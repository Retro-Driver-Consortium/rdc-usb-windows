"""run_wkndis.py - rdc-winwdm's NDIS 5 host (WKNDIS.SYS) read in a guest with a hosted USB miniport.

  run_wkndis.py nt  --system nt40 --dev usbnet|rtl8157 --base DISK --cdrom NT40.ISO --winwdm DIR --usb DIR
                    --miniport SYS --inf INF --service NAME --run DIR --qemu EXE [--port N]
                    [--ip A.B.C.D --mask M --peer A.B.C.D] [--pcap]
  run_wkndis.py w95 --dev usbnet|rtl8157 --base DISK --boot BOOT98SE.IMG --winwdm DIR --usb DIR
                    --miniport SYS --service NAME --run DIR --qemu EXE [--port N] [--ip ... --peer ...]
  run_wkndis.py check nt|w95 RUNDIR      the checks again over a run folder
  run_wkndis.py selftest                 media and checks on made-up texts, no guest

What a reading is (rdc-winwdm design record 0030; its roadmap tasks 6.2-R, 6.3-R, 6.4-R and 7.4-R):

NT 4.0. The machine is tests/guests/nt/ntvm.py's NT 4.0 machine with QEMU's qemu-xhci at 00:05.0 and, on its
port 1, the leg's device: QEMU's usb-net (--dev usbnet; user networking, so the guest's DHCP server and the
peer it pings are QEMU's 10.0.2.2) or a real Realtek RTL8157 passed by usb-host (--dev rtl8157; the peer is
the host's adapter, --peer, and the guest takes --ip/--mask). A copy-on-write overlay is made over the
installed disk (--base, only read). The steps, each with a screen:
 1. A:\\RUN.CMD: WKNDIS.SYS copied into System32\\Drivers (where WDMHOST.SYS loads it as ndis.sys, record 0030
    section 3.2), HOSTCTL install of rdc-usb-windows' xHCI driver with its INF and of the miniport with its INF
    (record 0030 section 3.3: the miniport is a WDM function driver the host starts for its USB device),
    HOSTCTL boot (the host starts with the system, so that the adapter can be claimed at the next start),
    HOSTCTL start, 40 s, the tree and the log.
 2. The system's network setup (Control Panel, Network: "Windows NT Networking is not installed"), driven by
    keys: wired, Select from list, Have Disk, A:\\, the option "WINWDM network adapter (Windows NT 3.50,
    3.51 and 4.0)" of WINWDM's OEMSETUP.INF, TCP/IP alone, the system's files from the CD (D:\\I386), DHCP
    yes, the bindings, the network started, the workgroup, Finish, the restart declined.
 3. A:\\POST.CMD: the keys the network setup made, exported (the card, WKNDIS3, its card service, TCP/IP's
    linkage); with --ip, NET.REG imported (the card's TCP/IP parameters: no DHCP, the address).
 4. The system restarted from the Start menu; logged on again; A:\\TEST.CMD: ipconfig /all, ping of the peer
    100 times with 32 bytes and 100 times with 982 bytes (a 1024-byte frame), on --dev rtl8157 the bulk
    transfer (FTP, active mode: a 4 MiB file got from the rig's server on --peer:2121 and put back, twice,
    the host comparing each with what it sent), HOSTCTL tree and log;
    then PLUGOUT.TXT, on which the rig unplugs the device (QMP device_del), plugs it again 15 s later, and the
    guest pings 100 times more after 60 s, then ipconfig, the tree and the log again; DONE.TXT.
 5. Shut down from the Start menu; the floppy's texts kept.

Windows 95 OSR2 (--dev usbnet): the setup and replug reading are in w95_wkndis.py (see the README).

Exit: 0 every check passed, 1 a check failed, 2 the run did not finish, 3 the guest stopped, 4 a file missing.
Every run is an emulator reading (QEMU) and is recorded as one.
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "nt"))
import floppy  # noqa: E402
import ntvm  # noqa: E402

PEER_QEMU = "10.0.2.2"
NET_MAC = "52:54:00:12:34:56"
REAL = {"rtl8157": dict(vid=0x0BDA, pid=0x8157, name="Realtek RTL8157", mbps="5000")}
IGNORED_LIBUSB = "libusb_kernel_driver_active: -12 [NOT_SUPPORTED]"
OPTION_TEXT = "WINWDM network adapter (Windows NT 3.50, 3.51 and 4.0)"
CARD_SERVICE = "WkNdisA1"     # the card's service OEMSETUP.INF makes for the first card (read on NT 4.0)
BULK_BYTES = 4 * 1024 * 1024
NT3 = ("nt31", "nt35", "nt351")      # NT 3.x: Program Manager, no Start menu, no regedit /e (see NtReading.logon_nt3)


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def crlf(text):
    return text.replace("\r\n", "\n").replace("\n", "\r\n").encode("ascii")


def say(run, msg):
    line = "%s %s" % (time.strftime("%H:%M:%S"), msg)
    print(line)
    sys.stdout.flush()
    with open(os.path.join(run, "host.log"), "a") as f:
        f.write(line + "\n")


# ------------------------------------------------------------------ media (NT)

def nt_run_cmd(service, miniport, inf):
    return "\n".join([
        "@echo off",
        "copy a:\\wkndis.sys %SystemRoot%\\system32\\drivers\\wkndis.sys > a:\\r1copy.txt",
        "a:\\hostctl install rdcuxhci a:\\rdcuxhci.sys /inf a:\\rdcuxhcw.inf > a:\\r1inst1.txt",
        "a:\\hostctl install %s a:\\%s /inf a:\\%s > a:\\r1inst2.txt" % (service, miniport, inf),
        "a:\\hostctl boot > a:\\r1boot.txt",
        "a:\\hostctl start > a:\\r1start.txt",
        "a:\\hostctl hold NUL 40 > nul",
        "a:\\hostctl tree > a:\\r1tree.txt",
        "a:\\hostctl log > a:\\r1log.txt",
        "echo DONE > a:\\done1.txt", ""])


def nt_post_cmd(static):
    keys = [("p2wk3", "HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\WKNDIS3"),
            ("p2card", "HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\" + CARD_SERVICE),
            ("p2cards", "\"HKEY_LOCAL_MACHINE\\Software\\Microsoft\\Windows NT\\CurrentVersion\\NetworkCards\""),
            ("p2tcpl", "HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Tcpip\\Linkage")]
    lines = ["@echo off"]
    if static:
        lines.append("regedit /s a:\\net.reg")
    lines += ["regedit /e a:\\%s.txt %s" % (n, k) for n, k in keys]
    lines += ["echo DONE > a:\\done2.txt", ""]
    return "\n".join(lines)


def guest_pings(peer, host_pings, names, marker):
    """The guest pings the peer; or, where the peer answers no echo request (this machine's firewall answers
    none on its adapter, and the rig changes no setting of it), the guest writes MARKER and waits while the
    host pings the guest, whose replies the host's firewall lets in as answers."""
    if host_pings:
        return ["echo P > a:\\%s" % marker, "a:\\hostctl hold NUL 240 > nul"]
    return ["ping -n 100 -l %d %s > a:\\%s" % (size, peer, n) for n, size in names]


def nt_test_cmd(peer, bulk, host_pings=False, large_replug=False):
    lines = ["@echo off", "ipconfig /all > a:\\t3ipc.txt"] + \
        guest_pings(peer, host_pings, [("t3ping1.txt", 32), ("t3ping2.txt", 982)], "pingme1.txt")
    if bulk:
        # the bulk transfer both ways: a 4 MiB file got from the host's FTP server and put back, twice; the
        # host compares what came back with what it sent (FtpServer, port 2121)
        lines += ["ftp -n -s:a:\\ftp.scr > a:\\t3ftp.txt"]
    else:
        # the sustained load where QEMU's user network takes no connection into the guest (FTP's active
        # mode): 500 full frames (1472 bytes of data) and 100 echo requests of 8000 bytes, six fragments each
        lines += ["ping -n 500 -l 1472 %s > a:\\t3ping3.txt" % peer,
                  "ping -n 100 -l 8000 %s > a:\\t3ping4.txt" % peer]
    lines += ["a:\\hostctl tree > a:\\t3tree.txt",
              "a:\\hostctl log > a:\\t3log.txt",
              "echo OUT > a:\\plugout.txt",
              "a:\\hostctl hold NUL 75 > nul"] + \
        guest_pings(peer, host_pings, [("t4ping.txt", 32)], "pingme2.txt") + \
             ["ipconfig /all > a:\\t4ipc.txt",
              "a:\\hostctl tree > a:\\t4tree.txt",
              "a:\\hostctl log > a:\\t4log.txt",
              "echo DONE > a:\\done.txt", ""]
    if large_replug:
        lines.insert(lines.index("ipconfig /all > a:\\t4ipc.txt"),
                     "ping -n 100 -l 8000 %s > a:\\t4large.txt" % peer)
    return "\n".join(lines)


def ftp_script(peer):
    return "\n".join(["open %s 2121" % peer, "user rdc rdc", "binary", "get bulk.bin c:\\bulk.bin",
                      "put c:\\bulk.bin back1.bin", "get bulk.bin c:\\bulk2.bin", "put c:\\bulk2.bin back2.bin",
                      "bye", ""])


class FtpServer:
    """The host's side of the bulk transfer: a minimal FTP server (USER, PASS, TYPE, PORT, RETR, STOR, QUIT)
    on PEER:2121, active mode only (NT 4.0's and Windows 95's ftp.exe send PORT). It serves bulk.bin and
    keeps each file stored, with the time each transfer took; nothing else is served or written."""

    def __init__(self, host, data, folder, port=2121):
        import socket
        import threading
        self.data, self.folder, self.log = data, folder, []
        self.s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.s.bind((host, port))
        self.s.listen(2)
        self.s.settimeout(1)
        self.stop = False
        self.t = threading.Thread(target=self.loop, daemon=True)
        self.t.start()

    def note(self, m):
        self.log.append("%s %s" % (time.strftime("%H:%M:%S"), m))

    def loop(self):
        import socket
        while not self.stop:
            try:
                c, addr = self.s.accept()
            except socket.timeout:
                continue
            except OSError:
                return
            self.note("control from %s:%d" % addr)
            try:
                self.session(c)
            except Exception as e:
                self.note("session error %r" % e)
            c.close()

    def session(self, c):
        import socket
        f = c.makefile("rwb")

        def reply(t):
            f.write((t + "\r\n").encode())
            f.flush()
        reply("220 rdc wkndis rig")
        dest = None
        c.settimeout(600)
        while True:
            line = f.readline().decode("latin-1").strip()
            if not line:
                return
            cmd, _, arg = line.partition(" ")
            cmd = cmd.upper()
            self.note("> " + (cmd if cmd == "PASS" else line))
            if cmd == "USER":
                reply("331 password")
            elif cmd == "PASS":
                reply("230 in")
            elif cmd in ("TYPE", "MODE", "STRU"):
                reply("200 ok")
            elif cmd == "PORT":
                p = [int(x) for x in arg.split(",")]
                dest = ("%d.%d.%d.%d" % tuple(p[:4]), p[4] * 256 + p[5])
                reply("200 port")
            elif cmd in ("RETR", "STOR") and dest:
                if cmd == "RETR" and arg != "bulk.bin":
                    reply("550 no such file")
                    continue
                reply("150 opening")
                d = socket.create_connection(dest, 30)
                t0 = time.time()
                if cmd == "RETR":
                    d.sendall(self.data)
                    n = len(self.data)
                else:
                    chunks = []
                    while True:
                        b = d.recv(65536)
                        if not b:
                            break
                        chunks.append(b)
                    got = b"".join(chunks)
                    n = len(got)
                    name = os.path.basename(arg)
                    with open(os.path.join(self.folder, name), "wb") as o:
                        o.write(got)
                    self.note("stored %s: %d bytes, %s" % (name, n, "EQUAL" if got == self.data else "DIFFERENT"))
                d.close()
                dt = max(time.time() - t0, 0.001)
                self.note("%s %s: %d bytes in %.2f s (%.0f KB/s)" % (cmd, arg, n, dt, n / dt / 1024))
                reply("226 done")
                dest = None
            elif cmd == "QUIT":
                reply("221 bye")
                return
            else:
                reply("502 not here")

    def close(self):
        self.stop = True
        try:
            self.s.close()
        except OSError:
            pass


def multi_sz(*items):
    b = "".join(i + "\0" for i in items) + "\0"
    return ",".join("%02x" % ord(c) for c in b)


def net_reg(ip, mask):
    """The card's TCP/IP parameters as NT 4.0's TCP/IP reads them: no DHCP, one address."""
    k = "HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\%s\\Parameters\\Tcpip" % CARD_SERVICE
    return "\n".join(["REGEDIT4", "", "[%s]" % k, "\"EnableDHCP\"=dword:00000000",
                      "\"IPAddress\"=hex(7):%s" % multi_sz(ip), "\"SubnetMask\"=hex(7):%s" % multi_sz(mask),
                      "\"DefaultGateway\"=hex(7):%s" % multi_sz(""), ""])


def bulk_data():
    """4 MiB that no compression shortens and every run makes the same: a counter hashed."""
    out = bytearray()
    i = 0
    while len(out) < BULK_BYTES:
        out += hashlib.sha256(b"wkndis-bulk-%d" % i).digest()
        i += 1
    return bytes(out[:BULK_BYTES])


def nt_floppy(a, out, work):
    stage = os.path.join(work, "floppy-files")
    os.makedirs(stage, exist_ok=True)
    files = []

    def put(src, name=None):
        d = os.path.join(stage, (name or os.path.basename(src)).upper())
        shutil.copyfile(src, d)
        files.append(d)
    for n in ("WDMHOST.SYS", "HOSTCTL.EXE", "WKNDIS.SYS", "WKNDIS3.SYS", "WKNDIS31.SYS"):
        put(os.path.join(a.winwdm, n))
    put(os.path.join(a.winwdm, "NT3", "OEMSETUP.INF"))
    put(os.path.join(a.usb, "rdcuxhci.sys"))
    put(os.path.join(a.usb, "rdcuxhcw.inf"))
    put(a.miniport)
    put(a.inf)
    made = {"RUN.CMD": nt_run_cmd(a.service, os.path.basename(a.miniport), os.path.basename(a.inf)),
            "POST.CMD": nt_post_cmd(bool(a.ip)),
            "TEST.CMD": nt_test_cmd(a.peer or PEER_QEMU, a.dev != "usbnet", a.dev != "usbnet",
                        getattr(a, "release_replug_check", False))}
    if a.ip:
        made["NET.REG"] = net_reg(a.ip, a.mask)
    if a.dev != "usbnet":
        made["FTP.SCR"] = ftp_script(a.peer)
    for n, t in made.items():
        p = os.path.join(stage, n)
        with open(p, "wb") as f:
            f.write(crlf(t))
        files.append(p)
    floppy.make(out, files, label="WKNDIS")
    return files


# ------------------------------------------------------------------ machine

def nt_machine(a, disk, fl, run):
    s = ntvm.SYSTEMS[a.system]
    args = ["-machine", "pc", "-cpu", s["cpu"], "-m", str(s["mem"]), "-display", "none", "-vga", "std",
            "-rtc", "base=localtime", "-no-shutdown",
            "-drive", "file=%s,format=qcow2,if=ide,index=0" % disk, "-boot", "c",
            "-drive", "file=%s,format=raw,if=floppy,index=0" % fl,
            ] + (["-drive", "file=%s,media=cdrom,if=ide,index=2,readonly=on" % a.cdrom] if a.cdrom else []) + [
            "-debugcon", "file:%s" % os.path.join(run, "debugcon.log"), "-global", "isa-debugcon.iobase=0xe9",
            "-serial", "file:%s" % os.path.join(run, "com1.log"),
            "-device", "qemu-xhci,id=xh,addr=0x5"] + s["extra"]
    if getattr(a, "srcdir", None):
        # NT 3.1 cannot read an ATAPI CD (no D: in the guest, read in a hold): the system's I386 folder is given as
        # a FAT16 disk (QEMU's vvfat, writes kept in a temporary overlay), the second disk on the first IDE channel
        args += ["-drive", "if=ide,index=1,driver=vvfat,dir=%s,fat-type=16,snapshot=on" % a.srcdir]
    if a.dev == "usbnet":
        # --no-dhcp: an isolated hub port, no DHCP server: the real device's case with QEMU's device
        net = "hubport,id=n0,hubid=7" if getattr(a, "no_dhcp", False) else "user,id=n0"
        args += ["-netdev", net, "-device", usbnet_device()]
    else:
        args += ["-net", "none"]
    if a.pcap:
        args += ["-trace", "usb_xhci_*", "-D", os.path.join(run, "qtrace.log")]
    return args


def usbnet_device():
    return "usb-net,id=dev1,netdev=n0,bus=xh.0,port=1,mac=%s" % NET_MAC


class Guest:
    def __init__(self, qemu, args, run, port):
        self.run, self.port = run, port
        cmd = [qemu] + args + ["-qmp", "tcp:127.0.0.1:%d,server=on,wait=off" % port]
        with open(os.path.join(run, "cmdline.txt"), "a") as f:
            f.write(subprocess.list2cmdline(cmd) + "\n")
        self.out = open(os.path.join(run, "qemu.log"), "ab")
        self.p = subprocess.Popen(cmd, stdout=self.out, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL)
        with open(os.path.join(run, "pids.txt"), "a") as f:
            f.write("%d qemu\n" % self.p.pid)
        self.q = ntvm.Qmp(port, timeout=60)

    def status(self):
        try:
            return self.q.cmd("query-status")["status"]
        except Exception:
            return "gone"

    def quit(self):
        try:
            self.q.cmd("quit")
        except Exception:
            pass
        try:
            self.p.wait(30)
        except Exception:
            self.p.kill()
        self.out.close()


class NtReading:
    def __init__(self, a):
        self.a = a
        self.run = os.path.abspath(a.run)
        self.n = 0
        self.fl = os.path.join(self.run, "floppy.img")
        self.notes = []
        self.nt3 = a.system in NT3

    def shot(self, label):
        self.n += 1
        try:
            self.g.q.shot(os.path.join(self.run, "%02d-%s.png" % (self.n, label)))
        except Exception as e:
            say(self.run, "screen %s not taken: %s" % (label, e))

    def keys(self, *ks, wait=0.6):
        for k in ks:
            self.g.q.key(k, wait)

    def type(self, text):
        self.g.q.type(text)

    def settle(self, label, least, most, step=6):
        """Waits LEAST seconds, then until the screen stays the same for STEP seconds (at most MOST)."""
        time.sleep(least)
        scratch = os.path.join(self.run, "settle.ppm")
        prev, t0 = None, time.time()
        while time.time() - t0 < most:
            if self.g.status() not in ("running",):
                break
            try:
                self.g.q.cmd("screendump", filename=scratch)
            except Exception:
                break
            time.sleep(0.3)
            with open(scratch, "rb") as f:
                cur = f.read()
            if cur == prev:
                break
            prev = cur
            time.sleep(step)
        self.shot(label)

    def wizard_active(self):
        """Whether the network setup's wizard, whose title bar is the screen's top rows, is the active window:
        NT 4.0's active caption is navy (0, 0, 128), an inactive one grey (128, 128, 128)."""
        scratch = os.path.join(self.run, "title.ppm")
        try:
            self.g.q.cmd("screendump", filename=scratch)
            time.sleep(0.5)
            b = open(scratch, "rb").read()
        except Exception:
            return False
        parts = b.split(b"\n", 3)          # P6, width height, 255, pixels
        try:
            w = int(parts[1].split()[0])
        except (IndexError, ValueError):
            return False
        o = (11 * w + 200) * 3
        r, g, bl = parts[3][o:o + 3]
        say(self.run, "wizard caption pixel %d,%d,%d" % (r, g, bl))
        return bl >= 100 and r < 40 and g < 40

    def stop_screen(self):
        try:
            rows = self.g.q.text(os.path.join(self.run, "vram.bin"))
        except Exception:
            return None
        t = "\n".join(rows)
        if "STOP" in t and ("0x" in t or "***" in t):
            with open(os.path.join(self.run, "stop-screen.txt"), "a") as f:
                f.write(t.rstrip() + "\n")
            return next((r.strip() for r in t.splitlines() if "STOP" in r), "STOP")
        return None

    def dead(self, label):
        st = self.g.status()
        if st != "running":
            self.shot("stopped-" + label)
            return "guest status " + st
        stop = self.stop_screen()
        if stop:
            self.shot("STOP-" + label)
            return "blue screen: " + stop
        if self.a.dev != "usbnet":
            other = libusb_other(os.path.join(self.run, "qemu.log"))
            if other:
                # lane realdev's rule for a real device (rdc-usb-windows record 0017 s5.1): any libusb line but
                # the ignored one stops the reading, the device taken away first
                try:
                    self.g.q.cmd("device_del", id="rdreal")
                except Exception:
                    pass
                self.shot("libusb-" + label)
                return "libusb line: " + other[0]
        return None

    def wait_file(self, name, limit, label):
        t0 = time.time()
        while time.time() - t0 < limit:
            try:
                floppy.get(self.fl, name)
                return True
            except (KeyError, OSError, ValueError):
                pass
            r = self.dead(label)
            if r:
                say(self.run, "GUEST STOPPED waiting for %s: %s" % (name, r))
                return None
            time.sleep(5)
        say(self.run, "TIMEOUT: no %s after %d s" % (name, limit))
        self.shot("timeout-" + label)
        return False

    def logon(self, label):
        self.settle("boot-" + label, 60, 420)
        r = self.dead("boot-" + label)
        if r:
            return r
        if self.nt3:
            return self.logon_nt3(label)
        self.keys("ctrl-alt-delete", wait=3)
        self.keys("alt-u", wait=1)
        self.type("Administrator")
        self.keys("ret")
        self.settle("logon-" + label, 30, 300)
        self.keys("ret", wait=3)     # the Welcome box
        self.keys("ctrl-esc", wait=2)
        self.keys("r", wait=2)
        self.type("cmd\n")
        self.settle("cmd-" + label, 5, 60, 3)
        return self.dead("cmd-" + label)

    def logon_nt3(self, label):
        """NT 3.x: Ctrl+Alt+Del; the first logon types the user name (the box's field is empty), a later
        one finds Administrator in it already and the password field active (typing the name there is refused:
        read on NT 3.51); Program Manager's File, Run opens a command prompt (there is no Start menu)."""
        self.keys("ctrl-alt-delete", wait=10)     # NT 3.1 took more than 3 s to show the logon box; a second press would end it
        self.shot("logon-box-" + label)
        if label == "1":
            self.type("Administrator")
        self.keys("ret")
        self.settle("logon-" + label, 40, 300)
        self.keys("alt-f", wait=2)
        self.keys("r", wait=2)
        self.type("cmd")
        self.keys("ret")
        self.settle("cmd-" + label, 8, 60, 3)
        return self.dead("cmd-" + label)

    def restart(self):
        """Start, Shut Down, Restart the computer, Yes."""
        self.keys("ctrl-esc", wait=2)
        self.keys("u", wait=4)
        self.keys("alt-r", wait=1)
        self.keys("ret", wait=2)
        self.shot("restart")

    def shutdown(self):
        if self.nt3:
            # Program Manager's File, Shutdown (the choice "Shutdown" is the default); the command prompt first
            self.type("exit\n")
            time.sleep(3)
            self.keys("alt-f", wait=2)
            self.keys("s", wait=3)
            self.keys("ret", wait=2)
            self.settle("shutdown", 30, 240, 10)
            return
        self.keys("ctrl-esc", wait=2)
        self.keys("u", wait=4)
        self.keys("alt-s", wait=1)
        self.keys("ret", wait=2)
        self.settle("shutdown", 30, 240, 10)

    def network_setup_nt3(self):
        """NT 3.x's network setup, by keys, read on NT 3.51 (a screen after each step): Control Panel's
        Network says "Windows NT Networking is not installed. Install it now?" (Yes), the system's files from
        D:\\I386 (NT 3.51 offers it; NT 3.1 offers A:\\ and cannot see the CD, so its folder is a disk, see below),
        no card detection, the card <Other> Requires disk from manufacturer on A:\\, the INF's option, TCP/IP
        alone with DHCP, Network Settings OK, the workgroup, and Restart Computer."""
        self.type("control ncpa.cpl\n")
        self.settle("ncpa-ask", 8, 60, 3)                 # Windows NT Networking is not installed; Install it now? Yes
        self.keys("ret")
        self.settle("wiz-source", 8, 120, 3)              # the path of the distribution files
        self.type("D:\\I386")
        self.keys("ret")
        self.settle("wiz-detect", 20, 180, 4)             # Network Adapter Card Detection: Do Not Detect
        self.keys("alt-n")
        self.settle("wiz-detect2", 5, 60, 3)              # no card found, Continue (the other button is Remote)
        self.keys("ret")
        self.settle("wiz-card", 8, 120, 3)                # Add Network Adapter: the list's last row is <None>, the one before <Other>
        self.keys("end", "up")
        self.shot("wiz-card-other")
        self.keys("ret")
        self.settle("wiz-insert", 5, 60, 3)               # Insert Disk, A:\ is offered
        self.keys("ret")
        self.settle("wiz-oem-option", 8, 120, 3)          # Select OEM Option: 3.1's option, then 3.50/3.51/4.0's
        self.keys("end" if self.a.system == "nt35" else "down" if self.a.system == "nt351" else "up")
        self.shot("wiz-oem-chosen")
        self.keys("ret")
        if self.a.system == "nt31":
            return self.network_setup_nt31_tcpip()
        self.settle("wiz-protocols", 15, 180, 4)          # TCP/IP ticked alone
        self.keys("ret")
        self.settle("wiz-tcpip", 20, 300, 4)              # TCP/IP Installation Options: Enable Automatic DHCP Configuration
        self.keys("alt-e")
        self.shot("wiz-tcpip-dhcp")
        self.keys("ret")
        self.settle("wiz-settings", 40, 600, 6)           # Network Settings listing the card; OK
        self.keys("ret")
        self.nt3_finish()

    def nt3_finish(self):
        if self.a.system == "nt31":
            # NT 3.1 with the network unable to start: "Network Setup Warning ... failed to start", its OK first
            # (with no box the key is the workgroup's OK and the later keys land on the restart box)
            self.settle("wiz-after-settings", 15, 300, 4)
            self.keys("ret")
        self.settle("wiz-workgroup", 15, 300, 4)          # Domain/Workgroup Settings: WORKGROUP; OK
        self.keys("ret")
        self.settle("wiz-restart-ask", 30, 600, 6)        # Networking is now installed; Restart Computer
        self.keys("ret", wait=2)
        self.shot("wiz-restarting")

    def network_setup_nt31_tcpip(self):
        """NT 3.1, read in a held guest: after the card the setup offers no protocols (NetBEUI is there), and
        Network Settings, Add Software, TCP/IP Protocol (the list's type-ahead: t), the files again from
        D:\\I386; Network Settings OK brings TCP/IP Configuration, which has no DHCP: the address, the mask
        (set after the address, which fills in a class mask) and the gateway of QEMU's user network. With
        WKNDIS31.SYS unable to load the network cannot start and the setup says so (read: system error 127)."""
        self.settle("wiz-settings", 40, 600, 6)           # Network Settings: the card, NetBEUI
        self.keys("alt-s")                                # Add Software...
        self.settle("wiz-addsoft", 8, 120, 3)
        self.type("t")                                    # TCP/IP Protocol
        self.shot("wiz-addsoft-tcpip")
        self.keys("ret")
        self.settle("wiz-source2", 10, 180, 3)            # the path asked for again, A:\ offered
        self.type("D:\\I386")
        self.keys("ret")
        self.settle("wiz-settings2", 40, 600, 6)          # Network Settings again
        self.keys("ret")                                  # OK
        self.settle("wiz-tcpip-config", 20, 300, 4)       # TCP/IP Configuration
        self.keys("alt-i")
        self.type("10.0.2.15")
        self.keys("alt-u")
        self.type("255.255.255.0")
        self.keys("alt-d")
        self.type("10.0.2.2")
        self.shot("wiz-tcpip-config-filled")
        self.keys("ret")
        self.nt3_finish()

    def network_setup(self):
        """The network setup's wizard, by keys; a screen after each step."""
        if self.nt3:
            return self.network_setup_nt3()
        self.type("control ncpa.cpl\n")
        self.settle("ncpa-ask", 6, 60, 3)                 # Windows NT Networking is not installed; Yes
        self.keys("ret")
        self.settle("wiz-wired", 5, 60, 3)                # Wired to the network (ticked)
        self.keys("alt-n")
        self.settle("wiz-adapters", 4, 60, 3)
        self.keys("alt-s")                                # Select from list...
        self.settle("wiz-select", 5, 120, 3)
        self.keys("alt-h")                                # Have Disk...
        self.settle("wiz-insert", 3, 60, 3)
        self.type("A:\\")
        self.keys("ret")
        self.settle("wiz-oem-option", 5, 120, 3)          # Select OEM Option: the INF's two options
        self.keys("down", "down")                         # the list is sorted: 3.1, then 3.50/3.51/4.0
        self.shot("wiz-oem-chosen")
        self.keys("ret")
        self.settle("wiz-adapter-listed", 4, 60, 3)
        self.keys("alt-n")
        self.settle("wiz-protocols", 4, 60, 3)            # TCP/IP ticked alone
        self.keys("alt-n")
        self.settle("wiz-services", 4, 60, 3)
        self.keys("alt-n")
        self.settle("wiz-ready", 4, 60, 3)
        self.keys("alt-n")
        self.settle("wiz-source", 6, 120, 3)              # Setup needs to copy some Windows NT files
        self.type("D:\\I386")
        self.keys("ret")
        self.settle("wiz-dhcp", 25, 300, 4)               # TCP/IP Setup: DHCP? Yes
        self.keys("alt-y")
        self.settle("wiz-bindings", 20, 300, 4)
        self.keys("alt-n")
        self.settle("wiz-start", 4, 60, 3)                # ready to start the network
        self.keys("alt-n")
        if self.a.dev != "usbnet" or getattr(self.a, "no_dhcp", False):
            # A real device's network has no DHCP server: the network's start waits for one (the screen stands
            # still under the hourglass) and then says "The DHCP client could not obtain an IP address", answered
            # No (read with the RTL8157, run final.realdev.nt4-rtl8157); POST.CMD writes the static address.
            self.settle("wiz-dhcp-wait", 150, 400, 4)
            self.keys("alt-n")
            # The box closes leaving no window active (read in final.realdev.nt4-rtl8157-r2: both title bars
            # grey, the next keys lost): Alt+Tab until the wizard's title bar, at the top of the screen, is the
            # active colour again.
            for _ in range(4):
                time.sleep(3)
                if self.wizard_active():
                    break
                self.keys("alt-tab", wait=2)
            self.shot("wiz-dhcp-closed")
        self.settle("wiz-workgroup", 20, 300, 4)
        self.keys("alt-n")
        self.settle("wiz-finish", 8, 120, 4)
        self.keys("ret")
        self.settle("wiz-restart-ask", 4, 60, 3)          # restart now? No
        self.keys("alt-n")
        self.settle("wiz-closed", 4, 60, 3)

    # the device out and in again
    def replug(self):
        q = self.g.q
        if self.a.dev == "usbnet":
            r1 = q.cmd("device_del", id="dev1")
            time.sleep(15)
            dev = usbnet_device().split(",")
            props = dict(p.split("=", 1) for p in dev[1:])
            r2 = q.cmd("device_add", driver=dev[0], **props)
        else:
            r1 = q.cmd("device_del", id="rdreal")
            time.sleep(15)
            r2 = self.plug_real()
        say(self.run, "unplugged (%s) and plugged again (%s)" % (r1, r2))

    def host_ping(self, name, size):
        r = subprocess.run(["ping", "-n", "100", "-l", str(size), "-w", "1000", self.a.ip],
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        with open(os.path.join(self.run, name), "wb") as f:
            f.write(r.stdout)
        tail = r.stdout.decode("latin-1").strip().splitlines()[-3:]
        say(self.run, "host ping %s, %d bytes: %s" % (self.a.ip, size, " / ".join(t.strip() for t in tail)))

    def plug_real(self):
        d = REAL[self.a.dev]
        r = self.g.q.cmd("device_add", driver="usb-host", id="rdreal", bus="xh.0", port="4",
                         vendorid=d["vid"], productid=d["pid"])
        time.sleep(5)
        info = self.g.q.hmp("info usb")
        say(self.run, "usb-host %s: %s" % (d["name"], info.strip().replace("\r\n", " / ")))
        with open(os.path.join(self.run, "info-usb.txt"), "a") as f:
            f.write(info + "\n")
        return r

    def go(self):
        a = self.a
        os.makedirs(self.run, exist_ok=True)
        disk = os.path.join(self.run, "disk.qcow2")
        nt_floppy(a, self.fl, self.run)
        qimg = os.path.join(os.path.dirname(a.qemu), "qemu-img.exe")
        if not os.path.exists(qimg):
            qimg = "qemu-img"
        fmt = "qcow2" if a.base.lower().endswith(".qcow2") else "raw"
        subprocess.run([qimg, "create", "-q", "-f", "qcow2", "-b", os.path.abspath(a.base), "-F", fmt, disk],
                       check=True)
        say(self.run, "overlay on %s" % a.base)
        self.ftp = None
        if a.dev != "usbnet":
            self.ftp = FtpServer(a.peer, bulk_data(), self.run)
            say(self.run, "FTP server on %s:2121" % a.peer)
        self.g = Guest(a.qemu, nt_machine(a, disk, self.fl, self.run), self.run, a.port)
        rc = 2
        try:
            rc = self.steps()
        except Exception as e:
            say(self.run, "rig error: %r" % e)
            rc = 2
        finally:
            self.g.quit()
            say(self.run, "QEMU ended")
            if self.ftp:
                self.ftp.close()
                with open(os.path.join(self.run, "ftp-server.log"), "w") as f:
                    f.write("\n".join(self.ftp.log) + "\n")
                for n in ("back1.bin", "back2.bin"):
                    try:
                        os.remove(os.path.join(self.run, n))
                    except OSError:
                        pass
            self.collect()
            for f in (disk, os.path.join(self.run, "vram.bin"), os.path.join(self.run, "settle.ppm")):
                try:
                    os.remove(f)
                except OSError:
                    pass
        return rc

    def steps(self):
        a = self.a
        if a.dev != "usbnet":
            self.plug_real()
        r = self.logon("1")
        if r:
            say(self.run, "FAILED at the first logon: " + r)
            return 3
        self.type("a:\\run\n")
        ok = self.wait_file("DONE1.TXT", 300, "run")
        self.shot("run-done")
        if ok is None:
            return 3
        if not ok:
            return 2
        self.network_setup()
        r = self.dead("network-setup")
        if r:
            say(self.run, "GUEST STOPPED in the network setup: " + r)
            return 3
        if not self.nt3:
            self.type("a:\\post\n")
            ok = self.wait_file("DONE2.TXT", 120, "post")
            self.shot("post-done")
            if not ok:
                return 3 if ok is None else 2
            self.restart()
        # (NT 3.x: no regedit to export keys, so no POST.CMD; the network setup's last box restarts the system)
        r = self.logon("2")
        if r:
            say(self.run, "FAILED at the second logon: " + r)
            return 3
        self.type("a:\\test\n")
        if a.dev != "usbnet":
            ok = self.wait_file("PINGME1.TXT", 600, "test")
            if not ok:
                return 3 if ok is None else 2
            self.host_ping("hping1.txt", 32)
            self.host_ping("hping2.txt", 982)
        ok = self.wait_file("PLUGOUT.TXT", 1200, "test")
        self.shot("test-plugout")
        if not ok:
            return 3 if ok is None else 2
        self.replug()
        if a.dev != "usbnet":
            ok = self.wait_file("PINGME2.TXT", 600, "test2")
            if not ok:
                return 3 if ok is None else 2
            self.host_ping("hping3.txt", 32)
        ok = self.wait_file("DONE.TXT", 900, "test2")
        self.shot("test-done")
        if not ok:
            return 3 if ok is None else 2
        self.shutdown()
        return 0

    def collect(self):
        out = os.path.join(self.run, "floppy")
        os.makedirs(out, exist_ok=True)
        try:
            for name, _, _, _ in floppy.entries(self.fl)[1]:
                if name.upper().endswith(".TXT"):
                    with open(os.path.join(out, name), "wb") as f:
                        f.write(floppy.get(self.fl, name))
        except Exception as e:
            say(self.run, "floppy unreadable: %s" % e)


# ------------------------------------------------------------------ checks

def text(path):
    """A text the guest wrote: REGEDIT's exports are UTF-16 on NT 4.0, the rest ANSI."""
    try:
        b = open(path, "rb").read()
    except OSError:
        return None
    if b[:2] == b"\xff\xfe":
        return b[2:].decode("utf-16-le", "replace")
    return b.decode("latin-1")


def ping_lost(t):
    """(sent, received, lost) of NT's ping summary, or None."""
    m = re.search(r"Sent = (\d+), Received = (\d+), Lost = (\d+)", t or "")
    return tuple(int(x) for x in m.groups()) if m else None


def ping_replies(t):
    """NT 4.0's ping prints no summary: the replies counted against the requests."""
    if t is None:
        return None
    m = re.search(r"Host \S+ replied to (all )?(\d+) of the (\d+) pings", t)
    if m:      # NT 3.1's ping: "Host 10.0.2.2 replied to all 100 of the 100 pings" (its replies are not one per line)
        sent = int(m.group(3))
        got = int(m.group(2))
        return got, sent - got
    replies = len(re.findall(r"^Reply from ", t, re.M))
    fails = len(re.findall(r"^(Request timed out|Destination host unreachable|.*TTL expired|PING: transmit failed)", t, re.M))
    return replies, fails


def nt_checks(run, dev, service, peer, ip, system="nt40", large_replug=False):
    d = (text(os.path.join(run, "debugcon.log")) or "").replace(chr(13), "")   # the host writes CR LF, the kernel LF
    fl = lambda n: text(os.path.join(run, "floppy", n))   # noqa: E731
    c = []

    def add(task, what, ok, seen=""):
        c.append(dict(task=task, check=what, passed=bool(ok), seen=seen[:400]))
    m = re.search(r"^host: node (\d+) rdcuxhci start device -> 0$", d, re.M)
    add("6.2-R", "the xHCI controller started under WDMHOST (host: node N rdcuxhci start device -> 0)", m)
    m = re.search(r"^host: node (\d+) child of \d+: (USB\\VID_\w+&PID_\w+) .* -> %s$" % service, d, re.M)
    add("6.2-R", "the USB device given the miniport (host: node N child ... -> %s)" % service, m, m.group(0) if m else "")
    m = re.search(r"^host: node (\d+) function %s AddDevice -> 0$" % service, d, re.M)
    add("6.2-R", "the miniport's AddDevice through WKNDIS.SYS (record 0030 s3.3)", m)
    bad = re.findall(r"^host: .*unresolved ndis\.sys!.*$|^host: ndis\.sys: WKNDIS\.SYS not loaded.*$", d, re.M)
    add("6.2-R", "WKNDIS.SYS loaded as ndis.sys, no NDIS name unresolved", not bad, "; ".join(bad))
    m = re.search(r"^wkndis: adapter ready, number (\d+)$", d, re.M)
    add("6.2-R", "the hosted adapter ready (wkndis: adapter ready, number N)", m, m.group(0) if m else "")
    f = re.findall(r"^wkndis: InitializeHandler failed.*$", d, re.M)
    add("6.2-R", "no failed InitializeHandler", not f, "; ".join(f))
    m = re.search(r"^host: node (\d+) %s start device -> 0$" % service, d, re.M)
    add("6.2-R", "the miniport's device started (host: node N %s start device -> 0)" % service, m)
    if dev != "usbnet":
        info = text(os.path.join(run, "info-usb.txt")) or ""
        add("6.2-R", "the real device passed at %s Mb/s (QEMU's info usb)" % REAL[dev]["mbps"],
            re.search(r"Speed %s Mb/s.*ID: rdreal" % REAL[dev]["mbps"], info), info.strip().replace("\n", " / ")[:300])
        other = libusb_other(os.path.join(run, "qemu.log"))
        add("6.2-R", "no libusb line but the ignored one (realdev's rule)", not other, "; ".join(other[:3]))
    stop = text(os.path.join(run, "stop-screen.txt"))
    add("6.2-R 6.4-R", "no blue screen", not stop, " | ".join((stop or "").splitlines()[:4]))
    if system not in NT3:
        cards = fl("P2CARDS.TXT") or ""
        add("7.4-R", "OEMSETUP.INF taken by NT 4.0's network setup: card 1, ServiceName %s, InfOption WKNDIS3" % CARD_SERVICE,
            re.search(r'"ServiceName"="%s"' % CARD_SERVICE, cards) and re.search(r'"InfOption"="WKNDIS3"', cards),
            cards.replace("\r\n", " | ")[:400])
        wk3 = fl("P2WK3.TXT") or ""
        add("7.4-R", "the WKNDIS3 service made with its image (ImagePath ...\\drivers\\wkndis3.sys, group NDIS)",
            re.search(r'"Group"="NDIS"', wk3) and "77,6b,6e,64,69,73,33,2e,73,79,73" in wk3.replace("\\\r\n  ", ""))
        card = fl("P2CARD.TXT") or ""
        add("7.4-R", "the card's Parameters: WaitSeconds 30, BusType 0, BusNumber 0, no AdapterNumber",
            re.search(r'"WaitSeconds"=dword:0000001e', card) and re.search(r'"BusType"=dword:00000000', card)
            and re.search(r'"BusNumber"=dword:00000000', card) and "AdapterNumber" not in card)
        tl = fl("P2TCPL.TXT") or ""
        add("7.4-R", "TCP/IP bound to the card (Tcpip\\Linkage Bind holds \\Device\\%s)" % CARD_SERVICE,
            multi_hex("\\Device\\" + CARD_SERVICE) in tl.replace("\\\r\n  ", "").lower())
    elif system == "nt351":
        # NT 3.50 also captures ipconfig, but its adapter format is unverified.
        # Miniport readiness and traffic check the NT 3.50 USB-net path.
        # NT 3.x has no regedit to export the keys: the network setup is read from ipconfig, whose
        # adapter is named by the card's service (the card's Parameters and the linkage are not read there)
        ipc0 = fl("T3IPC.TXT") or ""
        add("7.4-R", "OEMSETUP.INF taken by the network setup of %s: ipconfig lists the card %s (WINWDM NDIS 5 adapter)" % (system, CARD_SERVICE),
            re.search(r"adapter %s:" % CARD_SERVICE, ipc0) and "WINWDM NDIS 5 adapter" in ipc0, ipc0.replace(chr(13), "").replace(chr(10), " | ")[:400])
    if system not in ("nt31", "nt35"):
        ipc = fl("T3IPC.TXT") or ""
        want_ip = ip or "10.0.2.15"
        add("6.4-R", "ipconfig: the card has address %s" % want_ip, re.search(r"IP Address[ .]*: %s" % re.escape(want_ip), ipc),
            ipc.replace("\r\n", " | ")[:400])
        if dev == "usbnet":
            add("6.4-R", "ipconfig: the card's physical address is the device's (52-54-00-12-34-56)",
                "52-54-00-12-34-56" in ipc)
    hostp = lambda n: text(os.path.join(run, n))   # noqa: E731
    pings = [(fl, "T3PING1.TXT", "the guest pings %s 100 x 32 bytes" % peer),
             (fl, "T3PING2.TXT", "the guest pings %s 100 x 982 bytes (1024-byte frames)" % peer)]
    if dev != "usbnet":
        pings = [(hostp, "hping1.txt", "the host pings the guest %s 100 x 32 bytes" % ip),
                 (hostp, "hping2.txt", "the host pings the guest %s 100 x 982 bytes (1024-byte frames)" % ip)]
    for get, n, what in pings:
        r = ping_replies(get(n))
        add("6.2-R 6.4-R", "%s: every reply" % what, r and r[0] == 100 and r[1] == 0,
            "replies %s, failures %s" % r if r else "not read")
    if dev != "usbnet":
        ft = fl("T3FTP.TXT") or ""
        sv = text(os.path.join(run, "ftp-server.log")) or ""
        add("6.2-R", "bulk: ftp.exe's four transfers completed (226 four times)",
            len(re.findall(r"^226 ", ft, re.M)) >= 4, ft.replace("\r\n", " | ")[-400:])
        for n in ("back1.bin", "back2.bin"):
            add("6.2-R", "bulk: %d bytes got by the guest and put back as %s, equal to what the host sent" % (BULK_BYTES, n),
                re.search(r"stored %s: %d bytes, EQUAL" % (re.escape(n), BULK_BYTES), sv),
                " | ".join(l for l in sv.splitlines() if "bytes" in l)[:400])
    if dev == "usbnet":
        for n, count, what in (("T3PING3.TXT", 500, "500 x 1472 bytes (full frames)"),
                               ("T3PING4.TXT", 100, "100 x 8000 bytes (six fragments each)")):
            r = ping_replies(fl(n))
            add("6.2-R", "sustained: the guest pings %s %s: every reply" % (peer, what),
                r and r[0] == count and r[1] == 0, "replies %s, failures %s" % r if r else "not read")
    after = d[d.find("surprise removal"):] if "surprise removal" in d else ""
    add("6.4-R", "the unplug reached the host (host: node N surprise removal -> 0) and the adapter came back "
        "(a later wkndis: adapter ready)", re.search(r"^host: node \d+ surprise removal -> 0$", d, re.M)
        and re.search(r"^wkndis: adapter ready, number \d+$", after, re.M))
    r = ping_replies(fl("T4PING.TXT") if dev == "usbnet" else hostp("hping3.txt"))
    add("6.4-R", "after the unplug and plug: 100 x 32-byte pings, every reply (the instance kept)",
        r and r[0] == 100 and r[1] == 0, "replies %s, failures %s" % r if r else "not read")
    if large_replug:
        r = ping_replies(fl("T4LARGE.TXT"))
        add("6.4-R", "after replug: 100 x 8000-byte pings", r == (100, 0),
            "replies %s, failures %s" % r if r else "not read")
    return c


def libusb_other(path):
    """QEMU's libusb lines other than the one lane realdev ignores."""
    try:
        t = open(path, "rb").read().decode("latin-1")
    except OSError:
        return []
    return [l.strip() for l in t.splitlines() if "libusb" in l and IGNORED_LIBUSB not in l]


def multi_hex(s):
    return ",".join("%02x" % ord(ch) for ch in s).lower()


def finish(run, checks, rc, hashes, kind):
    failed = [c for c in checks if not c["passed"]]
    if rc == 0 and failed:
        rc = 1
    res = dict(kind=kind, exit=rc, checks=checks, hashes=hashes, emulator="QEMU",
               failed=len(failed), passed=len(checks) - len(failed))
    with open(os.path.join(run, "result.json"), "w") as f:
        json.dump(res, f, indent=1)
    for c in checks:
        say(run, "%s [%s] %s%s" % ("PASS" if c["passed"] else "FAIL", c["task"], c["check"],
                                   (" -- " + c["seen"]) if c["seen"] and not c["passed"] else ""))
    say(run, "exit %d (%d of %d checks passed)" % (rc, len(checks) - len(failed), len(checks)))
    return rc


def parse_args(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("op", choices=["nt", "w95", "check", "selftest"])
    ap.add_argument("--boot", help="w95: the MS-DOS 7.1 boot floppy (rdc-winwdm's BOOT98SE.IMG)")
    ap.add_argument("rest", nargs="*")
    ap.add_argument("--system", default="nt40")
    ap.add_argument("--dev", default="usbnet", choices=["usbnet"] + sorted(REAL))
    ap.add_argument("--base")
    ap.add_argument("--cdrom")
    ap.add_argument("--srcdir", help="nt31/nt35: a folder holding I386, presented on a FAT16 IDE disk")
    ap.add_argument("--winwdm")
    ap.add_argument("--usb")
    ap.add_argument("--miniport")
    ap.add_argument("--inf")
    ap.add_argument("--service")
    ap.add_argument("--run")
    ap.add_argument("--qemu")
    ap.add_argument("--port", type=int, default=int(os.environ.get("GUESTQ_PORTBASE", "47460")))
    ap.add_argument("--ip")
    ap.add_argument("--mask", default="255.255.0.0")
    ap.add_argument("--peer")
    ap.add_argument("--pcap", action="store_true")
    ap.add_argument("--hold", action="store_true", help="w95: extend the removal and replacement waits, and hold unplugged for 60 s after native retirement")
    ap.add_argument("--no-dhcp", action="store_true", help="usbnet on an isolated hub port: the rig's path for a network with no DHCP server, shaken without a real device")
    ap.add_argument("--release-replug-check", action="store_true",
                    help="USB-net: require 8000-byte echoes after replug and check Win95 node persistence across restart")
    ap.add_argument("--accept-osr2-pre-loss", action="store_true",
                    help="Win95 OSR2 only: credit 99/100 for the pre-replug 8000-byte burst")
    a = ap.parse_args(argv)
    if a.release_replug_check and a.dev != "usbnet":
        ap.error("--release-replug-check requires --dev usbnet")
    if a.accept_osr2_pre_loss and (a.op != "w95" or not a.release_replug_check):
        ap.error("--accept-osr2-pre-loss requires w95 --release-replug-check")
    return a


def main():
    a = parse_args()
    if a.op == "check":
        run = a.rest[1]
        with open(os.path.join(run, "result.json")) as f:
            r = json.load(f)
        with open(os.path.join(run, "args.json")) as f:
            args = json.load(f)
        rc = 2 if r["exit"] == 2 else 3 if r["exit"] == 3 else 0
        if a.rest[0] == "w95":
            return finish(run, w95_checks(run, args["peer"], args.get("release_replug_check", False),
                                          args.get("accept_osr2_pre_loss", False)), rc, r["hashes"], "w95")
        return finish(run, nt_checks(run, args["dev"], args["service"], args["peer"], args["ip"], args.get("system", "nt40"),
                                     args.get("release_replug_check", False)), rc, r["hashes"], "nt")
    if a.op == "selftest":
        return selftest()
    if a.op == "w95":
        return w95_main(a)
    if a.system not in ntvm.SYSTEMS:
        print("unknown --system %s" % a.system)
        return 4
    need = [a.base, a.cdrom or a.srcdir, a.miniport, a.inf, a.qemu] + \
        [os.path.join(a.winwdm, n) for n in ("WDMHOST.SYS", "HOSTCTL.EXE", "WKNDIS.SYS", "WKNDIS3.SYS",
                                             "WKNDIS31.SYS", os.path.join("NT3", "OEMSETUP.INF"))] + \
        [os.path.join(a.usb, n) for n in ("rdcuxhci.sys", "rdcuxhcw.inf")]
    for f in need:
        if not f or not os.path.exists(f):
            print("missing: %s" % f)
            return 4
    if a.dev != "usbnet" and not (a.ip and a.peer):
        print("--ip and --peer are needed with a real device")
        return 4
    if os.path.exists(a.run) and os.listdir(a.run):
        print("run folder not empty: %s" % a.run)
        return 4
    os.makedirs(a.run, exist_ok=True)
    peer = a.peer or PEER_QEMU
    with open(os.path.join(a.run, "args.json"), "w") as f:
        json.dump(dict(dev=a.dev, service=a.service, peer=peer, ip=a.ip, system=a.system,
                       release_replug_check=a.release_replug_check), f)
    hashes = {os.path.basename(p): sha256(p) for p in need[2:4] + need[5:] if os.path.isfile(p)}
    rc = NtReading(a).go()
    return finish(a.run, nt_checks(a.run, a.dev, a.service, peer, a.ip, a.system, a.release_replug_check),
                  rc, hashes, "nt")


def w95_checks(run, peer, release_replug=False, accept_pre_loss=False):
    import w95_wkndis
    c = []

    def add(task, what, ok, seen=""):
        c.append(dict(task=task, check=what, passed=bool(ok), seen=(seen or "")[:400]))
    w95_wkndis.checks(run, add, text, ping_replies, peer, release_replug, accept_pre_loss)
    return c


def w95_main(a):
    sys.path.insert(0, os.path.join(HERE, "..", "winwdm-usbd"))
    import run_wwusbd as w   # the boot floppy's FAT12 editor and its AUTOEXEC.BAT rule
    import w95_wkndis
    need = [a.base, a.boot, a.miniport, a.qemu, os.path.join(a.usb, "rdcuxhci.sys")] + \
        [os.path.join(a.winwdm, n) for n in ("WINWDM.386", "WKNDIS.SYS", "WKNDIS95.INF", "WKNDIS95.SYS")]
    for f in need:
        if not f or not os.path.exists(f):
            print("missing: %s" % f)
            return 4
    if a.dev != "usbnet":
        print("the Windows 95 reading takes --dev usbnet only")
        return 4
    if os.path.exists(a.run) and os.listdir(a.run):
        print("run folder not empty: %s" % a.run)
        return 4
    os.makedirs(a.run, exist_ok=True)
    peer = a.peer or PEER_QEMU
    with open(os.path.join(a.run, "args.json"), "w") as f:
        json.dump(dict(dev=a.dev, service=a.service, peer=peer, ip=a.ip, system="w95osr2",
                       release_replug_check=a.release_replug_check, accept_osr2_pre_loss=a.accept_osr2_pre_loss), f)
    hashes = {os.path.basename(p): sha256(p) for p in need if os.path.isfile(p) and p != a.base and p != a.qemu}
    rc = w95_wkndis.W95Reading(a, say, Guest, crlf, w).go()
    return finish(a.run, w95_checks(a.run, peer, a.release_replug_check, a.accept_osr2_pre_loss),
                  rc, hashes, "w95")


def selftest():
    """No guest: the made texts and the checks over made-up readings."""
    bad = 0
    r = net_reg("169.254.197.10", "255.255.0.0")
    if "hex(7):31,36,39,2e" not in r or not r.endswith("\n"):
        print("FAIL net_reg")
        bad += 1
    if ping_replies("Reply from 10.0.2.2: bytes=32 time<10ms TTL=255\r\n" * 100) != (100, 0):
        print("FAIL ping_replies")
        bad += 1
    if ping_replies("Pinging host 10.0.2.2 (unnamed)Host 10.0.2.2 replied to all 100 of the 100 pings") != (100, 0):
        print("FAIL ping_replies nt31")
        bad += 1
    if ping_replies("Host 10.0.2.2 replied to 97 of the 100 pings") != (97, 3):
        print("FAIL ping_replies nt31 lost")
        bad += 1
    if ping_replies("Reply from 10.0.2.2: bytes=32\r\nRequest timed out.\r\n") != (1, 1):
        print("FAIL ping_replies timeout")
        bad += 1
    if len(bulk_data()) != BULK_BYTES:
        print("FAIL bulk size")
        bad += 1
    t = nt_test_cmd("10.0.2.2", False)
    if "plugout" not in t or "ftp" in t:
        print("FAIL test cmd")
        bad += 1
    import w95_wkndis as w95

    peer = "10.0.2.2"
    batches = (w95.test_bat(peer), w95.bind_bat(peer), w95.post_bat(peer))
    pings = [line for batch in batches for line in batch.splitlines() if line.startswith("PING ")]
    if ([line.split()[2:7] for line in pings] !=
            [[str(n), "-w", "1000", "-l", str(size)]
             for n, size in ((100, 32), (100, 982), (500, 1472), (100, 8000), (1, 32), (100, 32))]):
        print("FAIL w95 finite ping counts and timeouts")
        bad += 1
    adapter = r"WKNDIS\ADAPTER\8A74049E&525400123456"
    removal = ("WINWDM PnP: %s: REMOVE_DEVICE 00000000\n"
               "WINWDM PnP: %s: REMOVE_DEVICE 00000000\n" % (adapter, w95.NET_INSTANCE))
    reenumeration = "WINWDM PnP: %s\\BA93C6D8&0: Reenumerate_DevNode 0\n" % w95.ROOT_HUB
    if (w95.old_adapter_retired(removal, adapter) or w95.old_adapter_retired(reenumeration + removal, adapter)
            or not w95.old_adapter_retired(removal + reenumeration, adapter)):
        print("FAIL w95 native removal gate")
        bad += 1
    child = "WINWDM PnP: %s: Create_DevNode 0, devnode c11a7558\n" % adapter
    ready = "wkndis: adapter ready, number 1\n"
    registry = '[HKEY_LOCAL_MACHINE\\Enum\\%s\\Bindings]\n"MSTCP\\\\0000"=""\n' % adapter
    if (w95.replacement_adapter(child + ready, "1") or w95.replacement_adapter(ready, "0")
            or w95.replacement_adapter(ready + child, "0") != adapter
            or not w95.mstcp_bound(registry, adapter) or w95.mstcp_bound(registry, adapter + "0")):
        print("FAIL w95 replacement and MSTCP binding")
        bad += 1
    print("selftest: %d failed" % bad)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
