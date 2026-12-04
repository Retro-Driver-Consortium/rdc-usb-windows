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
import tempfile
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "nt"))
import floppy  # noqa: E402
import ntvm  # noqa: E402
import emuhook  # noqa: E402

PEER_QEMU = "10.0.2.2"
NET_MAC = "52:54:00:12:34:56"
REAL = {"rtl8157": dict(vid=0x0BDA, pid=0x8157, name="Realtek RTL8157", mbps="5000"),
        "ax88179": dict(vid=0x0B95, pid=0x1790, name="ASIX AX88179", mbps="5000"),
        "ax88772": dict(vid=0x0B95, pid=0x7720, name="ASIX AX88772", mbps="480")}
CAPTURE_SERVICES = ("WkNdisA1", "Tcpip", "NetBT", "NBF", "Afd", "ax179f", "WKNDIS3", "NDIS", "Streams", "Dhcp",
                    "LanmanWorkstation", "WDMHOST")
CAPTURE_KEYS = len(CAPTURE_SERVICES)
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


def wpa_test_cmd(peer, ssid, psk):
    """The WPA reading's guest side: the extra disk (wpadir) is found by its file, the service registered and
    started, the supplicant told to join, the result and the link read, one ping after the join."""
    lines = ["@echo off", "set W=",
             "for %%d in (d e f g h i) do if exist %%d:\\wpajoin.exe set W=%%d:",
             "echo found %W% > a:\\wpa0.txt",
             "%W%\\wkwpasvc reg > a:\\wpa1.txt",
             "net start WKWPASVC >> a:\\wpa1.txt",
             "ping -n 10 127.0.0.1 > nul",
             "%W%\\wpajoin cmd PING > a:\\wpa2.txt",
             "%W%\\wpajoin cmd WKWPA_ADAPTERS >> a:\\wpa2.txt",
             "%W%\\wpajoin cmd SCAN_RESULTS >> a:\\wpa2.txt",
             "%%W%%\\wpajoin join %s %s 120 > a:\\wpa3.txt" % (ssid, psk),
             "%W%\\wpajoin cmd STATUS > a:\\wpa4.txt",
             "%W%\\wpajoin cmd EVENTS 0 > a:\\wpa5.txt",
             "copy %SystemRoot%\\wpasvc.log a:\\wpasvc.txt > nul",
             "ipconfig /all > a:\\t3ipc.txt",
             "ping -n 10 %s > a:\\t3ping1.txt" % peer,
             "a:\\hostctl log > a:\\t3log.txt",
             "echo OUT > a:\\plugout.txt",
             "a:\\hostctl hold NUL 30 > nul",
             "echo DONE > a:\\done.txt", ""]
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
    if getattr(a, "real_lan", False):
        if a.tool:
            put(a.tool)
        made["TEST.CMD"] = real_lan_test_cmd()
        if a.system in ("nt35", "nt351"):
            # wwlan7: ipconfig, route and the network services' keys captured (REGDMP31.EXE, the fe95nt lane's console registry reader)
            put(os.environ.get("WKNDIS_REGDMP", "E:\\rdc-usb-scratch\\fe95nt\\regdmp-out\\REGDMP31.EXE"))
            svc = "HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\"
            cap = ["ipconfig /all > a:\\c_ipc.txt", "route print > a:\\c_route.txt", "net start > a:\\c_start.txt"]
            for i, k in enumerate(CAPTURE_SERVICES):
                cap.append('a:\\regdmp31 "%s%s" a:\\c_%d.txt >> a:\\c_err.txt 2>&1' % (svc, k, i))
            made["TEST.CMD"] = made["TEST.CMD"].replace("@echo off\n", "@echo off\n" + "\n".join(cap) + "\n", 1)
        if a.system == "nt31" and a.lan_static:
            made["TEST.CMD"] = real_lan_test_cmd_nt31(a.lan_static.split(",")[2])
    if getattr(a, "wpa", None):
        ssid, psk = a.wpa.split("=", 1)
        made["TEST.CMD"] = wpa_test_cmd(a.peer or PEER_QEMU, ssid, psk)
    if a.ip:
        made["NET.REG"] = net_reg(a.ip, a.mask)
    if a.dev != "usbnet" and not getattr(a, "real_lan", False):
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
    if getattr(a, "wpadir", None):
        args += ["-drive", "file=%s,media=cdrom,if=ide,index=3,readonly=on" % a.wpadir]
    if a.dev == "usbnet" and getattr(a, "wpa", None):
        # the WPA reading: usb-net on a hub with QEMU's user network and a socket to the host authenticator
        # (4-byte length framing, wkwlauth's)
        args += ["-netdev", "user,id=u0", "-netdev", "hubport,id=h1,hubid=7,netdev=u0",
                 "-netdev", "socket,id=s0,connect=127.0.0.1:%d" % a.wpa_port,
                 "-netdev", "hubport,id=h2,hubid=7,netdev=s0",
                 "-netdev", "hubport,id=n0,hubid=7", "-device", usbnet_device()]
    elif a.dev == "usbnet" and emuhook.active():
        args += emuhook.hub_args() + ["-device", emuhook.device()]
    elif a.dev == "usbnet":
        # --no-dhcp: an isolated hub port, no DHCP server: the real device's case with QEMU's device
        net = "hubport,id=n0,hubid=7" if getattr(a, "no_dhcp", False) else "user,id=n0"
        args += ["-netdev", net, "-device", usbnet_device()]
    else:
        args += ["-net", "none"]
    if a.pcap:
        args += ["-trace", "usb_xhci_*", "-D", os.path.join(run, "qtrace.log")]
    return args


def usbnet_device():
    if emuhook.active():
        return emuhook.device()
    return "usb-net,id=dev1,netdev=n0,bus=xh.0,port=1,mac=%s" % NET_MAC


class Guest:
    def __init__(self, qemu, args, run, port):
        self.run, self.port = run, port
        cmd = [qemu] + args + ["-qmp", "tcp:127.0.0.1:%d,server=on,wait=off" % port]
        with open(os.path.join(run, "cmdline.txt"), "a") as f:
            f.write(subprocess.list2cmdline(cmd) + "\n")
        self.out = open(os.path.join(run, "qemu.log"), "ab")
        self.p = subprocess.Popen(cmd, stdout=self.out, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL)
        try:
            with open(os.path.join(run, "pids.txt"), "a") as f:
                f.write("%d qemu\n" % self.p.pid)
            self.q = ntvm.Qmp(port, timeout=60)
        except BaseException:
            # only the process this rig started, and only when the start failed
            self.p.kill()
            try:
                self.p.wait(10)
            except Exception:
                pass
            self.out.close()
            raise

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
            try:
                self.p.wait(10)
            except Exception:
                pass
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
        if self.a.system == "nt35":
            self.dismiss_scm("logon" + label)         # wwlan7: the SCM box of the second boot sits over the Welcome box
        self.keys("ctrl-alt-delete", wait=10)     # NT 3.1 took more than 3 s to show the logon box; a second press would end it
        self.shot("logon-box-" + label)
        if label == "1":
            self.type("Administrator")
        if self.a.system == "nt35" and label == "2" and getattr(self, "nt35_hard_reset", False):
            self.keys("ret")                  # wwlan7: the logon box (Administrator filled in, empty password): OK
        elif self.a.system == "nt35" and label == "2":
            # NT 3.50 logs on again by itself after the network setup's restart: Ctrl+Alt+Del then shows the Windows NT
            # Security box ("You are logged on as ..."), whose default button locks the workstation: Escape closes it
            self.keys("esc")
        else:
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
        if self.a.system == "nt35":
            # wwlan7: NT 3.50 offers NWLink ticked and TCP/IP clear (3.51 offers TCP/IP): the focus is on NWLink, Space clears it,
            # Alt-T ticks TCP/IP (without this TCP/IP was never installed and an NWLink configuration box blocked the setup)
            self.keys("spc", wait=1)
            self.keys("alt-t", wait=1)
            self.shot("wiz-protocols-set")
        self.keys("ret")
        self.settle("wiz-tcpip", 20, 300, 4)              # TCP/IP Installation Options: Enable Automatic DHCP Configuration
        self.keys("alt-e")
        self.shot("wiz-tcpip-dhcp")
        self.keys("ret")
        self.settle("wiz-settings", 40, 600, 6)           # Network Settings listing the card; OK
        self.keys("ret")
        self.nt3_finish()

    def scm_popup(self):
        """NT 3.50: the Service Control Manager's box 'At least one service or driver failed during system startup'
        (its yellow exclamation icon at about x 160, y 227 of the 640 x 480 screen), shown at unpredictable moments
        of the network setup; the key that answers the setup's own box must not go to it."""
        scratch = os.path.join(self.run, "scm.ppm")
        try:
            self.g.q.cmd("screendump", filename=scratch)
            time.sleep(0.5)
            b = open(scratch, "rb").read()
        except Exception:
            return False
        parts = b.split(b"\n", 3)
        try:
            w = int(parts[1].split()[0])
        except (IndexError, ValueError):
            return False
        n = 0
        for y in range(216, 242):
            for x in range(148, 176):
                o = (y * w + x) * 3
                px = parts[3][o:o + 3]
                if len(px) == 3 and px[0] > 200 and px[1] > 200 and px[2] < 90:
                    n += 1
        say(self.run, "SCM box icon pixels: %d" % n)
        return n >= 30

    def dismiss_scm(self, label):
        tries = ("MOUSEF", "MOUSEF", "alt-tab ret", "alt-esc ret", "MOUSE", "ret", "alt-tab alt-tab ret")
        for i in range(len(tries)):
            if not self.scm_popup():
                return
            if os.environ.get("WKNDIS_SCMDIAG"):
                # diagnosis: the box is up; let the guest flush its event log, then stop QEMU so the leg can read the disk
                self.shot("%s-scm-diag" % label)
                say(self.run, "SCMDIAG: box seen at %s, stopping the guest in 90 s" % label)
                time.sleep(90)
                try:
                    self.g.q.hmp("quit")
                except Exception:
                    pass
                time.sleep(5)
                shutil.copyfile(os.path.join(self.run, "disk.qcow2"), os.path.join(self.run, "diag.qcow2"))
                raise SystemExit(7)
            if tries[i] == "MOUSEF":
                # as MOUSE, but in steps of 4 pixels: NT 3.50's pointer acceleration scales a large step (the pointer
                # stopped at 325, 247 for a target of 320, 296), a small one it takes as it comes
                for _ in range(4):
                    self.g.q.hmp("mouse_move -300 -300")
                    time.sleep(0.2)
                for _ in range(80):
                    self.g.q.hmp("mouse_move 4 0")
                    time.sleep(0.03)
                for _ in range(74):
                    self.g.q.hmp("mouse_move 0 4")
                    time.sleep(0.03)
                time.sleep(0.5)
                self.shot("%s-scm-mouse-%d" % (label, i))
                self.g.q.hmp("mouse_button 1")
                time.sleep(0.4)
                self.g.q.hmp("mouse_button 0")
                time.sleep(4)
            elif tries[i] == "MOUSE":
                # the box takes no keyboard focus (the keys go to the command window behind it): click its OK button
                # (a PS/2 mouse is relative: to the top left corner first, then to the button at 320, 296)
                for dx, dy in ((-300, -300), (-300, -300), (-300, -300), (0, 0)):
                    self.g.q.hmp("mouse_move %d %d" % (dx, dy))
                    time.sleep(0.3)
                for dx, dy in ((100, 100), (100, 100), (100, 96)):
                    self.g.q.hmp("mouse_move %d %d" % (dx, dy))
                    time.sleep(0.3)
                self.g.q.hmp("mouse_move 20 0")
                self.g.q.hmp("mouse_button 1")
                time.sleep(0.3)
                self.g.q.hmp("mouse_button 0")
                time.sleep(4)
            else:
                self.keys(*tries[i].split(), wait=4)
            self.shot("%s-scm-%d" % (label, i))

    def nt3_finish(self):
        if self.a.system == "nt31":
            # NT 3.1 with the network unable to start: "Network Setup Warning ... failed to start", its OK first
            # (with no box the key is the workgroup's OK and the later keys land on the restart box)
            # NT 3.50 shows "Service Control Manager: At least one service or driver failed during system startup" there
            self.settle("wiz-after-settings", 15, 300, 4)
            self.keys("ret")
        if self.a.system == "nt35":
            self.settle("wiz-after-settings", 15, 300, 4)
            self.dismiss_scm("settings")
        self.settle("wiz-workgroup", 15, 300, 4)          # Domain/Workgroup Settings: WORKGROUP; OK
        if self.a.system == "nt35":
            self.dismiss_scm("workgroup")
        self.keys("ret")
        self.settle("wiz-restart-ask", 30, 600, 6)        # Networking is now installed; Restart Computer
        if self.a.system == "nt35":
            self.dismiss_scm("restart")
            self.settle("wiz-restart-ask2", 10, 120, 5)
        self.keys("ret", wait=2)
        self.shot("wiz-restarting")
        if self.a.system == "nt35":
            self.nt35_ensure_restart()

    def boots_seen(self):
        d = text(os.path.join(self.run, "debugcon.log")) or ""
        return d.count("WINWDM host:")

    def nt35_ensure_restart(self):
        """NT 3.50 read in -3: after the Workgroup box nothing restarted the system (one boot in the debug console, the first
        session's command window still on screen, the network never started, so ipconfig and every test file were empty).
        Wait for a second boot; Enter once more for a restart box; then a hard reset (the setup's files are written by then)."""
        def wait_boot(limit):
            end = time.time() + limit
            while time.time() < end:
                if self.boots_seen() >= 2:
                    return True
                time.sleep(5)
            return False
        if wait_boot(90):
            return
        say(self.run, "NT 3.50: no restart after the setup; Enter once more")
        self.keys("ret", wait=2)
        self.shot("wiz-restart-extra")
        if wait_boot(90):
            return
        say(self.run, "NT 3.50: still no restart; QEMU system_reset")
        self.g.q.hmp("system_reset")
        self.nt35_hard_reset = True       # wwlan7: no automatic logon after a hard reset, the Welcome box asks for the password
        wait_boot(60)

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
        lan = getattr(self.a, "lan_static", None)     # wwlan7: a real LAN has no DHCP for NT 3.1: ip,mask,gateway
        ip3, mask3, gw3 = lan.split(",") if lan else ("10.0.2.15", "255.255.255.0", "10.0.2.2")
        self.keys("alt-i")
        self.type(ip3)
        self.keys("alt-u")
        self.type(mask3)
        self.keys("alt-d")
        self.type(gw3)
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
        if (self.a.dev != "usbnet" and not getattr(self.a, "real_lan", False)) or getattr(self.a, "no_dhcp", False):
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
            if emuhook.active():
                emuhook.replug_prepare(q)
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
        lock = os.path.join(tempfile.gettempdir(), "rdreal-%s-%s.lock" % (d["vid"], d["pid"]))
        try:
            fd = os.open(lock, os.O_CREAT | os.O_EXCL | os.O_WRONLY)
        except FileExistsError:
            raise SystemExit("another real-device run holds %s (delete it if no run is active)" % lock)
        os.write(fd, str(os.getpid()).encode())
        os.close(fd)
        self.real_lock = lock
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
        if a.dev != "usbnet" and not a.load_only and not a.expect_refusal and not getattr(a, "real_lan", False):
            self.ftp = FtpServer(a.peer, bulk_data(), self.run)
            say(self.run, "FTP server on %s:2121" % a.peer)
        try:
            self.g = Guest(a.qemu, nt_machine(a, disk, self.fl, self.run), self.run, a.port)
        except BaseException:
            if self.ftp:
                self.ftp.close()
            if getattr(self, "real_lock", None):
                try:
                    os.remove(self.real_lock)
                except OSError:
                    pass
            raise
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
            if getattr(self, "real_lock", None):
                try:
                    os.remove(self.real_lock)
                except OSError:
                    pass
            if getattr(a, "real_lan", False) and a.system == "nt35":      # wwlan7: kept for the event log and hives
                try:
                    shutil.copyfile(disk, os.path.join(self.run, "diag.qcow2"))
                except OSError as e:
                    say(self.run, "diag.qcow2 copy failed: %s" % e)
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
        if a.expect_refusal or a.load_only:
            time.sleep(30)
            r = self.dead("after-refusal")
            if r:
                say(self.run, "GUEST STOPPED after the refusal: " + r)
                return 3
            self.shutdown()
            return 0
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
        if getattr(a, "real_lan", False):
            ok = self.wait_file("DONE.TXT", 900, "real-lan test")
            self.shot("test-done")
            if not ok:
                return 3 if ok is None else 2
            self.shutdown()
            return 0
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


def nt_checks(run, dev, service, peer, ip, system="nt40", large_replug=False, load_only=False):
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
    if load_only:
        return c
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
            mac = os.environ.get("WKNDIS_MAC", "52-54-00-12-34-56")
            add("6.4-R", "ipconfig: the card's physical address is the device's (%s)" % mac,
                mac in ipc)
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


def wpa_checks(run, ssid):
    """6.9-R on one system: the supplicant joined the network, the host authenticator saw the handshake."""
    fl = lambda n: text(os.path.join(run, "floppy", n)) or ""   # noqa: E731
    auth = (text(os.path.join(run, "auth.log")) or "").replace(chr(13), "")
    c = []

    def add(task, what, ok, seen=""):
        c.append(dict(task=task, check=what, passed=bool(ok), seen=(seen or "")[:400]))
    j = fl("WPA3.TXT")
    add("6.9-R", "the service answers PING (WKWPASVC registered and started)", "PONG" in fl("WPA2.TXT"),
        fl("WPA1.TXT").replace(chr(13), " | ") + fl("WPA2.TXT").replace(chr(13), " | "))
    add("6.9-R", "wpajoin: the supplicant reports wpa_state=COMPLETED for %s" % ssid, "JOINED" in j, j.replace(chr(13), " | "))
    add("6.9-R", "the authenticator saw the station (HELLO and ASSOC of %s)" % ssid,
        re.search(r"HELLO ", auth) and re.search(r"ASSOC \S+ %s" % re.escape(ssid), auth),
        " | ".join(auth.splitlines()[:6]))
    add("6.9-R", "the authenticator saw the pairwise key installed and equal to the miniport's (PTK installed, KEYCHECK PTK match)", re.search(r"PTK installed", auth) and re.search(r"KEYCHECK PTK match", auth), "")
    add("6.9-R", "the authenticator saw the group key installed and equal to the miniport's (KEYCHECK GTK match)", re.search(r"KEYCHECK GTK \d+ match", auth), "")
    add("6.9-R", "the authenticator's own result is PASS", "result=PASS" in auth, " | ".join(auth.splitlines()[-3:]))
    r = ping_replies(fl("T3PING1.TXT"))
    add("6.9-R", "after the join: 10 pings of the peer through the adapter, replies", r and r[0] >= 8,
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


def real_lan_test_cmd_nt31(gw):
    """NT 3.1 has no ipconfig, no DHCP client and no Win32 console tools of ours: ping the gateway (static address)."""
    return "\n".join(["@echo off", "ping -n 10 %s > a:\\t3ping1.txt" % gw,
        "a:\\hostctl tree > a:\\t3tree.txt", "a:\\hostctl log > a:\\t3log.txt",
        "echo DONE > a:\\done.txt", ""])


def real_lan_test_cmd():
    return "\n".join(["@echo off", "ipconfig /all > a:\\t3ipc.txt",
        "a:\\httpget gw a:\\t3ipc.txt a:\\gwping.cmd a:\\t3ping1.txt",
        "if errorlevel 1 goto nogw", "call a:\\gwping.cmd",
        "a:\\httpget http a:\\t3ipc.txt a:\\t3http.txt", ":nogw",
        "echo DONE > a:\\done.txt", ""])


def real_lan_checks(run, nt31_static=False):
    """A real device on a LAN with DHCP (lane wwlan4): the driver loaded and started, the card has a DHCP lease (not 169.254),
    the gateway answered pings, the gateway answered an HTTP GET. Addresses stay in the raw files, not in the verdict."""
    d = (text(os.path.join(run, "debugcon.log")) or "").replace(chr(13), "")
    fl = lambda n: text(os.path.join(run, "floppy", n)) or ""   # noqa: E731
    c = []

    def add(task, what, ok, seen=""):
        c.append(dict(task=task, check=what, passed=bool(ok), seen=(seen or "")[:400]))
    add("6.2-R", "the hosted adapter ready", re.search(r"^wkndis: adapter ready, number d+$".replace("d+", chr(92) + "d+"), d, re.M))
    add("6.2-R", "no failed InitializeHandler", not re.search(r"wkndis: InitializeHandler failed", d))
    stop = text(os.path.join(run, "stop-screen.txt"))
    add("6.2-R", "no blue screen", not stop)
    other = libusb_other(os.path.join(run, "qemu.log"))
    add("6.2-R", "no libusb line but the ignored one (realdev's rule)", not other, "; ".join(other[:3]))
    if nt31_static:
        # NT 3.1: static address (no DHCP client, no ipconfig, no HTTP tool): adapter started and bound, gateway pings
        tree = fl("T3TREE.TXT") or fl("R1TREE.TXT")
        add("6.2-R", "the device's stack started (hostctl tree: started ax179f-class function)", re.search(r"started \S+ USB\\VID_", tree), tree[:200])
        r = ping_replies(fl("T3PING1.TXT"))
        add("6.4-R", "the guest pings its default gateway 10 times (static address): at least 8 replies", r and r[0] >= 8,
            "replies %d, failures %d" % r if r else "not read")
        return c
    ipc = fl("T3IPC.TXT")
    m = re.search(r"IP Address[ .]*: *([0-9.]+)", ipc)
    add("6.4-R", "the card has a DHCP lease (an address that is not 169.254.x.x and not 0.0.0.0)",
        m and not m.group(1).startswith(("169.254.", "0.0.0.0")), "address read" if m else "")
    r = ping_replies(fl("T3PING1.TXT"))
    add("6.4-R", "the guest pings its default gateway 4 times: at least 3 replies", r[0] >= 3, "replies %d, failures %d" % r)
    h = fl("T3HTTP.TXT")
    add("6.4-R", "an HTTP GET of the gateway returns an HTTP status line", h.startswith("HTTP/"), h[:12])
    return c


def refusal_checks(run, service):
    """A KMDF build (it imports wdfldr.sys, which no host supplies): refused by name, no adapter, no blue screen."""
    d = (text(os.path.join(run, "debugcon.log")) or "").replace(chr(13), "")
    fl = lambda n: text(os.path.join(run, "floppy", n))   # noqa: E731
    c = []

    def add(task, what, ok, seen=""):
        c.append(dict(task=task, check=what, passed=bool(ok), seen=(seen or "")[:400]))
    add("6.7", "the host started (the debug console holds WINWDM host's start line)", "WINWDM host:" in d)
    add("6.7", "the host tried the service's image (host: loading %s ...)" % service,
        re.search(r"^host: loading %s " % re.escape(service), d, re.M))
    m = re.search(r"^host: .*wdfldr.*$", d, re.M | re.I)
    add("6.7", "the host refuses the image by name (a debug line naming wdfldr)", m, m.group(0) if m else "")
    add("6.7", "no hosted adapter ready (no wkndis: adapter ready)", not re.search(r"^wkndis: adapter ready", d, re.M))
    add("6.7", "no function start of the service (no host: node N %s start device -> 0)" % service,
        not re.search(r"^host: node \d+ %s start device -> 0$" % re.escape(service), d, re.M))
    add("6.7", "the guest ran its commands after the refusal (DONE1.TXT written)", fl("DONE1.TXT") is not None)
    stop = text(os.path.join(run, "stop-screen.txt"))
    add("6.7", "no blue screen", not stop, " | ".join((stop or "").splitlines()[:4]))
    return c


def capture_incomplete(run):
    """NT 3.50/3.51 real-LAN runs capture ipconfig, route, net start and service keys (REGDMP31) on the floppy; what is missing
    or reported failed by the tool is listed (empty: complete, or no capture was asked for)."""
    fdir = os.path.join(run, "floppy")
    err = text(os.path.join(fdir, "C_ERR.TXT"))
    if err is None and not os.path.isfile(os.path.join(fdir, "C_START.TXT")):
        return []
    out = []
    n = len(re.findall(r"REGDMP31 failed", err or ""))
    if n:
        out.append("REGDMP31 reported %d failure(s) in C_ERR.TXT" % n)
    for i in range(CAPTURE_KEYS):
        if not os.path.isfile(os.path.join(fdir, "C_%d.TXT" % i)):
            out.append("C_%d.TXT (service key dump) missing" % i)
    for nme in ("C_IPC.TXT", "C_ROUTE.TXT", "C_START.TXT"):
        t = text(os.path.join(fdir, nme))
        if not t or not t.strip():
            out.append("%s missing or empty" % nme)
    return out


def finish(run, checks, rc, hashes, kind, incomplete=None):
    failed = [c for c in checks if not c["passed"]]
    if rc == 0 and failed:
        rc = 1
    res = dict(kind=kind, exit=rc, checks=checks, hashes=hashes, emulator="QEMU",
               failed=len(failed), passed=len(checks) - len(failed))
    if incomplete:
        res["incomplete"] = list(incomplete)
        for x in incomplete:
            say(run, "INCOMPLETE: " + x)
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
    ap.add_argument("--expect-refusal", action="store_true",
                    help="nt: the miniport is a KMDF build (imports wdfldr.sys): the host must refuse it by name, no adapter, no blue screen")
    ap.add_argument("--load-only", action="store_true",
                    help="nt: no network setup and no traffic: the reading ends once the miniport's device started (a real device whose peer cannot be set up)")
    ap.add_argument("--rtm", action="store_true", help="w95: the first release (4.00.950): its hardware dialogs, not OSR2's wizard")
    ap.add_argument("--rtm-explore", action="store_true", help="w95 --rtm: only screens after the node appears (no keys); for the key sequence")
    ap.add_argument("--release-replug-check", action="store_true",
                    help="USB-net: require 8000-byte echoes after replug and check Win95 node persistence across restart")
    ap.add_argument("--accept-osr2-pre-loss", action="store_true",
                    help="Win95 OSR2 only: credit 99/100 for the pre-replug 8000-byte burst")
    ap.add_argument("--wpa", help="WPA reading: SSID=PASSPHRASE the supplicant joins (the test miniport's networks, wkwl-wpa2 ...)")
    ap.add_argument("--wpadir", help="WPA reading: a folder with wkwpasvc.exe and wpajoin.exe, given as a FAT16 disk")
    ap.add_argument("--wpa-auth", help="WPA reading: the host authenticator, wkwlauth.exe")
    ap.add_argument("--wpa-port", type=int, default=47999)
    ap.add_argument("--emu", help="lane wwlan4: a usb-redir device emulator script (axemu.py, ax7emu.py, ax172emu.py) instead of QEMU's usb-net")
    ap.add_argument("--emu-hwid", help="Windows 95 with --emu: the device's hardware id, USB\\VID_xxxx&PID_yyyy")
    ap.add_argument("--emu-rev", default="0000", help="Windows 95 with --emu: its bcdDevice")
    ap.add_argument("--real-lan", action="store_true", help="a real device cabled to a LAN with DHCP: DHCP, ping the gateway, one HTTP GET (lane wwlan4)")
    ap.add_argument("--lan-static", help="--real-lan on NT 3.1 (no DHCP client): ip,mask,gateway of the real LAN, set in the setup (lane wwlan7)")
    ap.add_argument("--tool", help="--real-lan: httpget.exe, put on the floppy")
    ap.add_argument("--emu-mac", help="the emulated device's MAC, 00-0E-C6-... form, for the ipconfig check")
    ap.add_argument("--emu-args", help="its extra arguments, one string")
    a = ap.parse_args(argv)
    if a.real_lan and not a.tool and not a.lan_static:
        ap.error("--real-lan requires --tool (httpget.exe) unless --lan-static is given")
    if a.lan_static:
        parts = a.lan_static.split(",")
        if a.system != "nt31" or len(parts) != 3 or not all(re.fullmatch(r"\d+\.\d+\.\d+\.\d+", x) for x in parts):
            ap.error("--lan-static: NT 3.1 only, ip,mask,gateway as dotted addresses")
    if a.release_replug_check and a.dev != "usbnet":
        ap.error("--release-replug-check requires --dev usbnet")
    if a.accept_osr2_pre_loss and (a.op != "w95" or not a.release_replug_check):
        ap.error("--accept-osr2-pre-loss requires w95 --release-replug-check")
    return a


def main():
    a = parse_args()
    if a.emu_mac:
        os.environ["WKNDIS_MAC"] = a.emu_mac
    if a.op == "check":
        run = a.rest[1]
        with open(os.path.join(run, "result.json")) as f:
            r = json.load(f)
        with open(os.path.join(run, "args.json")) as f:
            args = json.load(f)
        rc = 2 if r["exit"] == 2 else 3 if r["exit"] == 3 else 0
        if a.rest[0] == "w95":
            if args.get("expect_refusal"):
                return finish(run, w95_refusal_checks(run, args["service"]), rc, r["hashes"], "w95")
            return finish(run, w95_checks(run, args["peer"], args.get("release_replug_check", False),
                                          args.get("accept_osr2_pre_loss", False)), rc, r["hashes"], "w95")
        checks, incomplete = nt_mode_checks(run, args)
        return finish(run, checks, rc, r["hashes"], "nt", incomplete)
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
    if a.dev != "usbnet" and not (a.ip and a.peer) and not a.load_only and not a.real_lan:
        print("--ip and --peer are needed with a real device")
        return 4
    if os.path.exists(a.run) and os.listdir(a.run):
        print("run folder not empty: %s" % a.run)
        return 4
    os.makedirs(a.run, exist_ok=True)
    peer = a.peer or PEER_QEMU
    with open(os.path.join(a.run, "args.json"), "w") as f:
        json.dump(dict(dev=a.dev, service=a.service, peer=peer, ip=a.ip, system=a.system,
                       release_replug_check=a.release_replug_check, real_lan=bool(a.real_lan), lan_static=a.lan_static,
                       wpa_ssid=a.wpa.split("=", 1)[0] if a.wpa else None, expect_refusal=bool(a.expect_refusal),
                       load_only=bool(a.load_only)), f)
    hashes = {os.path.basename(p): sha256(p) for p in need[2:4] + need[5:] if os.path.isfile(p)}
    auth = None
    if a.wpa:
        ssid, psk = a.wpa.split("=", 1)
        authlog = os.path.join(a.run, "auth.log")
        cmd = [a.wpa_auth, "--port", str(a.wpa_port), "--seconds", "3000", "--psk", a.wpa, "--log", authlog,
               "--show-keys", "--expect", "ptk", "--expect", "gtk"]
        auth = subprocess.Popen(cmd, stdout=open(os.path.join(a.run, "auth.out"), "wb"), stderr=subprocess.STDOUT)
        for _ in range(50):
            time.sleep(0.2)
            if os.path.exists(authlog) and "LISTEN" in (text(authlog) or ""):
                break
    emuhook.configure(a)
    if emuhook.active():
        emuhook.start()
    try:
        rc = NtReading(a).go()
    finally:
        emuhook.stop()
        if auth:
            time.sleep(5)
            auth.terminate()
            try:
                auth.wait(15)
            except Exception:
                auth.kill()
    mode = dict(dev=a.dev, service=a.service, peer=peer, ip=a.ip, system=a.system,
                release_replug_check=a.release_replug_check, real_lan=a.real_lan, lan_static=a.lan_static,
                wpa_ssid=a.wpa.split("=", 1)[0] if a.wpa else None, expect_refusal=a.expect_refusal, load_only=a.load_only)
    checks, incomplete = nt_mode_checks(a.run, mode)
    return finish(a.run, checks, rc, hashes, "nt", incomplete)


def nt_mode_checks(run, m):
    """The checks of an NT run, chosen by the mode the run was made in (saved in args.json, so `check` applies the same)."""
    peer, system = m["peer"], m.get("system", "nt40")
    if m.get("wpa_ssid"):
        return nt_checks(run, m["dev"], m["service"], peer, m["ip"], system, False)[:8] + wpa_checks(run, m["wpa_ssid"]), []
    if m.get("real_lan"):
        return (real_lan_checks(run, system == "nt31" and bool(m.get("lan_static"))),
                capture_incomplete(run) if system in ("nt35", "nt351") else [])
    if m.get("expect_refusal"):
        return refusal_checks(run, m["service"]), []
    if m.get("load_only"):
        return nt_checks(run, m["dev"], m["service"], peer, m["ip"], system, False, True), []
    return nt_checks(run, m["dev"], m["service"], peer, m["ip"], system, m.get("release_replug_check", False)), []


def w95_checks(run, peer, release_replug=False, accept_pre_loss=False):
    import w95_wkndis
    c = []

    def add(task, what, ok, seen=""):
        c.append(dict(task=task, check=what, passed=bool(ok), seen=(seen or "")[:400]))
    w95_wkndis.checks(run, add, text, ping_replies, peer, release_replug, accept_pre_loss)
    return c


def w95_refusal_checks(run, service):
    """Windows 95: a KMDF build is refused by name, no adapter, the system kept running (the screen at the end is kept for a look)."""
    d = (text(os.path.join(run, "debugcon.log")) or "").replace(chr(13), "")
    c = []

    def add(task, what, ok, seen=""):
        c.append(dict(task=task, check=what, passed=bool(ok), seen=(seen or "")[:400]))
    add("6.7", "the debug console is not empty (the system started the host)", len(d.strip()) > 0)
    m = re.search(r"^.*wdfldr.*$", d, re.M | re.I)
    add("6.7", "the loader refuses the image by name (a debug line naming wdfldr)", m, m.group(0) if m else "")
    after = d[m.end():].strip() if m else ""
    add("6.7", "the system went on running: the debug console holds a line after the refusal", len(after) > 0,
        "no line after the refusal" if not after else "")
    add("6.7", "no hosted adapter ready (no wkndis: adapter ready)", not re.search(r"^wkndis: adapter ready", d, re.M))
    add("6.7", "no WKNDIS\\ADAPTER node made", not re.search(r"WKNDIS\\ADAPTER\\[0-9A-F]{8}&\w+: Create_DevNode", d))
    return c


def w95_main(a):
    if a.emu_hwid:
        os.environ["WKNDIS_HWID"], os.environ["WKNDIS_REV"] = a.emu_hwid, a.emu_rev
        os.environ["WKNDIS_INST"] = "1"      # the emulators carry serial 1: the instance is the serial alone (read on 95 OSR2, wwlan4-w95-emu-ax179f9-6)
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
        json.dump(dict(dev=a.dev, service=a.service, peer=peer, ip=a.ip, system="w95rtm" if a.rtm else "w95osr2",
                       release_replug_check=a.release_replug_check, accept_osr2_pre_loss=a.accept_osr2_pre_loss,
                       expect_refusal=bool(a.expect_refusal)), f)
    hashes = {os.path.basename(p): sha256(p) for p in need if os.path.isfile(p) and p != a.base and p != a.qemu}
    emuhook.configure(a)
    try:
        if emuhook.active():
            emuhook.start()
        rc = w95_wkndis.W95Reading(a, say, Guest, crlf, w).go()
    finally:
        emuhook.stop()
    if a.expect_refusal:
        return finish(a.run, w95_refusal_checks(a.run, a.service), rc, hashes, "w95")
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
    import tempfile
    with tempfile.TemporaryDirectory() as td:
        def mk(files, dbg=""):
            """A made run folder: debugcon.log and floppy files."""
            for n in os.listdir(td):
                full = os.path.join(td, n)
                if os.path.isdir(full):
                    shutil.rmtree(full)
                else:
                    os.remove(full)
            os.makedirs(os.path.join(td, "floppy"))
            with open(os.path.join(td, "debugcon.log"), "w") as f:
                f.write(dbg)
            for n, t in files.items():
                with open(os.path.join(td, "floppy", n), "w") as f:
                    f.write(t)

        def verdict(cs):
            return all(c["passed"] for c in cs)
        # (a) refusal checks: no pass without their evidence
        good = "WINWDM host: x\nhost: loading kmdfsvc from y\nhost: cannot read WDFLDR.SYS\nhost: next line\n"
        mk({"DONE1.TXT": "DONE"}, good)
        if not verdict(refusal_checks(td, "kmdfsvc")):
            print("FAIL refusal good")
            bad += 1
        for name, files, dbg in (("empty console", {"DONE1.TXT": "DONE"}, ""),
                                 ("no DONE1", {}, good),
                                 ("no loading line", {"DONE1.TXT": "DONE"}, "WINWDM host: x\nhost: cannot read WDFLDR.SYS\n"),
                                 ("no host start", {"DONE1.TXT": "DONE"}, "host: loading kmdfsvc from y\nhost: cannot read WDFLDR.SYS\n")):
            mk(files, dbg)
            if verdict(refusal_checks(td, "kmdfsvc")):
                print("FAIL refusal passes without evidence: " + name)
                bad += 1
        mk({}, "boot\nthe loader: WDFLDR.VXD refused\nmore output\n")
        if not verdict(w95_refusal_checks(td, "kmdfsvc")):
            print("FAIL w95 refusal good")
            bad += 1
        for name, dbg in (("empty", ""), ("no line after", "boot\nWDFLDR.VXD refused\n"), ("no wdfldr", "boot\nmore\n")):
            mk({}, dbg)
            if verdict(w95_refusal_checks(td, "kmdfsvc")):
                print("FAIL w95 refusal passes without evidence: " + name)
                bad += 1
        # (c) the registry capture: complete, failed, missing
        full = {"C_IPC.TXT": "x", "C_ROUTE.TXT": "x", "C_START.TXT": "x", "C_ERR.TXT": ""}
        full.update({"C_%d.TXT" % i: "k" for i in range(CAPTURE_KEYS)})
        mk(full)
        if capture_incomplete(td):
            print("FAIL capture complete reported incomplete")
            bad += 1
        mk(dict(full, **{"C_ERR.TXT": "REGDMP31 failed: error 0x714\n"}))
        if not capture_incomplete(td):
            print("FAIL capture failure not reported")
            bad += 1
        part = dict(full)
        del part["C_3.TXT"]
        mk(part)
        if not capture_incomplete(td):
            print("FAIL capture missing dump not reported")
            bad += 1
        mk({})
        if capture_incomplete(td):
            print("FAIL no capture asked for reported incomplete")
            bad += 1
        # finish() carries the incomplete list into result.json and the log
        mk({})
        finish(td, [dict(task="t", check="c", passed=True, seen="")], 0, {}, "nt", ["x missing"])
        with open(os.path.join(td, "result.json")) as f:
            if json.load(f).get("incomplete") != ["x missing"]:
                print("FAIL finish incomplete")
                bad += 1
        # (d) check applies the run mode: real-LAN, refusal and WPA runs choose their own checks
        base = dict(dev="ax88179", service="ax179f", peer="10.0.2.2", ip=None, system="nt31", release_replug_check=False)
        mk({"R1TREE.TXT": "0 started x USB\\VID_0B95&PID_1790 y", "T3PING1.TXT": "Host 1.2.3.4 replied to all 10 of the 10 pings"},
           "WINWDM host: x\nwkndis: adapter ready, number 0\n")
        cs, inc = nt_mode_checks(td, dict(base, real_lan=True, lan_static="1.2.3.4,255.255.255.0,1.2.3.1"))
        if not verdict(cs) or inc:
            print("FAIL check mode real-lan nt31 static: %r" % [c for c in cs if not c["passed"]])
            bad += 1
        cs, inc = nt_mode_checks(td, dict(base, real_lan=True, lan_static=None))
        if verdict(cs):
            print("FAIL check mode real-lan without static passes on an nt31 run with no DHCP files")
            bad += 1
        cs, inc = nt_mode_checks(td, dict(base, expect_refusal=True))
        if any("wdfldr" in c["check"] for c in cs) is False:
            print("FAIL check mode refusal not applied")
            bad += 1
        cs, inc = nt_mode_checks(td, dict(base, wpa_ssid="net"))
        if not any("wpa" in c["check"].lower() or "supplicant" in c["check"].lower() for c in cs[8:]) and len(cs) <= 8:
            print("FAIL check mode wpa not applied")
            bad += 1
    print("selftest: %d failed" % bad)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
