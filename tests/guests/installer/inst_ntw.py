"""The installer on Windows NT 3.1 to 4.0 under rdc-winwdm: one reading (one
leg) of design record 0057, section 6 and step 6 (roadmap task 19.2), on QEMU.

  inst_ntw.py leg LEG --base IMG --pkg DIR --wwdm-setup FILE --run DIR
                  [--prev-pkg DIR] [--qemu EXE] [--port N] [--timeout S] [--hash-base]
  inst_ntw.py check LEG DIR     the checks again over a run folder
  inst_ntw.py selftest --pkg DIR --wwdm-setup FILE --work DIR [--prev-pkg DIR]
                                host only: the leg's media made and read back,
                                the checks against texts made up for it

--pkg is a package folder as scripts\\make-packages.ps1 makes it (out\\pkg\\
<flavour>): tools\\rdcuinst\\RDCUINST.EXE and nt3-4\\ with USBDRV\\<class>\\nt3-4\\ (the images, the INFs
and rdcuusbd.sys). --wwdm-setup is rdc-winwdm's own setup for the system,
DESKTOP\\SETUP.EXE of its release on NT 4.0 (its README.md). --base is the
installed system's disk, only read: the run works on a qcow2 overlay in --run,
deleted at the end.

The medium is a folder of --run, given to the guest as a FAT16 disk on IDE 1
(QEMU's vvfat, the guest's writes to it kept apart and thrown away, as
tests/guests/nt/ntvm.py's srcdir is): RDCMED.TAG, which RUN.CMD looks for on
the drive letters C to J, PKG\\ (the package's tools\\rdcuinst and nt3-4) and
WWDM\\SETUP.EXE. A floppy carries RUN.CMD and takes back what each step left,
as tests/guests/winwdm-usbd/run_wwusbd.py's NT legs do: log on, a command
prompt, A:\\RUN typed, DONE.TXT waited for, the guest shut down from the logon
box (its NtRun). All starts share the same overlay, each with its own
RUN.CMD; the floppy's text files of start N are kept in floppyN\\.

Leg j1 (the lane's job 1; NT 4.0 SP1, qemu-xhci with a keyboard on port 1,
bound to the VGA's console so that the harness's keys reach the PS/2
keyboard, as tests/guests/winwdm-usbd/oldinf.py binds it):
  start 1: rdc-winwdm's setup (SETUP.EXE /S), WDMHOST's key exported;
           RDCUINST.EXE /list (exit 0, the plan, nothing written: the key
           exported again and the drivers folder listed); /yes with the host
           stopped (exit 0 and the demand-start note; the images in
           System32\\drivers compared byte for byte with the package's by FC,
           usbd.sys with rdcuusbd.sys; WDMHOST's Drivers keys; no
           Services\\<name>; Software\\RdcUsb's InstallDir; the record and
           the INFs in the install folder); HOSTCTL start, tree and log (the
           controller and its root hub on rdcuxhci, a device behind it);
           /uninstall /yes with the host running (exit 3; the Drivers keys and
           InstallDir gone).
  start 2: what the restart left (no image, no usbd.sys, no record, no Drivers
           key) and HOSTCTL start and tree (no node on rdcuxhci).
Typing on the keyboard is not read (no keyboard class is hosted there).

Leg tb1 checks the native /tbnet install on NT 4.0, exporting WDMHOST's
Start before install, after install, and after uninstall across a restart.

Leg uj1 upgrades NT 4.0 from --prev-pkg. Pass the unpacked earlier release,
including its tools and nt3-4\\cm\\tbnet binaries. It installs the old
package with /thunderbolt /tbnet in C:\\RDCUSB, restarts, then installs the
candidate in C:\\RDCNEW. The last start reads both folders, the drivers
and settings, and the HOSTCTL tree.

The exit code: 0 every check passed, 1 a check failed, 2 the run did not
finish (no DONE.TXT, a harness error), 3 the guest stopped (a blue screen).
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "winwdm-usbd"))
sys.path.insert(0, os.path.join(HERE, "..", "nt"))
import oldinf as O  # noqa: E402  (parse_regfile, parse_tree, tree_under, HOST_KEY, with_rdvga, LEGS)
import run_wwusbd as W  # noqa: E402  (Guest, NtRun, overlay, say, crlf, floppy)

floppy = W.floppy

# The drivers the NT route installs (src/installer/rdcu_inst_ntw.c, ntwDefs)
# and the package's usbd.sys, by their names in nt3-4\.
IMAGES = [("rdcuxhci", "rdcuxhci.sys", "rdcuxhcw.inf"), ("rdcuehci", "rdcuehci.sys", "rdcuehcw.inf"),
          ("rdcucm", "rdcucm.sys", "rdcucmw.inf")]
USBD = "rdcuusbd.sys"
# nt3-4\ and its connection manager folders (roadmap task 18.10): "" is
# nt3-4\ itself, then cm\.
NT34_SUBS = ("", "cm")


def nt34_sub(pkg, name):
    """The folder under nt3-4\\ ("" or "cm") that holds NAME in
    the package PKG, None where none does."""
    for sub in NT34_SUBS:
        if os.path.isfile(os.path.join(pkg, "nt3-4", sub, name)):
            return sub
    return None


def medium_nt34(run, name):
    """NAME's path on a run folder's medium, under NT3-4 or its CM folder."""
    for sub in NT34_SUBS:
        p = os.path.join(run, "medium", "PKG", "NT3-4", sub.upper(), name.upper())
        if os.path.isfile(p):
            return p
    return os.path.join(run, "medium", "PKG", "NT3-4", name.upper())
XHCI_CTL = O.CTL["xhci"]

LEGS = {
    # the xHCI leg's controller and keyboard alone: its stick's drive and
    # usb-storage are the INF rig's, and qemu_args passes devices only
    "j1": {"system": "nt40", "devices": [d for d in O.LEGS["xhci"]["devices"]
                                         if not d.startswith("-drive:") and not d.startswith("usb-storage")]},
    # the same controller and keyboard on NT 3.51 (the install guide's NT3 kit; the kit's setup is given as --wwdm-setup)
    "j2": {"system": "nt351", "devices": [d for d in O.LEGS["xhci"]["devices"]
                                          if not d.startswith("-drive:") and not d.startswith("usb-storage")]},
}
LEGS["j1t"] = dict(LEGS["j1"], thunderbolt=True)
LEGS["tb1"] = dict(LEGS["j1"])
LEGS["uj1"] = dict(LEGS["j1"], starts=3)

TOOL = "%M%\\PKG\\TOOLS\\RDCUINST\\RDCUINST.EXE"
# The legacy rdc-winwdm desktop setup used by this rig installs the host
# files under %SystemRoot%\winwdm\HOST (its desktop.nsi).
HOSTCTL = "%SystemRoot%\\winwdm\\HOST\\HOSTCTL.EXE"
SVC = "HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services"
SW = "HKEY_LOCAL_MACHINE\\SOFTWARE\\RdcUsb"
RDCUSB_KEY = SVC + "\\RdcUsb"
OLD_DIR = r"C:\RDCUSB"
NEW_DIR = r"C:\RDCNEW"


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


# ---------------------------------------------------------------- the guest's scripts

def exit_lines(name):
    """The exit code of the last command into A:\\<name>X.TXT (IF ERRORLEVEL
    in rising order, each later one standing). A space before the
    redirection: CMD reads a digit right before > as a handle number."""
    # No SET between the run and its reads: in a .CMD file SET clears ERRORLEVEL (the /list exit 1 of the first
    # shakedown was read 0 so); ECHO does not. Each line writes the file again, the last true one standing.
    return (["if not errorlevel 1 echo 0 > a:\\%sX.TXT" % name] +
            ["if errorlevel %d echo %d > a:\\%sX.TXT" % (n, n, name) for n in range(1, 10)])


def tool_lines(name, switches, package="PKG"):
    tool = TOOL.replace("\\PKG\\", "\\" + package + "\\")
    return (["%s %s /nopause /log C:\\%s.LOG > a:\\%s.TXT" % (tool, switches, name, name)] + exit_lines(name) +
            ["if exist C:\\%s.LOG copy C:\\%s.LOG a:\\%sLOG.TXT > nul" % (name, name, name)])


def export(name, key):
    """A key that is there exported to the floppy (REGEDIT /E of a key that is
    not there is never asked: a box may answer it)."""
    return ["start /w regedit /e a:\\%s.TXT \"%s\"" % (name, key)]


def drivers(name):
    return ["dir %%SystemRoot%%\\system32\\drivers > a:\\%s.TXT" % name]


def folders(name):
    """Both places the install folder may be (the console says which), each
    answered into a file of its own with stderr taken too: a missing folder's
    File Not Found is on stderr and would be lost with stdout alone."""
    return ["dir C:\\RDCUSB > a:\\%s1.TXT 2>&1" % name,
            "dir %%SystemRoot%%\\RDCUSB > a:\\%s2.TXT 2>&1" % name]


HOST_OVERLAY = False  # set when --wwdm-host gives a newer HOSTCTL.EXE and WDMHOST.SYS


def run_cmd(leg, start):
    """RUN.CMD for one start on the overlay."""
    lines = ["@echo off", "echo start > a:\\STARTED.TXT", "set M="]
    # Stop at the first drive that has the tag: NT 3.51 raises a "No Disk" box on the empty drive that follows.
    lines += ["if \"%%M%%\"==\"\" if exist %s:\\RDCMED.TAG set M=%s:" % (d, d) for d in "DEFGHIJC"]
    lines += ["echo %M%> a:\\MEDIUM.TXT", "if \"%M%\"==\"\" goto end"]
    if start == 1:
        lines += ["echo %SystemRoot%> a:\\SYSROOT.TXT"]
        lines += ["start /w %M%\\WWDM\\SETUP.EXE /S"] + exit_lines("WWSET")
        if HOST_OVERLAY:
            # A setup that leaves WDMHOST unregistered (the NT3 kind, and the
            # older DESKTOP one): the kit's own HOSTCTL registers it, as its
            # install guide says, from the newer files on the medium.
            lines += ["if not exist %SystemRoot%\\winwdm\\HOST\\nul md %SystemRoot%\\winwdm\\HOST",
                      "copy %M%\\WWDM\\HOST\\HOSTCTL.EXE %SystemRoot%\\winwdm\\HOST\\ > nul",
                      "copy %M%\\WWDM\\HOST\\WDMHOST.SYS %SystemRoot%\\winwdm\\HOST\\ > nul",
                      "%SystemRoot%\\winwdm\\HOST\\HOSTCTL.EXE host register > a:\\HREG.TXT 2>&1"] + exit_lines("HREG")
        lines += ["dir %SystemRoot%\\winwdm > a:\\WWDIR.TXT",
                  "dir %SystemRoot%\\winwdm\\HOST >> a:\\WWDIR.TXT"]
        if leg == "uj1":
            lines += [r"start /w regedit /s A:\NET.REG"]
            lines += tool_lines("INST", "/thunderbolt /tbnet /yes /to " + OLD_DIR, package="PREV")
            lines += [":end", "echo DONE > a:\\DONE.TXT"]
            return "\n".join(lines) + "\n"
        lines += export("R0HOST", SVC + "\\WDMHOST") + drivers("D0")
        if leg == "tb1":
            lines += tool_lines("INST", "/thunderbolt /tbnet /yes")
            lines += export("R2HOST", SVC + "\\WDMHOST")
            lines += [":end", "echo DONE > a:\\DONE.TXT"]
            return "\n".join(lines) + "\n"
        lines += tool_lines("LIST", "/list")
        lines += export("R1HOST", SVC + "\\WDMHOST") + drivers("D1")
        lines += tool_lines("INST", "/thunderbolt /yes" if LEGS[leg].get("thunderbolt") else "/yes")
        lines += export("R2HOST", SVC + "\\WDMHOST") + export("R2SW", SW) + drivers("D2") + folders("I2")
        lines += ["start /w regedit /e C:\\S2.REG \"%s\"" % SVC,
                  "find /i \"[%s\\rdcu\" C:\\S2.REG > a:\\K2.TXT" % SVC]
        lines += ["echo FC> a:\\FC2.TXT"]
        for _, image, _ in IMAGES:
            # the image where the package put it: nt3-4\, or its cm\ (roadmap task 18.10)
            for sub in NT34_SUBS:
                at = "%%M%%\\PKG\\NT3-4\\%s%s" % (sub.upper() + "\\" if sub else "", image.upper())
                lines.append("if exist %s fc /b %%SystemRoot%%\\system32\\drivers\\%s %s >> a:\\FC2.TXT"
                             % (at, image, at))
        lines.append("fc /b %%SystemRoot%%\\system32\\drivers\\usbd.sys %%M%%\\PKG\\NT3-4\\%s >> a:\\FC2.TXT"
                     % USBD.upper())
        lines += ["%s start > a:\\START.TXT" % HOSTCTL,
                  "%s hold NUL 20 > nul" % HOSTCTL,
                  "%s tree > a:\\TREE.TXT" % HOSTCTL,
                  "%s log > a:\\HLOG.TXT" % HOSTCTL]
        lines += tool_lines("UNIN", "/uninstall /yes")
        lines += export("R3HOST", SVC + "\\WDMHOST") + export("R3SW", SW) + drivers("D3") + folders("I3")
    elif leg == "tb1":
        lines += tool_lines("UNIN", "/uninstall /yes")
        lines += export("R3HOST", SVC + "\\WDMHOST")
    elif leg == "uj1":
        lines += export("SERVICES", SVC) + export("RDCUSB", SW) + drivers("DRIVERS")
        lines += ["dir %s > a:\\OLD.TXT 2>&1" % OLD_DIR,
                  "dir %s > a:\\NEW.TXT 2>&1" % NEW_DIR]
        if start == 2:
            lines += tool_lines("UPG", "/yes /to " + NEW_DIR)
        else:
            lines += ["%s start > a:\\START4.TXT" % HOSTCTL] + exit_lines("START4")
            lines += ["%s hold NUL 15 > nul" % HOSTCTL,
                      "%s tree > a:\\TREE4.TXT" % HOSTCTL] + exit_lines("TREE4")
    else:
        lines += export("R4HOST", SVC + "\\WDMHOST") + export("R4SW", SW) + drivers("D4") + folders("I4")
        lines += ["%s start > a:\\START4.TXT" % HOSTCTL] + exit_lines("START4")
        lines += ["%s hold NUL 15 > nul" % HOSTCTL,
                  "%s tree > a:\\TREE4.TXT" % HOSTCTL] + exit_lines("TREE4")
    lines += [":end", "echo DONE > a:\\DONE.TXT"]
    return "\n".join(lines) + "\n"


def stage_package(pkg, dst, previous=False, native=False):
    hashes = {}
    os.makedirs(os.path.join(dst, "TOOLS", "RDCUINST"))
    os.makedirs(os.path.join(dst, "NT3-4"))
    src = os.path.join(pkg, "tools", "rdcuinst", "RDCUINST.EXE")
    if not os.path.isfile(src):
        raise SystemExit("package %s lacks tools\\rdcuinst\\RDCUINST.EXE" % pkg)
    shutil.copyfile(src, os.path.join(dst, "TOOLS", "RDCUINST", "RDCUINST.EXE"))
    hashes["tools\\rdcuinst\\RDCUINST.EXE"] = sha256(src)
    # the window and the other programs beside it (the window's leg starts RDCUWIZ.EXE from here)
    srcdir = os.path.dirname(src)
    for n in sorted(os.listdir(srcdir)):
        if n.upper() != "RDCUINST.EXE" and os.path.isfile(os.path.join(srcdir, n)):
            shutil.copyfile(os.path.join(srcdir, n), os.path.join(dst, "TOOLS", "RDCUINST", n.upper()))
            hashes["tools\\rdcuinst\\%s" % n.upper()] = sha256(os.path.join(srcdir, n))
    ww = os.path.join(pkg, "nt3-4")
    need = [i for _, i, _ in IMAGES] + [inf for _, _, inf in IMAGES] + [USBD]
    for n in need:
        if nt34_sub(pkg, n) is None:
            raise SystemExit("package %s lacks nt3-4\\%s" % (pkg, n))
    # nt3-4\ with its connection manager folder cm\ (roadmap task 18.10)
    subs = list(NT34_SUBS)
    if native:
        sub = os.path.join("cm", "tbnet")
        for name in ("oemsetup.inf", "rdcunet.sys"):
            path = os.path.join(ww, sub, name)
            if not os.path.isfile(path):
                raise SystemExit("tb1 needs %s" % path)
        subs.append(sub)
    if previous:
        sub = os.path.join("cm", "tbnet")
        for name in ("rdcunetw.inf", "rdcunet.sys"):
            path = os.path.join(ww, sub, name)
            if not os.path.isfile(path):
                raise SystemExit("--prev-pkg lacks %s (use the unpacked earlier release with binaries)" % path)
        subs.append(sub)
    for sub in subs:
        sdir = os.path.join(ww, sub)
        if not os.path.isdir(sdir):
            continue
        ddir = os.path.join(dst, "NT3-4", sub.upper())
        os.makedirs(ddir, exist_ok=True)
        for n in sorted(os.listdir(sdir)):
            s = os.path.join(sdir, n)
            if os.path.isfile(s):
                shutil.copyfile(s, os.path.join(ddir, n.upper()))
                hashes[("nt3-4\\%s\\%s" % (sub, n)).replace("\\\\", "\\")] = sha256(s)
    # the class files for NT 3.1 to 4.0: USBDRV\<class>\nt3-4\ (the installer finds them there)
    usbdrv = os.path.join(pkg, "USBDRV")
    if os.path.isdir(usbdrv):
        for cls in sorted(os.listdir(usbdrv)):
            csrc = os.path.join(usbdrv, cls, "nt3-4")
            if not os.path.isdir(csrc):
                continue
            cdst = os.path.join(dst, "USBDRV", cls.upper(), "NT3-4")
            os.makedirs(cdst)
            for n in sorted(os.listdir(csrc)):
                if os.path.isfile(os.path.join(csrc, n)):
                    shutil.copyfile(os.path.join(csrc, n), os.path.join(cdst, n.upper()))
                    hashes["USBDRV\\%s\\nt3-4\\%s" % (cls, n)] = sha256(os.path.join(csrc, n))
    return hashes


def media(a, leg, run):
    """The medium folder and {name: sha256} of what it carries."""
    m = os.path.join(run, "medium")
    hashes = {}
    os.makedirs(os.path.join(m, "WWDM"))
    with open(os.path.join(m, "RDCMED.TAG"), "wb") as f:
        f.write(W.crlf("medium of tests/guests/installer/inst_ntw.py, leg %s\n" % leg))
    hashes.update(stage_package(a.pkg, os.path.join(m, "PKG"), native=leg == "tb1"))
    if leg == "uj1":
        prev = getattr(a, "prev_pkg", None)
        if not prev:
            raise SystemExit("uj1 needs --prev-pkg DIR (unpacked earlier release with binaries)")
        hashes.update(("PREV\\" + name, digest) for name, digest in
                      stage_package(prev, os.path.join(m, "PREV"), previous=True).items())
    if not os.path.isfile(a.wwdm_setup):
        raise SystemExit("no rdc-winwdm setup %s" % a.wwdm_setup)
    shutil.copyfile(a.wwdm_setup, os.path.join(m, "WWDM", "SETUP.EXE"))
    # the NT3 kit's setup takes its payload from the files beside it (its folder is flat);
    # the desktop kit's folder holds SETUP.EXE alone, so this adds nothing there
    kit = os.path.dirname(os.path.abspath(a.wwdm_setup))
    for n in sorted(os.listdir(kit)):
        s = os.path.join(kit, n)
        if os.path.isfile(s) and n.upper() != "SETUP.EXE" and len(os.listdir(kit)) < 64:
            shutil.copyfile(s, os.path.join(m, "WWDM", n.upper()))
            hashes["rdc-winwdm kit file %s" % n.upper()] = sha256(s)
    hashes["rdc-winwdm SETUP.EXE"] = sha256(a.wwdm_setup)
    if getattr(a, "wwdm_host", None):
        os.makedirs(os.path.join(m, "WWDM", "HOST"))
        for n in ("HOSTCTL.EXE", "WDMHOST.SYS"):
            src = os.path.join(a.wwdm_host, n)
            if not os.path.isfile(src):
                raise SystemExit("no %s in --wwdm-host %s" % (n, a.wwdm_host))
            shutil.copyfile(src, os.path.join(m, "WWDM", "HOST", n))
            hashes["rdc-winwdm host overlay %s" % n] = sha256(src)
    return m, hashes


def make_floppy(leg, start, run):
    stage = os.path.join(run, "floppy-files%d" % start)
    os.makedirs(stage, exist_ok=True)
    p = os.path.join(stage, "RUN.CMD")
    with open(p, "wb") as f:
        f.write(W.crlf(run_cmd(leg, start)))
    fl = os.path.join(run, "floppy.img")
    files = [p]
    if leg == "uj1" and start == 1:
        # Old Setup records a machine-wide value when it already exists.
        net_reg = os.path.join(stage, "NET.REG")
        with open(net_reg, "wb") as f:
            f.write(W.crlf('REGEDIT4\n\n[%s]\n"RdcUsbCmNet"=dword:00000001\n' % RDCUSB_KEY))
        files.append(net_reg)
    floppy.make(fl, files, label="RDCNTW")
    return fl


# ---------------------------------------------------------------- the run

def device_args(leg):
    """The -device arguments of LEG's machine; an entry that is not a device
    (oldinf's "-drive:" form, a stick's image) is refused."""
    devs = LEGS[leg]["devices"]
    for d in devs:
        if d.startswith("-") or "@STICK@" in d:
            raise ValueError("leg %s: %s is not a -device value" % (leg, d))
    return sum((["-device", d] for d in devs), [])


def qemu_args(leg, disk, fl, medium, run, start):
    import ntvm
    args = ntvm.qemu_command(LEGS[leg]["system"], disk, 0, floppy=fl, boot="c", srcdir=medium, srcindex=1,
                             extra=["-debugcon", "file:%s" % os.path.join(run, "debugcon%d.log" % start),
                                    "-global", "isa-debugcon.iobase=0xe9"] + device_args(leg),
                             log=os.path.join(run, "com1-%d.log" % start))
    args = O.with_rdvga(args[1:])
    i = args.index("-qmp")
    del args[i:i + 2]
    return args


class NtwRun(W.NtRun):
    """Run run_wwusbd's NT steps on one overlay."""

    def go(self):
        a = self.a
        os.makedirs(self.run, exist_ok=True)
        disk = os.path.join(self.run, "disk.qcow2")
        medium, self.hashes = media(a, a.leg, self.run)
        W.overlay(W.qemu_img_for(a.qemu), a.base, disk)
        W.say(self.run, "leg %s: overlay on %s" % (a.leg, a.base))
        rc = 2
        try:
            for start in range(1, LEGS[a.leg].get("starts", 2) + 1):
                fl = make_floppy(a.leg, start, self.run)
                self.g = W.Guest(a.qemu, qemu_args(a.leg, disk, fl, medium, self.run, start), self.run, a.port,
                                 "nt%d" % start)
                try:
                    rc = self.steps()
                finally:
                    self.g.quit()
                    W.say(self.run, "start %d: QEMU ended, exit %d" % (start, rc))
                    self.collect_to(fl, "floppy%d" % start)
                if rc != 0:
                    break
        finally:
            for f in (disk, os.path.join(self.run, "vram.bin"), os.path.join(self.run, "settle.ppm"),
                      os.path.join(self.run, "floppy.img")):
                try:
                    os.remove(f)
                except OSError:
                    pass
        return rc

    def collect_to(self, fl, sub):
        out = os.path.join(self.run, sub)
        os.makedirs(out, exist_ok=True)
        try:
            for name, _, _, _ in floppy.entries(fl)[1]:
                if name.upper().endswith(".TXT"):
                    with open(os.path.join(out, name.upper()), "wb") as f:
                        f.write(floppy.get(fl, name))
        except Exception as e:
            W.say(self.run, "floppy of %s unreadable: %s" % (sub, e))


# ---------------------------------------------------------------- reading the texts

def texts_of(run, starts=2):
    """The NAMED floppy text files by start and each start's debug console."""
    t = {}
    for start in range(1, starts + 1):
        d = os.path.join(run, "floppy%d" % start)
        t[start] = {}
        if os.path.isdir(d):
            for n in os.listdir(d):
                with open(os.path.join(d, n), "rb") as f:
                    t[start][n.upper()[:-4]] = f.read().decode("latin-1").replace("\r\n", "\n")
        p = os.path.join(run, "debugcon%d.log" % start)
        t["%d-debug" % start] = open(p, "rb").read().decode("latin-1") if os.path.exists(p) else ""
    return t


def _has(text, pattern):
    return text is not None and re.search(pattern, text, re.I | re.M) is not None


def code(t, name):
    v = (t or {}).get(name + "X")
    mo = re.match(r"\s*(\d)\s*$", v or "")
    return int(mo.group(1)) if mo else None


def driver_keys(reg):
    """{name: {value: (kind, value)}} of each key directly under
    WDMHOST\\Drivers in an export, and {name: [subkeys' values]} of its
    AddReg ids."""
    keys = O.parse_regfile(reg or "")
    base = O.HOST_KEY + "\\DRIVERS\\"
    top, addreg = {}, {}
    for k, v in keys.items():
        if not k.startswith(base):
            continue
        rest = k[len(base):].split("\\")
        if len(rest) == 1:
            top[rest[0]] = v
        else:
            addreg.setdefault(rest[0], []).append(("\\".join(rest[1:]), v))
    return top, addreg


def dir_names(text):
    """The file names of a DIR listing (its last column, on the lines that
    give a size; a name may hold spaces), sorted and upper-cased: the
    headers and the totals left out."""
    return sorted(m.group(1).upper() for m in
                  re.finditer(r"^\S[^\r\n]*?[ \t][\d,]+[ \t]+([^\r\n]+?)[ \t]*$", text or "", re.M)
                  if "<DIR>" not in m.group(0).upper() and not re.match(r"^\s*\d+ File\(s\)", m.group(0)))


def dir_entries(text):
    """The files of a DIR listing as (name upper-cased, size, date, time)
    4-tuples, the four columns read together, sorted: a file whose bytes
    change is a different size, date or time, so a different listing. NT has
    no hashing tool; DIR gives the size and the time of last write beside
    each name, to the minute."""
    out = []
    for m in re.finditer(r"^(\d+/\d+/\d+)[ \t]+(\d+:\d+[aApP])[ \t]+([\d,]+)[ \t]+([^\r\n]+?)[ \t]*$",
                         text or "", re.M):
        out.append((m.group(4).upper(), int(m.group(3).replace(",", "")), m.group(1), m.group(2).upper()))
    return sorted(out)


def dir_read(text):
    """A DIR listing that was made: it names at least one file (the drivers
    folder is never empty), so an empty or lost text is no evidence that a
    file is absent."""
    return bool(dir_names(text))


def folder_texts(t, name):
    """The two install folders' DIR answers of NAME, each in its own file."""
    return [t.get(name + "1"), t.get(name + "2")]


def install_dir_ok(s1):
    """Software\\RdcUsb's InstallDir after the install: a REG_SZ naming one
    of the two places RUN.CMD lists (C:\\RDCUSB, answered in I21, or the
    Windows folder's RDCUSB, in I22), and that place's listing holding the
    record and the three INFs."""
    keys = O.parse_regfile(s1.get("R2SW") or "")
    vals = [v["InstallDir"] for k, v in keys.items() if k.upper() == SW.upper() and "InstallDir" in v]
    if len(vals) != 1 or vals[0][0] != "sz":
        return False
    path = vals[0][1].rstrip("\\")
    if path.upper() == "C:\\RDCUSB":
        listing = s1.get("I21")
    elif (s1.get("SYSROOT") or "").strip() and path.upper() == (s1["SYSROOT"].strip().rstrip("\\") + "\\RDCUSB").upper():
        listing = s1.get("I22")
    else:
        return False
    return all(_has(listing, r"\s%s\s*$" % re.escape(n)) for n in
               ["rdcuwwnt.txt"] + [inf for _, _, inf in IMAGES])


def folders_read(texts):
    """Each install folder's listing was made: each DIR answered, with its
    totals or with File Not Found (RUN.CMD takes a missing folder's answer
    from stderr with 2>&1)."""
    return all(_has(x, r"File\(s\)|File Not Found") for x in texts)


def reg_read(text, key):
    """A REGEDIT /E export of KEY that was made: its REGEDIT4 header and the
    key named, so a header-only or interrupted export is no evidence."""
    return (text or "").lstrip().upper().startswith("REGEDIT4") and \
        _has(text, r"^\s*\[%s\]\s*$" % re.escape(key))


def find_read(text):
    """FIND's answer over C:\\S2.REG was made: its file header."""
    return _has(text, r"^-+ C:\\S2\.REG\s*$")


def listed(text, image):
    """A drivers folder listing names IMAGE (DIR's last column)."""
    return _has(text, r"\s%s\s*$" % re.escape(image))


def medium_inf_texts(run):
    """{name: INF text} of each driver's package INF on the medium of a run
    folder, None where the medium or the INF is missing."""
    out = {}
    for name, _, inf in IMAGES:
        p = medium_nt34(run, inf)
        try:
            with open(p, "rb") as f:
                out[name] = f.read().decode("latin-1").replace("\r\n", "\n")
        except OSError:
            out[name] = None
    return out


def hwids_match(got, want):
    """GOT, a parsed HardwareIds list, is exactly WANT, order free and case
    free."""
    return got is not None and sorted(i.upper() for i in got) == sorted(i.upper() for i in want)


def xhci_addreg_expect(inf_text):
    """{id: {'function': n, 'cls': name, 'bot': (kind, value)}} of the
    rdcuxhci ids whose install section writes driver values, read from the
    INF's models, AddService and AddReg lines and its [Version] Class: the
    ids the installer writes an AddReg key and a Driver subkey for."""
    if not inf_text:
        return None
    exp = O.inf_import(inf_text, "rdcuxhci")
    cls = O.Inf(inf_text).value("Version", "Class")
    out = {}
    for ident, meta in exp["per_id"].items():
        bot = meta["driver"].get("RdcUsbResumeKeepBot")
        if bot is None:
            continue
        out[ident] = dict(function=meta["function"], cls=cls, bot=bot)
    return out


def xhci_addreg_ok(xa, want):
    """XA the parsed AddReg entries of RDCUXHCI ((sub, values) of
    driver_keys), WANT {id: ...} of xhci_addreg_expect: every id's AddReg key
    holds Function and Class and its Driver subkey RdcUsbResumeKeepBot, each
    on the same id, and no id the INF writes no driver values for holds
    RdcUsbResumeKeepBot."""
    got = {}
    for sub, v in xa:
        parts = sub.split("\\")
        if len(parts) < 2 or parts[0].upper() != "ADDREG":
            continue
        ident = parts[1].replace("#", "\\")
        e = got.setdefault(ident, {})
        if len(parts) == 2:
            e["addreg"] = v
        elif len(parts) == 3 and parts[2].upper() == "DRIVER":
            e["driver"] = v
    if not want:
        return False
    ok = True
    for ident, w in want.items():
        ar = got.get(ident, {}).get("addreg", {})
        dr = got.get(ident, {}).get("driver", {})
        if ar.get("Function") != ("dword", w["function"]) or \
           ar.get("Class") != ("sz", w["cls"]) or \
           dr.get("RdcUsbResumeKeepBot") != w["bot"]:
            ok = False
    bot = [i for i, e in got.items() if "RdcUsbResumeKeepBot" in e.get("driver", {})]
    return ok and set(bot) == set(want)


def upgrade_checks(t):
    s1, before, after = (t[n] for n in (1, 2, 3))
    old_top, old_sub = driver_keys(before.get("SERVICES"))
    new_top, new_sub = driver_keys(after.get("SERVICES"))

    def net_setting(values):
        return next((v for n, v in values.items() if n.upper() == "RDCUSBCMNET"), None)

    def cm_settings(subs):
        return {key: net_setting(v) for key, v in subs.get("RDCUCM", [])}

    old_cm = cm_settings(old_sub)
    new_cm = cm_settings(new_sub)
    old_services = O.parse_regfile(before.get("SERVICES") or "")
    new_services = O.parse_regfile(after.get("SERVICES") or "")
    setup_path = O.parse_regfile(after.get("RDCUSB") or "").get(SW.upper(), {}).get("InstallDir")
    tree = O.parse_tree(after.get("TREE4") or "")
    return [
        ("all three starts ran to their end", all("DONE" in (t[n].get("DONE") or "") for n in (1, 2, 3))),
        ("previous rdc-winwdm Setup and RDC Setup ran",
         code(s1, "WWSET") == 0 and code(s1, "INST") in (0, 3)),
        ("before upgrade: miniport image, INF and driver key installed",
         listed(before.get("DRIVERS"), "rdcunet.sys") and listed(before.get("OLD"), "rdcunetw.inf")
         and "RDCUNET" in old_top),
        ("before upgrade: the RdcUsbCmNet Parameters, AddReg and machine-wide values were enabled",
         O.HOST_KEY in old_services and old_cm.get("PARAMETERS") == ("dword", 1) and
         net_setting(old_services.get(RDCUSB_KEY.upper(), {})) == ("dword", 1) and
         any(key.startswith("ADDREG\\") and key.endswith("\\DRIVER") and val == ("dword", 1)
             for key, val in old_cm.items())),
        ("candidate Setup succeeded", code(before, "UPG") in (0, 3)),
        ("after restart: rdcunet.sys gone from System32\\drivers",
         dir_read(after.get("DRIVERS")) and not listed(after.get("DRIVERS"), "rdcunet.sys")),
        ("after restart: rdcunetw.inf gone from previous and current install folders",
         setup_path is not None and setup_path[0] == "sz" and setup_path[1].upper() == NEW_DIR and
         folders_read([after.get("OLD"), after.get("NEW")]) and listed(after.get("NEW"), "rdcuwwnt.txt") and
         not any(listed(after.get(folder), "rdcunetw.inf") for folder in ("OLD", "NEW"))),
        ("after restart: Drivers\\rdcunet key gone",
         O.HOST_KEY in new_services and "RDCUNET" not in new_top and "RDCUNET" not in new_sub),
        ("after restart: networking is off: RdcUsbCmNet absent or 0 in rdcucm Parameters, AddReg Driver keys "
         "and the machine-wide key",
         O.HOST_KEY in new_services and
         not any(val == ("dword", 1) for key, val in new_cm.items()
                 if key == "PARAMETERS" or re.fullmatch(r"ADDREG\\[^\\]+\\DRIVER", key)) and
         net_setting(new_services.get(RDCUSB_KEY.upper(), {})) != ("dword", 1)),
        ("after restart: rdcucm still installed",
         "RDCUCM" in new_top and listed(after.get("DRIVERS"), "rdcucm.sys")),
        ("after restart: HOSTCTL tree shows the xHCI controller started on rdcuxhci",
         code(after, "START4") == 0 and code(after, "TREE4") == 0 and
         any(n[4].upper().startswith(XHCI_CTL["pci"]) and n[2:4] == ("started", "rdcuxhci")
             for n in tree)),
    ]


def checks(leg, run):
    """[(what, passed)] over a run folder."""
    t = texts_of(run, LEGS[leg].get("starts", 2))
    if leg == "uj1":
        return upgrade_checks(t), t
    s1, s2 = t[1], t[2]
    if leg == "tb1":
        starts = [O.parse_regfile(t[n].get(name) or "").get(O.HOST_KEY, {}).get("Start")
                  for n, name in ((1, "R0HOST"), (1, "R2HOST"), (2, "R3HOST"))]
        return [
            ("both starts ran to their end", all("DONE" in (s.get("DONE") or "") for s in (s1, s2))),
            ("rdc-winwdm setup left WDMHOST at demand start", starts[0] == ("dword", 3)),
            ("/tbnet requests a restart", code(s1, "INST") == 3),
            ("/tbnet sets WDMHOST to system start", starts[1] == ("dword", 1)),
            ("/uninstall succeeds", code(s2, "UNIN") in (0, 3)),
            ("/uninstall restores the prior demand start", starts[2] == starts[0] == ("dword", 3)),
        ], t
    c = []
    inf_texts = medium_inf_texts(run)
    hwids = {n: (O.hostctl_id_list(txt) if txt else None) for n, txt in inf_texts.items()}
    # the connection manager's ids are those of its INF and of its INX (the plan names both files)
    try:
        with open(medium_nt34(run, "RDCUCMF.INX"), "rb") as f:
            inx = f.read().decode("latin-1").replace("\r\n", "\n")
        if hwids.get("rdcucm") is not None:
            hwids["rdcucm"] = sorted(set(hwids["rdcucm"]) | set(O.hostctl_id_list(inx)))
    except OSError:
        pass
    # rdc-winwdm's own setup
    host0 = O.parse_regfile(s1.get("R0HOST") or "").get(O.HOST_KEY, {})
    c += [("the medium found by its tag", bool((s1.get("MEDIUM") or "").strip())),
          ("rdc-winwdm's setup made Services\\WDMHOST with Start 3 (demand)", host0.get("Start") == ("dword", 3)),
          ("rdc-winwdm's HOSTCTL.EXE in %SystemRoot%\\winwdm\\HOST", listed(s1.get("WWDIR"), "HOSTCTL.EXE"))]
    # A: /list
    lst = (s1.get("LIST") or "") + "\n" + (s1.get("LISTLOG") or "")
    lst = re.sub(r"\n {3,}(?=\S)", " ", lst.replace("\r", ""))
    c += [("/list exit 0", code(s1, "LIST") == 0)]
    for name, image, _ in IMAGES:
        c.append(("/list's plan: %s copied, hosted by rdc-winwdm as %s" % (image, name),
                  _has(lst, r"^\s*%s: copied to .*; hosted by rdc-winwdm as %s, \d+ hardware id"
                       % (re.escape(image), name))))
    c += [("/list's plan: usbd.sys copied (this Windows has none)",
           _has(lst, r"^\s*usbd\.sys: copied to .*\(this Windows has none\)")),
          ("/list wrote nothing: WDMHOST's key as before",
           s1.get("R0HOST") is not None and O.parse_regfile(s1.get("R0HOST")) == O.parse_regfile(s1.get("R1HOST") or "x")),
          ("/list wrote nothing: the drivers folder's files the same before and after",
           bool(dir_entries(s1.get("D0"))) and dir_entries(s1.get("D0")) == dir_entries(s1.get("D1"))),
          ("/list wrote nothing: no image of the package in System32\\drivers",
           s1.get("D1") is not None and not any(listed(s1.get("D1"), i) for _, i, _ in IMAGES)
           and not listed(s1.get("D1"), "usbd.sys"))]
    # B: the install with the host stopped
    inst = (s1.get("INST") or "") + "\n" + (s1.get("INSTLOG") or "")
    top, addreg = driver_keys(s1.get("R2HOST"))
    c += [("/yes exit 0 (the host stopped, demand start)", code(s1, "INST") == 0),
          ("the demand-start note", _has(inst, r"rdc-winwdm's host is stopped and starts on demand"))]
    for name, image, _ in IMAGES:
        c.append(("%s in System32\\drivers" % image, listed(s1.get("D2"), image)))
    c += [("usbd.sys in System32\\drivers", listed(s1.get("D2"), "usbd.sys")),
          ("each image and usbd.sys the same bytes as the package's (FC, 4 of 4)",
           len(re.findall(r"FC: no differences encountered", s1.get("FC2") or "", re.I)) ==
           4)]
    for name, image, _ in IMAGES:
        v = top.get(name.upper(), {})
        ip = v.get("ImagePath")
        hw = v.get("HardwareIds")
        c += [("Drivers\\%s: ImagePath \\SystemRoot\\System32\\drivers\\%s" % (name, image),
               ip is not None and ip[0] in ("sz", "expand") and
               ip[1].lower() == ("\\systemroot\\system32\\drivers\\%s" % image).lower()),
              ("Drivers\\%s: HardwareIds the package's INF lists, no Start" % name,
               hw is not None and hw[0] == "multi" and hwids[name] is not None and
               hwids_match(hw[1], hwids[name]) and "Start" not in v)]
    xa = addreg.get("RDCUXHCI", [])
    xwant = xhci_addreg_expect(inf_texts.get("rdcuxhci"))
    c += [("rdcuxhci's AddReg: each of the INF's controller ids holds Function 1 and Class USB "
           "and its Driver key RdcUsbResumeKeepBot 1, on the same id",
           xwant is not None and xhci_addreg_ok(xa, xwant)),
          ("nothing under Services\\rdcuxhci, rdcuehci or rdcucm",
           find_read(s1.get("K2")) and not _has(s1.get("K2"), r"^\[%s\\rdcu(xhci|ehci|cm)\]" % re.escape(SVC))),
          ("Software\\RdcUsb's InstallDir a string naming the install folder that holds the record and the INFs",
           install_dir_ok(s1)),
          ("the install's record and the three INFs in the install folder",
           any(all(_has(x, r"\s%s\s*$" % re.escape(n)) for n in
                   ["rdcuwwnt.txt"] + [inf for _, _, inf in IMAGES])
               for x in folder_texts(s1, "I2")))]
    # C: the host started, the controller served
    nodes = O.parse_tree(s1.get("TREE") or "")
    idx = [i for i, n in enumerate(nodes) if n[4].upper().startswith(XHCI_CTL["pci"])]
    ok = bool(idx) and nodes[idx[0]][2] == "started" and nodes[idx[0]][3] == "rdcuxhci"
    c.append(("HOSTCTL tree: the controller %s started on rdcuxhci" % XHCI_CTL["pci"], ok))
    below = O.tree_under(nodes, idx[0]) if idx else []
    hubs = [(j, n) for j, n in enumerate(below) if n[4].upper() == XHCI_CTL["hub"]]
    c.append(("HOSTCTL tree: its root hub %s started on rdcuxhci" % XHCI_CTL["hub"],
              bool(hubs) and hubs[0][1][2] == "started" and hubs[0][1][3] == "rdcuxhci"))
    dev = [n for n in below[hubs[0][0] + 1:] if n[0] > hubs[0][1][0] and n[4].upper().startswith("USB\\VID_")] \
        if hubs else []
    c.append(("HOSTCTL tree: a device (the keyboard) behind the root hub given its node", bool(dev)))
    # D: the uninstall with the host running
    top3, _ = driver_keys(s1.get("R3HOST"))
    c += [("/uninstall exit 3 (the host running)", code(s1, "UNIN") == 3),
          ("WDMHOST's key exported after the uninstall", s1.get("R3HOST") is not None and
           O.HOST_KEY in O.parse_regfile(s1.get("R3HOST"))),
          ("the three Drivers keys gone", not any(n.upper() in top3 for n, _, _ in IMAGES)),
          ("Software\\RdcUsb's InstallDir gone",
           reg_read(s1.get("R3SW"), SW) and not any("InstallDir" in v for v in O.parse_regfile(s1["R3SW"]).values()))]
    # after the restart
    top4, _ = driver_keys(s2.get("R4HOST"))
    tree4 = O.parse_tree(s2.get("TREE4") or "")
    i4 = folder_texts(s2, "I4")
    c += [("start 2 ran to its end", "DONE" in (s2.get("DONE") or "")),
          ("after the restart no image of the package and no usbd.sys in System32\\drivers",
           dir_read(s2.get("D4")) and not any(listed(s2["D4"], i) for _, i, _ in IMAGES)
           and not listed(s2["D4"], "usbd.sys")),
          ("after the restart no Drivers key", s2.get("R4HOST") is not None and
           O.HOST_KEY in O.parse_regfile(s2["R4HOST"]) and not any(n.upper() in top4 for n, _, _ in IMAGES)),
          ("after the restart no record and no INF of the package in the install folder",
           folders_read(i4) and
           not any(_has(x, r"\s%s\s*$" % re.escape(n)) for n in
                   ["rdcuwwnt.txt"] + [inf for _, _, inf in IMAGES] for x in i4)),
          ("after the restart HOSTCTL start and tree answered (exit 0 each)",
           code(s2, "START4") == 0 and code(s2, "TREE4") == 0),
          ("after the restart no node on rdcuxhci", s2.get("TREE4") is not None and code(s2, "TREE4") == 0 and
           not any(n[3] == "rdcuxhci" for n in tree4))]
    if LEGS[leg].get("thunderbolt"):
        nt34 = os.path.join(run, "medium", "PKG", "NT3-4")
        c += [("the medium holds the connection manager in NT3-4\\CM",
               all(os.path.isfile(os.path.join(nt34, "CM", n)) and
                   not os.path.isfile(os.path.join(nt34, n))
                   for n in ("RDCUCMW.INF", "RDCUCM.SYS", "RDCUCMF.INX"))),
              ("the plan omits Thunderbolt networking", bool(inst) and
               not _has(inst, r"Thunderbolt networking"))]
    return c, t


def finish(a, rc, hashes):
    run = os.path.abspath(a.run)
    c, t = checks(a.leg, run)
    passed = all(p for _, p in c)
    result = {"leg": a.leg, "base": a.base, "base_sha256": sha256(a.base) if a.hash_base else "not read",
              "package": hashes, "harness_exit": rc,
              "checks": [{"what": w, "passed": bool(p)} for w, p in c], "passed": passed,
              "texts": {str(k): sorted(v) for k, v in t.items() if isinstance(v, dict)}}
    if rc == 0 and not passed:
        rc = 1
    result["exit"] = rc
    with open(os.path.join(run, "result.json"), "w") as fh:
        json.dump(result, fh, indent=1)
    for w, p in c:
        W.say(run, "%s  %s" % ("PASS" if p else "FAIL", w))
    W.say(run, "exit %d" % rc)
    return rc


# ---------------------------------------------------------------- self-test

# The self-test's package INFs: each driver's HardwareIds is held to this
# INF, not to the package the selftest is given (three ids each, so a
# missing, wrong or extra id is a case of its own).
MADE_IDS = {
    "rdcuxhci": ["PCI\\CC_0C0330", "PCI\\VEN_1B36&DEV_000D", "USB\\RDCUXHCI_ROOT_HUB"],
    "rdcuehci": ["PCI\\CC_0C0320", "PCI\\VEN_8086&DEV_293A", "USB\\RDCUEHCI_ROOT_HUB"],
    "rdcucm": ["PCI\\CC_0C0340", "PCI\\VEN_8086&DEV_15BF", "PCI\\VEN_8086&DEV_156A"],
}


def made_inf(ids):
    """A minimal package INF whose models lines list IDS (each a line of its
    own); oldinf's hostctl_id_list reads the raw scan's PCI\\VEN_ ids first,
    then the models'."""
    lines = ["[Manufacturer]", "%M%=M", "[M]"]
    for i in ids:
        lines.append("%D%=D," + i)
    return "\n".join(lines) + "\n"


def made_xhci_inf():
    """The self-test's rdcuxhcw.inf, the ids of MADE_IDS: the two controller
    ids share an install section whose AddReg writes RdcUsbResumeKeepBot 1
    and the root hub id's section writes none, and [Version] names the class,
    so the AddReg check reads its ids and values from this INF (each
    controller id's AddReg key holds Function 1 and Class USB, its Driver
    subkey RdcUsbResumeKeepBot 1)."""
    return ("[Version]\nClass=USB\n\n"
            "[Manufacturer]\n%M%=M\n\n"
            "[M]\n"
            "%D%=D,PCI\\CC_0C0330\n"
            "%D%=D,PCI\\VEN_1B36&DEV_000D\n"
            "%D%=RootHub.Dev,USB\\RDCUXHCI_ROOT_HUB\n\n"
            "[D.NT]\nAddReg=D.AddReg\n\n"
            "[D.NT.Services]\nAddService=rdcuxhci,0x00000002,D.AddService\n\n"
            "[D.AddReg]\nHKR,,RdcUsbResumeKeepBot,0x00010003,1\n\n"
            "[RootHub.Dev.NT]\n\n"
            "[RootHub.Dev.NT.Services]\nAddService=rdcuxhci,0x00000002,D.AddService\n\n"
            "[D.AddService]\nServiceBinary=%12%\\rdcuxhci.sys\n")


MADE_INF_TEXTS = {n: (made_xhci_inf() if n == "rdcuxhci" else made_inf(MADE_IDS[n])) for n, _, _ in IMAGES}


def multi_sz(ids):
    """A REG_MULTI_SZ value's hex(7) text of IDS, as REGEDIT /E writes it."""
    return "hex(7):" + ",".join("%02x" % b for b in
                                ("".join(i + "\0" for i in ids) + "\0").encode("utf-16-le"))


def made_up(inf_texts):
    """The texts of a run that passes, as the guest writes them; INF_TEXTS
    {name: INF text} supplies each driver's HardwareIds."""
    def reg(*keys):
        out = ["REGEDIT4", ""]
        for k, vals in keys:
            out.append("[%s]" % k)
            out += vals
            out.append("")
        return "\n".join(out) + "\n"
    hk = "HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\WDMHOST"
    host = (hk, ["\"Start\"=dword:00000003", "\"ImagePath\"=\"System32\\\\drivers\\\\WDMHOST.SYS\""])
    drv = []
    for name, image, _ in IMAGES:
        drv.append(("%s\\Drivers\\%s" % (hk, name),
                    ["\"ImagePath\"=\"\\\\SystemRoot\\\\System32\\\\drivers\\\\%s\"" % image,
                     "\"HardwareIds\"=%s" % multi_sz(O.hostctl_id_list(inf_texts[name]))]))
    for ident, w in xhci_addreg_expect(inf_texts["rdcuxhci"]).items():
        key = "%s\\Drivers\\rdcuxhci\\AddReg\\%s" % (hk, ident.replace("\\", "#"))
        drv.append((key, ['"Function"=dword:%08x' % w["function"], '"Class"="%s"' % w["cls"]]))
        drv.append((key + "\\Driver", ['"RdcUsbResumeKeepBot"=dword:%08x' % w["bot"][1]]))
    # DIR's lines as NT 4.0 writes them: date, time, size, name
    def dline(name, size="12,345", date="11/18/96", time="12:00p"):
        return "%s  %s  %s %s" % (date, time, size, name)
    dirs = "\n".join(dline(n) for n in ("atapi.sys", "WDMHOST.SYS", "extra driver.sys"))
    ddrv = dirs + "\n" + "\n".join(dline(i) for _, i, _ in IMAGES) + \
        "\n" + dline("usbd.sys", "6,144") + "\n"
    rec_infs = ["rdcuwwnt.txt"] + [f for _, _, f in IMAGES]
    tree = ("  1 started rdcuxhci PCI\\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01 [0]\n"
            "    2 started rdcuxhci USB\\RDCUXHCI_ROOT_HUB [0] \\Device\\RDCURH1\n"
            "      3 started (raw) USB\\VID_0627&PID_0001&REV_0000 [0]\n")
    s1 = {"MEDIUM": "D:", "SYSROOT": "C:\\WINNT", "WWSETX": "0", "WWDIR": "x  37,376 HOSTCTL.EXE",
          "R0HOST": reg(host), "D0": dirs, "R1HOST": reg(host), "D1": dirs, "LISTX": "0",
          "LIST": "The plan:\n" + "".join("  %s: copied to C:\\WINNT\\system32\\drivers; hosted by rdc-winwdm as %s, "
                                          "3 hardware id(s) (%s)\n" % (i, n, f) for n, i, f in IMAGES) +
                  "  usbd.sys: copied to C:\\WINNT\\system32\\drivers (this Windows has none)\n",
          "INSTX": "0", "INST": "rdc-winwdm's host is stopped and starts on demand: it loads the drivers",
          "R2HOST": reg(host, *drv), "R2SW": reg(("HKEY_LOCAL_MACHINE\\SOFTWARE\\RdcUsb",
                                                 ["\"InstallDir\"=\"C:\\\\RDCUSB\""])),
          "D2": ddrv, "I21": "\n".join("x  1,000 %s" % n for n in rec_infs), "I22": "File Not Found",
          "K2": "\n---------- C:\\S2.REG\n",
          "FC2": "FC\n" + "Comparing files A and B\nFC: no differences encountered\n\n" * 4,
          "TREE": tree, "UNINX": "3", "R3HOST": reg(host), "R3SW": reg(("HKEY_LOCAL_MACHINE\\SOFTWARE\\RdcUsb", [])),
          "D3": ddrv}
    s2 = {"MEDIUM": "D:", "R4HOST": reg(host), "R4SW": reg(("HKEY_LOCAL_MACHINE\\SOFTWARE\\RdcUsb", [])),
          "D4": dirs, "I41": "File Not Found", "I42": "File Not Found",
          "START4X": "0", "TREE4": "", "TREE4X": "0", "DONE": "DONE"}
    return s1, s2


def reg_drop_key(text, key):
    """REGEDIT4 TEXT with KEY's block gone (its [key] line, its values and
    the blank line after), the other keys' blocks left as they are."""
    lines = text.split("\n")
    out, i = [], 0
    while i < len(lines):
        if lines[i].strip().lower() == "[%s]" % key.lower():
            i += 1
            while i < len(lines) and lines[i].strip() != "":
                i += 1
            i += 1
            continue
        out.append(lines[i])
        i += 1
    return "\n".join(out)


def selftest(a):
    fails = []

    def ok(what, cond):
        print("%s  %s" % ("PASS" if cond else "FAIL", what))
        if not cond:
            fails.append(what)
    work = os.path.abspath(a.work)
    run = os.path.join(work, "j1")
    if os.path.exists(run):
        shutil.rmtree(run)
    os.makedirs(run)
    m, hashes = media(a, "j1", run)
    ok("the medium holds its tag, RDCUINST.EXE, the package's images and rdc-winwdm's setup",
       all(os.path.isfile(os.path.join(m, *p.split("\\"))) for p in
           ["RDCMED.TAG", "PKG\\TOOLS\\RDCUINST\\RDCUINST.EXE", "PKG\\NT3-4\\RDCUXHCI.SYS",
            "PKG\\NT3-4\\RDCUUSBD.SYS", "WWDM\\SETUP.EXE"]))
    for start in (1, 2):
        fl = make_floppy("j1", start, run)
        text = floppy.get(fl, "RUN.CMD")
        ok("start %d: RUN.CMD read back as written, ASCII with CRLF" % start,
           text == W.crlf(run_cmd("j1", start)) and b"\n" not in text.replace(b"\r\n", b""))
    ok("DIR rows: a folder, its number-bearing name included, and the totals are no files",
       dir_names("11/18/96  12:00p       <DIR>          cache 1 old files\n"
                 "11/18/96  12:00p       <DIR>          .\n"
                 "               6 File(s)        320,512 bytes\n") == [] and
       dir_names("11/18/96  12:00p             12,345 a b.sys\n") == ["A B.SYS"])
    ok("DIR entries: a file's name, size, date and time are read together",
       dir_entries("11/18/96  12:00p             12,345 a b.sys\n") == [("A B.SYS", 12345, "11/18/96", "12:00P")])
    t1 = run_cmd("j1", 1)
    exports = [l for l in t1.split("\n") if l.startswith("start /w regedit /e")]
    ok("start 1: no REGEDIT /E of a key that may be missing (Services\\rdcu*; Software\\RdcUsb before the install)",
       not any("\\Services\\rdcu" in l for l in exports) and
       all(t1.index(l) > t1.index("/yes") for l in exports if "\\SOFTWARE\\RdcUsb" in l))
    ok("start 1: the steps in order (setup, list, install, host, uninstall)",
       t1.index("SETUP.EXE /S") < t1.index("/list") < t1.index("/yes") < t1.index("HOSTCTL.EXE start >") <
       t1.index("/uninstall"))
    after = t1.split("/uninstall", 1)[1].split("\n")[1:11]
    ok("start 1: the uninstall's exit code read with no SET before the reads (SET clears ERRORLEVEL in a .CMD)",
       not any(l.lower().startswith("set ") for l in after) and after[-1].startswith("if errorlevel 9 echo 9 > a:\\UNINX.TXT"))
    shutil.rmtree(run)
    if a.prev_pkg:
        run = os.path.join(work, "uj1")
        m, _ = media(a, "uj1", run)
        ok("uj1: previous networking and both Setup executables staged with their own bytes",
           all(sha256(os.path.join(m, tree, *path.upper().split("/"))) ==
               sha256(os.path.join(pkg, *path.split("/")))
               for tree, pkg, path in (
                   ("PREV", a.prev_pkg, "nt3-4/cm/tbnet/rdcunet.sys"),
                   ("PREV", a.prev_pkg, "nt3-4/cm/tbnet/rdcunetw.inf"),
                   ("PREV", a.prev_pkg, "tools/rdcuinst/RDCUINST.EXE"),
                   ("PKG", a.pkg, "tools/rdcuinst/RDCUINST.EXE"))))
        for start, command in (
                (1, r"\PREV\TOOLS\RDCUINST\RDCUINST.EXE /thunderbolt /tbnet /yes"),
                (2, r"\PKG\TOOLS\RDCUINST\RDCUINST.EXE /yes /to " + NEW_DIR),
                (3, r"\HOSTCTL.EXE tree")):
            fl = make_floppy("uj1", start, run)
            text = floppy.get(fl, "RUN.CMD")
            if start == 1:
                ok("uj1: machine-wide value fixture read back", b'"RdcUsbCmNet"=dword:00000001' in
                   floppy.get(fl, "NET.REG"))
            ok("uj1: start %d RUN.CMD read back with its command" % start,
               text == W.crlf(run_cmd("uj1", start)) and command.encode("ascii") in text)
        shutil.rmtree(run)
    else:
        print("SKIP  uj1: pass --prev-pkg to read back the upgrade medium")

    def ev(s1, s2):
        r = os.path.join(work, "check")
        if os.path.exists(r):
            shutil.rmtree(r)
        md = os.path.join(r, "medium", "PKG", "NT3-4")
        os.makedirs(md)
        for name, _, inf in IMAGES:
            with open(os.path.join(md, inf.upper()), "wb") as fh:
                fh.write(W.crlf(MADE_INF_TEXTS[name]))
        for start, s in ((1, s1), (2, s2)):
            d = os.path.join(r, "floppy%d" % start)
            os.makedirs(d)
            for n, text in s.items():
                with open(os.path.join(d, n + ".TXT"), "wb") as fh:
                    fh.write(W.crlf(text))
        c, _ = checks("j1", r)
        shutil.rmtree(r)
        return c
    s1, s2 = made_up(MADE_INF_TEXTS)
    c = ev(s1, s2)
    for w, p in c:
        if not p:
            print("      made-up check failed: %s" % w)
    ok("made-up texts: every check passes", all(p for _, p in c))
    # the console wraps a plan line at its width (NT 4.0's reading): the wrapped plan still reads
    t = dict(s1, LIST=s1["LIST"].replace("; hosted by rdc-winwdm as", "; hosted by rdc-winwdm as\n   "))
    ok("made-up texts with the plan's lines wrapped: every check passes", all(p for _, p in ev(t, s2)))
    eh_ids = O.hostctl_id_list(MADE_INF_TEXTS["rdcuehci"])
    cm_ids = O.hostctl_id_list(MADE_INF_TEXTS["rdcucm"])
    r2_missing = reg_drop_key(s1["R2HOST"], SVC + "\\WDMHOST\\Drivers\\rdcuxhci\\AddReg\\PCI#CC_0C0330")
    r2_missing = reg_drop_key(r2_missing, SVC + "\\WDMHOST\\Drivers\\rdcuxhci\\AddReg\\PCI#CC_0C0330\\Driver")
    turns = [
        ("LISTX", "1", "/list exit 1"),
        ("R1HOST", s1["R1HOST"].replace("dword:00000003", "dword:00000001"), "/list changing WDMHOST"),
        ("D1", s1["D2"], "/list copying the images"),
        ("INSTX", "3", "the install exit 3"),
        ("INST", "", "no demand-start note"),
        ("D2", s1["D0"], "no image copied"),
        ("FC2", s1["FC2"].replace("no differences encountered", "Compare more files", 1), "an image that differs"),
        ("R2HOST", s1["R2HOST"].replace("\"HardwareIds\"", "\"Start\"=dword:00000003\n\"HardwareIds\"", 1),
         "a Start in a Drivers key"),
        ("R2HOST", s1["R2HOST"].replace("RdcUsbResumeKeepBot\"=dword:00000001", "RdcUsbResumeKeepBot\"=dword:00000000"),
         "RdcUsbResumeKeepBot 0"),
        ("R2HOST", s1["R2HOST"].replace("PCI#CC_0C0330", "PCI#CC_DEAD00"), "an unrelated id in rdcuxhci's AddReg"),
        ("R2HOST", r2_missing, "an id missing from rdcuxhci's AddReg"),
        ("R2HOST", s1["R2HOST"].replace("PCI#CC_0C0330\\Driver", "PCI#CC_DEAD00\\Driver"),
         "rdcuxhci's Function and RdcUsbResumeKeepBot under different ids"),
        ("K2", s1["K2"] + "[%s\\rdcuxhci]\n" % SVC, "a Services\\rdcuxhci key"),
        ("R2SW", "REGEDIT4\n", "no InstallDir"),
        ("R2SW", s1["R2SW"].replace("\"InstallDir\"=\"C:\\\\RDCUSB\"", "\"InstallDir\"=\"\""), "an empty InstallDir"),
        ("R2SW", s1["R2SW"].replace("\"InstallDir\"=\"C:\\\\RDCUSB\"", "\"InstallDir\"=dword:00000000"),
         "a DWORD InstallDir"),
        ("R2SW", s1["R2SW"].replace("\"InstallDir\"=\"C:\\\\RDCUSB\"", "\"InstallDir\"=\"C:\\\\OTHER\""),
         "an InstallDir naming another folder"),
        ("R2SW", s1["R2SW"].replace("\"InstallDir\"=\"C:\\\\RDCUSB\"", "\"InstallDir\"=\"C:\\\\WINNT\\\\RDCUSB\""),
         "an InstallDir naming the folder that does not hold the record"),
        ("I21", "File Not Found", "no record"),
        ("TREE", s1["TREE"].replace("started rdcuxhci PCI", "stopped rdcuxhci PCI"), "the controller not started"),
        ("TREE", s1["TREE"].replace("      3 started (raw) USB\\VID_0627&PID_0001&REV_0000 [0]\n", ""),
         "no device behind the root hub"),
        ("UNINX", "0", "the uninstall exit 0"),
        ("R3HOST", s1["R2HOST"], "the Drivers keys left"),
        ("R3SW", s1["R2SW"], "InstallDir left"),
        ("D1", s1["D0"].replace("11/18/96  12:00p  12,345 atapi.sys\n", ""), "/list removing another driver"),
        ("D1", s1["D0"].replace("11/18/96  12:00p  12,345 extra driver.sys", ""),
         "/list removing a driver whose name has a space"),
        ("D1", s1["D0"].replace("11/18/96  12:00p  12,345 atapi.sys", "11/18/96  12:00p        0 atapi.sys"),
         "/list corrupting a driver's bytes (size changed, name kept)"),
        ("D1", s1["D0"].replace("11/18/96  12:00p  12,345 atapi.sys", "11/18/96  12:01p  12,345 atapi.sys"),
         "/list rewriting a driver (its time changed, size kept)"),
        ("D1", s1["D0"].replace("11/18/96  12:00p  12,345 atapi.sys", "11/19/96  12:00p  12,345 atapi.sys"),
         "/list rewriting a driver (its date changed, size and time kept)"),
        ("R2HOST", s1["R2HOST"].replace('"HardwareIds"=%s' % multi_sz(eh_ids),
                                        '"HardwareIds"=%s' % multi_sz(eh_ids[1:])),
         "an EHCI id missing from HardwareIds"),
        ("R2HOST", s1["R2HOST"].replace('"HardwareIds"=%s' % multi_sz(cm_ids),
                                        '"HardwareIds"=%s' % multi_sz(["PCI\\VEN_DEAD&DEV_BEEF"] + cm_ids[1:])),
         "a wrong connection-manager id in HardwareIds"),
        ("R2HOST", s1["R2HOST"].replace('"HardwareIds"=%s' % multi_sz(cm_ids),
                                        '"HardwareIds"=%s' % multi_sz(cm_ids + ["PCI\\VEN_DEAD&DEV_BEEF"])),
         "an extra id in HardwareIds"),
        ("D0", "", "an empty listing before /list"),
        ("K2", "", "FIND's answer lost"),
        ("R3SW", "", "the export of Software\\RdcUsb after the uninstall lost"),
        ("R3SW", "REGEDIT4\n", "a header-only export of Software\\RdcUsb after the uninstall"),
    ]
    for key, val, what in turns:
        t = dict(s1)
        t[key] = val
        ok("made-up texts with %s fail" % what, not all(p for _, p in ev(t, s2)))
    for key, val, what in (("D4", s1["D2"], "the images left after the restart"),
                           ("R4HOST", s1["R2HOST"], "a Drivers key after the restart"),
                           ("TREE4", s1["TREE"], "a node on rdcuxhci after the restart"),
                           ("DONE", "", "start 2 not at its end"),
                           ("START4X", "1", "a failed HOSTCTL start after the restart"),
                           ("TREE4X", "1", "a failed HOSTCTL tree after the restart"),
                           ("I41", "x  1,000 rdcuxhcw.inf\n    1 File(s)          1,000 bytes\n",
                            "an INF left after the restart"),
                           ("D4", "", "the drivers folder's listing lost after the restart"),
                           ("I41", "", "the install folders' listing lost after the restart")):
        t = dict(s2)
        t[key] = val
        ok("made-up texts with %s fail" % what, not all(p for _, p in ev(s1, t)))
    j1 = device_args("j1")
    ok("j1's machine: -device values alone, no stick's drive and no usb-storage",
       j1[::2] == ["-device"] * len(LEGS["j1"]["devices"]) and
       not any("@STICK@" in d or d.startswith("-") or d.startswith("usb-storage") for d in j1[1::2]))
    LEGS["bad"] = {"system": "nt40", "devices": ["-drive:if=none,file=@STICK@"]}
    try:
        device_args("bad")
        refused = False
    except ValueError:
        refused = True
    finally:
        del LEGS["bad"]
    ok("a -drive: entry refused as a device", refused)
    # the install folder in the Windows folder: InstallDir bound to SYSROOT's own RDCUSB
    win = dict(s1, I21="File Not Found", I22=s1["I21"],
               R2SW=s1["R2SW"].replace("\"InstallDir\"=\"C:\\\\RDCUSB\"", "\"InstallDir\"=\"C:\\\\WINNT\\\\RDCUSB\""))
    ok("made-up texts with the install folder in the Windows folder: every check passes",
       win["R2SW"] != s1["R2SW"] and all(p for _, p in ev(win, s2)))
    other = dict(win, R2SW=win["R2SW"].replace("C:\\\\WINNT\\\\RDCUSB", "D:\\\\OTHER\\\\RDCUSB"))
    ok("made-up texts with InstallDir naming another drive's RDCUSB beside the Windows folder's listing fail",
       other["R2SW"] != win["R2SW"] and not all(p for _, p in ev(other, s2)))
    ok("made-up texts with the Windows folder unread fail",
       not all(p for _, p in ev(dict(win, SYSROOT=""), s2)))
    t = dict(s1)
    del t["R1HOST"]
    ok("made-up texts without the export after /list fail", not all(p for _, p in ev(t, s2)))
    print("selftest: %d failure(s)" % len(fails))
    return 1 if fails else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    s = sub.add_parser("leg")
    s.add_argument("leg", choices=sorted(LEGS))
    s.add_argument("--base", required=True)
    s.add_argument("--pkg", required=True)
    s.add_argument("--prev-pkg", help="unpacked earlier release with binaries (required for uj1)")
    s.add_argument("--wwdm-setup", required=True)
    s.add_argument("--wwdm-host", help="folder with a newer HOSTCTL.EXE and WDMHOST.SYS, registered after setup")
    s.add_argument("--run", required=True)
    s.add_argument("--qemu", default=shutil.which("qemu-system-i386") or "qemu-system-i386")
    s.add_argument("--port", type=int, default=int(os.environ.get("GUESTQ_PORTBASE") or 4570))
    s.add_argument("--timeout", type=int, default=1200, help="each start's limit for DONE.TXT, seconds")
    s.add_argument("--hash-base", action="store_true")
    s = sub.add_parser("selftest")
    s.add_argument("--pkg", required=True)
    s.add_argument("--prev-pkg", help="unpacked earlier release with binaries (required for uj1)")
    s.add_argument("--wwdm-setup", required=True)
    s.add_argument("--work", required=True)
    s = sub.add_parser("check")
    s.add_argument("leg", choices=sorted(LEGS))
    s.add_argument("run")
    a = ap.parse_args()
    if a.cmd == "selftest":
        return selftest(a)
    if a.cmd == "check":
        c, _ = checks(a.leg, os.path.abspath(a.run))
        for w, p in c:
            print("%s  %s" % ("PASS" if p else "FAIL", w))
        return 0 if all(p for _, p in c) else 1
    run = os.path.abspath(a.run)
    if os.path.exists(run) and os.listdir(run):
        raise SystemExit("%s is not empty: a reading starts from a new folder" % run)
    a.system = LEGS[a.leg]["system"]
    global HOST_OVERLAY
    HOST_OVERLAY = bool(a.wwdm_host)
    r = NtwRun(a)
    rc = 2
    try:
        rc = r.go()
    except Exception as e:
        W.say(run, "harness error: %r" % e)
        rc = 2
    return finish(a, rc, getattr(r, "hashes", {}))


if __name__ == "__main__":
    sys.exit(main())
