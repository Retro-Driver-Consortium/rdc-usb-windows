"""The usbd.sys rig: rdc-winwdm and this project's drivers in one guest boot.

One reading installs rdc-winwdm's driver host (WDMHOST.SYS on NT 3.1 to 4.0)
or its VxD (WINWDM.386 on Windows 95), this project's rdcuxhci.sys on QEMU's
qemu-xhci, and the rig's test driver rdcuusbt.sys (or rdcuabst.sys) on
QEMU's pci-testdev; boots; and reads back from the debug console (port 0xE9)
what rdc-winwdm logged: the images loaded, where usbd.sys was found (design
record 0024 of rdc-winwdm), the names of a dependency not found, and the
controller and the test device started or not. README.md says what each leg
proves.

  run_wwusbd.py nt   --system nt40|nt351|nt35|nt31 --leg file|none|absent
                     --base IMG --pkg DIR --run DIR [--qemu EXE] [--port N]
                     [--timeout S]
  run_wwusbd.py w95  --leg drivers|none|system --base IMG --boot IMG
                     --pkg DIR --run DIR [--qemu EXE] [--port N] [--seconds S]
  run_wwusbd.py check nt|w95 LEG DIR
                     the checks again over a run folder's logs
  run_wwusbd.py selftest --pkg DIR [--boot IMG] [--work DIR]
                     host only: the package's images, the media each leg
                     makes, and the checks against logs made up for each
                     outcome

--pkg is a folder holding WDMHOST.SYS, HOSTCTL.EXE, WINWDM.386 (rdc-winwdm's
build), rdcuxhci.sys and rdcuxhci.inf (this project's qemu flavour),
rdcuusbd.sys (this project's usbd.sys) and rdcuusbt.sys and rdcuabst.sys
(build-rdcuusbt.cmd). --base is the installed system's disk, only read: the
run works on a qcow2 overlay in --run. --boot (Windows 95) is an MS-DOS 7.1
boot floppy, only read: a copy of it with this rig's AUTOEXEC.BAT and
CONFIG.SYS boots the set-up start. The exit code: 0 every check passed, 1 a
check failed, 2 the run did not finish (no end of the guest's command, a
harness error), 3 the guest stopped (a blue screen).

QEMU is started by this script as its own child and ended by it; its PID is
written to pids.txt.
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "nt"))
import floppy  # noqa: E402  (tests/guests/nt/floppy.py)

PACKAGE = ["WDMHOST.SYS", "HOSTCTL.EXE", "WINWDM.386", "rdcuxhci.sys", "rdcuxhci.inf",
           "rdcuusbd.sys", "rdcuusbt.sys", "rdcuabst.sys"]
# four: rdcuusb4.sys, which also calls Windows 7's four names (design record
# 0024, section 3.4), over this project's usbd.sys file.
NT_LEGS = ("file", "none", "absent", "four")
NT_DRIVER = {"file": "rdcuusbt", "none": "rdcuusbt", "absent": "rdcuabst", "four": "rdcuusb4"}
# The lines rdcuusb4.sys writes, each PASS when the answer is Windows 7's.
FOUR_LINES = ["QueryBusTime", "ValidateConfigurationDescriptor good", "ValidateConfigurationDescriptor short",
              "ValidateConfigurationDescriptor twice", "GetRegistryKeyValue", "GetPdoRegistryParameter"]
W95_LEGS = ("drivers", "none", "system")
XHCI = "PCI\\VEN_1B36&DEV_000D"
TESTDEV = "PCI\\VEN_1B36&DEV_0005"
# 8 bytes, interrupt, full speed: (8 + 13) * 8 * 7 / 6, rdcuusbd.sys's formula
# (src/wdm/usbd/rdcu_usbd.c, USBD_CalculateUsbBandwidth).
RDCU_BANDWIDTH = "000000c4"
# The kernel names the test drivers may import; with WRITE_PORT_UCHAR of
# hal.dll and the two routines of usbd.sys, their whole import list, held by
# selftest.
UT_KERNEL = ["IoAttachDeviceToDeviceStack", "IoCreateDevice", "IoDeleteDevice", "IoDetachDevice", "IofCallDriver",
             "IofCompleteRequest", "KeInitializeEvent", "KeSetEvent", "KeWaitForSingleObject", "PoCallDriver",
             "PoStartNextPowerIrp"]
# Floppy root files of the boot floppy that the set-up start must not run.
BOOT_DROP = ["JO.SYS", "AUTOEXEC.BAT", "CONFIG.SYS"]
# NT: the timeline's time scale per system (NT 3.51 runs under -icount).
NT_SCALE = {"nt40": 1.0, "nt351": 3.0, "nt35": 1.0, "nt31": 1.0}
NT_SHELL = {"nt40": "explorer", "nt351": "progman", "nt35": "progman", "nt31": "progman"}


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def crlf(text):
    return text.replace("\r\n", "\n").replace("\n", "\r\n").encode("ascii")


# ---------------------------------------------------------------- PE imports

def pe_imports(path):
    """{module (upper case): [name or '#ordinal', ...]} of a 32-bit PE image."""
    b = open(path, "rb").read()
    pe = struct.unpack_from("<I", b, 0x3C)[0]
    if b[pe:pe + 4] != b"PE\0\0":
        raise ValueError("not a PE image: " + path)
    nsec = struct.unpack_from("<H", b, pe + 6)[0]
    opt = pe + 24
    if struct.unpack_from("<H", b, opt)[0] != 0x10B:
        raise ValueError("not a 32-bit image: " + path)
    imp_rva = struct.unpack_from("<I", b, opt + 104)[0]
    secs = []
    for i in range(nsec):
        s = pe + 24 + struct.unpack_from("<H", b, pe + 20)[0] + i * 40
        vsize, va, rsize, raw = struct.unpack_from("<IIII", b, s + 8)
        secs.append((va, max(vsize, rsize), raw))

    def off(rva):
        for va, size, raw in secs:
            if va <= rva < va + size:
                return raw + rva - va
        raise ValueError("RVA %x outside the sections" % rva)

    def cstr(rva):
        o = off(rva)
        return b[o:b.index(b"\0", o)].decode("ascii")

    out = {}
    if not imp_rva:
        return out
    d = off(imp_rva)
    while True:
        ilt, _, _, name, iat = struct.unpack_from("<IIIII", b, d)
        if not name:
            break
        names = []
        t = off(ilt or iat)
        while True:
            v = struct.unpack_from("<I", b, t)[0]
            if not v:
                break
            names.append("#%d" % (v & 0xFFFF) if v & 0x80000000 else cstr(v + 2))
            t += 4
        out[cstr(name).upper()] = names
        d += 20
    return out


# ---------------------------------------------------------------- FAT12 root

class Fat12:
    """The root directory of a FAT12 floppy image: files read, deleted and
    added. Enough for a boot floppy whose AUTOEXEC.BAT is replaced."""

    def __init__(self, data):
        self.img = bytearray(data)
        (self.bps, self.spc, self.res, self.nfat, self.nroot, total, _, self.spf) = \
            struct.unpack_from("<HBHBHHBH", self.img, 11)
        if self.bps != 512 or self.spc < 1 or total * 512 != len(self.img):
            raise ValueError("not a FAT12 floppy image this script reads")
        self.root = (self.res + self.nfat * self.spf) * 512
        self.data = self.root + self.nroot * 32
        self.clusters = (total * 512 - self.data) // (self.spc * 512)

    def fat(self, c):
        o = self.res * 512 + c * 3 // 2
        v = self.img[o] | (self.img[o + 1] << 8)
        return (v >> 4) if c & 1 else (v & 0xFFF)

    def set_fat(self, c, value):
        for k in range(self.nfat):
            o = (self.res + k * self.spf) * 512 + c * 3 // 2
            v = self.img[o] | (self.img[o + 1] << 8)
            v = (v & 0x000F) | (value << 4) if c & 1 else (v & 0xF000) | value
            self.img[o] = v & 0xFF
            self.img[o + 1] = v >> 8

    def entries(self):
        for i in range(self.nroot):
            o = self.root + i * 32
            e = self.img[o:o + 32]
            if e[0] == 0:
                return
            if e[0] == 0xE5 or e[11] & 0x08 or e[11] == 0x0F:
                continue
            stem = e[0:8].decode("ascii", "replace").rstrip()
            ext = e[8:11].decode("ascii", "replace").rstrip()
            yield o, stem + ("." + ext if ext else ""), struct.unpack_from("<H", e, 26)[0], \
                struct.unpack_from("<I", e, 28)[0]

    def names(self):
        return [n for _, n, _, _ in self.entries()]

    def read(self, name):
        for _, n, first, size in self.entries():
            if n.upper() == name.upper():
                out, c = bytearray(), first
                while 2 <= c < 0xFF8 and len(out) < size:
                    o = self.data + (c - 2) * self.spc * 512
                    out += self.img[o:o + self.spc * 512]
                    c = self.fat(c)
                return bytes(out[:size])
        raise KeyError(name)

    def delete(self, name):
        for o, n, first, _ in list(self.entries()):
            if n.upper() == name.upper():
                c = first
                while 2 <= c < 0xFF8:
                    nxt = self.fat(c)
                    self.set_fat(c, 0)
                    c = nxt
                self.img[o] = 0xE5
                return True
        return False

    def add(self, name, data):
        self.delete(name)
        per = self.spc * 512
        need = (len(data) + per - 1) // per
        free = [c for c in range(2, self.clusters + 2) if self.fat(c) == 0][:need]
        if len(free) < need:
            raise ValueError("no room for %s on the floppy" % name)
        for i, c in enumerate(free):
            self.set_fat(c, free[i + 1] if i + 1 < need else 0xFFF)
            o = self.data + (c - 2) * per
            self.img[o:o + per] = data[i * per:(i + 1) * per].ljust(per, b"\0")
        for i in range(self.nroot):
            o = self.root + i * 32
            if self.img[o] in (0, 0xE5):
                e = bytearray(32)
                e[0:11] = floppy.name83(name)
                e[11] = 0x20
                struct.pack_into("<HHHI", e, 22, 12 << 11, (15 << 9) | (1 << 5) | 1,
                                 free[0] if need else 0, len(data))
                self.img[o:o + 32] = e
                return
        raise ValueError("no free root entry for " + name)


# ---------------------------------------------------------------- media

def check_package(pkg, leg=None):
    """The package's files present; returns {name: sha256}. rdcuusb4.sys,
    built only with WDK 7.1, is wanted by the four leg alone."""
    names = PACKAGE + (["rdcuusb4.sys"] if leg == "four" else [])
    missing = [n for n in names if not os.path.isfile(os.path.join(pkg, n))]
    if missing:
        raise SystemExit("package %s lacks %s" % (pkg, ", ".join(missing)))
    return {n: sha256(os.path.join(pkg, n)) for n in names}


def nt_run_cmd(leg):
    driver = NT_DRIVER[leg]
    lines = [
        "@echo off",
        "a:\\hostctl install rdcuxhci a:\\rdcuxhci.sys /inf a:\\rdcuxhci.inf > a:\\inst.txt",
        "a:\\hostctl install %s a:\\%s.sys \"%s\" >> a:\\inst.txt" % (driver, driver, TESTDEV),
    ]
    if leg != "none":
        lines.append("copy a:\\usbd.sys %SystemRoot%\\system32\\drivers\\usbd.sys > a:\\copy.txt")
    if leg == "four":
        # The file installed is the package's: compared byte for byte (FCMP.TXT).
        lines.append("fc /b a:\\usbd.sys %SystemRoot%\\system32\\drivers\\usbd.sys > a:\\fcmp.txt")
    lines += [
        "dir %SystemRoot%\\system32\\drivers\\usbd.sys > a:\\usbdir.txt",
        "a:\\hostctl start > a:\\start.txt",
        "a:\\hostctl hold NUL 20 > nul",
        "a:\\hostctl tree > a:\\tree.txt",
        "a:\\hostctl log > a:\\log.txt",
        "echo DONE > a:\\done.txt",
    ]
    return "\n".join(lines) + "\n"


def nt_floppy(pkg, leg, out, work):
    """The NT leg's floppy: the host, HOSTCTL, the drivers, RUN.CMD."""
    driver = NT_DRIVER[leg] + ".sys"
    stage = os.path.join(work, "floppy-files")
    os.makedirs(stage, exist_ok=True)
    files = []
    for n in ("WDMHOST.SYS", "HOSTCTL.EXE", "rdcuxhci.sys", "rdcuxhci.inf", driver):
        shutil.copyfile(os.path.join(pkg, n), os.path.join(stage, n.upper()))
        files.append(os.path.join(stage, n.upper()))
    if leg != "none":
        shutil.copyfile(os.path.join(pkg, "rdcuusbd.sys"), os.path.join(stage, "USBD.SYS"))
        files.append(os.path.join(stage, "USBD.SYS"))
    with open(os.path.join(stage, "RUN.CMD"), "wb") as f:
        f.write(crlf(nt_run_cmd(leg)))
    files.append(os.path.join(stage, "RUN.CMD"))
    floppy.make(out, files, label="WWUSBD")
    return files


def w95_setup_reg():
    """The registry file the set-up start imports: WINWDM.386 registered as
    its installer registers it (src/installer/desktop.nsi: StaticVxD of
    Services\\VxD\\WDMKIT), and the two devnodes given their hosted drivers
    as rdc-winwdm's readings give them (DevLoader *WDMKIT, NTMPDriver)."""
    def node(key, desc, hwid, compat, cls, driver_key):
        return [
            "[HKEY_LOCAL_MACHINE\\Enum\\%s]" % key,
            "\"Class\"=\"%s\"" % cls,
            "\"Driver\"=\"%s\"" % driver_key.replace("\\", "\\\\"),
            "\"DeviceDesc\"=\"%s\"" % desc,
            "\"Mfg\"=\"QEMU\"",
            "\"HardwareID\"=\"%s\"" % hwid.replace("\\", "\\\\"),
            "\"CompatibleIDs\"=\"%s\"" % compat.replace("\\", "\\\\"),
            "\"ConfigFlags\"=hex:00,00,00,00",
            "",
        ]
    lines = [
        "REGEDIT4",
        "",
        "[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\VxD\\WDMKIT]",
        "\"StaticVxD\"=\"C:\\\\WINDOWS\\\\WINWDM\\\\WINWDM.386\"",
        "",
        "[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\USB]",
        "@=\"Universal serial bus controller\"",
        "\"Icon\"=\"-20\"",
        "",
        "[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\USB\\0000]",
        "\"DriverDesc\"=\"rdcuxhci.sys hosted by WINWDM (RDC)\"",
        "\"DevLoader\"=\"*WDMKIT\"",
        "\"NTMPDriver\"=\"rdcuxhci.sys\"",
        "",
        "[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\USB\\0001]",
        "\"DriverDesc\"=\"rdcuusbt.sys hosted by WINWDM (RDC)\"",
        "\"DevLoader\"=\"*WDMKIT\"",
        "\"NTMPDriver\"=\"rdcuusbt.sys\"",
        "",
    ]
    lines += node(XHCI + "\\BUS_00&DEV_05&FUNC_00", "QEMU xHCI host controller (RDC)",
                  XHCI + "&SUBSYS_11001AF4&REV_01," + XHCI + "&SUBSYS_11001AF4," + XHCI + "&REV_01," + XHCI,
                  XHCI + "&REV_01," + XHCI + ",PCI\\VEN_1B36&CC_0C0330,PCI\\VEN_1B36&CC_0C03,PCI\\VEN_1B36,"
                  "PCI\\CC_0C0330,PCI\\CC_0C03", "USB", "USB\\0000")
    lines += node(TESTDEV + "\\BUS_00&DEV_07&FUNC_00", "QEMU PCI test device (RDC)",
                  TESTDEV + "&SUBSYS_11001AF4&REV_00," + TESTDEV + "&SUBSYS_11001AF4," + TESTDEV + "&REV_00," + TESTDEV,
                  TESTDEV + "&REV_00," + TESTDEV + ",PCI\\VEN_1B36&CC_FF00,PCI\\VEN_1B36&CC_FF,PCI\\VEN_1B36,"
                  "PCI\\CC_FF00,PCI\\CC_FF", "USB", "USB\\0001")
    return "\n".join(lines) + "\n"


def w95_autoexec(leg):
    lines = [
        "@ECHO OFF",
        "C:",
        "ECHO ##SETUP %s## > COM1" % leg,
        "MD C:\\WINDOWS\\SYSTEM32",
        "MD C:\\WINDOWS\\SYSTEM32\\DRIVERS",
        "MD C:\\WINDOWS\\WINWDM",
        "COPY B:\\WINWDM.386 C:\\WINDOWS\\WINWDM\\WINWDM.386",
        "COPY B:\\RDCUXHCI.SYS C:\\WINDOWS\\SYSTEM32\\DRIVERS\\RDCUXHCI.SYS",
        "COPY B:\\RDCUUSBT.SYS C:\\WINDOWS\\SYSTEM32\\DRIVERS\\RDCUUSBT.SYS",
    ]
    if leg == "drivers":
        lines.append("COPY B:\\USBD.SYS C:\\WINDOWS\\SYSTEM32\\DRIVERS\\USBD.SYS")
    lines += [
        "C:\\WINDOWS\\REGEDIT.EXE /L:C:\\WINDOWS\\SYSTEM.DAT /R:C:\\WINDOWS\\USER.DAT B:\\SETUP.REG",
        "IF EXIST C:\\WINDOWS\\SYSTEM32\\DRIVERS\\USBD.SYS ECHO ##USBD SYSTEM32\\DRIVERS## > COM1",
        "IF EXIST C:\\WINDOWS\\SYSTEM\\USBD.SYS ECHO ##USBD SYSTEM## > COM1",
        "IF EXIST C:\\WINDOWS\\WINWDM\\USBD.SYS ECHO ##USBD WINWDM## > COM1",
        "DIR C:\\WINDOWS\\WINWDM > COM1",
        "DIR C:\\WINDOWS\\SYSTEM32\\DRIVERS > COM1",
        "ECHO ##DONE## > COM1",
    ]
    return "\n".join(lines) + "\n"


def w95_media(pkg, boot, leg, work):
    """The set-up start's two floppies: A: the boot floppy with this rig's
    AUTOEXEC.BAT and CONFIG.SYS, B: the files and the registry file."""
    fs = Fat12(open(boot, "rb").read())
    for n in BOOT_DROP:
        fs.delete(n)
    fs.add("AUTOEXEC.BAT", crlf(w95_autoexec(leg)))
    fs.add("CONFIG.SYS", crlf("FILES=30\n"))
    a = os.path.join(work, "boot-a.img")
    with open(a, "wb") as f:
        f.write(fs.img)
    stage = os.path.join(work, "floppy-files")
    os.makedirs(stage, exist_ok=True)
    files = []
    for n in ("WINWDM.386", "rdcuxhci.sys", "rdcuusbt.sys"):
        shutil.copyfile(os.path.join(pkg, n), os.path.join(stage, n.upper()))
        files.append(os.path.join(stage, n.upper()))
    if leg == "drivers":
        shutil.copyfile(os.path.join(pkg, "rdcuusbd.sys"), os.path.join(stage, "USBD.SYS"))
        files.append(os.path.join(stage, "USBD.SYS"))
    with open(os.path.join(stage, "SETUP.REG"), "wb") as f:
        f.write(crlf(w95_setup_reg()))
    files.append(os.path.join(stage, "SETUP.REG"))
    b = os.path.join(work, "data-b.img")
    floppy.make(b, files, label="WWUSBD")
    return a, b


# ---------------------------------------------------------------- checks

def _has(text, pattern):
    return re.search(pattern, text, re.I | re.M) is not None


def _order(text, first, second):
    a = re.search(first, text, re.I | re.M)
    return a is not None and re.search(second, text[a.end():], re.I | re.M) is not None


def nt_checks(leg, log):
    """[(what, passed)] over the debug console text of an NT leg."""
    d = NT_DRIVER[leg]
    c = [("the controller started: host: node N rdcuxhci start device -> 0",
          _has(log, r"^host: node \d+ rdcuxhci start device -> 0$")),
         ("the test driver's image looked for: host: loading %s from" % d,
          _has(log, r"^host: loading %s from " % d))]
    if leg in ("file", "four"):
        c += [("usbd.sys mapped from its file: host: mapped usbd.sys at", _has(log, r"^host: mapped usbd\.sys at ")),
              ("%s mapped: host: mapped %s.sys at" % (d, d), _has(log, r"^host: mapped %s\.sys at " % d)),
              ("no name of usbd.sys unresolved", not _has(log, r"unresolved usbd\.sys!")),
              ("no host table answer", not _has(log, r"no usbd\.sys file; the host's own routines answer")),
              ("USBD_ParseConfigurationDescriptorEx answered", _has(log, r"^%s: ParseConfigurationDescriptorEx PASS" % d)),
              ("USBD_CalculateUsbBandwidth answered as rdcuusbd.sys computes it (0xc4)",
               _has(log, r"^%s: CalculateUsbBandwidth PASS %s" % (d, RDCU_BANDWIDTH))),
              ("the test device started: host: node N %s start device -> 0" % d,
               _has(log, r"^host: node \d+ %s start device -> 0$" % d))]
        if leg == "four":
            c += [("%s answered as Windows 7's usbd.sys: %s: %s PASS" % (w, d, w), _has(log, r"^%s: %s PASS " % (d, w)))
                  for w in FOUR_LINES]
            c += [("the driver key's value written first: %s: driver key written 00000000" % d,
                   _has(log, r"^%s: driver key written 00000000$" % d)),
                  ("no FAIL line of %s" % d, not _has(log, r"^%s: .* FAIL\b" % d))]
    elif leg == "none":
        c += [("no usbd.sys file, the table answers: host: %s.sys: no usbd.sys file; the host's own routines answer" % d,
               _has(log, r"^host: %s\.sys: no usbd\.sys file; the host's own routines answer$" % d)),
              ("refused: host: %s.sys: unresolved usbd.sys!USBD_CalculateUsbBandwidth" % d,
               _has(log, r"^host: %s\.sys: unresolved usbd\.sys!_?USBD_CalculateUsbBandwidth(@12)?$" % d)),
              ("no usbd.sys mapped", not _has(log, r"^host: mapped usbd\.sys at ")),
              ("the test driver's code did not run", not _has(log, r"^%s: DriverEntry" % d)),
              ("the test device not started", not _has(log, r"^host: node \d+ %s start device -> 0$" % d))]
    else:
        c += [("usbd.sys mapped from its file", _has(log, r"^host: mapped usbd\.sys at ")),
              ("host: rdcuabst.sys: dependency absent.sys not found, then unresolved absent.sys!RdcuAbsent",
               _order(log, r"^host: rdcuabst\.sys: dependency absent\.sys not found$",
                      r"^host: rdcuabst\.sys: unresolved absent\.sys!RdcuAbsent$")),
              ("the test driver's code did not run", not _has(log, r"^rdcuabst: DriverEntry")),
              ("the test device not started", not _has(log, r"^host: node \d+ rdcuabst start device -> 0$"))]
    return c


def w95_checks(leg, log):
    """[(what, passed)] over the debug console text of a Windows 95 leg."""
    x = re.escape(XHCI + "\\")
    t = re.escape(TESTDEV + "\\")
    c = [("WINWDM.386 loaded: WINWDM: stage 2 started", _has(log, r"^WINWDM: stage 2 started")),
         ("Init_Complete reached", _has(log, r"^WINWDM PnP: Init_Complete: \d+ devnode")),
         ("the controller started: WINWDM PnP: PCI\\VEN_1B36&DEV_000D\\...: START_DEVICE 00000000",
          _has(log, r"^WINWDM PnP: %s[^:]*: START_DEVICE 00000000" % x))]
    started = _has(log, r"^WINWDM PnP: %s[^:]*: START_DEVICE 00000000" % t)
    answered = (_has(log, r"^rdcuusbt: ParseConfigurationDescriptorEx PASS") and
                _has(log, r"^rdcuusbt: CalculateUsbBandwidth PASS"))
    if leg == "drivers":
        c += [("usbd.sys read from SYSTEM32\\DRIVERS",
               _has(log, r"^WINWDM loader: library usbd\.sys read from C:\\WINDOWS\\SYSTEM32\\DRIVERS\\usbd\.sys")),
              ("USBD_ParseConfigurationDescriptorEx answered", _has(log, r"^rdcuusbt: ParseConfigurationDescriptorEx PASS")),
              ("USBD_CalculateUsbBandwidth answered as rdcuusbd.sys computes it (0xc4)",
               _has(log, r"^rdcuusbt: CalculateUsbBandwidth PASS %s" % RDCU_BANDWIDTH)),
              ("the test device started: START_DEVICE 00000000", started)]
    elif leg == "none":
        c += [("usbd.sys not found in any of its folders: refused",
               _has(log, r"^WINWDM loader: library usbd\.sys not found in any of its folders: refused")),
              ("its names listed: WINWDM PnP: missing import usbd.sys!...",
               _has(log, r"^WINWDM PnP: missing import usbd\.sys!")),
              ("the test device not started",
               _has(log, r"^WINWDM PnP: %s[^:]*: not started" % t) and not started)]
    else:
        read = r"^WINWDM loader: library usbd\.sys read from C:\\WINDOWS\\SYSTEM\\usbd\.sys"
        refused = (_order(log, read, r"^WINWDM loader: library usbd\.sys [^\r\n]*refused") and
                   _has(log, r"^WINWDM PnP: %s[^:]*: not started" % t) and not started)
        c += [("usbd.sys read from SYSTEM (the supplement's)", _has(log, read)),
              ("an outcome: the test device started with both routines answered, or usbd.sys refused with its "
               "reason after it was read and the test device not started", (started and answered) or refused)]
    return c


def installed_same(text):
    """fc /b's answer for two equal files, and no other line of a difference."""
    return bool(re.search(r"no differences encountered", text, re.I)) and not re.search(r"^[0-9A-Fa-f]{8}: ", text, re.M)


def evaluate_run(kind, leg, log, run):
    """evaluate() and, for NT's four leg, the floppy's FCMP.TXT of the run
    folder: the same checks live (finish) and again (check)."""
    ev = evaluate(kind, leg, log)
    if kind == "nt" and leg == "four":
        fcmp = os.path.join(run, "floppy", "FCMP.TXT")
        text = open(fcmp, "rb").read().decode("latin-1") if os.path.exists(fcmp) else ""
        same = installed_same(text)
        ev["checks"].append({"what": "the usbd.sys installed is the package's, byte for byte (fc /b: no differences)",
                             "passed": same})
        ev["passed"] = ev["passed"] and same
    return ev


def evaluate(kind, leg, log):
    checks = nt_checks(leg, log) if kind == "nt" else w95_checks(leg, log)
    lines = [l for l in log.splitlines()
             if re.search(r"usbd|absent|rdcuusbt|rdcuabst|rdcuxhci start|START_DEVICE|not started|"
                          r"Init_Complete|missing import|unresolved|dependency", l, re.I)]
    return {"checks": [{"what": w, "passed": bool(p)} for w, p in checks],
            "passed": all(p for _, p in checks), "lines": lines[:400]}


# ---------------------------------------------------------------- QEMU

class Guest:
    """QEMU as this script's child, with QMP on 127.0.0.1:port."""

    def __init__(self, qemu, args, run, port, label):
        import ntvm  # tests/guests/nt/ntvm.py: QMP, keys, screens
        self.ntvm, self.run, self.port = ntvm, run, port
        cmd = [qemu] + args + ["-qmp", "tcp:127.0.0.1:%d,server=on,wait=off" % port]
        with open(os.path.join(run, "cmdline-%s.txt" % label), "w") as f:
            f.write(subprocess.list2cmdline(cmd) + "\n")
        self.out = open(os.path.join(run, "qemu-%s.log" % label), "wb")
        self.p = subprocess.Popen(cmd, stdout=self.out, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL)
        try:
            with open(os.path.join(run, "pids.txt"), "a") as f:
                f.write("%s %d\n" % (label, self.p.pid))
            self.q = ntvm.Qmp(port, timeout=60)
        except BaseException:
            # No cleanup of the caller covers a guest not yet made.
            self.p.kill()
            self.p.wait(30)
            self.out.close()
            raise

    def status(self):
        try:
            return self.q.cmd("query-status")["status"]
        except Exception as e:
            return "qmp-error:%s" % e

    def shot(self, path):
        try:
            self.q.shot(path)
        except Exception:
            pass

    def quit(self):
        try:
            self.q.cmd("quit")
        except Exception:
            pass
        try:
            self.q.close()
        except Exception:
            pass
        try:
            self.p.wait(60)
        except Exception:
            self.p.kill()
            self.p.wait(30)
        self.out.close()


def overlay(qemu_img, base, disk):
    if os.path.exists(disk):
        os.remove(disk)
    fmt = "qcow2" if base.lower().endswith(".qcow2") else "raw"
    subprocess.run([qemu_img, "create", "-q", "-f", "qcow2", "-b", os.path.abspath(base), "-F", fmt, disk], check=True)


def say(run, msg):
    line = "%s %s" % (time.strftime("%H:%M:%S"), msg)
    print(line)
    sys.stdout.flush()
    with open(os.path.join(run, "host.log"), "a") as f:
        f.write(line + "\n")


def qemu_img_for(qemu):
    d = os.path.dirname(qemu)
    for n in ("qemu-img.exe", "qemu-img"):
        if d and os.path.isfile(os.path.join(d, n)):
            return os.path.join(d, n)
    return "qemu-img"


# ---------------------------------------------------------------- NT

def nt_qemu_args(system, disk, fl, run):
    """QEMU's arguments for an NT leg, the program and QMP left out: the
    machine of tests/guests/nt/ntvm.py for the system, the floppy, the debug
    console at port 0xE9, qemu-xhci at 00:05.0 and pci-testdev at 00:07.0."""
    import ntvm
    args = ntvm.qemu_command(system, disk, 0, floppy=fl, boot="c",
                             extra=["-debugcon", "file:%s" % os.path.join(run, "debugcon.log"),
                                    "-global", "isa-debugcon.iobase=0xe9",
                                    "-device", "qemu-xhci,addr=0x5",
                                    "-device", "pci-testdev,addr=0x7"],
                             log=os.path.join(run, "com1.log"))
    # ntvm's command starts with the program and has its own -qmp pair;
    # Guest adds this script's, so both go.
    args = args[1:]
    i = args.index("-qmp")
    del args[i:i + 2]
    return args


class NtRun:
    """One NT reading: the harness steps of rdc-winwdm's WDMHOST readings
    (log on, a command prompt, A:\\RUN typed, DONE.TXT waited for on the
    floppy, the guest shut down from the logon box)."""

    def __init__(self, a):
        self.a = a
        self.run = os.path.abspath(a.run)
        self.scale = NT_SCALE[a.system]
        self.shell = NT_SHELL[a.system]
        self.n = 0

    def shot(self, label):
        self.n += 1
        self.g.shot(os.path.join(self.run, "%02d-%s.png" % (self.n, label)))

    def stop_screen(self, label):
        try:
            rows = self.g.q.text(os.path.join(self.run, "vram.bin"))
        except Exception:
            return None
        t = "\n".join(rows)
        if "STOP" in t and ("0x" in t or "***" in t):
            with open(os.path.join(self.run, "text-%s.txt" % label), "w") as f:
                f.write(t.rstrip() + "\n")
            return t
        return None

    def dead(self, label):
        t = self.stop_screen(label)
        if t:
            self.shot("STOP-" + label)
            return "blue screen: " + next((r.strip() for r in t.splitlines() if "STOP" in r), "?")
        st = self.g.status()
        if st != "running":
            self.shot("stopped-" + label)
            return "guest status " + st
        return None

    def settle(self, label, least, most, step=8):
        time.sleep(least * self.scale)
        scratch = os.path.join(self.run, "settle.ppm")
        prev, t0 = None, time.time()
        while time.time() - t0 < most * self.scale:
            if self.g.status() != "running":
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

    def go(self):
        a = self.a
        os.makedirs(self.run, exist_ok=True)
        disk = os.path.join(self.run, "disk.qcow2")
        fl = os.path.join(self.run, "floppy.img")
        nt_floppy(a.pkg, a.leg, fl, self.run)
        overlay(qemu_img_for(a.qemu), a.base, disk)
        say(self.run, "overlay on %s" % a.base)
        self.g = Guest(a.qemu, nt_qemu_args(a.system, disk, fl, self.run), self.run, a.port, "nt")
        rc = 2
        try:
            rc = self.steps()
        finally:
            self.g.quit()
            say(self.run, "QEMU ended")
            self.collect(fl)
            for f in (disk, os.path.join(self.run, "vram.bin"), os.path.join(self.run, "settle.ppm")):
                try:
                    os.remove(f)
                except OSError:
                    pass
        return rc

    def steps(self):
        a, q = self.a, self.g.q
        self.settle("boot", 60, 420)
        r = self.dead("boot")
        if r:
            say(self.run, "FAILED at boot: " + r)
            return 3
        q.key("ctrl-alt-delete", 3)
        q.key("alt-u", 1)
        q.type("Administrator")
        q.key("ret")
        self.settle("logon", 30, 300)
        if self.shell == "explorer":
            q.key("ret", 3)      # the Welcome box
            q.key("ctrl-esc", 2)
            q.key("r", 2)
        else:
            q.key("alt-f", 1)
            q.key("r", 2)
        q.type("cmd\n")
        self.settle("cmd", 5, 60, 3)
        r = self.dead("cmd")
        if r:
            say(self.run, "FAILED before the command: " + r)
            return 3
        q.type("a:\\run\n")
        self.shot("typed")
        t0 = time.time()
        fl = os.path.join(self.run, "floppy.img")
        while time.time() - t0 < a.timeout * self.scale:
            try:
                floppy.get(fl, "DONE.TXT")
                break
            except (KeyError, OSError, ValueError):
                pass
            r = self.dead("wait")
            if r:
                say(self.run, "GUEST STOPPED during the command: " + r)
                return 3
            time.sleep(5)
        else:
            say(self.run, "TIMEOUT: no DONE.TXT after %d s" % a.timeout)
            self.shot("timeout")
            return 2
        say(self.run, "DONE.TXT arrived")
        time.sleep(5)
        r = self.dead("after")
        if r:
            say(self.run, "GUEST STOPPED after DONE: " + r)
            return 3
        q.key("ctrl-alt-delete", 3)
        q.key("alt-s", 3)
        q.key("ret", 2)
        self.settle("shutdown-end", 30, 240, 10)
        r = self.dead("shutdown-end")
        if r and not r.startswith("guest status shutdown"):
            say(self.run, "GUEST STOPPED in shutdown: " + r)
            return 3
        return 0

    def collect(self, fl):
        out = os.path.join(self.run, "floppy")
        os.makedirs(out, exist_ok=True)
        try:
            for name, _, _, _ in floppy.entries(fl)[1]:
                if name.upper().endswith(".TXT"):
                    with open(os.path.join(out, name), "wb") as f:
                        f.write(floppy.get(fl, name))
        except Exception as e:
            say(self.run, "floppy unreadable: %s" % e)


# ---------------------------------------------------------------- Windows 95

W95_ARGS = ["-machine", "pc,usb=off", "-cpu", "pentium", "-m", "64", "-vga", "std", "-rtc", "base=localtime",
            "-net", "none", "-icount", "shift=2", "-no-shutdown", "-display", "none"]


def w95_boot(a, run, label, args, limit, done):
    """One boot; ends at done(serial, debugcon) or after limit seconds."""
    serial = os.path.join(run, "%s-serial.log" % label)
    debug = os.path.join(run, "%s-debugcon.log" % label)
    for f in (serial, debug):
        open(f, "wb").close()
    g = Guest(a.qemu, W95_ARGS + args + ["-serial", "file:" + serial, "-debugcon", "file:" + debug],
              run, a.port, label)
    t0 = time.time()
    finished = False
    try:
        while time.time() - t0 < limit:
            time.sleep(3)
            if g.p.poll() is not None:
                # QEMU ended by itself: the guest stopped or turned off.
                with open(os.path.join(run, "%s-exited.txt" % label), "w") as f:
                    f.write("QEMU ended by itself, exit %s\n" % g.p.returncode)
                break
            if label == "setup" and time.time() - t0 > 20 and int(time.time() - t0) % 15 < 3:
                try:
                    g.q.key("ret")       # a DOS prompt such as "press any key"
                except Exception:
                    pass
            if done(open(serial, "rb").read(), open(debug, "rb").read()):
                finished = True
                time.sleep(30 if label == "run" else 3)
                break
        g.shot(os.path.join(run, "%s-final.png" % label))
    finally:
        g.quit()
    say(run, "%s boot: %.0f s, %s" % (label, time.time() - t0, "ended as expected" if finished else "limit reached"))
    return finished


def w95_go(a):
    run = os.path.abspath(a.run)
    os.makedirs(run, exist_ok=True)
    disk = os.path.join(run, "disk.qcow2")
    fa, fb = w95_media(a.pkg, a.boot, a.leg, run)
    overlay(qemu_img_for(a.qemu), a.base, disk)
    say(run, "overlay on %s" % a.base)
    drive = ["-drive", "file=%s,format=qcow2,if=ide,index=0" % disk]
    try:
        ok = w95_boot(a, run, "setup", drive + ["-drive", "file=%s,format=raw,if=floppy,index=0" % fa,
                                                 "-drive", "file=%s,format=raw,if=floppy,index=1" % fb,
                                                 "-boot", "a"], 600, lambda s, d: b"##DONE##" in s)
        if not ok:
            say(run, "the set-up start did not end with ##DONE##")
            return 2
        t = re.escape(TESTDEV.encode() + b"\\")
        x = re.escape(XHCI.encode() + b"\\")
        outcome = lambda dev: rb"^WINWDM PnP: " + dev + rb"[^:]*: (START_DEVICE|not started)"

        def done(serial, debug):
            return (re.search(outcome(t), debug, re.M) is not None and
                    re.search(outcome(x), debug, re.M) is not None)
        if not w95_boot(a, run, "run", drive + ["-boot", "c", "-device", "qemu-xhci,addr=0x5",
                                                "-device", "pci-testdev,addr=0x7"], a.seconds, done):
            say(run, "the run start ended without both devnodes' outcome")
            return 3 if os.path.exists(os.path.join(run, "run-exited.txt")) else 2
        return 0
    finally:
        try:
            os.remove(disk)
        except OSError:
            pass


# ---------------------------------------------------------------- main

def finish(kind, a, rc, hashes, logname):
    run = os.path.abspath(a.run)
    log = ""
    p = os.path.join(run, logname)
    if os.path.exists(p):
        log = open(p, "rb").read().decode("latin-1").replace("\r\n", "\n")
    ev = evaluate_run(kind, a.leg, log, run)
    result = {"kind": kind, "leg": a.leg, "system": getattr(a, "system", "w95"), "base": a.base,
              "base_sha256": sha256(a.base) if a.hash_base else "not read",
              "package": hashes, "harness_exit": rc}
    result.update(ev)
    if rc == 0 and not ev["passed"]:
        rc = 1
    result["exit"] = rc
    with open(os.path.join(run, "result.json"), "w") as f:
        json.dump(result, f, indent=1)
    for c in ev["checks"]:
        say(run, "%s  %s" % ("PASS" if c["passed"] else "FAIL", c["what"]))
    say(run, "exit %d" % rc)
    return rc


def selftest(a):
    """Host-only checks of the rig: no guest is started."""
    fails = []

    def ok(what, cond):
        print("%s  %s" % ("PASS" if cond else "FAIL", what))
        if not cond:
            fails.append(what)

    work = os.path.abspath(a.work)
    os.makedirs(work, exist_ok=True)
    check_package(a.pkg, "four")
    imp = pe_imports(os.path.join(a.pkg, "rdcuusbt.sys"))
    names = [n.lstrip("_").split("@")[0] for n in imp.get("USBD.SYS", [])]
    ok("rdcuusbt.sys imports usbd.sys's USBD_CalculateUsbBandwidth and USBD_ParseConfigurationDescriptorEx",
       "USBD_CalculateUsbBandwidth" in names and "USBD_ParseConfigurationDescriptorEx" in names)
    ok("rdcuusbt.sys imports nothing from absent.sys", "ABSENT.SYS" not in imp)
    imp2 = pe_imports(os.path.join(a.pkg, "rdcuabst.sys"))
    ok("rdcuabst.sys imports absent.sys!RdcuAbsent and usbd.sys",
       imp2.get("ABSENT.SYS") == ["RdcuAbsent"] and "USBD.SYS" in imp2)
    four = {"NTOSKRNL.EXE": sorted(UT_KERNEL + ["IoOpenDeviceRegistryKey", "RtlInitUnicodeString", "ZwClose",
                                                 "ZwOpenKey", "ZwSetValueKey"]),
            "USBD.SYS": sorted(["USBD_CalculateUsbBandwidth", "_USBD_ParseConfigurationDescriptorEx@28",
                                "USBD_QueryBusTime", "USBD_ValidateConfigurationDescriptor",
                                "USBD_GetRegistryKeyValue", "USBD_GetPdoRegistryParameter"])}
    for n, extra in (("rdcuusbt.sys", {}), ("rdcuabst.sys", {"ABSENT.SYS": ["RdcuAbsent"]}), ("rdcuusb4.sys", four)):
        want = {"NTOSKRNL.EXE": sorted(UT_KERNEL), "HAL.DLL": ["WRITE_PORT_UCHAR"],
                "USBD.SYS": ["USBD_CalculateUsbBandwidth", "_USBD_ParseConfigurationDescriptorEx@28"]}
        want.update(extra)
        got = {k: sorted(v) for k, v in pe_imports(os.path.join(a.pkg, n)).items()}
        ok("%s imports exactly its list (%d names)" % (n, sum(len(v) for v in want.values())), got == want)
    for n in ("rdcuxhci.sys", "rdcuusbd.sys"):
        ok("%s imports no usbd.sys (design record 0024, section 1)" % n,
           "USBD.SYS" not in pe_imports(os.path.join(a.pkg, n)))
    for leg in NT_LEGS:
        fl = os.path.join(work, "nt-%s.img" % leg)
        nt_floppy(a.pkg, leg, fl, os.path.join(work, "nt-" + leg))
        names = sorted(n for n, _, _, _ in floppy.entries(fl)[1])
        want = sorted(["WDMHOST.SYS", "HOSTCTL.EXE", "RDCUXHCI.SYS", "RDCUXHCI.INF", "RUN.CMD",
                       NT_DRIVER[leg].upper() + ".SYS"] +
                      (["USBD.SYS"] if leg != "none" else []))
        ok("NT %s floppy holds %s" % (leg, " ".join(want)), names == want)
        same = all(floppy.get(fl, n) == open(os.path.join(a.pkg, src), "rb").read()
                   for n, src in (("WDMHOST.SYS", "WDMHOST.SYS"), ("RDCUXHCI.SYS", "rdcuxhci.sys")) )
        if leg != "none":
            same = same and floppy.get(fl, "USBD.SYS") == open(os.path.join(a.pkg, "rdcuusbd.sys"), "rb").read()
        ok("NT %s floppy's files read back equal" % leg, same)
        cmd = floppy.get(fl, "RUN.CMD").decode("ascii")
        ok("NT %s RUN.CMD copies usbd.sys only where the leg has a file" % leg,
           ("copy a:\\usbd.sys" in cmd) == (leg != "none") and cmd.endswith("\r\n") and "\n" not in cmd.replace("\r\n", ""))
    if a.boot:
        for leg in W95_LEGS:
            d = os.path.join(work, "w95-" + leg)
            os.makedirs(d, exist_ok=True)
            fa, fb = w95_media(a.pkg, a.boot, leg, d)
            fs = Fat12(open(fa, "rb").read())
            ok("95 %s boot floppy: JO.SYS gone, IO.SYS and COMMAND.COM kept" % leg,
               "JO.SYS" not in fs.names() and "IO.SYS" in fs.names() and "COMMAND.COM" in fs.names())
            ok("95 %s boot floppy: AUTOEXEC.BAT read back as written" % leg,
               fs.read("AUTOEXEC.BAT") == crlf(w95_autoexec(leg)))
            orig = Fat12(open(a.boot, "rb").read())
            ok("95 %s boot floppy: COMMAND.COM unchanged" % leg, fs.read("COMMAND.COM") == orig.read("COMMAND.COM"))
            bn = sorted(n for n, _, _, _ in floppy.entries(fb)[1])
            ok("95 %s data floppy: USBD.SYS present only on the drivers leg" % leg,
               ("USBD.SYS" in bn) == (leg == "drivers"))
            ok("95 %s data floppy: WINWDM.386 reads back equal" % leg,
               floppy.get(fb, "WINWDM.386") == open(os.path.join(a.pkg, "WINWDM.386"), "rb").read())
            reg = floppy.get(fb, "SETUP.REG").decode("ascii")
            ok("95 %s SETUP.REG registers WINWDM.386 by StaticVxD and gives both devnodes" % leg,
               "\"StaticVxD\"=\"C:\\\\WINDOWS\\\\WINWDM\\\\WINWDM.386\"" in reg and
               "\"NTMPDriver\"=\"rdcuxhci.sys\"" in reg and "\"NTMPDriver\"=\"rdcuusbt.sys\"" in reg and
               "[HKEY_LOCAL_MACHINE\\Enum\\PCI\\VEN_1B36&DEV_0005\\BUS_00&DEV_07&FUNC_00]" in reg)
    for system in sorted(NT_SCALE):
        args = nt_qemu_args(system, "d.qcow2", "f.img", work)
        ok("NT %s QEMU arguments: no program, no QMP, the debug console, both devices, the floppy" % system,
           args[0] == "-machine" and "-qmp" not in args and "isa-debugcon.iobase=0xe9" in args and
           "qemu-xhci,addr=0x5" in args and "pci-testdev,addr=0x7" in args and "file=f.img,format=raw,if=floppy,index=0" in args)
    # The checks over made-up logs: each leg's expected log passes, and each
    # of its lines taken away (or a contrary line added) fails it.
    s = "host: node 2 rdcuxhci start device -> 0\n"
    nt_logs = {
        "file": s + "host: loading rdcuusbt from \\SystemRoot\\System32\\drivers\\rdcuusbt.sys\n"
                    "host: mapped USBD.SYS at 80400000 (8192 bytes, alignment 1000/200)\n"
                    "rdcuusbt: DriverEntry 00000000\nrdcuusbt: ParseConfigurationDescriptorEx PASS 00000009\n"
                    "rdcuusbt: CalculateUsbBandwidth PASS 000000c4\n"
                    "host: mapped rdcuusbt.sys at 80410000 (8192 bytes, alignment 1000/200)\n"
                    "host: node 3 rdcuusbt start device -> 0\n",
        "four": s + "host: loading rdcuusb4 from \\SystemRoot\\System32\\drivers\\rdcuusb4.sys\n"
                    "host: mapped USBD.SYS at 80400000 (8192 bytes, alignment 1000/200)\n"
                    "rdcuusb4: DriverEntry 00000000\nrdcuusb4: ParseConfigurationDescriptorEx PASS 00000009\n"
                    "rdcuusb4: CalculateUsbBandwidth PASS 000000c4\n"
                    "rdcuusb4: QueryBusTime PASS c00000bb\n"
                    "rdcuusb4: ValidateConfigurationDescriptor good PASS 00000000\n"
                    "rdcuusb4: ValidateConfigurationDescriptor short PASS c0003000\n"
                    "rdcuusb4: ValidateConfigurationDescriptor twice PASS c0100009\n"
                    "rdcuusb4: GetRegistryKeyValue PASS 00000000\n"
                    "host: mapped rdcuusb4.sys at 80410000 (8192 bytes, alignment 1000/200)\n"
                    "rdcuusb4: driver key written 00000000\n"
                    "rdcuusb4: GetPdoRegistryParameter PASS 00000000\n"
                    "host: node 3 rdcuusb4 start device -> 0\n",
        "none": s + "host: loading rdcuusbt from \\SystemRoot\\System32\\drivers\\rdcuusbt.sys\n"
                    "host: rdcuusbt.sys: no USBD.SYS file; the host's own routines answer\n"
                    "host: rdcuusbt.sys: unresolved USBD.SYS!USBD_CalculateUsbBandwidth\n",
        "absent": s + "host: loading rdcuabst from \\SystemRoot\\System32\\drivers\\rdcuabst.sys\n"
                      "host: mapped USBD.SYS at 80400000 (8192 bytes, alignment 1000/200)\n"
                      "host: rdcuabst.sys: dependency absent.sys not found\n"
                      "host: rdcuabst.sys: unresolved absent.sys!RdcuAbsent\n",
    }
    w = ("WINWDM: stage 2 started\nWINWDM PnP: Init_Complete: 2 devnode(s) owned\n"
         "WINWDM PnP: PCI\\VEN_1B36&DEV_000D\\BUS_00&DEV_05&FUNC_00: START_DEVICE 00000000\n")
    w_logs = {
        "drivers": w + "WINWDM loader: library USBD.SYS read from C:\\WINDOWS\\SYSTEM32\\DRIVERS\\USBD.SYS\n"
                       "rdcuusbt: ParseConfigurationDescriptorEx PASS 00000009\n"
                       "rdcuusbt: CalculateUsbBandwidth PASS 000000c4\n"
                       "WINWDM PnP: PCI\\VEN_1B36&DEV_0005\\BUS_00&DEV_07&FUNC_00: START_DEVICE 00000000\n",
        "none": w + "WINWDM loader: library USBD.SYS not found in any of its folders: refused\n"
                    "WINWDM PnP: missing import USBD.SYS!USBD_CalculateUsbBandwidth\n"
                    "WINWDM PnP: PCI\\VEN_1B36&DEV_0005\\BUS_00&DEV_07&FUNC_00: not started (DriverEntry or imports failed)\n",
        "system": w + "WINWDM loader: library USBD.SYS read from C:\\WINDOWS\\SYSTEM\\USBD.SYS\n"
                      "WINWDM loader: library USBD.SYS uses structured exceptions: refused\n"
                      "WINWDM PnP: PCI\\VEN_1B36&DEV_0005\\BUS_00&DEV_07&FUNC_00: not started (DriverEntry or imports failed)\n",
    }
    for kind, logs in (("nt", nt_logs), ("w95", w_logs)):
        for leg, text in logs.items():
            ok("%s %s: the expected log passes" % (kind, leg), evaluate(kind, leg, text)["passed"])
            lines = text.splitlines()
            caught = 0
            for i in range(len(lines)):
                cut = "\n".join(lines[:i] + lines[i + 1:]) + "\n"
                if not evaluate(kind, leg, cut)["passed"]:
                    caught += 1
            # Lines whose loss no check notices: the driver's DriverEntry line
            # (no check needs it) and, on the absent leg, none.
            spare = sum(1 for l in lines if re.match(r"rdcuusb[t4]: DriverEntry", l))
            ok("%s %s: each needed line taken away fails it (%d of %d)" % (kind, leg, caught, len(lines) - spare),
               caught == len(lines) - spare)
    ok("nt none: a DriverEntry line fails it", not evaluate("nt", "none", nt_logs["none"] + "rdcuusbt: DriverEntry 0\n")["passed"])
    ok("nt file: an unresolved usbd.sys name fails it",
       not evaluate("nt", "file", nt_logs["file"] + "host: rdcuusbt.sys: unresolved USBD.SYS!X\n")["passed"])
    ok("nt four: a failed write of the driver key's value fails it",
       not evaluate("nt", "four", nt_logs["four"].replace("driver key written 00000000", "driver key written c0000022"))["passed"])
    ok("nt four: an added FAIL line fails it",
       not evaluate("nt", "four", nt_logs["four"] + "rdcuusb4: GetPdoRegistryParameter FAIL c0000034\n")["passed"])
    ok("nt four: fc /b's answer for equal files passes", installed_same("Comparing files A:\\usbd.sys and C:\\X\\USBD.SYS\r\nFC: no differences encountered\r\n"))
    replay = os.path.join(work, "replay-four")
    os.makedirs(os.path.join(replay, "floppy"), exist_ok=True)
    fcmp = os.path.join(replay, "floppy", "FCMP.TXT")
    if os.path.exists(fcmp):
        os.remove(fcmp)
    ok("nt four: a run folder with no FCMP.TXT fails, live and again",
       not evaluate_run("nt", "four", nt_logs["four"], replay)["passed"])
    with open(fcmp, "wb") as f:
        f.write(b"Comparing files A:\\usbd.sys and C:\\X\\USBD.SYS\r\n00000010: 4D 5A\r\n")
    ok("nt four: a run folder whose FCMP.TXT shows a difference fails",
       not evaluate_run("nt", "four", nt_logs["four"], replay)["passed"])
    with open(fcmp, "wb") as f:
        f.write(b"Comparing files A:\\usbd.sys and C:\\X\\USBD.SYS\r\nFC: no differences encountered\r\n")
    ok("nt four: a run folder whose FCMP.TXT finds no difference passes",
       evaluate_run("nt", "four", nt_logs["four"], replay)["passed"])
    ok("nt four: a difference or no answer fails", not installed_same("") and
       not installed_same("Comparing files a and b\r\n00000010: 4D 5A\r\nFC: no differences encountered\r\n"))
    ok("nt file: another bandwidth value fails it",
       not evaluate("nt", "file", nt_logs["file"].replace("PASS 000000c4", "PASS 000000c5"))["passed"])
    ok("nt absent: the two lines in the other order fail it",
       not evaluate("nt", "absent", nt_logs["absent"].replace(
           "host: rdcuabst.sys: dependency absent.sys not found\nhost: rdcuabst.sys: unresolved absent.sys!RdcuAbsent\n",
           "host: rdcuabst.sys: unresolved absent.sys!RdcuAbsent\nhost: rdcuabst.sys: dependency absent.sys not found\n"))["passed"])
    ok("w95 none: the test device started fails it",
       not evaluate("w95", "none", w_logs["none"] + "WINWDM PnP: PCI\\VEN_1B36&DEV_0005\\BUS_00&DEV_07&FUNC_00: START_DEVICE 00000000\n")["passed"])
    ok("w95 system: started with both routines answered passes too",
       evaluate("w95", "system", w + "WINWDM loader: library USBD.SYS read from C:\\WINDOWS\\SYSTEM\\USBD.SYS\n"
                "rdcuusbt: ParseConfigurationDescriptorEx PASS 00000009\nrdcuusbt: CalculateUsbBandwidth PASS 00000100\n"
                "WINWDM PnP: PCI\\VEN_1B36&DEV_0005\\BUS_00&DEV_07&FUNC_00: START_DEVICE 00000000\n")["passed"])
    sys_refused = w_logs["system"].splitlines()
    ok("w95 system: the refusal before usbd.sys was read fails it",
       not evaluate("w95", "system", "\n".join(sys_refused[:3] + [sys_refused[4], sys_refused[3]] + sys_refused[5:]) + "\n")["passed"])
    ok("w95 drivers: usbd.sys read from SYSTEM instead fails it",
       not evaluate("w95", "drivers", w_logs["drivers"].replace("SYSTEM32\\DRIVERS\\USBD", "SYSTEM\\USBD"))["passed"])
    print("selftest: %d failed" % len(fails))
    return 1 if fails else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    sub = ap.add_subparsers(dest="op", required=True)
    for name, legs in (("nt", NT_LEGS), ("w95", W95_LEGS)):
        p = sub.add_parser(name)
        if name == "nt":
            p.add_argument("--system", required=True, choices=sorted(NT_SCALE))
            p.add_argument("--timeout", type=int, default=600)
        else:
            p.add_argument("--boot", required=True)
            p.add_argument("--seconds", type=int, default=900)
        p.add_argument("--leg", required=True, choices=legs)
        p.add_argument("--base", required=True)
        p.add_argument("--pkg", required=True)
        p.add_argument("--run", required=True)
        p.add_argument("--qemu", default="qemu-system-i386")
        p.add_argument("--port", type=int, default=0)
        p.add_argument("--hash-base", action="store_true", help="the base's SHA-256 in result.json")
    c = sub.add_parser("check")
    c.add_argument("kind", choices=["nt", "w95"])
    c.add_argument("leg")
    c.add_argument("dir")
    s = sub.add_parser("selftest")
    s.add_argument("--pkg", required=True)
    s.add_argument("--boot")
    s.add_argument("--work", default="selftest-work")
    a = ap.parse_args()
    if a.op == "selftest":
        return selftest(a)
    if a.op == "check":
        name = "debugcon.log" if a.kind == "nt" else "run-debugcon.log"
        text = open(os.path.join(a.dir, name), "rb").read().decode("latin-1").replace("\r\n", "\n")
        ev = evaluate_run(a.kind, a.leg, text, a.dir)
        for x in ev["checks"]:
            print("%s  %s" % ("PASS" if x["passed"] else "FAIL", x["what"]))
        return 0 if ev["passed"] else 1
    if not a.port:
        a.port = int(os.environ.get("GUESTQ_PORTBASE") or 0) or (45000 + os.getpid() % 1000)
    if os.path.exists(a.run) and os.listdir(a.run):
        raise SystemExit("run folder %s is not empty" % a.run)
    os.makedirs(a.run, exist_ok=True)
    hashes = check_package(a.pkg, a.leg)
    say(a.run, "leg %s %s, port %d, package %s" % (a.op, a.leg, a.port, a.pkg))
    try:
        if a.op == "nt":
            rc = NtRun(a).go()
        else:
            rc = w95_go(a)
    except Exception as e:
        say(a.run, "harness error: %r" % e)
        rc = 2
    return finish(a.op, a, rc, hashes, "debugcon.log" if a.op == "nt" else "run-debugcon.log")


if __name__ == "__main__":
    sys.exit(main())
