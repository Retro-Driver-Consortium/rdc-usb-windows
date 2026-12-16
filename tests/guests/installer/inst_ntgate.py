"""The NT 4.0 gate readings of 0.1.4.0 beyond the class drivers: serial (task 17.1-R),
hubs, SuperSpeed and UAS (task 18.4-R) and the shutdown's reach to the device
(task 19.6-R, NT part), under rdc-winwdm on NT 4.0.

  python inst_ntgate.py CASE leg j1 [inst_ntw.py's own arguments]
  python inst_ntgate.py CASE check j1 RUN      the checks again over a run folder

CASE (also RDCU_GATE) is one of:

  ser    A CDC ACM adapter (QEMU model usb-userial, kind=acm: class 02, subclass 02, the
         id `USB\\Class_02&SubClass_02` of the package's rdcuserw.inf) beside the
         keyboard. The leg's install installs the package, so the serial class driver
         comes from USBDRV\\SERIAL\\NT3-4 as a user would get it. Judged: the host's
         tree shows a started node of rdcuser on that adapter; the guest's
         HKLM\\HARDWARE\\DEVICEMAP\\SERIALCOMM names a COM port; text the guest writes to
         that port is what the model's character device (a file) received.
  topo   qemu-xhci with every port paired, a High-Speed hub (usb-hub, tt=single) on port 1
         and a SuperSpeed hub (usb-hub3) on port 2 with a stick behind each (ports 1.1 and
         2.1), a SuperSpeed stick on root port 3 and a UAS drive (usb-uas-storejet) on
         root port 4, each with a FAT16 volume holding its own <NAME>.TAG. Judged per
         device: its node started on rdcumsc under its hub, a drive letter with its tag,
         and a file written to the drive compared back byte for byte (FC) in the guest; the
         speed the model reports for each port; and the file the guest wrote last,
         without waiting, on the High-Speed and the root stick before the shutdown, found
         on the device's image afterwards (task 19.6-R: what the shutdown leaves).

  ehci   ICH9's EHCI with its three UHCI companions, a High-Speed hub on port 1 with a stick
         behind it (1.1), judged as the HS stick of topo is, on rdcuehci.

  usbd   The USBD exports install matrix on NT 4.0 (task 25.3-R, with the installer's rows
         "this Windows has none", already read by every install leg): a usbd.sys of
         another maker (rdc-winwdm's own USB\\USBD.SYS, from the kit, RDCU_FOREIGN_USBD) in
         System32\\drivers: /list and /yes leave it ("the system has one"), the uninstall
         leaves it; then with it removed /yes copies the package's, a second /yes says "this
         package's copy is in place", and the uninstall removes it at the restart. Judged
         by the installer's own lines, FC and directory listings; no device is attached
         beyond the leg's keyboard.

The machine is the leg's own (inst_ntw.py j1) with the added devices; the guest's
RUN.CMD is the leg's with lines added; nothing is read by eye. A check whose evidence
is missing fails.
"""
import hashlib
import os
import re
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "winwdm-usbd"))
sys.path.insert(0, os.path.join(HERE, "..", "nt"))
sys.path.insert(0, os.path.join(HERE, "..", "winwdm"))
import inst_ntw as N  # noqa: E402

sys.path.insert(0, os.path.join(HERE, '..'))
from qemuguest import msd_trace_args  # noqa: E402

LETTERS = "C D E F G H I J K L"
FOREIGN_SHA256 = "8ca67b58b2104bc7bd66f5b3fcd64700e40face89a5a88ecad0ce5841bab3b3c"
SHUTDOWN_BOX_SHA256 = "3d8194a40694fb4896dcc4ea5f6692ab132eeb79424cd45321418eaac2ad0965"
SER_TEXT = "RDCSER-HELLO-17.1"
# name, model port path, node: the order the guest reads them in
STICKS_ALL = [("HS", "1.1", "hub-hs"), ("SS", "2.1", "hub-ss"), ("ROOT", "3", "root"), ("UAS", "4", "root")]
STICKS_EHCI = [("HS", "1.1", "hub-hs")]


def sticks(which=None):
    return STICKS_EHCI if (which or case()) == "ehci" else STICKS_ALL

SERIAL = {"HS": "RDCHUBHS0001", "SS": "RDCHUBSS0001", "ROOT": "RDCHUBROOT0001", "UAS": "RDCHUBUAS0001"}
WRITE_SRC = "%M%\\PKG\\NT3-4\\RDCUXHCI.SYS"
SRC_REL = ("nt3-4", "rdcuxhci.sys")
PWR = ("HS", "ROOT")


def case():
    c = os.environ.get("RDCU_GATE", "")
    if c not in ("ser", "topo", "ehci", "usbd"):
        raise SystemExit("RDCU_GATE (or the first argument) must be ser, topo, ehci or usbd")
    return c


def make_stick(run, name):
    """A 40 MB disk image with one FAT16 partition holding NAME.TAG."""
    import ntboot
    path = os.path.join(run, "stick-%s.img" % name)
    ntboot.format_fat16(path, 40)
    fs = ntboot.Fat16(path)
    try:
        fs.add_file("", name + ".TAG", ("rdc gate stick " + name + chr(13) + chr(10)).encode("ascii"))
    finally:
        fs.close()
    return path


_orig_qemu_args = N.qemu_args


def fwd(p):
    return p.replace("\\", "/")


def qemu_args(leg, disk, fl, medium, run, start):
    # the leg's own devices are changed once, here, for the machine of start 1 only
    if start != 1:
        return _orig_qemu_args(leg, disk, fl, medium, run, start)
    with open(os.path.join(run, "gate.txt"), "w") as f:
        f.write(case() + "\n")
    saved = list(N.LEGS[leg]["devices"])
    try:
        if case() == "ehci":
            # ICH9's EHCI with its three UHCI companions (id xh), the keyboard full speed on a companion
            N.LEGS[leg]["devices"] = list(N.O.ICH9_DEVICES) + [
                "usb-kbd,id=kbd1,bus=xh.0,port=3,usb_version=1,display=rdvga"]
        if case() == "topo":
            devs = []
            for d in saved:
                if d.startswith("qemu-xhci"):
                    d = "qemu-xhci,id=xh,addr=0x5,p2=8,p3=8"
                elif d.startswith("usb-kbd"):
                    d = d.replace("port=1,", "port=6,")
                devs.append(d)
            N.LEGS[leg]["devices"] = devs
        args = _orig_qemu_args(leg, disk, fl, medium, run, start)
    finally:
        N.LEGS[leg]["devices"] = saved
    if case() == "ser":
        out = os.path.join(run, "ser0.out")
        args += ["-chardev", "file,id=ser0,path=%s" % fwd(out),
                 "-device", "usb-userial,id=ser1,chardev=ser0,kind=acm,bus=xh.0,port=3"]
        return args
    if case() == "usbd":
        return args
    args += ["-device", "usb-hub,id=hubhs,tt=single,bus=xh.0,port=1,serial=RDCHUB2001"]
    if case() == "topo":
        args += ["-device", "usb-hub3,id=hubss,bus=xh.0,port=2,serial=RDCHUB3001",
                 "-trace", "usb_set_interface", "-trace", "usb_uas_*", "-D", fwd(os.path.join(run, "uas-trace.log"))]
    if case() == 'ehci' and os.environ.get('RDCU_MSD_TRACE') == '1':
        args += msd_trace_args(run, start)
    for name, port, _ in sticks():
        img = make_stick(run, name)
        args += ["-drive", "if=none,id=d%s,format=raw,file=%s" % (name, fwd(img))]
        model = "usb-uas-storejet" if name == "UAS" else "usb-storage,removable=on"
        args += ["-device", "%s,id=disk%s,bus=xh.0,port=%s,drive=d%s,serial=%s" % (model, name, port, name, SERIAL[name])]
    return args


_orig_run_cmd = N.run_cmd


def usbd_cmd():
    """RUN.CMD of start 1 of the usbd case."""
    T = N.TOOL
    drv = "%SystemRoot%\\system32\\drivers"
    L = ["@echo off", "echo start > a:\\STARTED.TXT", "set M="]
    L += ["if \"%%M%%\"==\"\" if exist %s:\\RDCMED.TAG set M=%s:" % (d, d) for d in "DEFGHIJC"]
    L += ["echo %M%> a:\\MEDIUM.TXT", "if \"%M%\"==\"\" goto end", "start /w %M%\\WWDM\\SETUP.EXE /S"]
    L += N.exit_lines("WWSET")
    L += ["copy %M%\\FOREIGN\\USBD.SYS " + drv + "\\usbd.sys > nul",
          "fc /b " + drv + "\\usbd.sys %M%\\FOREIGN\\USBD.SYS > a:\\FA0.TXT"]
    fo = "%M%\\FOREIGN\\USBD.SYS"
    ours = "%M%\\PKG\\NT3-4\\RDCUUSBD.SYS"
    L += N.tool_lines("LA", "/list")
    L += ["fc /b " + drv + "\\usbd.sys " + fo + " > a:\\FA0B.TXT"]
    L += N.tool_lines("YA", "/yes")
    L += ["fc /b " + drv + "\\usbd.sys " + fo + " > a:\\FA1.TXT"]
    L += N.tool_lines("UA", "/uninstall /yes")
    L += ["fc /b " + drv + "\\usbd.sys " + fo + " > a:\\FA2.TXT",
          "dir " + drv + "\\usbd.sys > a:\\DA2.TXT 2>&1",
          "fc /b " + fo + " " + ours + " > a:\\FDIFF.TXT"]
    # the other maker's usbd.sys taken away: the package's is copied, then found in place
    L += ["del " + drv + "\\usbd.sys"]
    L += N.tool_lines("LB", "/list")
    L += N.tool_lines("YB", "/yes")
    L += ["fc /b " + drv + "\\usbd.sys " + ours + " > a:\\FB1.TXT"]
    L += N.tool_lines("LC", "/list")
    L += N.tool_lines("YC", "/yes")
    L += ["fc /b " + drv + "\\usbd.sys " + ours + " > a:\\FC1.TXT"]
    L += N.tool_lines("UB", "/uninstall /yes")
    L += ["dir " + drv + "\\usbd.sys > a:\\DB2.TXT 2>&1", ":end", "echo DONE > a:\\DONE.TXT"]
    return "\n".join(L) + "\n"


def for_tag(name, action):
    return "for %%d in (" + LETTERS + ") do if exist %%d:\\" + name + ".TAG " + action


def run_cmd(leg, start):
    text = _orig_run_cmd(leg, start)
    if start != 1:
        return text
    if case() == "usbd":
        return usbd_cmd()
    if "hold NUL 20 > nul" not in text:
        raise ValueError("the leg's RUN.CMD has no hold NUL 20 line to lengthen")
    text = text.replace("hold NUL 20 > nul", "hold NUL %d > nul" % (90 if case() in ("topo", "ehci") else 30))
    add = []
    if case() == "ser":
        add += ["start /w regedit /e a:\\SERCOM.TXT \"HKEY_LOCAL_MACHINE\\HARDWARE\\DEVICEMAP\\SERIALCOMM\"",
                "start cmd /c \"echo " + SER_TEXT + "> COM3\"",
                N.HOSTCTL + " hold NUL 15 > nul"]
    else:
        for name, _, _ in sticks():
            add += [for_tag(name, "echo %%d> a:\\SL" + name + ".TXT"),
                    for_tag(name, "type %%d:\\" + name + ".TAG > a:\\ST" + name + ".TXT"),
                    for_tag(name, "copy " + WRITE_SRC + " %%d:\\WR.DAT > nul"),
                    for_tag(name, "fc /b " + WRITE_SRC + " %%d:\\WR.DAT > a:\\FC" + name + ".TXT")]
    out, done = [], False
    for line in text.split("\n"):
        out.append(line)
        if line.endswith("log > a:\\HLOG.TXT"):
            out += add
            done = True
    if not done:
        raise ValueError("the leg's RUN.CMD has no HLOG line to put the gate lines after")
    text = "\n".join(out)
    if case() in ("topo", "ehci"):
        # the last writes before the guest is shut down: no hold after them
        pw = [for_tag(n, "copy " + WRITE_SRC + " %%d:\\PWR.DAT > nul") for n in PWR]
        if "\n:end\n" not in text:
            raise ValueError("the leg's RUN.CMD has no :end label")
        text = text.replace("\n:end\n", "\n" + "\n".join(pw) + "\n:end\n")
    return text


_orig_media = N.media


def media(a, leg, run):
    m, hashes = _orig_media(a, leg, run)
    if case() == "usbd":
        src = os.environ.get("RDCU_FOREIGN_USBD", "")
        if not os.path.isfile(src):
            raise SystemExit("RDCU_FOREIGN_USBD must name the kit's USB\\USBD.SYS")
        import shutil
        os.makedirs(os.path.join(m, "FOREIGN"))
        shutil.copyfile(src, os.path.join(m, "FOREIGN", "USBD.SYS"))
        hashes["foreign usbd.sys (the kit's USB\\USBD.SYS)"] = N.sha256(src)
        with open(os.path.join(run, "foreign.sha256"), "w") as f:
            f.write(N.sha256(src) + chr(10))
    return m, hashes


_orig_dead = N.NtwRun.dead
_usb_done = set()


def dead(self, label):
    if label == "shutdown-end":
        # NT 4.0's last screen, "It is now safe to turn off your computer", is a dialog of the GUI, not text: the
        # pixels of its box (x 200-439, y 128-227 of the 640x480 screen) are hashed and compared with the box
        # as read in nt4b-ehci-r3 (SHUTDOWN_BOX_SHA256)
        self._shutn = getattr(self, "_shutn", 0) + 1
        ppm = os.path.join(self.run, "shutdown-%d.ppm" % self._shutn)
        note = "status: %s" % self.g.status()
        try:
            self.g.q.cmd("screendump", filename=ppm)
            time.sleep(0.5)
            with open(ppm, "rb") as f:
                data = f.read()
            m = re.match(rb"P6\s+(\d+)\s+(\d+)\s+255\s", data)
            w, h = int(m.group(1)), int(m.group(2))
            px = data[m.end():]
            crop = b"".join(px[(y * w + 200) * 3:(y * w + 440) * 3] for y in range(128, 228))
            if (w, h) != (640, 480):
                raise ValueError("screen is %dx%d, not 640x480" % (w, h))
            note += "\nbox %dx%d sha256 %s" % (w, h, hashlib.sha256(crop).hexdigest())
        except Exception as e:
            note += "\nscreen unreadable: %r" % (e,)
        finally:
            try:
                os.remove(ppm)
            except OSError:
                pass
        with open(os.path.join(self.run, "shutdown-%d.txt" % self._shutn), "w") as f:
            f.write(note + "\n")
    # once, right after DONE.TXT: what the model says it has on its ports
    if label == "after" and self.run not in _usb_done:
        _usb_done.add(self.run)
        try:
            r = self.g.q.cmd("human-monitor-command", **{"command-line": "info usb"})
            with open(os.path.join(self.run, "usb-info1.txt"), "w") as f:
                f.write(str(r))
        except Exception as e:
            with open(os.path.join(self.run, "usb-info1.txt"), "w") as f:
                f.write("info usb failed: %r\n" % (e,))
    return _orig_dead(self, label)


def _read(run, name):
    # what the guest's floppy took back from start 1 (never the staged RUN.CMD folder)
    p = os.path.join(run, "floppy1", name)
    if os.path.isfile(p):
        with open(p, "rb") as f:
            return f.read().decode("latin-1").replace("\r\n", "\n")
    return None


def tree_nodes(tree):
    """[(depth, state, image, hwid, instance)] of HOSTCTL's tree text: one line each,
    two literal spaces per depth, the instance text in brackets."""
    out = []
    for line in (tree or "").split("\n"):
        m = re.match(r"^((?:  )*)(\d+) (\S+) (\S+) (\S+) \[([^\]]*)\]", line)
        if m:
            out.append((len(m.group(1)) // 2, m.group(3), m.group(4), m.group(5), m.group(6)))
    return out


def speeds(info):
    """{port path: Mb/s} from QEMU's `info usb`."""
    out = {}
    for m in re.finditer(r"Device [\d.]+, Port ([\d.]+), Speed (\d+) Mb/s", info or ""):
        out[m.group(1)] = int(m.group(2))
    return out


def stick_files(run, name):
    """(WR.DAT, PWR.DAT) bytes read from a stick's image after the guest ended."""
    import ntboot
    path = os.path.join(run, "stick-%s.img" % name)
    if not os.path.isfile(path):
        with open(os.path.join(run, "stick-%s.err.txt" % name), "a") as f:
            f.write("no image %s; the folder holds: %s" % (path, " ".join(sorted(os.listdir(run)))) + chr(10))
        return None, None
    fs = ntboot.Fat16(path)
    got = []
    try:
        for fn in ("WR.DAT", "PWR.DAT"):
            try:
                got.append(fs.read_file(fn))
            except Exception as e:
                got.append(None)
                with open(os.path.join(run, "stick-%s.err.txt" % name), "a") as f:
                    f.write("%s: %r" % (fn, e) + chr(10))
    finally:
        fs.close()
    return tuple(got)


def src_bytes(run):
    p = os.path.join(run, "medium", "PKG", SRC_REL[0].upper(), SRC_REL[1].upper())
    with open(p, "rb") as f:
        return f.read()


def gate_checks(run):
    try:
        with open(os.path.join(run, "gate.txt")) as f:
            which = f.read().strip()
    except OSError:
        return [("gate: the run folder says which case it is", False)]
    tree = _read(run, "TREE.TXT")
    c = []
    if which not in ("ser", "topo", "ehci", "usbd"):
        return [("gate: the case %r is one this rig knows" % which, False)]
    if which == "usbd":
        return usbd_checks(run)
    if tree is None:
        return [("gate: the host's tree was read", False)]
    nodes = tree_nodes(tree)
    if which == "ser":
        ser = [n for n in nodes if n[2] == "rdcuser" and n[0] >= 2 and n[1] == "started" and
               n[3].upper().startswith("USB\\VID_2E8A&PID_000A") and
               re.search(r"rdcuser USB\\VID_2E8A&PID_000A\S* \[[^\]]*\] \S+ class:Ports", tree) is not None]
        c.append(("serial: a started node of rdcuser, the adapter (found %d: %s)" %
                  (len(ser), "; ".join(n[3] for n in ser) or "none"), len(ser) == 1))
        com = _read(run, "SERCOM.TXT") or ""
        ports = re.findall(r'^"[^"]*"="(COM\d+)"', com, re.M)
        ours = re.findall(r'^"\\\\Device\\\\Rdcu[^"]*"="(COM\d+)"', com, re.M)
        c.append(("serial: SERIALCOMM maps this project's device (Device Rdcu...) to COM3 (found %s; all ports %s)" %
                  (",".join(ours) or "none", ",".join(ports) or "none"), ours == ["COM3"]))
        try:
            with open(os.path.join(run, "ser0.out"), "rb") as f:
                got = f.read().decode("latin-1")
        except OSError:
            got = ""
        c.append(("serial: the text written to COM3 reached the device's character device (%d bytes)" % len(got),
                  SER_TEXT in got))
        return c
    # topo, ehci
    which_sticks = sticks(which)
    by_serial = {}
    for i, n in enumerate(nodes):
        m = re.match(r"([^\]-]+)(?:-|$)", n[4])
        if m:
            by_serial.setdefault(m.group(1), []).append((i, n))
    hubs = [(i, n) for i, n in enumerate(nodes) if "_HUB" in n[3].upper() and "ROOT" not in n[3].upper()]
    hs_hub = [(i, n) for i, n in hubs if "PID_55AB" in n[3].upper()]
    ss_hub = [(i, n) for i, n in hubs if "PID_55AD" in n[3].upper()]
    for lab, h in (("High-Speed", hs_hub), ("SuperSpeed", ss_hub))[:1 if which == "ehci" else 2]:
        c.append(("topology: the %s hub's node started on %s (found %s)" % (lab, "rdcuehci" if which == "ehci" else "rdcuxhci", [(n[1], n[2], n[3]) for _, n in h]),
                  len(h) == 1 and h[0][1][1] == "started" and h[0][1][2] == ("rdcuehci" if which == "ehci" else "rdcuxhci")))
    expect_parent = {"HS": hs_hub, "SS": ss_hub}
    src = src_bytes(run)
    if which == "ehci":
        c.append(("topology: the EHCI controller's node started on rdcuehci",
                  any(n[1] == "started" and n[2] == "rdcuehci" and n[3].upper().startswith("PCI\\VEN_8086&DEV_293A")
                      for n in nodes)))
    for name, port, kind in which_sticks:
        hit = by_serial.get(SERIAL[name], [])
        node = hit[0] if len(hit) == 1 else None
        c.append(("%s: one node, started on rdcumsc (found %s)" % (name, [(h[1][1], h[1][2]) for h in hit]),
                  node is not None and node[1][1] == "started" and node[1][2] == "rdcumsc"))
        if name in expect_parent:
            ph = expect_parent[name]
            ok = False
            if node is not None and len(ph) == 1:
                hi, hn = ph[0]
                # after the hub in the tree, deeper than it, with no node of its depth or less in between
                ok = (node[0] > hi and node[1][0] > hn[0] and
                      all(nodes[k][0] > hn[0] for k in range(hi + 1, node[0] + 1)))
            c.append(("%s: its node is below its hub's in the tree" % name, ok))
        if kind == "root":
            c.append(("%s: its node is directly under the root hub (depth 2)" % name,
                      node is not None and node[1][0] == 2))
        let = (_read(run, "SL%s.TXT" % name) or "").strip()
        tag = (_read(run, "ST%s.TXT" % name) or "").strip()
        c.append(("%s: a drive letter (%s) with %s.TAG read from it" % (name, let or "none", name),
                  re.fullmatch("[C-L]", let) is not None and tag == "rdc gate stick " + name))
        fcx = _read(run, "FC%s.TXT" % name) or ""
        c.append(("%s: a file written to the drive compares equal in the guest (FC)" % name,
                  "no differences encountered" in fcx))
        wr, pw = stick_files(run, name)
        c.append(("%s: the written file is on the device's image after the guest ended, same bytes (%s)" %
                  (name, "none" if wr is None else "%d bytes" % len(wr)), wr == src))
        if name in PWR:
            c.append(("%s: the file written last, before the shutdown, is on the device's image (%s)" %
                      (name, "none" if pw is None else "%d bytes" % len(pw)), pw == src))
    if which == "topo":
        tr = _plain(os.path.join(run, "uas-trace.log"))
        uas = [l for l in tr.split(chr(10)) if "usb_uas_" in l]
        alt1 = [l for l in tr.split(chr(10)) if "usb_set_interface" in l and "altsetting 1," in l]
        kinds = sorted(set(l.split()[0] for l in uas if l.split()))
        c.append(("UAS: the model's trace shows the UAS protocol used (usb_uas_ lines: %d, kinds %s; a set-interface to alt 1: %d)" %
                  (len(uas), ",".join(kinds), len(alt1)),
                  all(k in kinds for k in ("usb_uas_command", "usb_uas_xfer_data", "usb_uas_sense")) and len(alt1) >= 1))
    sh = _plain(os.path.join(run, "shutdown-1.txt"))
    c.append(("power: start 1's shutdown reached NT 4.0's last screen (\"It is now safe to turn off your computer\": "
              "the box's pixels equal the reference; read: %s)" % (sh.strip().replace(chr(10), " | ")[:140] or "no record"),
              ("sha256 " + SHUTDOWN_BOX_SHA256) in sh))
    sp = speeds(_plain(os.path.join(run, "usb-info1.txt")))
    want = {"1": 480, "1.1": 480} if which == "ehci" else {"1": 480, "2": 5000, "1.1": 480, "2.1": 5000, "3": 5000, "4": 5000}
    for port, mb in sorted(want.items()):
        c.append(("speed: the model reports %d Mb/s on port %s (found %s)" % (mb, port, sp.get(port, "none")),
                  sp.get(port) == mb))
    return c


def usbd_checks(run):
    def txt(n):
        return (_read(run, n + ".TXT") or "") + "\n" + (_read(run, n + "LOG.TXT") or "")

    def code(n):
        v = (_read(run, n + "X.TXT") or "").strip()
        return int(v) if v.isdigit() else None

    def eq(n):
        return "no differences encountered" in (_read(run, n + ".TXT") or "")

    def has(n, pat):
        return re.search(pat, txt(n), re.I | re.M) is not None

    def ntree(sub, name):
        p = os.path.join(run, sub, name)
        if os.path.isfile(p):
            with open(p, "rb") as f:
                return f.read().decode("latin-1").replace("\r\n", "\n")
        return None
    d4 = ntree("floppy2", "D4.TXT") or ""
    c = [("usbd: rdc-winwdm's setup exit 0", code("WWSET") == 0),
         ("usbd: the other maker's usbd.sys is the kit's, SHA-256 %s" % FOREIGN_SHA256,
          FOREIGN_SHA256 == (_plain(os.path.join(run, "foreign.sha256")).strip())),
         ("usbd: the other maker's usbd.sys (the kit's) and the package's differ (FC finds differences)",
          re.search(r"^[0-9A-F]{8}: ", _read(run, "FDIFF.TXT") or "", re.M) is not None and not eq("FDIFF")),
         ("usbd: the other maker's usbd.sys was put in System32\\drivers (FC against the kit's: equal)", eq("FA0")),
         ("usbd row 'the system has one': /list exit 0, its plan says the system has one, left as it is, and wrote nothing (FC equal)",
          code("LA") == 0 and has("LA", r"usbd\.sys: the system has one \([0-9.]+\); left as it is") and eq("FA0B")),
         ("usbd row 'the system has one': /yes exit 0 and the file is the other maker's still (FC equal)",
          code("YA") == 0 and has("YA", r"usbd\.sys: the system has one") and eq("FA1")),
         ("usbd row 'the system has one': the uninstall exit 0, the file the other maker's still and listed",
          code("UA") == 0 and eq("FA2") and re.search(r"usbd\.sys", _read(run, "DA2.TXT") or "", re.I) is not None),
         ("usbd row 'this Windows has none': /list exit 0, says copied (this Windows has none)",
          code("LB") == 0 and has("LB", r"usbd\.sys: copied to .*\(this Windows has none\)")),
         ("usbd row 'this Windows has none': /yes exit 0 and the file is the package's rdcuusbd.sys (FC equal)",
          code("YB") == 0 and eq("FB1")),
         ("usbd row 'the package's copy is there': /list exit 0, says this package's copy is in place, left as it is",
          code("LC") == 0 and has("LC", r"usbd\.sys: this package's copy is in place; left as it is")),
         ("usbd row 'the package's copy is there': /yes exit 0, the same words, the file still the package's (FC equal)",
          code("YC") == 0 and has("YC", r"usbd\.sys: this package's copy is in place; left as it is") and eq("FC1")),
         ("usbd: the uninstall exit 0 (the host stopped), says it removed usbd.sys, and the file is gone",
          code("UB") == 0 and has("UB", r"drivers\\usbd\.sys: removed") and
          re.search(r"File Not Found", _read(run, "DB2.TXT") or "", re.I) is not None),
         ("usbd: start 2 ran to its end and its listing of the drivers folder has no usbd.sys",
          "DONE" in (ntree("floppy2", "DONE.TXT") or "") and "Directory of" in d4 and
          re.search(r"usbd\.sys", d4, re.I) is None)]
    return c


def _plain(p):
    try:
        with open(p, "rb") as f:
            return f.read().decode("latin-1")
    except OSError:
        return ""


_orig_checks = N.checks


def checks(leg, run):
    c, t = _orig_checks(leg, run)
    try:
        with open(os.path.join(run, "gate.txt")) as f:
            g = f.read().strip()
        ehci, usbd = g == "ehci", g == "usbd"
    except OSError:
        ehci = usbd = False
    if usbd:
        return gate_checks(run), t
    if ehci:
        # the leg's own tree checks name the xHCI controller; the EHCI case reads its own below
        # the leg's three xHCI tree checks (controller, root hub, a device behind it): the EHCI case reads its own
        c = [x for x in c if not x[0].startswith(("HOSTCTL tree: the controller", "HOSTCTL tree: its root hub",
                                                  "HOSTCTL tree: a device (the keyboard)"))]
    return list(c) + gate_checks(run), t


def main():
    argv = sys.argv[1:]
    if argv and argv[0] in ("ser", "topo", "ehci", "usbd"):
        os.environ["RDCU_GATE"] = argv.pop(0)
    if not argv:
        print(__doc__)
        return 2
    N.qemu_args = qemu_args
    N.run_cmd = run_cmd
    N.media = media
    N.checks = checks
    N.NtwRun.dead = dead
    sys.argv = [os.path.join(HERE, "inst_ntw.py")] + argv
    return N.main()


if __name__ == "__main__":
    sys.exit(main())
