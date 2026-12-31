"""The installer on Windows 95 under rdc-winwdm: one reading (one leg) of
design record 0057, step 6, on QEMU.

  inst_w95.py leg LEG --base IMG --boot IMG --pkg DIR [--winwdm FILE --winwdm-version V] [--prev-pkg DIR]
                  --run DIR [--qemu EXE] [--port N] [--seconds S] [--hash-base]
  inst_w95.py check LEG DIR     the checks again over a run folder
  inst_w95.py selftest --pkg DIR --boot IMG --work DIR [--prev-pkg DIR]
                                host only: each leg's media made and read back,
                                the checks against logs made up for them

--pkg is a package folder as scripts\\make-packages.ps1 makes it (out\\pkg\\
<flavour>): tools\\rdcuinst\\RDCUINST.EXE and RDCUDI.EXE, and 95\\ with USBDRV\\<class>\\95\\. Only
those are carried, with src\\installer\\INSTALL.BAT beside them (--install-bat,
default the one of this tree). --winwdm is rdc-winwdm's WINWDM.386 (legs that
have rdc-winwdm). --base is the installed Windows 95 disk, only read: the run
works on a qcow2 overlay in --run, deleted at the end. --boot is an MS-DOS 7.1
boot floppy, only read: a copy with this rig's AUTOEXEC.BAT boots the set-up
start.

The set-up start (MS-DOS from the floppy, the medium as D:) copies the
package to C:\\RDC\\PKG and this rig's guest scripts to C:\\RDC; on legs with
rdc-winwdm it puts WINWDM.386 in C:\\WINDOWS\\WINWDM; and it leaves a
C:\\AUTOEXEC.BAT (c_autoexec) by which the disk's own MS-DOS, at the first
start from the disk and before Windows loads, imports SETUP.REG: WINWDM.386
registered as rdc-winwdm's installer does (StaticVxD of Services\\VxD\\WDMKIT,
as tests/guests/winwdm-usbd does), and C:\\RDC\\GO.BAT under the Run key.
Nothing of a controller's devnode is written: Windows finds the controller
itself. Each Windows start then runs GO.BAT, which does that start's steps,
sends what they left on COM1 (RD LOG blocks) and shuts Windows down. The
console tool is run as INSTALL.BAT runs it on Windows 95, 98 SE and ME
(TOOLS\\RDCUINST\\RDCUINST.EXE /dir 98-me ...), from C:\\RDC\\PKG, with its
log in C:\\RDC\\OUT.

What each start sends: the console's text and log and its exit code;
regedit's exports of HKEY_DYN_DATA\\Config Manager\\Enum, HKLM\\Enum\\PCI and
the USB class's driver keys; the folders INF\\OTHER, INF and SYSTEM32\\DRIVERS;
the record RDCUW95.REC (and RDCUW95.RE$, RDCUW95.RE~) and RDCUDI.RES. The debug
console (port 0xE9, WINWDM.386's log) is kept per start.

Leg h1 (design record 0284) installs the earlier release from --prev-pkg on
OSR2 with xHCI, which put hidclass.sys into SYSTEM32\\DRIVERS, runs the
candidate Setup over it, which places the stand-in beside WINWDM.386 and
removes the old copy, then uninstalls.

Leg u1 upgrades OSR2 with an OHCI controller from --prev-pkg. Pass the
unpacked earlier release, including its tools and 95\\cm\\tbnet binaries.
The rig installs it with /thunderbolt /tbnet, restarts, adds a linked hosted
adapter registry fixture, then runs candidate Setup. The last start reads
the cleanup and the surviving connection manager and controller.

Two legs serve the release's last guest round on OSR2: w1, design record
0054's check with no rdc-winwdm (the install refused with its message,
nothing changed), and m2, design record 0009 section 13 (roadmap question
1164): Services\\RdcUsb's RdcUsbInterruptMode set to 4 by SETUP.REG before
Windows first starts (with RdcUsbLogDebugView 1, so that the driver's log
ring reaches the debug console through WINWDM.386's DbgPrint), the install,
and after its restart the controller served, the 4 read and run as 0, no
mode-4 note, and the driver's platform answer.

The exit code: 0 every check passed, 1 a check failed, 2 the run did not
finish (no end line of a start, a harness error), 3 the guest stopped (QEMU
ended before a start's end line).
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import textwrap
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "winwdm-usbd"))
sys.path.insert(0, os.path.join(HERE, "..", "nt"))
import run_wwusbd as ww  # noqa: E402  (Fat12, Guest, overlay, say, qemu_img_for)

XHCI = "PCI\\VEN_1B36&DEV_000D"

# The USB controllers of a leg, one type at a time, with a keyboard and a
# stick behind it.
CONTROLLERS = {
    "xhci": ["-device", "qemu-xhci,id=hc,addr=0x5,p2=4,p3=4"],
    "ehci": ["-device", "ich9-usb-ehci1,id=hc,addr=0x1d.7,multifunction=on",
             "-device", "ich9-usb-uhci1,masterbus=hc.0,firstport=0,addr=0x1d.0,multifunction=on",
             "-device", "ich9-usb-uhci2,masterbus=hc.0,firstport=2,addr=0x1d.1",
             "-device", "ich9-usb-uhci3,masterbus=hc.0,firstport=4,addr=0x1d.2"],
    "ohci": ["-device", "pci-ohci,id=hc,addr=0x5"],
    "uhci": ["-device", "piix3-usb-uhci,id=hc,addr=0x5"],
}

# The PCI ids QEMU gives each leg's controllers (the first is the one the
# restart's check looks for): qemu-xhci 1B36:000D; ich9-usb-ehci1 8086:293A
# and its companions ich9-usb-uhci1 to 3 8086:2934 to 2936 (QEMU's
# piix3-usb-uhci takes no masterbus); piix3-usb-uhci alone 8086:7020;
# pci-ohci 106B:003F.
CONTROLLER_IDS = {"xhci": ["VEN_1B36&DEV_000D"], "ehci": ["VEN_8086&DEV_293A", "VEN_8086&DEV_2934"],
                  "ohci": ["VEN_106B&DEV_003F"], "uhci": ["VEN_8086&DEV_7020"]}

# Design record 0257: the class route's model per controller type, the id
# the install job's CLASSID line names on the first release.
CLASS_IDS = {"ohci": "PCI\\\\CC_0C0310", "uhci": "PCI\\\\CC_0C0300"}
# and the description rdcuehcw.inf gives that model, which the helper's
# DRIVER line names for the node it selected
CLASS_DESCS = {"ohci": "USB Open Host Controller (RDC)", "uhci": "USB Universal Host Controller (RDC)"}

# Each leg: the base (as the wrapper names it), rdc-winwdm or not, the
# controller, and the steps of each Windows start (GUESTJOBS of the lane).
#   list       RDCUINST.EXE /list
#   install    RDCUINST.EXE /yes
#   uninstall  RDCUINST.EXE /uninstall /yes
#   delrec     RDCUW95.REC and its other names deleted
#   window     RDCUWIZ.EXE started, 60 s, the screen kept
#   (every start sends the exports and the files)
LEGS = {
    "r1": {"base": "rtm", "winwdm": False, "hc": "xhci", "starts": [["list"]]},
    "r2": {"base": "rtm", "winwdm": True, "hc": "xhci", "starts": [["list"]]},
    "r3": {"base": "rtm", "winwdm": True, "hc": "xhci", "starts": [["install"], []]},
    "r4": {"base": "rtm", "winwdm": True, "hc": "xhci", "starts": [["install"], [], ["uninstall"], []]},
    "r5": {"base": "rtm", "winwdm": True, "hc": "ehci", "starts": [["install"], []]},
    "r6": {"base": "rtm", "winwdm": True, "hc": "ohci", "starts": [["install"], []]},
    "r7": {"base": "osr2", "winwdm": True, "hc": "xhci",
           "starts": [["list", "install"], [], ["uninstall"], []], "wizard": "ret"},
    "r8": {"base": "osr2s", "winwdm": True, "hc": "xhci", "starts": [["install"]]},
    "r9": {"base": "rtm", "winwdm": True, "hc": "xhci", "starts": [["window"]]},
    "r10": {"base": "rtm", "winwdm": True, "hc": "xhci",
            "starts": [["install"], [], ["delrec", "uninstall"], []]},
    "r11": {"base": "rtm", "winwdm": True, "hc": "xhci", "starts": [["list"]]},
    # The release's last round (module docstring): mode4 writes the two values
    # of Services\RdcUsb in SETUP.REG and exports that key in every start.
    "w1": {"base": "osr2", "winwdm": False, "hc": "xhci", "starts": [["install"]]},
    "m2": {"base": "osr2", "winwdm": True, "hc": "xhci", "starts": [["install"], []], "mode4": True},
    # Roadmap task 18.10: the install with Thunderbolt
    # chosen, read from 95\cm\, then the uninstall.
    "t1": {"base": "rtm", "winwdm": True, "hc": "xhci",
           "starts": [["tbinstall"], [], ["uninstall"], []]},
    "h1": {"base": "osr2", "winwdm": True, "hc": "xhci",
           "starts": [["oldinstall"], ["hidfcold"], ["install"], ["hidfcnew"], ["uninstall"], []],
           "wizard": "ret"},
    "u1": {"base": "osr2", "winwdm": True, "hc": "ohci",
           "starts": [["previnstall"], ["netfixture", "upgrade"], []], "wizard": "ret"},
    # Roadmap task 18.8 (design record 0257): a UHCI alone on the first
    # release (r6 is its OHCI), and OSR2's OHCI, whose ids carry
    # PCI\CC_0C0310 (the 0.1.5.0 reading): its Update Device Driver Wizard
    # answered with Enter wherever the rig's look recognises it (its first,
    # Next and Cancel page; later pages are not recognised) in every start, the
    # restart's included, so that the devices behind the controller are
    # installed.
    "r12": {"base": "rtm", "winwdm": True, "hc": "uhci", "starts": [["install"], []]},
    "r15": {"base": "osr2", "winwdm": True, "hc": "ohci", "starts": [["install"], []], "wizard": "ret"},
    "r16": {"base": "osr2", "winwdm": True, "hc": "ohci",
            "starts": [["list", "install"], [], ["uninstall"], []], "wizard": "ret"},
}

# The key both values of leg m2 are read from first (rdcu_hcd_ctl.c,
# hcdReadDwordFrom: Services\RdcUsb, the machine-wide key, before the
# controller's driver key, which the install makes and the set-up start
# cannot name).
RDCUSB_KEY = "HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\RdcUsb"

TOOL = "TOOLS\\RDCUINST\\RDCUINST.EXE"
SWITCHES = {"list": "/list /nopause", "install": "/yes /nopause",
            "tbinstall": "/thunderbolt /yes /nopause",
            "uninstall": "/uninstall /yes /nopause",
            "oldinstall": "/yes /nopause",
            "previnstall": "/thunderbolt /tbnet /yes /nopause",
            "upgrade": "/thunderbolt /yes /nopause"}
SERVICES_KEY = RDCUSB_KEY.rsplit("\\", 1)[0]
ENUM_KEY = r"HKEY_LOCAL_MACHINE\Enum"
NET_ENUM = ENUM_KEY + r"\RDCUCM\TBNET"
NET_CLASS = SERVICES_KEY + r"\Class\Net"
NET_FIXTURE = (
    'REGEDIT4\n\n[%s\\RDCUTEST]\n' % NET_ENUM +
    '"HardwareID"="RDCUCM\\\\TBNET"\n"Driver"="Net\\\\9876"\n"Class"="Net"\n\n'
    '[%s\\9876]\n' % NET_CLASS +
    '"InfPath"="rdcunetw.inf"\n"DevLoader"="*WDMKIT"\n"NTMPDriver"="rdcunet.sys"\n'
)
BOOT_DROP = ["JO.SYS", "AUTOEXEC.BAT", "CONFIG.SYS"]
# The standard VGA with an id, so that the USB keyboard can be bound to its
# console (display=rdvga, as tests/guests/rdcu-9x does): keys sent by QMP's
# sendkey then reach the PS/2 keyboard, which Windows 95 reads, and not the
# USB keyboard, which has no driver before the install.
W95_ARGS = ["-machine", "pc,usb=off", "-cpu", "pentium", "-m", "64", "-vga", "none",
            "-device", "VGA,id=rdvga,addr=0x2", "-rtc", "base=localtime",
            "-net", "none", "-icount", "shift=2", "-display", "none"]


def crlf(text):
    return text.replace("\r\n", "\n").replace("\n", "\r\n").encode("ascii")


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


# ---------------------------------------------------------------- the guest's scripts

def send_bat():
    return "\n".join([
        "@echo off",
        "rem SEND.BAT name file - a file on COM1 between RD LOG lines",
        "if not exist %2 goto none",
        "echo RD LOG-BEGIN %1>COM1",
        "type %2>COM1",
        "echo.>COM1",
        "echo RD LOG-END %1>COM1",
        "goto end",
        ":none",
        "echo RD LOG-MISSING %1 %2>COM1",
        ":end",
    ]) + "\n"


def collect_bat(leg=None):
    """COLLECT.BAT n: what start n left, on COM1. A mode4 leg also sends
    Services\\RdcUsb (RDCUSB_KEY)."""
    out = "C:\\RDC\\OUT"
    lines = ["@echo off", "rem COLLECT.BAT n - the exports and files of start n, on COM1"]
    keys = [("dyn", "\"HKEY_DYN_DATA\\Config Manager\\Enum\""),
            ("pci", "HKEY_LOCAL_MACHINE\\Enum\\PCI"),
            ("cls", "HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\USB"),
            ("vxd", "HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\VxD\\WDMKIT")]
    if leg is not None and LEGS[leg].get("mode4"):
        keys.append(("rdcusb", RDCUSB_KEY))
    if leg == "u1":
        # Export parents so an absent child can be distinguished from a failed export.
        keys += [("enum", ENUM_KEY), ("svc", SERVICES_KEY)]
    for tag, key in keys:
        f = "%s\\%%1%s.REG" % (out, tag.upper())
        lines += ["if exist %s del %s" % (f, f),
                  "start /w C:\\WINDOWS\\REGEDIT.EXE /e %s %s" % (f, key),
                  "call C:\\RDC\\SEND.BAT %%1-%s %s" % (tag, f)]
    for tag, d in (("other", "C:\\WINDOWS\\INF\\OTHER"), ("drivers", "C:\\WINDOWS\\SYSTEM32\\DRIVERS"),
                   ("inf", "C:\\WINDOWS\\INF\\*.INF"), ("winwdm", "C:\\WINDOWS\\WINWDM")):
        f = "%s\\%%1%s.TXT" % (out, tag.upper()[:5])
        lines += ["dir %s%s > %s" % ("/a " if leg == "h1" else "", d, f),
                  "call C:\\RDC\\SEND.BAT %%1-%s %s" % (tag, f)]
    for tag, f in (("rec", "C:\\WINDOWS\\RDCUW95.REC"), ("rec-tmp", "C:\\WINDOWS\\RDCUW95.RE$"),
                   ("rec-bak", "C:\\WINDOWS\\RDCUW95.RE~"), ("dires", "C:\\RDCUDI.RES"),
                   ("dires-win", "C:\\WINDOWS\\RDCUDI.RES")):
        lines.append("call C:\\RDC\\SEND.BAT %%1-%s %s" % (tag, f))
    return "\n".join(lines) + "\n"


def step_lines(n, k, step):
    """The batch lines of step k of start n."""
    out = "C:\\RDC\\OUT"
    name = "%d%s" % (n, step[:3].upper())
    if step == "delrec":
        return ["echo RD STEP %d delrec>COM1" % n,
                "if exist C:\\WINDOWS\\RDCUW95.REC del C:\\WINDOWS\\RDCUW95.REC",
                "if exist C:\\WINDOWS\\RDCUW95.RE$ del C:\\WINDOWS\\RDCUW95.RE$",
                "if exist C:\\WINDOWS\\RDCUW95.RE~ del C:\\WINDOWS\\RDCUW95.RE~"]
    if step == "window":
        return ["echo RD STEP %d window>COM1" % n,
                "cd \\RDC\\PKG",
                "start TOOLS\\RDCUINST\\RDCUWIZ.EXE",
                "C:\\WINDOWS\\COMMAND\\CHOICE.COM /c:y /t:y,60 /n > nul",
                "echo RD WINDOW %d>COM1" % n,
                "C:\\WINDOWS\\COMMAND\\CHOICE.COM /c:y /t:y,30 /n > nul"]
    if step in ("hidfcold", "hidfcnew"):
        # the installed stand-in against the medium's own copy, byte by byte
        there, staged = (("SYSTEM32\\DRIVERS", "PREV") if step == "hidfcold" else ("WINWDM", "PKG"))
        return ["fc /b C:\\WINDOWS\\%s\\hidclass.sys C:\\RDC\\%s\\USBDRV\\HID\\95\\HIDCLASS.SYS > %s\\HFC.TXT"
                % (there, staged, out),
                "call C:\\RDC\\SEND.BAT %d-hidfc %s\\HFC.TXT" % (n, out)]
    if step == "netfixture":
        # The rig has no Thunderbolt NHI, so no network PDO appears by itself.
        return [r"start /w C:\WINDOWS\REGEDIT.EXE /s C:\RDC\TBNET.REG",
                r"call C:\RDC\COLLECT.BAT B"]
    lab = "x%d_%d" % (n, k)
    lines = ["echo RD STEP %d %s>COM1" % (n, step),
             "C:",
             "cd \\RDC\\" + ("PREV" if step in ("oldinstall", "previnstall") else "PKG"),
             "%s /dir 98-me %s /log %s\\%s.LOG > %s\\%s.TXT" % (TOOL, SWITCHES[step], out, name, out, name)]
    for code in range(9, -1, -1):
        lines += ["if errorlevel %d echo RD EXIT %d %s %d>COM1" % (code, n, step, code),
                  "if errorlevel %d goto %s" % (code, lab)]
    lines += [":" + lab,
              "call C:\\RDC\\SEND.BAT %d-%s-text %s\\%s.TXT" % (n, step, out, name),
              "call C:\\RDC\\SEND.BAT %d-%s-log %s\\%s.LOG" % (n, step, out, name)]
    return lines


def go_bat(leg):
    """GO.BAT: run under the Run key at each start; the first start whose
    marker C:\\RDC\\Sn.DON is not there is run, then Windows is shut down."""
    starts = LEGS[leg]["starts"]
    lines = ["@echo off", "rem GO.BAT - leg %s of tests/guests/installer/inst_w95.py" % leg,
             "if not exist C:\\RDC\\OUT\\NUL md C:\\RDC\\OUT"]
    for n in range(1, len(starts) + 1):
        lines.append("if not exist C:\\RDC\\S%d.DON goto s%d" % (n, n))
    lines += ["echo RD AFTER %s>COM1" % leg, "goto end"]
    for n, steps in enumerate(starts, 1):
        lines += [":s%d" % n, "echo RD START %d begin %s>COM1" % (n, leg),
                  "ver>C:\\RDC\\OUT\\VER.TXT", "call C:\\RDC\\SEND.BAT %d-ver C:\\RDC\\OUT\\VER.TXT" % n]
        for k, s in enumerate(steps):
            lines += step_lines(n, k, s)
        lines += ["call C:\\RDC\\COLLECT.BAT %d" % n,
                  "echo done>C:\\RDC\\S%d.DON" % n,
                  "echo RD START %d end %s>COM1" % (n, leg),
                  "start C:\\WINDOWS\\RUNDLL.EXE USER.EXE,ExitWindows",
                  "goto end"]
    lines.append(":end")
    return "\n".join(lines) + "\n"


def setup_reg(winwdm, mode4=False, version=None):
    lines = ["REGEDIT4", "",
             "[HKEY_LOCAL_MACHINE\\Software\\Microsoft\\Windows\\CurrentVersion\\Run]",
             "\"RdcInstW95\"=\"C:\\\\WINDOWS\\\\COMMAND.COM /c C:\\\\RDC\\\\GO.BAT\"", ""]
    if winwdm:
        # As rdc-winwdm's installer registers WINWDM.386 (its src/installer/
        # desktop.nsi), and as tests/guests/winwdm-usbd registers it. The
        # version is the given kit's own: Setup asks for one of 1.7 or later
        # (design record 0054, section 9), and the rig does not guess it.
        lines += ["[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\VxD\\WDMKIT]",
                  "\"StaticVxD\"=\"C:\\\\WINDOWS\\\\WINWDM\\\\WINWDM.386\"", "",
                  "[HKEY_LOCAL_MACHINE\\Software\\Microsoft\\Windows\\CurrentVersion"
                  "\\Uninstall\\WdmKit]", "\"DisplayVersion\"=\"%s\"" % version, ""]
    if mode4:
        # Leg m2: the 4 (docs/using's RdcUsbInterruptMode) and the log ring
        # to the debugger, which WINWDM.386 writes to port 0xE9
        # (rdcu_hcd_log.c, hcdLogEmit and HcdDbgEmit).
        lines += ["[%s]" % RDCUSB_KEY,
                  "\"RdcUsbInterruptMode\"=dword:00000004",
                  "\"RdcUsbLogDebugView\"=dword:00000001", ""]
    return "\n".join(lines) + "\n"


def c_autoexec(mode4=False):
    """C:\\AUTOEXEC.BAT the set-up start leaves: at the first start from the
    disk, before Windows loads, the disk's own MS-DOS (7.0 on the first
    release, whose real-mode REGEDIT refuses the boot floppy's 7.1:
    "Incorrect MS-DOS version") imports SETUP.REG and sends back on COM1
    what the import left; at later starts it does nothing. The base's own
    AUTOEXEC.BAT is "@ECHO OFF". A mode4 leg also sends Services\\RdcUsb."""
    # run from C:\\WINDOWS with names relative to it, so that each command
    # line's arguments stay within real-mode MS-DOS's 127 characters
    rr = "REGEDIT /L:SYSTEM.DAT /R:USER.DAT"
    back = []
    if mode4:
        back = [rr + " /E \\RDC\\OUT\\RDCUSB.REG " + RDCUSB_KEY,
                "ECHO RD LOG-BEGIN 0-reg-rdcusb>COM1", "TYPE C:\\RDC\\OUT\\RDCUSB.REG>COM1",
                "ECHO RD LOG-END 0-reg-rdcusb>COM1"]
    return "\n".join([
        "@ECHO OFF",
        "IF EXIST C:\\RDC\\REG.DON GOTO end",
        "ECHO RD REG import>COM1",
        "C:", "CD \\WINDOWS",
        rr + " \\RDC\\SETUP.REG",
        rr + " /E \\RDC\\OUT\\RUN.REG HKEY_LOCAL_MACHINE\\Software\\Microsoft\\Windows\\CurrentVersion\\Run",
        "ECHO RD LOG-BEGIN 0-reg-run>COM1", "TYPE C:\\RDC\\OUT\\RUN.REG>COM1", "ECHO RD LOG-END 0-reg-run>COM1",
        rr + " /E \\RDC\\OUT\\WDMKIT.REG HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\VxD\\WDMKIT",
        "ECHO RD LOG-BEGIN 0-reg-wdmkit>COM1", "TYPE C:\\RDC\\OUT\\WDMKIT.REG>COM1",
        "ECHO RD LOG-END 0-reg-wdmkit>COM1"] + back + [
        "CD \\", "ECHO done>C:\\RDC\\REG.DON",
        ":end",
    ]) + "\n"


def autoexec(leg, dirs):
    lines = ["@ECHO OFF", "C:", "ECHO ##SETUP %s## > COM1" % leg,
             "MD C:\\RDC", "MD C:\\RDC\\OUT", "COPY D:\\RDC\\*.* C:\\RDC"]
    for d in dirs:
        lines += ["MD C:\\RDC\\%s" % d, "COPY D:\\RDC\\%s\\*.* C:\\RDC\\%s" % (d, d)]
    if LEGS[leg]["winwdm"]:
        lines += ["MD C:\\WINDOWS\\WINWDM", "COPY D:\\WINWDM.386 C:\\WINDOWS\\WINWDM\\WINWDM.386"]
    lines += ["COPY C:\\RDC\\CAUTO.BAT C:\\AUTOEXEC.BAT",
              "TYPE C:\\AUTOEXEC.BAT > COM1",
              "DIR /S C:\\RDC > COM1",
              "DIR C:\\WINDOWS\\WINWDM > COM1",
              "ECHO ##DONE## > COM1"]
    return "\n".join(lines) + "\n"


def medium_subs(pkg, previous=False):
    """The package folders the medium carries: tools\\rdcuinst, 95\\, the
    connection manager's 95\\cm\\
    (roadmap task 18.10) where the package has them, and the class folders
    USBDRV\\<class>\\95\\ (design record 0053, section 11; maintainers: "95\\
    and nt3-4\\ (Recommended)")."""
    subs = ["tools\\rdcuinst", "95"]
    if os.path.isdir(os.path.join(pkg, "95", "cm")):
        subs.append("95\\cm")
    if previous:
        subs.append("95\\cm\\tbnet")
    usbdrv = os.path.join(pkg, "USBDRV")
    if os.path.isdir(usbdrv):
        for cls in sorted(os.listdir(usbdrv)):
            if os.path.isdir(os.path.join(usbdrv, cls, "95")):
                subs.append("USBDRV\\%s\\95" % cls)
    return subs


def medium_dirs(subs, root="PKG"):
    """The medium's folders under RDC, each once, parents first: what the
    set-up start makes on C:\\RDC (autoexec)."""
    dirs = [root]
    for sub in subs:
        parts = sub.upper().split("\\")
        for i in range(len(parts)):
            p = root + "\\" + "\\".join(parts[:i + 1])
            if p not in dirs:
                dirs.append(p)
    return dirs


def require_tbnet(pkg, family):
    for name in ("rdcunetw.inf", "rdcunet.sys"):
        path = os.path.join(pkg, family, "cm", "tbnet", name)
        if not os.path.isfile(path):
            raise SystemExit("--prev-pkg lacks %s (use the unpacked earlier release with binaries)" % path)


def stage_package(pkg, pkgdst, subs, hashes, prefix="", window=False):
    for sub in subs:
        src = os.path.join(pkg, *sub.split("\\"))
        if not os.path.isdir(src):
            raise SystemExit("package %s lacks %s" % (pkg, sub))
        dst = os.path.join(pkgdst, sub.upper())
        os.makedirs(dst)
        for f in sorted(os.listdir(src)):
            s = os.path.join(src, f)
            if os.path.isfile(s):
                if len(f.split(".")[0]) > 8:
                    raise SystemExit("%s: not an 8.3 name" % s)
                shutil.copyfile(s, os.path.join(dst, f.upper()))
                hashes[prefix + "%s\\%s" % (sub, f)] = sha256(s)
    for f in ("RDCUINST.EXE", "RDCUDI.EXE") + (("RDCUWIZ.EXE",) if window else ()):
        if not os.path.isfile(os.path.join(pkgdst, "TOOLS", "RDCUINST", f)):
            raise SystemExit("package %s lacks tools\\rdcuinst\\%s" % (pkg, f))


def media(a, leg, run):
    """The medium folder (D: in the set-up start) and the boot floppy copy.
    Returns (medium, floppy, {name: sha256})."""
    if LEGS[leg]["winwdm"] and not re.fullmatch(r"[0-9]+(\.[0-9]+)+", a.winwdm_version or ""):
        raise SystemExit("leg %s needs --winwdm-version, the version of the kit --winwdm comes from" % leg)
    m = os.path.join(run, "medium")
    rdc = os.path.join(m, "RDC")
    os.makedirs(rdc)
    hashes = {}
    pkgdst = os.path.join(rdc, "PKG")
    subs = medium_subs(a.pkg)
    dirs = medium_dirs(subs)
    stage_package(a.pkg, pkgdst, subs, hashes, window="window" in sum(LEGS[leg]["starts"], []))
    if leg == "u1":
        prev = getattr(a, "prev_pkg", None)
        if not prev:
            raise SystemExit("u1 needs --prev-pkg DIR (unpacked earlier release with binaries)")
        require_tbnet(prev, "95")
        prev_subs = medium_subs(prev, previous=True)
        stage_package(prev, os.path.join(rdc, "PREV"), prev_subs, hashes, prefix="PREV\\")
        dirs += medium_dirs(prev_subs, "PREV")
        with open(os.path.join(rdc, "TBNET.REG"), "wb") as f:
            f.write(crlf(NET_FIXTURE))
    if leg == "h1":
        prev = getattr(a, "prev_pkg", None)
        if not prev:
            raise SystemExit("h1 needs --prev-pkg DIR (unpacked earlier release with binaries)")
        prev_subs = medium_subs(prev)
        stage_package(prev, os.path.join(rdc, "PREV"), prev_subs, hashes, prefix="PREV\\")
        dirs += medium_dirs(prev_subs, "PREV")
    shutil.copyfile(a.install_bat, os.path.join(pkgdst, "INSTALL.BAT"))
    hashes["INSTALL.BAT"] = sha256(a.install_bat)
    mode4 = bool(LEGS[leg].get("mode4"))
    for name, text in (("GO.BAT", go_bat(leg)), ("COLLECT.BAT", collect_bat(leg)), ("SEND.BAT", send_bat()),
                       ("CAUTO.BAT", c_autoexec(mode4)),
                       ("SETUP.REG", setup_reg(LEGS[leg]["winwdm"], mode4, a.winwdm_version))):
        with open(os.path.join(rdc, name), "wb") as f:
            f.write(crlf(text))
    if LEGS[leg]["winwdm"]:
        if not a.winwdm or not os.path.isfile(a.winwdm):
            raise SystemExit("leg %s needs --winwdm (WINWDM.386)" % leg)
        shutil.copyfile(a.winwdm, os.path.join(m, "WINWDM.386"))
        hashes["WINWDM.386"] = sha256(a.winwdm)
    fs = ww.Fat12(open(a.boot, "rb").read())
    for n in BOOT_DROP:
        fs.delete(n)
    fs.add("AUTOEXEC.BAT", crlf(autoexec(leg, dirs)))
    fs.add("CONFIG.SYS", crlf("FILES=30\n"))
    fl = os.path.join(run, "boot-a.img")
    with open(fl, "wb") as f:
        f.write(fs.img)
    return m, fl, hashes


def stick(a, run):
    """A small FAT16 stick image, made by qemu-img from a folder."""
    src = os.path.join(run, "stick-src")
    os.makedirs(src)
    with open(os.path.join(src, "RDSTICK.TXT"), "wb") as f:
        f.write(crlf("RDC stick of inst_w95.py\n"))
    img = os.path.join(run, "stick.qcow2")
    subprocess.run([ww.qemu_img_for(a.qemu), "convert", "-f", "vvfat", "-O", "qcow2", "fat:16:" + src, img],
                   check=True, capture_output=True)
    return img


# ---------------------------------------------------------------- the run

# Windows 95's New Hardware Found box as the first reading's screen shows it
# (640 x 480, the standard VGA's palette): its title bar, colour (0, 0, 168),
# whole on rows 108 and 125 from x 131 to 514, and the desktop's colour
# (87, 168, 168) left of it.
BOX_BAR = (0, 0, 168)
BOX_ROWS = (108, 125)
BOX_SPAN = (131, 514)
DESKTOP = (87, 168, 168)


def read_ppm(path):
    """A binary PPM (P6, maximum 255): (width, height, RGB bytes); ValueError
    for anything else or a file cut short."""
    with open(path, "rb") as f:
        data = f.read()
    fields = []
    i = 0
    while len(fields) < 4:
        while i < len(data) and data[i:i + 1].isspace():
            i += 1
        j = i
        while j < len(data) and not data[j:j + 1].isspace():
            j += 1
        if j == i or j >= len(data):
            raise ValueError("%s: PPM header cut short" % path)
        fields.append(data[i:j])
        i = j
    if fields[0] != b"P6" or fields[3] != b"255" or not fields[1].isdigit() or not fields[2].isdigit():
        raise ValueError("%s: not a P6 PPM of maximum 255" % path)
    w, h = int(fields[1]), int(fields[2])
    rgb = data[i + 1:i + 1 + w * h * 3]
    if len(rgb) != w * h * 3:
        raise ValueError("%s: %d bytes of pixels, %d expected" % (path, len(rgb), w * h * 3))
    return w, h, rgb


def region_hash(w, rgb, rows, xs):
    """SHA-256 of the pixels of rows rows[0]..rows[1], columns xs[0]..xs[1]."""
    hh = hashlib.sha256()
    for y in range(rows[0], rows[1] + 1):
        hh.update(rgb[(y * w + xs[0]) * 3:(y * w + xs[1] + 1) * 3])
    return hh.hexdigest()


# The box's fingerprint, measured on the first reading's screen: the title
# bar with its text "New Hardware Found" and its two buttons, and the line
# of the choice "Do not install a driver (Windows will not prompt you
# again)" with its radio button.
BOX_MARKS = {((108, 125), (131, 514)): "249826293b2a98e947338c5ce8693b8247d45df48dd9eba8835264c6e4998793",
             ((264, 280), (140, 439)): "18d77eaf0ea1e13f548bbca55ed9c5339093c2e0c84297c008d635c1de95a730"}


def is_box(w, h, rgb, marks=None):
    """The screen holds the New Hardware Found box where and as the first
    reading's screen shows it: its title bar's place and colour, the
    desktop beside it, and its fingerprint (BOX_MARKS) pixel for pixel."""
    if (w, h) != (640, 480) or len(rgb) != w * h * 3:
        return False
    px = lambda x, y: tuple(rgb[(y * w + x) * 3:(y * w + x) * 3 + 3])
    for y in BOX_ROWS:
        if px(BOX_SPAN[0], y) != BOX_BAR or px(BOX_SPAN[1], y) != BOX_BAR or \
                px(BOX_SPAN[0] - 3, y) == BOX_BAR or px(BOX_SPAN[1] + 3, y) == BOX_BAR:
            return False
    if px(10, 300) != DESKTOP or px(100, 116) != DESKTOP:
        return False
    return all(region_hash(w, rgb, rows, xs) == want for (rows, xs), want in (marks or BOX_MARKS).items())


# OSR2 shows its Update Device Driver Wizard for such a controller instead.
# In the first position (640 x 480), its title bar is colour (0, 0, 168)
# from x 25 to 459 on rows 25 and 42. Cascaded windows move down and right
# by 22 pixels per step. The title bar fingerprint is shared by pages with
# Next and Finish buttons.
WIZ_ROWS = (25, 42)
WIZ_SPAN = (25, 459)
WIZ_OFFSETS = (0, 22, 44)
WIZ_MARKS = {(WIZ_ROWS, WIZ_SPAN): "14a4909d549918fe877920def86ae1d318613e0f412410d224e91234099fd921"}


# The flat top of the picture panel is desktop teal (87, 168, 168).
# Include both edges so a bare patch of desktop cannot match the strip.
WIZ_PANEL_ROWS = (56, 75)
WIZ_PANEL_LEFT = 36
WIZ_PANEL_ROW = bytes((135, 136, 143)) + bytes(DESKTOP) * 118 + bytes((255, 255, 255))


def is_wizard(w, h, rgb, marks=None):
    """Match OSR2's wizard by its title bar, picture panel and nearby desktop.

    Check the first position and two diagonal cascade steps. Caller-supplied
    marks replace WIZ_MARKS and shift with the bar at each position.
    """
    if (w, h) != (640, 480) or len(rgb) != w * h * 3:
        return False
    px = lambda x, y: tuple(rgb[(y * w + x) * 3:(y * w + x) * 3 + 3])
    if px(10, 400) != DESKTOP or px(600, 400) != DESKTOP:
        return False
    if marks is None:
        marks = WIZ_MARKS
    for d in WIZ_OFFSETS:
        top, bottom = WIZ_ROWS[0] + d, WIZ_ROWS[1] + d
        left, right = WIZ_SPAN[0] + d, WIZ_SPAN[1] + d
        if not all(px(left, y) == BOX_BAR and px(right, y) == BOX_BAR and
                   px(left - 3, y) != BOX_BAR and px(right + 3, y) != BOX_BAR
                   for y in (top, bottom)):
            continue
        panel_left = WIZ_PANEL_LEFT + d
        first_row = ((WIZ_PANEL_ROWS[0] + d) * w + panel_left) * 3
        last_row = ((WIZ_PANEL_ROWS[1] + d) * w + panel_left) * 3
        if any(rgb[i:i + len(WIZ_PANEL_ROW)] != WIZ_PANEL_ROW
               for i in range(first_row, last_row + 1, w * 3)):
            continue
        if all(region_hash(w, rgb, (y0 + d, y1 + d), (x0 + d, x1 + d)) == want
               for ((y0, y1), (x0, x1)), want in marks.items()):
            return True
    return False


def answer_box(g, run, label, serial, wizard="esc"):
    """Windows 95's own New Hardware Found box for a controller with no
    driver holds a start before the Run key's GO.BAT. Where the screen holds
    it (is_box) and GO.BAT has not begun, it is answered as a user without a
    driver for it does: Alt+D ("Do not install a driver"), Enter. OSR2's
    Update Device Driver Wizard (is_wizard) is recognized by its title bar
    and picture panel at the first or either cascaded position. It is
    cancelled (Esc), or answered with Enter for Next or Finish where the
    leg says so (wizard "ret").
    Every look, each key sent and any failure is in host.log, the screen
    kept."""
    if b"RD START" in open(serial, "rb").read():
        return
    ppm = os.path.join(run, "%s-look.ppm" % label)
    try:
        g.q.cmd("screendump", filename=ppm)
        time.sleep(0.5)
        screen = read_ppm(ppm)
        box = is_box(*screen)
        wiz = not box and is_wizard(*screen)
    except Exception as e:
        ww.say(run, "%s: the screen could not be read for the New Hardware Found box: %s" % (label, e))
        return
    finally:
        try:
            os.remove(ppm)
        except OSError:
            pass
    shot = os.path.join(run, "%s-look-%d.png" % (label, int(time.time())))
    g.shot(shot)
    if not box and not wiz:
        ww.say(run, "%s: no New Hardware Found box or Update Device Driver Wizard on the screen (%s); no key sent"
               % (label, os.path.basename(shot)))
        return
    if b"RD START" in open(serial, "rb").read():
        ww.say(run, "%s: GO.BAT began; no key sent" % label)
        return
    if box:
        ww.say(run, "%s: the New Hardware Found box on the screen (%s): keys Alt+D, Enter"
               % (label, os.path.basename(shot)))
        keys = ("alt-d", "ret")
    else:
        ww.say(run, "%s: the Update Device Driver Wizard on the screen (%s): key %s"
               % (label, os.path.basename(shot), "Enter (Next)" if wizard == "ret" else "Esc (Cancel)"))
        keys = (wizard,)
    for k in keys:
        try:
            g.q.key(k, 1)
            ww.say(run, "%s: key %s sent" % (label, k))
        except Exception as e:
            ww.say(run, "%s: key %s NOT sent: %s" % (label, k, e))
            return


def answer_scandisk(g, run, label, serial):
    """Start ScanDisk only on the DOS prompt seen after an unclean shutdown."""
    ppm = os.path.join(run, "%s-scandisk.ppm" % label)
    try:
        g.q.cmd("screendump", filename=ppm)
        w, h, rgb = read_ppm(ppm)
        # The "Press any key to run ScanDisk" line, without the blinking cursor.
        if (w, h) != (720, 400) or region_hash(w, rgb, (112, 127), (207, 636)) != \
                "fb9f00b2d73c5bc53ef73e654797e09ce2b05404503203d35a455fa69ceb56ce":
            return
        with open(serial, "rb") as log:
            if b"RD START" in log.read():
                return
        g.q.key("ret")
        ww.say(run, "%s: ScanDisk prompt on the screen: Enter sent" % label)
    except Exception as e:
        ww.say(run, "%s: ScanDisk prompt check failed: %s" % (label, e))
    finally:
        try:
            os.remove(ppm)
        except OSError:
            pass


def hmp_dump(g, run, label):
    """diag-w95-reinstall-freeze: at a start's limit, with the guest still
    running, what QEMU says of the OHCI's BAR, of who decodes its range,
    of the CPU and of the bytes there. Read only; written to
    <label>-hmp.txt."""
    cmds = ["info pci", "info mtree -f", "info registers",
            "xp /64wx 0x03fdf000", "xp /16wx 0xfebf1000"]
    with open(os.path.join(run, "%s-hmp.txt" % label), "w") as f:
        for c in cmds:
            try:
                r = g.q.cmd("human-monitor-command", **{"command-line": c})
                text = r.get("return", r) if isinstance(r, dict) else r
            except Exception as e:
                text = "failed: %r" % (e,)
            f.write("==== %s\n%s\n" % (c, text))


def boot(a, run, label, args, limit, done, shots=True, answer=False):
    """One start; ends at done(serial) and the guest's own power-off (or
    120 s after done), or at limit. Returns 'done', 'stopped' or 'limit'.
    On Windows starts, send Enter every 15 s after the end line to accept
    the shutdown dialog. Before GO.BAT begins, look for the DOS ScanDisk
    prompt from 150 s into the start and at most once a minute. Match the
    prompt's pixels before sending Enter. With answer, also call answer_box
    on its existing schedule ("esc" or "ret", or True for "esc")."""
    serial = os.path.join(run, "%s-serial.log" % label)
    debug = os.path.join(run, "%s-debugcon.log" % label)
    for f in (serial, debug):
        open(f, "wb").close()
    g = ww.Guest(a.qemu, W95_ARGS + args + ["-serial", "file:" + serial, "-debugcon", "file:" + debug],
                 run, a.port, label)
    t0 = time.time()
    seen = None
    state = "limit"
    n = 0
    next_try = t0 + 150
    next_enter = None
    try:
        while time.time() - t0 < limit:
            time.sleep(3)
            ended = g.p.poll() is not None
            # the serial log read before the process's end is judged, so an
            # end line written just before QEMU ended counts
            if seen is None:
                with open(serial, "rb") as log:
                    data = log.read()
                if done(data):
                    seen = time.time()
                    next_enter = seen + 15
            if ended:
                state = "done" if seen is not None else "stopped"
                break
            if label == "setup" and time.time() - t0 > 20 and int(time.time() - t0) % 15 < 3:
                try:
                    g.q.key("ret")       # a DOS prompt such as "press any key"
                except Exception:
                    pass
            if label != "setup" and seen is not None and time.time() >= next_enter:
                next_enter = time.time() + 15
                try:
                    g.q.key("ret")
                except Exception:
                    pass
            if seen is None and time.time() >= next_try:
                next_try = time.time() + 60
                if label != "setup" and b"RD START" not in data:
                    answer_scandisk(g, run, label, serial)
                if answer:
                    answer_box(g, run, label, serial, answer if isinstance(answer, str) else "esc")
            if shots and int(time.time() - t0) // 60 > n:
                n += 1
                g.shot(os.path.join(run, "%s-%03d.png" % (label, n)))
            if seen is not None and not os.path.exists(os.path.join(run, "%s-end.png" % label)):
                g.shot(os.path.join(run, "%s-end.png" % label))
            if seen is not None and time.time() - seen > 120:
                state = "done"
                break
        if g.p.poll() is None:
            g.shot(os.path.join(run, "%s-final.png" % label))
            if state == "limit":
                hmp_dump(g, run, label)
    finally:
        g.quit()
    ww.say(run, "%s start: %.0f s, %s%s" % (label, time.time() - t0, state,
                                            ", end line seen" if seen is not None else ", no end line"))
    return state


def go(a):
    leg = a.leg
    run = os.path.abspath(a.run)
    if os.path.exists(run) and os.listdir(run):
        raise SystemExit("%s is not empty: a reading starts from a new folder" % run)
    os.makedirs(run, exist_ok=True)
    m, fl, hashes = media(a, leg, run)
    st = stick(a, run)
    disk = os.path.join(run, "disk.qcow2")
    ww.overlay(ww.qemu_img_for(a.qemu), a.base, disk)
    ww.say(run, "leg %s: overlay on %s" % (leg, a.base))
    drive = ["-drive", "file=%s,format=qcow2,if=ide,index=0" % disk]
    rc = 0
    try:
        r = boot(a, run, "setup", drive + [
            "-drive", "if=none,id=md0,format=raw,snapshot=on,file=fat:16:" + m,
            "-device", "ide-hd,drive=md0,bus=ide.0,unit=1",
            "-drive", "file=%s,format=raw,if=floppy,index=0" % fl, "-boot", "a"],
            600, lambda s: b"##DONE##" in s, shots=False)
        if r != "done":
            ww.say(run, "the set-up start did not end with ##DONE##")
            return 2, hashes
        devs = list(CONTROLLERS[LEGS[leg]["hc"]]) + [
            "-device", "usb-kbd,bus=hc.0,port=1,display=rdvga",
            "-drive", "if=none,id=stk,format=qcow2,file=" + st,
            "-device", "usb-storage,bus=hc.0,port=2,drive=stk,removable=on,serial=RDSTICK0001"]
        for n in range(1, len(LEGS[leg]["starts"]) + 1):
            mark = ("RD START %d end" % n).encode()
            # no answer in a start after an install: a box there (the
            # root hub's, say) is what the reading is to show
            after_install = n > 1 and any(s in ("install", "tbinstall", "oldinstall", "previnstall", "upgrade") for s in LEGS[leg]["starts"][n - 2]) \
                and "wizard" not in LEGS[leg]
            r = boot(a, run, "start%d" % n, drive + ["-boot", "c"] + devs, a.seconds,
                     lambda s, mark=mark: mark in s,
                     answer=False if after_install else LEGS[leg].get("wizard", "esc"))
            if r == "stopped":
                ww.say(run, "start %d: QEMU ended before the end line" % n)
                return 3, hashes
            if r != "done":
                ww.say(run, "start %d: no end line within %d s" % (n, a.seconds))
                return 2, hashes
        return rc, hashes
    finally:
        for f in (disk, st):
            try:
                os.remove(f)
            except OSError:
                pass


# ---------------------------------------------------------------- reading the logs

def blocks(text):
    """{name: text} of the RD LOG blocks of a serial log; missing ones as None."""
    out = {}
    cur = None
    buf = []
    for raw in text.replace("\x00", "").split("\n"):
        line = raw.rstrip("\r")
        if line.startswith("RD LOG-BEGIN "):
            cur = line.split(" ", 2)[2].strip()
            buf = []
        elif line.startswith("RD LOG-END ") and cur is not None:
            # only the block's own end closes it whole; another's end
            # means it was cut, and it is dropped
            if line.split(" ", 2)[2].strip() == cur:
                out[cur] = "\n".join(buf)
            cur = None
        elif line.startswith("RD LOG-MISSING "):
            out[line.split(" ")[2]] = None
        elif cur is not None:
            buf.append(line)
    return out


def reg_keys(text):
    """[(key, {value name: (kind, raw)})] of a REGEDIT4 export; kind 'sz',
    'hex' (with its bytes) or 'dword'. Continuation lines joined."""
    keys = []
    cur = None
    lines = (text or "").replace("\r", "").split("\n")
    joined = []
    for l in lines:
        if joined and joined[-1].endswith("\\") and (l.startswith("  ") or not l.startswith(("[", "\"", "@"))):
            joined[-1] = joined[-1][:-1] + l.strip()
        else:
            joined.append(l)
    for l in joined:
        if l.startswith("[") and l.endswith("]"):
            cur = (l[1:-1], {})
            keys.append(cur)
        elif cur is not None and (l.startswith("\"") or l.startswith("@")):
            mo = re.match(r'^(@|"((?:[^"\\]|\\.)*)")=(.*)$', l)
            if not mo:
                continue
            name = "@" if mo.group(1) == "@" else mo.group(2).replace("\\\\", "\\")
            v = mo.group(3)
            if v.startswith("\""):
                cur[1][name] = ("sz", v[1:-1].replace("\\\\", "\\"))
            elif v.startswith("hex:") or v.startswith("hex("):
                # hex: is REG_BINARY; hex(n): keeps its type n (7 a
                # multi-string, 2 an expandable string)
                kind = "hex" if v.startswith("hex:") else "hex(%s)" % v[4:v.index(")")]
                hx = v.split(":", 1)[1]
                cur[1][name] = (kind, bytes(int(x, 16) for x in hx.split(",") if x.strip()))
            elif v.startswith("dword:"):
                cur[1][name] = ("dword", int(v[6:], 16))
    return keys


def value_text(v):
    """A value as text; a multi-string's (or a binary string's) entries
    joined with commas, none dropped."""
    if v is None:
        return None
    kind, raw = v
    if kind == "sz":
        return raw
    if kind.startswith("hex"):
        return ",".join(p.decode("latin-1") for p in raw.split(b"\0") if p)
    return str(raw)


def four_bytes(v):
    """A REG_BINARY of exactly four bytes, as its number; None otherwise."""
    if v is None or v[0] != "hex" or len(v[1]) != 4:
        return None
    return int.from_bytes(v[1], "little")


def facts(b, n):
    """Question 1328's facts from start n's exports: each PCI devnode of
    HKEY_DYN_DATA with its Status and Problem as exported (type, bytes,
    value), and the qemu-xhci entry's ids, with whether PCI\\CC_0C0330 is
    among its CompatibleIDs."""
    f = {"devnodes": [], "xhci": None}
    for key, vals in reg_keys(b.get("%d-dyn" % n)):
        hw = value_text(vals.get("HardWareKey"))
        if not hw or not hw.upper().startswith("PCI\\"):
            continue
        d = {"key": key.split("\\")[-1], "HardWareKey": hw, "HardWareKey_kind": vals["HardWareKey"][0]}
        for name in ("Status", "Problem"):
            v = vals.get(name)
            d[name] = None if v is None else {
                "kind": v[0], "bytes": len(v[1]) if v[0].startswith("hex") else None,
                "value": ("0x%08X" % four_bytes(v)) if four_bytes(v) is not None else repr(v[1])}
        f["devnodes"].append(d)
    for key, vals in reg_keys(b.get("%d-pci" % n)):
        if key.upper().startswith(("HKEY_LOCAL_MACHINE\\ENUM\\" + XHCI).upper()) and key.count("\\") == 4:
            compat = value_text(vals.get("CompatibleIDs"))
            f["xhci"] = {"key": key, "HardwareID": value_text(vals.get("HardwareID")),
                         "HardwareID_kind": vals.get("HardwareID", (None,))[0],
                         "CompatibleIDs": compat,
                         "CompatibleIDs_kind": vals.get("CompatibleIDs", (None,))[0],
                         "cc_0c0330": compat is not None and "PCI\\CC_0C0330" in
                         [x.strip().upper() for x in compat.split(",")],
                         "Driver": value_text(vals.get("Driver")),
                         "Class": value_text(vals.get("Class"))}
    return f


# The start of a line of the console's text or of its log, whose lines the
# engine starts with the time ("[02:08:20.220] ", as the readings' logs show).
LOGLINE = r"^(?:\[\d\d:\d\d:\d\d\.\d\d\d\] )?"
# The helper's own result line of an install job and of a remove job: the
# word alone at the end of a RESULT line, not the same word in a sentence.
RESULT_INSTALLED = LOGLINE + r"RESULT installed(-restart)?\s*$"
RESULT_REMOVED = LOGLINE + r"RESULT removed(-restart)?\s*$"


def _has(text, pattern):
    return text is not None and re.search(pattern, text, re.I | re.M) is not None


def exit_of(serial, n, step):
    mo = re.search(r"^RD EXIT %d %s (\d)" % (n, step), serial, re.M)
    return int(mo.group(1)) if mo else None


def gone(b, name):
    """The guest said the file is not there (RD LOG-MISSING): an absent or
    cut block is not taken as that."""
    return name in b and b[name] is None


def lacks(b, name, pattern):
    """A listing that arrived whole and holds no line of pattern."""
    t = b.get(name)
    return t is not None and not _has(t, pattern)


def text_of(b, n, step):
    return "\n".join(t for t in (b.get("%d-%s-text" % (n, step)), b.get("%d-%s-log" % (n, step))) if t)


def flat(t):
    """The text with each run of spaces and line ends made one space: the
    installer wraps a message at 79 columns."""
    return " ".join(t.split())


def ctl_line(vendev, kind, model):
    """The route's controller line of the log (rdcu_inst_w95w.c,
    types_read) for a controller of those PCI ids, its type and model."""
    return LOGLINE + r"w95: controller PCI\\%s\\\S*: %s, .*, model %d\s*$" % (vendev, kind, model)


def job_id(part):
    """The devnode id, upper case, of an install job of rdcuehcw.inf, from
    its "JOB install <id> <inf>" line (the INF by its file name, whatever
    its folder); None for another job or a job of another INF."""
    m = re.match(r"JOB install (\S+) (\S.*?)\s*$", part, re.M)
    if not m or re.split(r"[\\/]", m.group(2))[-1].upper() != "RDCUEHCW.INF":
        return None
    return m.group(1).upper()


def class_jobs(t, hc):
    """The devnode ids of the helper's install jobs of rdcuehcw.inf in t
    (each from its "JOB install <id> <inf>" line to the next JOB line) that
    hold a successful CALL DiBuildCompatDrvList and, after it (the helper
    builds the class list only where the compatible list came back empty),
    a successful CALL DiBuildClassDrvList of the type hc's class-code
    model, and a DRIVER line selecting that model's node (its description),
    upper case."""
    found = set()
    parts = re.split(LOGLINE + r"(?=JOB )", t or "", flags=re.M)
    for part in parts:
        m = job_id(part)
        if m and re.search(LOGLINE + r"CALL DiBuildCompatDrvList 0\s*$[\s\S]*" + LOGLINE +
                           r"CALL DiBuildClassDrvList %s 0\s*$" % CLASS_IDS[hc], part, re.M) and \
                re.search(LOGLINE + r'DRIVER RDCUEHCW\.INF Ehci\.Dev "%s"' % re.escape(CLASS_DESCS[hc]),
                          part, re.M | re.I) and \
                re.search(RESULT_INSTALLED, part, re.M) and not re.search(LOGLINE + r"RESULT (?!installed)", part, re.M):
            found.add(m)
    return found


def compat_jobs(t, desc):
    """The devnode ids of the helper's install jobs of rdcuehcw.inf in t that took Windows'
    own match: a successful CALL DiBuildCompatDrvList, the DRIVER line of
    rdcuehcw.inf's model of that description, a successful result, and no
    class list built; upper case."""
    found = set()
    for part in re.split(LOGLINE + r"(?=JOB )", t or "", flags=re.M):
        m = job_id(part)
        if m and re.search(LOGLINE + r"CALL DiBuildCompatDrvList 0\s*$", part, re.M) and \
                re.search(LOGLINE + r'DRIVER RDCUEHCW\.INF Ehci\.Dev "%s"' % re.escape(desc), part, re.M | re.I) and \
                re.search(RESULT_INSTALLED, part, re.M) and not re.search(LOGLINE + r"RESULT (?!installed)", part, re.M) and \
                "DiBuildClassDrvList" not in part:
            found.add(m)
    return found


def route_checks(leg, t):
    """Design record 0257 over an install start's console text and log t:
    which route each leg's controllers took. On the first release a
    controller pciread typed is installed by its type's class-code model
    (model 2, the helper's CALL DiBuildClassDrvList line naming it); OSR2
    gives the class code with its interface, Windows' own match (model 1)
    and no class route."""
    if leg == "r5":
        # each of the three UHCI companions, by its own devnode id: its line
        # model 2, and its own install job on the class route
        ids = set(m.upper() for m in re.findall(
            LOGLINE + r"w95: controller (PCI\\VEN_8086&DEV_293[456]\\\S*): UHCI, .*, model 2\s*$", t or "", re.M))
        all_uhci = set(m.upper() for m in re.findall(
            LOGLINE + r"w95: controller (PCI\\VEN_8086&DEV_293[456]\\\S*): ", t or "", re.M))
        devs = set(re.search(r"DEV_(293[456])", i).group(1) for i in ids)
        ehci = set(m.upper() for m in re.findall(
            LOGLINE + r"w95: controller (PCI\\VEN_8086&DEV_293A\\\S*): EHCI, .*, model 1\s*$", t or "", re.M))
        return [("the EHCI's own job took Windows' own match (no class list)",
                 len(ehci) == 1 and compat_jobs(t, "USB 2.0 Enhanced Host Controller (RDC)") >= ehci),
                ("the route: the EHCI model 1, the three UHCI companions (2934, 2935, 2936) each model 2",
                 _has(t, ctl_line("VEN_8086&DEV_293A", "EHCI", 1)) and len(ids) == 3 and ids == all_uhci and
                 devs == {"2934", "2935", "2936"}),
                ("the helper took the class route with the UHCI model in each companion's job",
                 len(ids) == 3 and class_jobs(t, "uhci") == ids)]
    if leg in ("r6", "r12"):
        hc = LEGS[leg]["hc"]
        ids = set(m.upper() for m in re.findall(
            LOGLINE + r"w95: controller (PCI\\%s\\\S*): %s, .*, model 2\s*$" % (CONTROLLER_IDS[hc][0], hc.upper()),
            t or "", re.M))
        return [("the route: the controller typed by pciread, model 2", len(ids) == 1),
                ("the helper took the class route with the type's model in its job",
                 len(ids) == 1 and class_jobs(t, hc) == ids),
                ("its row: Install", _has(t, r"\bInstall\s*$"))]
    if leg == "r15":
        ohci = set(m.upper() for m in re.findall(
            LOGLINE + r"w95: controller (PCI\\VEN_106B&DEV_003F\\\S*): OHCI, .*, model 1\s*$", t or "", re.M))
        return [("the route: the OHCI named by its ids, model 1", len(ohci) == 1),
                ("its own job took Windows' own match", len(ohci) == 1 and
                 compat_jobs(t, "USB Open Host Controller (RDC)") == ohci),
                ("no class route", not _has(t, r"DiBuildClassDrvList"))]
    return []


def served(dbg, pci, cls, hc):
    """A start: a devnode of the leg's controller (its PCI ids, CONTROLLER_IDS)
    started on WINWDM.386 by the debug console, its Enum entry's Driver value
    in that start's export, and that driver key holding DevLoader *WDMKIT and
    this project's image for the type as NTMPDriver."""
    image = {"xhci": "rdcuxhci.sys", "ehci": "rdcuehci.sys", "ohci": "rdcuehci.sys", "uhci": "rdcuehci.sys"}[hc]
    want = CONTROLLER_IDS[hc][0]
    enum = {k.upper(): v for k, v in reg_keys(pci)}
    drivers = {k.upper(): v for k, v in reg_keys(cls)}
    for inst in re.findall(r"^WINWDM PnP: (PCI\\[^:\r\n]*): START_DEVICE 00000000", dbg or "", re.M):
        if want not in inst.upper():
            continue
        drv = value_text(enum.get(("HKEY_LOCAL_MACHINE\\ENUM\\" + inst).upper(), {}).get("Driver"))
        if not drv:
            continue
        key = drivers.get(("HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\" + drv).upper(), {})
        if (value_text(key.get("DevLoader")) or "").upper() == "*WDMKIT" and \
                (value_text(key.get("NTMPDriver")) or "").lower() == image:
            return True
    return False


PKG_FILES = r"^(RDCUXHCI|RDCUEHCI)\s+SYS"
PKG_INF = r"RDCU(XHCW|EHCW)"


def upgrade_checks(b, serial, dbg, hc):
    def registry(tag):
        return {k.upper(): v for k, v in reg_keys(b.get(tag))}

    before_enum = registry("B-enum")
    before_svc = registry("B-svc")
    after_enums = [registry("%d-enum" % n) for n in (2, 3)]
    after_services = [registry("%d-svc" % n) for n in (2, 3)]
    node_prefix = NET_ENUM.upper() + "\\"
    class_prefix = NET_CLASS.upper() + "\\"

    def net_nodes(keys):
        return {k: v for k, v in keys.items() if k.startswith(node_prefix) or
                r"RDCUCM\TBNET" in (value_text(v.get("HardwareID")) or "").upper().split(",")}

    def net_setting(values):
        return next((v for name, v in values.items() if name.upper() == "RDCUSBCMNET"), None)

    old_nodes = net_nodes(before_enum)
    linked = set()
    for values in old_nodes.values():
        driver = value_text(values.get("Driver"))
        if driver and re.fullmatch(r"Net\\\d{4}", driver, re.I):
            linked.add(class_prefix + driver[-4:])
    net_inf = r"^\s*RDCUNETW(?:\s+|\.)INF\b"
    net_sys = r"^\s*RDCUNET(?:\s+|\.)SYS\b"
    console = b.get("2-upgrade-text")
    cm_sys = r"^\s*RDCUCM(?:\s+|\.)SYS\b"
    return [
        ("OSR2: VER says 4.00.1111", _has(b.get("1-ver"), r"4\.00\.1111")),
        ("previous Setup succeeded with networking selected",
         exit_of(serial, 1, "previnstall") in (0, 3) and
         _has(b.get("1-previnstall-text"), r"\[x\]\s+Thunderbolt networking")),
        ("before upgrade: previous miniport image and INF installed",
         _has(b.get("B-drivers"), net_sys) and any(_has(b.get("B-" + d), net_inf) for d in ("inf", "other"))),
        ("before upgrade: RdcUsbCmNet present",
         any(net_setting(v) is not None for k, v in before_svc.items()
             if k == RDCUSB_KEY.upper() or k.startswith(SERVICES_KEY.upper() + "\\CLASS\\"))),
        ("before upgrade: hosted adapter and linked Class\\Net key present",
         NET_ENUM.upper() + "\\RDCUTEST" in old_nodes and
         class_prefix + "9876" in linked and linked.issubset(before_svc)),
        ("candidate Setup requested a restart (exit 3)", exit_of(serial, 2, "upgrade") == 3),
        ("candidate plan and summary omit the networking choice",
         _has(console, r"^USB host controllers \(Windows 95, under rdc-winwdm\):") and
         not _has(console, r"^\s*(?:\[[ x]\]\s*)?Thunderbolt networking\b")),
        ("candidate console reports removal of the retired miniport image and INF",
         all(_has(console, r"%s: removed\s*$" % name) for name in (r"\\rdcunet\.sys", r"\\rdcunetw\.inf"))),
        ("candidate console reports deletion of the saved RdcUsbCmNet value",
         _has(console, r"\\RdcUsbCmNet: the saved value\s+was\s+deleted\.")),
        ("after restart: rdcunet.sys gone from SYSTEM32\\DRIVERS",
         _has(b.get("3-drivers"), cm_sys) and lacks(b, "3-drivers", net_sys)),
        ("after restart: rdcunetw.inf gone from INF and INF\\OTHER",
         all(_has(b.get("3-" + d), r"Directory of") and lacks(b, "3-" + d, net_inf)
             for d in ("inf", "other"))),
        ("after restart: networking is off: RdcUsbCmNet absent or 0 in driver and machine-wide keys",
         all(SERVICES_KEY.upper() in keys and not any(
             net_setting(v) in (("dword", 1), ("hex", b"\x01\x00\x00\x00"))
             for k, v in keys.items() if k == RDCUSB_KEY.upper() or k.startswith(SERVICES_KEY.upper() + "\\CLASS\\"))
             for keys in after_services)),
        ("after candidate Setup and after restart: RDCUCM\\TBNET devnodes gone",
         all(ENUM_KEY.upper() in keys and not net_nodes(keys) for keys in after_enums)),
        ("after candidate Setup and after restart: linked Class\\Net keys gone",
         all(NET_CLASS.upper() in keys and not any(
             k == drv or k.startswith(drv + "\\") for drv in linked for k in keys)
             for keys in after_services)),
        ("after restart: rdcucm remains installed",
         _has(b.get("3-drivers"), cm_sys) and _has(b.get("3-other"), r"^\s*RDCUCMW(?:\s+|\.)INF\b")),
        ("after restart: the %s controller is served" % hc.upper(),
         served(dbg, b.get("3-pci"), b.get("3-cls"), hc)),
    ]


def checks(leg, run):
    """[(what, passed)] and the facts, over a run folder's serial and debug
    console logs. What the checks do not hold (the rows' wording, the root
    hub, the stick, the window's text, SETUPX's own INF copies) is read by
    hand from the blocks."""
    serial = {}
    dbg = {}
    for n in range(1, len(LEGS[leg]["starts"]) + 1):
        p = os.path.join(run, "start%d-serial.log" % n)
        serial[n] = ""
        if os.path.exists(p):
            with open(p, "rb") as f:
                serial[n] = f.read().decode("latin-1").replace("\x00", "")
        p = os.path.join(run, "start%d-debugcon.log" % n)
        dbg[n] = ""
        if os.path.exists(p):
            with open(p, "rb") as f:
                dbg[n] = f.read().decode("latin-1")
    allser = "\n".join(serial[n] for n in sorted(serial))
    b = blocks(allser)
    hc = LEGS[leg]["hc"]
    # The Run key's read-back is not held: real-mode REGEDIT's /E of it
    # comes back empty on the first release while GO.BAT runs (start 1's
    # lines are the proof); WDMKIT's comes back within Services'.
    c = []
    if LEGS[leg]["winwdm"]:
        c.append(("the import read back before Windows: WINWDM.386 as WDMKIT's StaticVxD",
                  _has(b.get("0-reg-wdmkit"), r'"StaticVxD"=".*WINWDM\.386"')))
    c += [("start %d's end line" % n, ("RD START %d end" % n) in serial[n]) for n in serial]
    # the USB class key may be absent (a 95 with no USB driver): its
    # RD LOG-MISSING line is its answer
    c += [("start %d's exports and listings arrived" % n,
           all(b.get("%d-%s" % (n, t)) is not None for t in ("dyn", "pci", "other", "drivers")) and
           ("%d-cls" % n) in b)
          for n in serial]
    nothing = [("no record written", gone(b, "1-rec") and gone(b, "1-rec-tmp") and gone(b, "1-rec-bak")),
               ("no package INF in INF\\OTHER", lacks(b, "1-other", PKG_INF)),
               ("no driver image in SYSTEM32\\DRIVERS", lacks(b, "1-drivers", PKG_FILES))]
    if leg == "r1":
        c += [("/list exit 1", exit_of(allser, 1, "list") == 1),
              ("record 0054's message: rdc-winwdm installed first",
               _has(flat(text_of(b, 1, "list")), r"needs rdc-winwdm 1\.7 or later, installed first, and it was not found"))] + nothing
    elif leg in ("r2", "r11"):
        c += [("/list exit 0", exit_of(allser, 1, "list") == 0),
              ("the usbd.sys line", _has(text_of(b, 1, "list"), r"usbd\.sys")),
              ("an xHCI row", _has(text_of(b, 1, "list"), r"xHCI")),
              # question 1333: the class read by the helper's pciread job
              ("the helper's pciread: class 0C03, interface 30h",
               _has(text_of(b, 1, "list"), LOGLINE + r"CONFIG 00000008 0C0330[0-9A-F]{2}\s*$") and
               _has(text_of(b, 1, "list"), LOGLINE + r"RESULT read\s*$")),
              ("qemu-xhci's row: Install",
               _has(text_of(b, 1, "list"), r"\bInstall\s*$"))] + nothing
        if leg == "r2":
            c.append(("the helper's probe: probed", _has(text_of(b, 1, "list"), r"\bprobed\b")))
    elif leg in ("r3", "r5", "r6", "r12", "r15"):
        c += [("install exit 3", exit_of(allser, 1, "install") == 3),
              ("the helper's job installed", _has(text_of(b, 1, "install"), RESULT_INSTALLED)),
              ("the INF in INF\\OTHER", _has(b.get("1-other"), PKG_INF)),
              ("usbd.sys in SYSTEM32\\DRIVERS", _has(b.get("1-drivers"), r"^USBD\s+SYS")),
              ("the record holds CTL, INF, SUM and USBD lines",
               all(_has(b.get("1-rec"), r"^%s\b" % k) for k in ("CTL", "INF", "SUM", "USBD"))),
              ("after the restart (start 2) a controller started on WINWDM.386 with this project's image",
               served(dbg[2], b.get("2-pci"), b.get("2-cls"), hc))]
        if leg == "r5":
            ctl = [l.upper() for l in re.findall(r"^CTL\s+(\S+)", b.get("1-rec") or "", re.M)]
            c.append(("the record names the EHCI and a UHCI by their ids",
                      all(any(i in l for l in ctl) for i in CONTROLLER_IDS["ehci"])))
        if leg == "r15":
            c.append(("OSR2: VER says 4.00.1111", _has(b.get("1-ver"), r"4\.00\.1111")))
        c += route_checks(leg, text_of(b, 1, "install"))
    elif leg in ("r4", "r7", "r10", "r16"):
        c += [("install exit 3", exit_of(allser, 1, "install") == 3),
              ("after the restart (start 2) a controller started on WINWDM.386 with this project's image",
               served(dbg[2], b.get("2-pci"), b.get("2-cls"), hc)),
              ("uninstall exit 3", exit_of(allser, 3, "uninstall") == 3),
              ("the helper's job removed", _has(text_of(b, 3, "uninstall"), RESULT_REMOVED)),
              ("the record and its other names gone after the uninstall",
               all(gone(b, "%d-%s" % (n, r)) for n in (3, 4) for r in ("rec", "rec-tmp", "rec-bak"))),
              ("no package INF left in INF\\OTHER (start 4)", lacks(b, "4-other", PKG_INF)),
              ("no driver image left in SYSTEM32\\DRIVERS (start 4)", lacks(b, "4-drivers", PKG_FILES)),
              ("no controller on WINWDM.386 after the uninstall's restart (start 4)",
               dbg[4] != "" and not _has(dbg[4], r"^WINWDM PnP: PCI\\[^:]*: START_DEVICE 00000000"))]
        if leg in ("r7", "r16"):
            c += [("/list exit 0", exit_of(allser, 1, "list") == 0),
                  ("OSR2: VER says 4.00.1111", _has(b.get("1-ver"), r"4\.00\.1111"))]
        if leg == "r10":
            c.append(("the record deleted before the uninstall", "RD STEP 3 delrec" in serial[3]))
    elif leg == "t1":
        tb_inf = r"^RDCUCMW\s+INF"
        tb_sys = r"^RDCUCM\s+SYS"
        med = os.path.join(run, "medium", "RDC", "PKG", "95")
        c += [("the medium holds the connection manager in 95\\CM",
               all(os.path.isfile(os.path.join(med, "CM", n)) for n in ("RDCUCMW.INF", "RDCUCM.SYS")) and
               not any(os.path.isfile(os.path.join(med, n)) for n in
                       ("RDCUCMW.INF", "RDCUCM.SYS", "RDCUCMF.INX", os.path.join("CM", "RDCUCMF.INX")))),
              ("install exit 0 or 3", exit_of(allser, 1, "tbinstall") in (0, 3)),
              ("the plan omits Thunderbolt networking",
               bool(text_of(b, 1, "tbinstall")) and
               not _has(text_of(b, 1, "tbinstall"), r"Thunderbolt networking")),
              ("rdcucmw.inf in INF\\OTHER (start 1)",
               _has(b.get("1-other"), r"^RDCUCMW\s+INF")),
              ("rdcucm.sys in SYSTEM32\\DRIVERS (start 1)",
               _has(b.get("1-drivers"), r"^RDCUCM\s+SYS")),
              ("the record sums rdcucmw.inf",
               _has(b.get("1-rec"), r"^SUM\s+rdcucmw\.inf\b")),
              ("after the restart (start 2) a controller started on WINWDM.386 with this project's image",
               served(dbg[2], b.get("2-pci"), b.get("2-cls"), hc)),
              ("uninstall exit 0 or 3", exit_of(allser, 3, "uninstall") in (0, 3)),
              ("no connection manager INF left in INF\\OTHER (start 4)", lacks(b, "4-other", tb_inf)),
              ("no connection manager image left in SYSTEM32\\DRIVERS (start 4)",
               lacks(b, "4-drivers", tb_sys)),
              ("no package INF left in INF\\OTHER (start 4)", lacks(b, "4-other", PKG_INF))]
    elif leg == "h1":
        hid = r"^HIDCLASS\s+SYS"
        hdu = r"^RDCUHDU\s+SYS"
        spare = r"^HIDCLASS\s+RD"
        # an absence is read only off a listing DIR made of the folder itself
        listed = _has(b.get("6-drivers"), r"Directory of C:\\WINDOWS\\SYSTEM32\\DRIVERS")

        def staged(tree):
            """The SHA-256 of the stand-in the medium carried in RDC\\tree."""
            path = os.path.join(run, "medium", "RDC", tree, "USBDRV", "HID", "95", "HIDCLASS.SYS")
            return sha256(path) if os.path.isfile(path) else "no stand-in staged"
        old, new = staged("PREV"), staged("PKG")
        rec2, rec4 = b.get("2-rec") or "", b.get("4-rec") or ""
        c += [("the earlier release installed", exit_of(allser, 1, "oldinstall") in (0, 3)),
              ("its hidclass.sys in SYSTEM32\\DRIVERS (start 2)", _has(b.get("2-drivers"), hid)),
              ("its record sums the earlier release's own stand-in, with no HID row (start 2)",
               _has(rec2, r"^SUM[ \t]+hidclass\.sys[ \t]+%s[ \t\r]*$" % old) and not _has(rec2, r"^HIDN?\s")),
              ("the old copy's bytes are that release's (start 2)",
               _has(b.get("2-hidfc"), r"FC: no differences encountered")),
              ("candidate Setup exit 0 or 3", exit_of(allser, 3, "install") in (0, 3)),
              ("candidate Setup names the stand-in's new place",
               _has(text_of(b, 3, "install"), r"hidclass\.sys: put in \S*WINWDM\\hidclass\.sys")),
              ("the stand-in beside WINWDM.386 (start 4)", _has(b.get("4-winwdm"), hid)),
              ("the old copy gone from SYSTEM32\\DRIVERS (start 4)", lacks(b, "4-drivers", hid)),
              ("the USB HID driver there (start 4)", _has(b.get("4-drivers"), hdu)),
              ("the record names the new stand-in by path and the candidate's bytes (start 4)",
               _has(rec4, r"^HID[ \t]+%s[ \t]+C:\\WINDOWS\\WINWDM\\hidclass\.sys[ \t\r]*$" % new)),
              ("the new stand-in's bytes are the candidate's (start 4)",
               _has(b.get("4-hidfc"), r"FC: no differences encountered")),
              ("no open publication and no sum of the old copy left in the record (start 4)",
               rec4 != "" and not _has(rec4, r"^HIDN\s") and not _has(rec4, r"^SUM\s+hidclass\.sys")),
              ("no stand-in's spare copy left after the upgrade (start 4)",
               lacks(b, "4-drivers", spare) and lacks(b, "4-winwdm", spare)),
              ("after the restart (start 4) a controller started on WINWDM.386",
               served(dbg[4], b.get("4-pci"), b.get("4-cls"), hc)),
              ("uninstall exit 3", exit_of(allser, 5, "uninstall") == 3),
              ("the stand-in gone from beside WINWDM.386 (start 6)", lacks(b, "6-winwdm", hid)),
              ("no hidclass.sys or rdcuhdu.sys in SYSTEM32\\DRIVERS (start 6)",
               lacks(b, "6-drivers", hid) and lacks(b, "6-drivers", hdu)),
              ("WINWDM.386 itself left (start 6)", _has(b.get("6-winwdm"), r"^WINWDM\s+386")),
              ("no stand-in's spare copy left after the uninstall (start 6)",
               lacks(b, "6-drivers", spare) and lacks(b, "6-winwdm", spare)),
              ("the record and its other names gone after the uninstall",
               all(gone(b, "6-%s" % r) for r in ("rec", "rec-tmp", "rec-bak"))),
              ("SYSTEM32\\DRIVERS itself listed (start 6)", listed)]
    elif leg == "u1":
        c += upgrade_checks(b, allser, dbg[3], hc)
    elif leg == "r8":
        c += [("install exit 1", exit_of(allser, 1, "install") == 1),
              ("SYSTEM\\VMM32\\NTKERN.VXD named",
               _has(text_of(b, 1, "install"), r"SYSTEM\\VMM32\\NTKERN\.VXD"))] + nothing
    elif leg == "r9":
        c += [("the window step reached", "RD WINDOW 1" in serial.get(1, "")),
              ("the window's screen kept", os.path.exists(os.path.join(run, "start1-end.png")))] + nothing
    elif leg == "w1":
        t = flat(text_of(b, 1, "install"))
        c += [("OSR2: VER says 4.00.1111", _has(b.get("1-ver"), r"4\.00\.1111")),
              ("install exit 1", exit_of(allser, 1, "install") == 1),
              ("record 0054's message: rdc-winwdm not found, Services\\VxD\\WDMKIT not in the registry",
               _has(t, r"needs rdc-winwdm 1\.7 or later, installed first, and it was not found: "
                       r"\S*Services\\VxD\\WDMKIT is not in the registry")),
              ("the message names rdc-winwdm's SETUP.EXE", _has(t, r"SETUP\.EXE at the top of the unzipped folder")),
              ("the message says nothing has been changed", _has(t, r"Nothing has been changed\.")),
              ("the log's line: winwdm: no key (95; ...); stopped before any change",
               _has(t, r"winwdm: no key \(95; [^)\r\n]*\); stopped before any change")),
              ("WDMKIT not written (its export, where one was made, holds no StaticVxD)",
               "1-vxd" in b and not _has(b.get("1-vxd"), r"StaticVxD"))] + nothing
    elif leg == "m2":
        d2 = dbg.get(2, "")
        c += [("the import read back before Windows: Services\\RdcUsb holds RdcUsbInterruptMode 4 and "
               "RdcUsbLogDebugView 1",
               _has(b.get("0-reg-rdcusb"), r'^"RdcUsbInterruptMode"=dword:00000004') and
               _has(b.get("0-reg-rdcusb"), r'^"RdcUsbLogDebugView"=dword:00000001')),
              ("OSR2: VER says 4.00.1111", _has(b.get("1-ver"), r"4\.00\.1111")),
              ("install exit 3", exit_of(allser, 1, "install") == 3),
              ("the helper's job installed", _has(text_of(b, 1, "install"), RESULT_INSTALLED)),
              ("Services\\RdcUsb still holds the 4 after the install (start 2's export)",
               _has(b.get("2-rdcusb"), r'^"RdcUsbInterruptMode"=dword:00000004')),
              ("after the restart (start 2) a controller started on WINWDM.386 with this project's image",
               served(d2, b.get("2-pci"), b.get("2-cls"), hc)),
              ("the root hub's devnode made and started (start 2)",
               _has(d2, r"^WINWDM PnP: USB\\RDCUXHCI_ROOT_HUB\\[^:\r\n]*: Create_DevNode 0") and
               _has(d2, r"^WINWDM PnP: USB\\RDCUXHCI_ROOT_HUB\\[^:\r\n]*: START_DEVICE 00000000")),
              ("a device behind the root hub given its devnode (start 2)",
               # the instance holds colons (as 28754-0000:00:05.0-1)
               _has(d2, r"^WINWDM PnP: USB\\VID_\S*: Create_DevNode 0")),
              ("the driver read the 4: intr.mode.read=00000004", _has(d2, r"intr\.mode\.read=00000004")),
              ("the 4 ran as 0: every intr.mode note 00000000",
               _has(d2, r"intr\.mode=00000000") and not _has(d2, r"intr\.mode=(?!00000000)[0-9A-F]{8}")),
              ("no mode-4 start: no msg4. note", not _has(d2, r"msg4\.")),
              ("the platform answer read: plat.facts, bits 0 to 7 VMM (01)",
               any((int(v, 16) & 0xFF) == 1 for v in re.findall(r"plat\.facts=([0-9A-F]{8})", d2, re.I)))]
    f = facts(b, 1)
    if leg == "m2":
        d2 = dbg.get(2, "")
        f["m2"] = {n: sorted(set(re.findall(r"%s=([0-9A-F]{8})" % re.escape(n), d2, re.I)))
                   for n in ("plat.facts", "plat.wdm", "intr.mode.read", "intr.mode", "intr.delivery",
                             "intr.reason", "intr.pin")}
    if leg == "r11":
        # question 1328's assumptions, each a check of its own
        c += [("HKEY_DYN_DATA exported, PCI devnodes in it", bool(f["devnodes"])),
              ("every PCI devnode's Status a REG_BINARY of four bytes",
               bool(f["devnodes"]) and all(d["Status"] is not None and d["Status"]["kind"] == "hex" and
                                           d["Status"]["bytes"] == 4 for d in f["devnodes"])),
              ("every PCI devnode's Problem a REG_BINARY of four bytes",
               bool(f["devnodes"]) and all(d["Problem"] is not None and d["Problem"]["kind"] == "hex" and
                                           d["Problem"]["bytes"] == 4 for d in f["devnodes"])),
              ("the qemu-xhci entry of HKLM\\Enum\\PCI exported", f["xhci"] is not None),
              # question 1333: where the enumerator gives the class alone, the
              # route reads the type itself (the CompatibleIDs are kept as read)
              ("its CompatibleIDs read", bool(f["xhci"] and f["xhci"]["CompatibleIDs"] is not None)),
              ("the route's own read: its controller line in the log",
               _has(text_of(b, 1, "list"), LOGLINE + r"w95: controller PCI\\VEN_1B36&DEV_000D"))]
    return c, f, b


def finish(a, rc, hashes):
    run = os.path.abspath(a.run)
    c, f, b = checks(a.leg, run)
    logs = os.path.join(run, "logs")
    os.makedirs(logs, exist_ok=True)
    for name, text in b.items():
        if text is not None:
            with open(os.path.join(logs, re.sub(r"[^A-Za-z0-9_.-]", "_", name) + ".txt"), "w",
                      encoding="latin-1") as fh:
                fh.write(text + "\n")
    passed = all(p for _, p in c)
    result = {"leg": a.leg, "base": a.base, "base_sha256": sha256(a.base) if a.hash_base else "not read",
              "boot_sha256": sha256(a.boot), "package": hashes, "harness_exit": rc,
              "checks": [{"what": w, "passed": bool(p)} for w, p in c], "passed": passed, "facts": f,
              "blocks": sorted(k for k in b if b[k] is not None),
              "missing": sorted(k for k in b if b[k] is None)}
    if rc == 0 and not passed:
        rc = 1
    result["exit"] = rc
    with open(os.path.join(run, "result.json"), "w") as fh:
        json.dump(result, fh, indent=1)
    for w, p in c:
        ww.say(run, "%s  %s" % ("PASS" if p else "FAIL", w))
    ww.say(run, "facts: %s" % json.dumps(f))
    ww.say(run, "exit %d" % rc)
    return rc


# ---------------------------------------------------------------- self-test

def selftest(a):
    fails = []

    def ok(what, cond):
        print("%s  %s" % ("PASS" if cond else "FAIL", what))
        if not cond:
            fails.append(what)
    work = os.path.abspath(a.work)
    for leg in sorted(LEGS, key=lambda k: (k[0], int(k[1:]))):
        if leg == "h1" and not a.prev_pkg:
            print("SKIP  h1: pass --prev-pkg to read back the upgrade medium")
            continue
        if leg == "u1" and not a.prev_pkg:
            print("SKIP  u1: pass --prev-pkg to read back the upgrade medium")
            continue
        run = os.path.join(work, leg)
        if os.path.exists(run):
            shutil.rmtree(run)
        os.makedirs(run)
        a.leg = leg
        try:
            m, fl, hashes = media(a, leg, run)
        except SystemExit as e:
            # a package without the window (RDCUWIZ.EXE) has no r9
            print("SKIP  %s: %s" % (leg, e))
            ok("%s: refused only for the window" % leg, "RDCUWIZ.EXE" in str(e))
            shutil.rmtree(run)
            continue
        fs = ww.Fat12(open(fl, "rb").read())
        dirs = medium_dirs(medium_subs(a.pkg))
        if leg == "u1":
            dirs += medium_dirs(medium_subs(a.prev_pkg, previous=True), "PREV")
        if leg == "h1":
            dirs += medium_dirs(medium_subs(a.prev_pkg), "PREV")
        ok("%s: AUTOEXEC.BAT read back as written" % leg,
           fs.read("AUTOEXEC.BAT") == crlf(autoexec(leg, dirs)))
        ok("%s: no JO.SYS on the boot floppy" % leg, "JO.SYS" not in [n.upper() for n in fs.names()])
        go_text = open(os.path.join(m, "RDC", "GO.BAT"), "rb").read()
        ok("%s: GO.BAT ASCII with CRLF" % leg, b"\n" not in go_text.replace(b"\r\n", b""))
        ok("%s: one start label per start" % leg,
           all((":s%d\r\n" % n).encode() in go_text for n in range(1, len(LEGS[leg]["starts"]) + 1)))
        ok("%s: WINWDM.386 on the medium as the leg says" % leg,
           os.path.exists(os.path.join(m, "WINWDM.386")) == LEGS[leg]["winwdm"])
        ok("%s: RDCUINST.EXE and RDCUDI.EXE staged" % leg, all(os.path.isfile(os.path.join(
            m, "RDC", "PKG", "TOOLS", "RDCUINST", f)) for f in ("RDCUINST.EXE", "RDCUDI.EXE")))
        if leg == "u1":
            boot_text = fs.read("AUTOEXEC.BAT")
            ok("u1: previous networking and both Setup executables staged with their own bytes",
               all(sha256(os.path.join(m, "RDC", tree, *path.upper().split("/"))) ==
                   sha256(os.path.join(pkg, *path.split("/")))
                   for tree, pkg, path in (
                       ("PREV", a.prev_pkg, "95/cm/tbnet/rdcunet.sys"),
                       ("PREV", a.prev_pkg, "95/cm/tbnet/rdcunetw.inf"),
                       ("PREV", a.prev_pkg, "tools/rdcuinst/RDCUINST.EXE"),
                       ("PKG", a.pkg, "tools/rdcuinst/RDCUINST.EXE"))))
            ok("u1: the hosted adapter fixture reads back as written",
               open(os.path.join(m, "RDC", "TBNET.REG"), "rb").read() == crlf(NET_FIXTURE))
            ok("u1: boot copies the previous networking, and GO.BAT switches to candidate after restart",
               b"COPY D:\\RDC\\PREV\\95\\CM\\TBNET\\*.*" in boot_text and
               go_text.index(b"cd \\RDC\\PREV") < go_text.index(b"/tbnet") <
               go_text.index(b":s2\r\n") < go_text.index(b"REGEDIT.EXE /s C:\\RDC\\TBNET.REG") <
               go_text.index(b"COLLECT.BAT B") <
               go_text.index(b"cd \\RDC\\PKG") < go_text.index(b":s3\r\n"))
        shutil.rmtree(run)
    # the checks over made-up logs
    dyn = ("REGEDIT4\r\n\r\n[HKEY_DYN_DATA\\Config Manager\\Enum\\C29A1234]\r\n"
           "\"HardWareKey\"=\"PCI\\\\VEN_1B36&DEV_000D\\\\BUS_00&DEV_05&FUNC_00\"\r\n"
           "\"Problem\"=hex:1c,00,00,00\r\n\"Status\"=hex:0a,60,00,04\r\n")
    pci = ("REGEDIT4\r\n\r\n[HKEY_LOCAL_MACHINE\\Enum\\PCI\\VEN_1B36&DEV_000D\\BUS_00&DEV_05&FUNC_00]\r\n"
           "\"HardwareID\"=\"PCI\\\\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01,PCI\\\\VEN_1B36&DEV_000D\"\r\n"
           "\"CompatibleIDs\"=\"PCI\\\\CC_0C0330,PCI\\\\CC_0C03\"\r\n")
    # the same ids as a multi-string over a continuation line: PCI\CC_0C03,PCI\CC_0C0330
    multi = ",".join("%02x" % c for c in b"PCI\\CC_0C03\0PCI\\CC_0C0330\0\0")
    pci_multi = pci.replace("\"CompatibleIDs\"=\"PCI\\\\CC_0C0330,PCI\\\\CC_0C03\"",
                            "\"CompatibleIDs\"=hex(7):%s,\\\r\n  %s" % (multi[:29], multi[30:]))

    def ser(*parts):
        return "\r\n".join(parts) + "\r\n"

    def blk(name, text):
        return "RD LOG-BEGIN %s\r\n%s\r\nRD LOG-END %s" % (name, text, name)
    listing = ("RD STEP 1 list", "RD EXIT 1 list 0",
               blk("1-list-text", "xHCI Install usbd.sys"),
               blk("1-list-log", "w95: controller PCI\\VEN_1B36&DEV_000D\\BUS_00&DEV_05&FUNC_00: xHCI, state 1"
                   "\r\nCONFIG 00000008 0C033001\r\nRESULT read\r\n  QEMU xHCI   Install"))
    rest = (blk("1-dyn", dyn), blk("1-pci", pci), blk("1-cls", "REGEDIT4"), blk("1-other", " Directory of X"),
            blk("1-drivers", "USBD     SYS"), "RD LOG-MISSING 1-rec C:\\WINDOWS\\RDCUW95.REC",
            "RD LOG-MISSING 1-rec-tmp C:\\WINDOWS\\RDCUW95.RE$", "RD LOG-MISSING 1-rec-bak C:\\WINDOWS\\RDCUW95.RE~")
    imp = (blk("0-reg-run", "\"RdcInstW95\"=\"C:\\\\WINDOWS\\\\COMMAND.COM /c C:\\\\RDC\\\\GO.BAT\""),
           blk("0-reg-wdmkit", "\"StaticVxD\"=\"C:\\\\WINDOWS\\\\WINWDM\\\\WINWDM.386\""))
    good = ser(*(imp + ("RD START 1 begin r11",) + listing + rest + ("RD START 1 end r11",)))
    run = os.path.join(work, "check")
    os.makedirs(run, exist_ok=True)

    def ev(leg, text):
        with open(os.path.join(run, "start1-serial.log"), "w") as fh:
            fh.write(text)
        return checks(leg, run)
    ok("the install result: RESULT installed and installed-restart count",
       _has("x\r\nRESULT installed\r\n", RESULT_INSTALLED) and
       _has("[02:08:20.220] RESULT installed-restart\r\n", RESULT_INSTALLED))
    ok("the install result: a sentence naming rdc-winwdm installed, or a failed job, does not",
       not _has("rdc-winwdm is installed\r\nRESULT failed RDCUDI_CM_FAILED 0\r\n", RESULT_INSTALLED))
    ok("the remove result: RESULT removed and removed-restart count",
       _has("x\r\nRESULT removed\r\n", RESULT_REMOVED) and
       _has("[02:08:20.220] RESULT removed-restart\r\n", RESULT_REMOVED))
    ok("the remove result: To be removed, not removed or a failed job does not",
       not _has("To be removed (Windows 95):\r\nthe driver was not removed\r\nRESULT failed X 0\r\n",
                RESULT_REMOVED))
    # design record 0257: the routes' lines
    o = "PCI\\VEN_106B&DEV_003F\\BUS_00&DEV_05&FUNC_00"
    r6 = ("[02:08:20.220] w95: controller %s: OHCI, state 4, owner 0, driver -, status 0x00000620, "
          "problem 28, model 2\r\n[02:08:21.000] JOB install %s C:\\RDC\\PKG\\95\\RDCUEHCW.INF\r\n"
          "[02:08:21.000] CALL DiBuildCompatDrvList 0\r\n"
          "[02:08:21.000] CALL DiBuildClassDrvList PCI\\CC_0C0310 0\r\n"
          "[02:08:21.000] DRIVER RDCUEHCW.INF Ehci.Dev \"USB Open Host Controller (RDC)\" rank 0 date -\r\n"
          "[02:08:22.000] RESULT installed\r\n"
          "  PCI Card                       Install\r\n" % (o, o))
    ok("r6: the class route's lines pass", all(p for _, p in route_checks("r6", r6)))
    for old, new, what in (("model 2", "model 0", "model 0"), ("model 2", "model 1", "model 1"),
                           ("PCI\\CC_0C0310 0", "PCI\\CC_0C0300 0", "the UHCI model"),
                           ("PCI\\CC_0C0310 0", "PCI\\CC_0C0310 1", "the call failed"),
                           ("Install\r\n", "Skip (its INF names none of its ids)\r\n", "a Skip row"),
                           ("OHCI, state", "UHCI, state", "another type")):
        ok("r6: %s fails" % what, not all(p for _, p in route_checks("r6", r6.replace(old, new))))
    u = r6.replace("106B&DEV_003F", "8086&DEV_7020").replace("OHCI", "UHCI").replace("0C0310", "0C0300") \
          .replace("Open Host", "Universal Host")
    ok("r6: the UHCI node selected for the OHCI fails",
       not all(p for _, p in route_checks("r6", r6.replace("Open Host", "Universal Host"))))
    ok("r12: the UHCI's class route passes", all(p for _, p in route_checks("r12", u)))
    ok("r6: the call in another devnode's job fails",
       not all(p for _, p in route_checks("r6", r6.replace("JOB install %s" % o, "JOB install PCI\\X\\Y"))))
    ok("r12: the OHCI's lines fail", not all(p for _, p in route_checks("r12", r6)))
    c0 = "[02:08:21.000] CALL DiBuildCompatDrvList 0\r\n"
    ok("r6: a job of another INF fails",
       not all(p for _, p in route_checks("r6", r6.replace("95\\RDCUEHCW.INF\r\n", "95\\OTHER.INF\r\n"))))
    ok("r6: a class list with no compatible list built first fails",
       c0 in r6 and not all(p for _, p in route_checks("r6", r6.replace(c0, ""))))
    ok("r6: the compatible list built after the class list fails",
       not all(p for _, p in route_checks("r6", r6.replace(c0, "").replace("[02:08:21.000] DRIVER",
                                                                         c0 + "[02:08:21.000] DRIVER"))))
    ok("r6: the compatible list's call failing fails",
       not all(p for _, p in route_checks("r6", r6.replace("CompatDrvList 0\r\n", "CompatDrvList 1\r\n"))))
    u5 = "PCI\\VEN_8086&DEV_293%d\\BUS_00&DEV_1D&FUNC_00"
    r5 = ("w95: controller PCI\\VEN_8086&DEV_293A\\BUS_00&DEV_1D&FUNC_07: EHCI, state 4, model 1\r\n"
          "JOB install PCI\\VEN_8086&DEV_293A\\BUS_00&DEV_1D&FUNC_07 C:\\RDC\\PKG\\95\\RDCUEHCW.INF\r\n"
          "CALL DiBuildCompatDrvList 0\r\n"
          "DRIVER RDCUEHCW.INF Ehci.Dev \"USB 2.0 Enhanced Host Controller (RDC)\" rank 0 date -\r\n"
          "RESULT installed\r\n" +
          "".join(("w95: controller " + u5 + ": UHCI, state 4, model 2\r\n") % k for k in (4, 5, 6)) +
          "".join(("JOB install " + u5 + " C:\\RDC\\PKG\\95\\RDCUEHCW.INF\r\n"
                   "CALL DiBuildCompatDrvList 0\r\n"
                   "CALL DiBuildClassDrvList PCI\\CC_0C0300 0\r\n"
                   "DRIVER RDCUEHCW.INF Ehci.Dev \"USB Universal Host Controller (RDC)\" rank 0 date -\r\n"
                   "RESULT installed\r\n") % k for k in (4, 5, 6)))
    ok("r5: one controller's line three times fails",
       not all(p for _, p in route_checks("r5", r5.replace("DEV_2935\\BUS_00&DEV_1D&FUNC_00: UHCI",
                                                           "DEV_2934\\BUS_00&DEV_1D&FUNC_00: UHCI")
                                                  .replace("DEV_2936\\BUS_00&DEV_1D&FUNC_00: UHCI",
                                                           "DEV_2934\\BUS_00&DEV_1D&FUNC_00: UHCI"))))
    # three distinct controllers and jobs, all of one device id: only the
    # device-id check catches it
    one = r5
    for k, f in ((5, "1"), (6, "2")):
        one = one.replace("DEV_293%d\\BUS_00&DEV_1D&FUNC_00" % k, "DEV_2934\\BUS_00&DEV_1D&FUNC_0%s" % f)
    ok("r5: three companions of one device id fail", not all(p for _, p in route_checks("r5", one)))
    ok("r5: one controller's job three times fails",
       not all(p for _, p in route_checks("r5", r5.replace("DEV_2935\\BUS_00&DEV_1D&FUNC_00 C:",
                                                           "DEV_2934\\BUS_00&DEV_1D&FUNC_00 C:")
                                                  .replace("DEV_2936\\BUS_00&DEV_1D&FUNC_00 C:",
                                                           "DEV_2934\\BUS_00&DEV_1D&FUNC_00 C:"))))
    ok("r5: the EHCI's job on the class list fails",
       not all(p for _, p in route_checks("r5", r5.replace(
           "CALL DiBuildCompatDrvList 0\r\n", "CALL DiBuildCompatDrvList 0\r\nCALL DiBuildClassDrvList PCI\\CC_0C0320 0\r\n", 1))))
    ok("r5: a companion's job failing after its call fails",
       not all(p for _, p in route_checks("r5", r5.replace("RESULT installed\r\n", "RESULT failed X 1\r\n", 1))))
    ok("r5: another INF's node fails",
       not all(p for _, p in route_checks("r5", r5.replace("DRIVER RDCUEHCW.INF", "DRIVER OTHER.INF", 1))))
    ok("r5: EHCI by its ids, UHCI by the class route passes", all(p for _, p in route_checks("r5", r5)))
    ok("r5: the EHCI's job of another INF fails",
       not all(p for _, p in route_checks("r5", r5.replace("FUNC_07 C:\\RDC\\PKG\\95\\RDCUEHCW.INF",
                                                           "FUNC_07 C:\\RDC\\PKG\\95\\OTHER.INF"))))
    ok("r5: a companion's job of another INF fails",
       not all(p for _, p in route_checks("r5", r5.replace("FUNC_00 C:\\RDC\\PKG\\95\\RDCUEHCW.INF",
                                                           "FUNC_00 C:\\RDC\\PKG\\95\\OTHER.INF", 1))))
    ok("r5: a companion's class list with no compatible list built first fails",
       not all(p for _, p in route_checks("r5", r5.replace(
           "CALL DiBuildCompatDrvList 0\r\nCALL DiBuildClassDrvList", "CALL DiBuildClassDrvList", 1))))
    ok("r5: one companion of three on model 0 fails",
       not all(p for _, p in route_checks("r5", r5.replace("DEV_2935\\BUS_00&DEV_1D&FUNC_00: UHCI, state 4, model 2",
                                                            "DEV_2935\\BUS_00&DEV_1D&FUNC_00: UHCI, state 4, model 0"))))
    ok("r5: two class route jobs for three companions fail",
       not all(p for _, p in route_checks("r5", r5.replace("CALL DiBuildClassDrvList PCI\\CC_0C0300 0\r\n", "", 1))))
    ok("r5: an EHCI on the class route fails",
       not all(p for _, p in route_checks("r5", r5.replace("EHCI, state 4, model 1", "EHCI, state 4, model 2"))))
    r15 = ("w95: controller %s: OHCI, state 4, owner 0, driver -, status 0x00000620, problem 28, model 1\r\n"
           "JOB install %s C:\\RDC\\PKG\\95\\RDCUEHCW.INF\r\nCALL DiBuildCompatDrvList 0\r\n"
           "DRIVER RDCUEHCW.INF Ehci.Dev \"USB Open Host Controller (RDC)\" rank 1 date -\r\n"
           "RESULT installed-restart\r\n" % (o, o))
    ok("r15: OSR2's OHCI by its ids passes", all(p for _, p in route_checks("r15", r15)))
    ok("r15: no job for the OHCI fails",
       not all(p for _, p in route_checks("r15", r15.split("JOB install")[0])))
    ok("r15: its job failing fails",
       not all(p for _, p in route_checks("r15", r15.replace("RESULT installed-restart", "RESULT failed X 1"))))
    ok("r15: a class route on OSR2 fails",
       not all(p for _, p in route_checks("r15", r15 + "CALL DiBuildClassDrvList PCI\\CC_0C0310 0\r\n")))
    ok("route_checks: no checks for other legs", route_checks("r3", r6) == [])
    c, f, _ = ev("r11", good)
    ok("r11 made-up logs: every check passes", all(p for _, p in c))
    stamped = good
    for line in ("w95: controller ", "CONFIG 00000008 ", "RESULT read"):
        stamped = stamped.replace(line, "[02:08:20.220] " + line, 1)
    c, _, _ = ev("r11", stamped)
    ok("r11 made-up logs with the log's time on each line: every check passes",
       all(p for _, p in c))
    ok("r11: Status read as four bytes", f["devnodes"] and f["devnodes"][0]["Status"]["bytes"] == 4
       and f["devnodes"][0]["Status"]["value"] == "0x0400600A")
    ok("r11: PCI\\CC_0C0330 read among CompatibleIDs", bool(f["xhci"] and f["xhci"]["cc_0c0330"]))
    c, f, _ = ev("r11", good.replace(blk("1-pci", pci), blk("1-pci", pci_multi)))
    ok("r11: a multi-string over a continuation line read whole, its type kept",
       bool(f["xhci"] and f["xhci"]["cc_0c0330"] and f["xhci"]["CompatibleIDs_kind"] == "hex(7)"
            and f["xhci"]["CompatibleIDs"] == "PCI\\CC_0C03,PCI\\CC_0C0330"))
    for drop in (imp[1], blk("1-cls", "REGEDIT4"), "RD START 1 end r11", "RD EXIT 1 list 0", blk("1-dyn", dyn), blk("1-pci", pci),
                 blk("1-other", " Directory of X"), "RD LOG-MISSING 1-rec C:\\WINDOWS\\RDCUW95.REC",
                 listing[3]):
        c, _, _ = ev("r11", good.replace(drop, ""))
        ok("r11 without '%s' fails" % drop.split("\r\n")[0], not all(p for _, p in c))
    for old, new, what in (("RD EXIT 1 list 0", "RD EXIT 1 list 1", "/list exit 1"),
                           ("hex:0a,60,00,04", "hex(4):0a,60,00,04", "Status not REG_BINARY"),
                           ("\"Problem\"=hex:1c,00,00,00\r\n", "", "no Problem"),
                           ("hex:1c,00,00,00", "hex:1c,00", "a Problem of two bytes"),
                           ("CONFIG 00000008 0C033001", "CONFIG 00000008 0C032001", "an EHCI class read"),
                           ("RESULT read", "RESULT failed RDCUDI_CM_FAILED 0", "a failed pciread"),
                           ("   Install", "   Skip (its INF names none of its ids)", "no Install row"),
                           ("RD LOG-MISSING 1-rec C:\\WINDOWS\\RDCUW95.REC", blk("1-rec", "RDCUW95 1"),
                            "a record there"),
                           ("USBD     SYS", "RDCUXHCI SYS", "a driver image in the listing"),
                           (" Directory of X", "RDCUXHCW INF", "a package INF in INF\\OTHER")):
        c, _, _ = ev("r11", good.replace(old, new))
        ok("r11 with %s fails" % what, not all(p for _, p in c))
    c, _, _ = ev("r11", good.replace("RD LOG-END 1-other", "RD LOG-END 1-drivers"))
    ok("r11 with the INF listing cut (another block's end) fails", not all(p for _, p in c))
    inst = "PCI\\VEN_1B36&DEV_000D\\BUS_00&DEV_05&FUNC_00"
    sdbg = "WINWDM PnP: %s: START_DEVICE 00000000\r\n" % inst
    spci = "REGEDIT4\r\n\r\n[HKEY_LOCAL_MACHINE\\Enum\\%s]\r\n\"Driver\"=\"USB\\\\0000\"\r\n" % inst
    scls = ("REGEDIT4\r\n\r\n[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\USB\\0000]\r\n"
            "\"DevLoader\"=\"*WDMKIT\"\r\n\"NTMPDriver\"=\"rdcuxhci.sys\"\r\n")
    ok("served: the controller's own driver key read", served(sdbg, spci, scls, "xhci"))
    ok("served: its driver key another's fails", not served(sdbg, spci.replace("0000\"", "0001\""), scls, "xhci"))
    ok("served: another image fails", not served(sdbg, spci, scls.replace("rdcuxhci", "rdcuehci"), "xhci"))
    ok("served: another device started fails",
       not served(sdbg.replace("1B36&DEV_000D", "8086&DEV_7020"), spci.replace("1B36&DEV_000D", "8086&DEV_7020"),
                  scls, "xhci"))
    ok("served: not started fails", not served(sdbg.replace("00000000", "C0000001"), spci, scls, "xhci"))
    def screen(shift):
        rgb = bytearray(bytes(DESKTOP) * (640 * 480))
        if shift is not None:
            for y in range(BOX_ROWS[0], BOX_ROWS[1] + 1):
                for x in range(BOX_SPAN[0] + shift, BOX_SPAN[1] + shift + 1):
                    rgb[(y * 640 + x) * 3:(y * 640 + x) * 3 + 3] = bytes(BOX_BAR)
        return 640, 480, bytes(rgb)
    w0, h0, s0 = screen(0)
    own = {k: region_hash(w0, s0, *k) for k in BOX_MARKS}
    ok("a bar where the box's stands, its own marks: a box", is_box(w0, h0, s0, own))
    ok("a bar where the box's stands without the box's title and choice (another window): no box",
       not is_box(w0, h0, s0))
    ok("the desktop alone: no box", not is_box(*screen(None), marks=own))
    ok("a bar 40 pixels to the right: no box", not is_box(*screen(40), marks=own))
    ok("a screen of another size: no box", not is_box(800, 600, bytes(DESKTOP) * (800 * 600), own))

    def wscreen(dx, dy, panel=True):
        rgb = bytearray(bytes(DESKTOP) * (640 * 480))
        for y in range(WIZ_ROWS[0] + dy, WIZ_ROWS[1] + dy + 1):
            for x in range(WIZ_SPAN[0] + dx, WIZ_SPAN[1] + dx + 1):
                rgb[(y * 640 + x) * 3:(y * 640 + x) * 3 + 3] = bytes(BOX_BAR)
        if panel:
            for y in range(WIZ_PANEL_ROWS[0] + dy, WIZ_PANEL_ROWS[1] + dy + 1):
                start = (y * 640 + WIZ_PANEL_LEFT + dx) * 3
                rgb[start:start + len(WIZ_PANEL_ROW)] = WIZ_PANEL_ROW
        return 640, 480, bytes(rgb)
    w1s = wscreen(0, 0)
    wown = {k: region_hash(w1s[0], w1s[2], *k) for k in WIZ_MARKS}
    ok("a wizard's title bar and picture panel: a wizard", is_wizard(*w1s, marks=wown))
    ok("the same title bar without the picture panel: no wizard",
       not is_wizard(*wscreen(0, 0, panel=False), marks=wown))
    for d in (22, 44):
        ok("a wizard's title bar and picture panel %d pixels down and right: a wizard" % d,
           is_wizard(*wscreen(d, d), marks=wown))
    ok("the same without the wizard's title: no wizard", not is_wizard(*w1s))
    ok("a wizard's bar 40 pixels to the right: no wizard", not is_wizard(*wscreen(40, 0), marks=wown))
    ok("the box's screen: no wizard", not is_wizard(w0, h0, s0, wown))
    ppm = os.path.join(work, "cut.ppm")
    with open(ppm, "wb") as fh:
        fh.write(b"P6\n640 480\n255\n" + bytes(100))
    try:
        read_ppm(ppm)
        ok("a PPM cut short: refused", False)
    except ValueError:
        ok("a PPM cut short: refused", True)
    with open(ppm, "wb") as fh:
        fh.write(b"P6\n640")
    try:
        read_ppm(ppm)
        ok("a PPM header cut short: refused", False)
    except ValueError:
        ok("a PPM header cut short: refused", True)
    os.remove(ppm)
    c, _, _ = ev("r1", good.replace("RD EXIT 1 list 0", "RD EXIT 1 list 1").replace(
        "xHCI Install usbd.sys", "This Windows needs rdc-winwdm 1.7 or later, installed first, "
        "and it was not\r\nfound"))
    ok("r1 made-up logs: every check passes", all(p for _, p in c))
    # w1 and m2 over made-up logs, each required line taken away or turned
    # in turn
    ver = blk("1-ver", "Windows 95. [Version 4.00.1111]")
    msg = ("This Windows needs rdc-winwdm 1.7 or later, installed first, and it was not found: "
           "HKLM\\System\\CurrentControlSet\\Services\\VxD\\WDMKIT is not in the registry. Install rdc-winwdm first "
           "(from the releases of github.com/Retro-Driver-Consortium/rdc-winwdm; SETUP.EXE at the top of the unzipped folder), restart Windows, then run this Setup "
           "again. Nothing has been changed.")
    wlog = "[02:08:20.220] winwdm: no key (95; HKLM\\System\\CurrentControlSet\\Services\\VxD\\WDMKIT); " \
           "stopped before any change"
    w1 = ser(*((imp[0], "RD START 1 begin w1", ver, "RD STEP 1 install", "RD EXIT 1 install 1",
                blk("1-install-text", msg), blk("1-install-log", wlog)) + rest +
               ("RD LOG-MISSING 1-vxd C:\\RDC\\OUT\\1VXD.REG", "RD START 1 end w1")))
    ok("w1's made-up message holds the installer's text once", w1.count(msg) == 1)
    for name, log in (("", w1), (", wrapped at 79 columns", w1.replace(msg, "\r\n".join(textwrap.wrap(msg, 79))))):
        c, _, _ = ev("w1", log)
        ok("w1 made-up logs%s: every check passes" % name, all(p for _, p in c))
    for old, new, what in (("RD EXIT 1 install 1", "RD EXIT 1 install 3", "install exit 3"),
                           (" is not in the registry", " is not there", "another verdict"),
                           ("the top of the unzipped folder", "its NT3 folder", "the NT3 folder named"),
                           ("winwdm: no key (95;", "winwdm: found (95;", "the log's verdict found"),
                           ("RD LOG-MISSING 1-vxd C:\\RDC\\OUT\\1VXD.REG",
                            blk("1-vxd", "\"StaticVxD\"=\"C:\\\\WINDOWS\\\\WINWDM\\\\WINWDM.386\""),
                            "WDMKIT written"),
                           ("4.00.1111", "4.00.950", "the first release"),
                           ("RD LOG-MISSING 1-rec C:\\WINDOWS\\RDCUW95.REC", blk("1-rec", "RDCUW95 1"),
                            "a record there")):
        c, _, _ = ev("w1", w1.replace(old, new))
        ok("w1 with %s fails" % what, not all(p for _, p in c))
    rdcusb = blk("0-reg-rdcusb", "REGEDIT4\r\n\r\n[%s]\r\n\"RdcUsbInterruptMode\"=dword:00000004\r\n"
                                 "\"RdcUsbLogDebugView\"=dword:00000001" % RDCUSB_KEY)
    m1 = ser(*(imp + (rdcusb, "RD START 1 begin m2", ver, "RD STEP 1 install", "RD EXIT 1 install 3",
                      blk("1-install-text", "Install"), blk("1-install-log", "RESULT installed-restart")) + rest +
               ("RD START 1 end m2",)))
    m2s = ser("RD START 2 begin m2", blk("2-dyn", dyn), blk("2-pci", spci), blk("2-cls", scls),
              blk("2-other", "RDCUXHCW INF"), blk("2-drivers", "RDCUXHCI SYS"),
              blk("2-rdcusb", "REGEDIT4\r\n\r\n[%s]\r\n\"RdcUsbInterruptMode\"=dword:00000004" % RDCUSB_KEY),
              "RD START 2 end m2")
    m2d = (sdbg + "WINWDM PnP: USB\\RDCUXHCI_ROOT_HUB\\0: Create_DevNode 0, devnode c1187a94\r\n"
           "WINWDM PnP: USB\\RDCUXHCI_ROOT_HUB\\0: START_DEVICE 00000000\r\n"
           "WINWDM PnP: USB\\VID_0627&PID_0001\\28754-0000:00:05.0-1: Create_DevNode 0, devnode c1187c38\r\n"
           "plat.facts=00280101\r\nintr.mode.read=00000004\r\nintr.mode=00000000\r\nintr.delivery=00000001\r\n"
           "intr.reason=00000001\r\n")

    def ev2(leg, s1, s2, d2):
        for name, text in (("start1-serial.log", s1), ("start2-serial.log", s2), ("start2-debugcon.log", d2)):
            with open(os.path.join(run, name), "w") as fh:
                fh.write(text)
        return checks(leg, run)
    c, f, _ = ev2("m2", m1, m2s, m2d)
    for w, p in c:
        if not p:
            print("      made-up m2 check failed: %s" % w)
    ok("m2 made-up logs: every check passes", all(p for _, p in c))
    ok("m2: the notes' values kept among the facts",
       f.get("m2", {}).get("plat.facts") == ["00280101"] and f["m2"]["intr.mode.read"] == ["00000004"])
    for s1, s2, d2, what in (
            (m1.replace(rdcusb, ""), m2s, m2d, "no read-back of Services\\RdcUsb"),
            (m1.replace("RD EXIT 1 install 3", "RD EXIT 1 install 0"), m2s, m2d, "install exit 0"),
            (m1, m2s.replace("dword:00000004", "dword:00000000"), m2d, "the 4 gone after the install"),
            (m1, m2s, m2d.replace("intr.mode.read=00000004", "intr.mode.read=FFFFFFFF"), "the 4 not read"),
            (m1, m2s, m2d + "intr.mode=00000004\r\n", "a note of mode 4 in force"),
            (m1, m2s, m2d + "msg4.init=FFFFFFFF\r\n", "a msg4. note"),
            (m1, m2s, m2d.replace("plat.facts=00280101", "plat.facts=00080202"), "the platform answer NT"),
            (m1, m2s, m2d.replace("WINWDM PnP: USB\\VID_0627", "x"), "no device behind the root hub"),
            (m1, m2s, m2d.replace(sdbg, ""), "the controller not started")):
        c, _, _ = ev2("m2", s1, s2, d2)
        ok("m2 with %s fails" % what, not all(p for _, p in c))
    shutil.rmtree(run)
    print("selftest: %d failure(s)" % len(fails))
    return 1 if fails else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    for name in ("leg", "selftest"):
        s = sub.add_parser(name)
        if name == "leg":
            s.add_argument("leg", choices=sorted(LEGS))
            s.add_argument("--base", required=True)
            s.add_argument("--run", required=True)
            s.add_argument("--qemu", default=shutil.which("qemu-system-i386") or "qemu-system-i386")
            s.add_argument("--port", type=int, default=int(os.environ.get("GUESTQ_PORTBASE") or 4560))
            s.add_argument("--seconds", type=int, default=1500, help="each Windows start's limit")
            s.add_argument("--hash-base", action="store_true")
        else:
            s.add_argument("--work", required=True)
        s.add_argument("--boot", required=True)
        s.add_argument("--pkg", required=True)
        s.add_argument("--prev-pkg", help="unpacked earlier release with binaries (required for u1)")
        s.add_argument("--winwdm")
        s.add_argument("--winwdm-version", help="that kit's version, as its Setup registers it (1.9)")
        s.add_argument("--install-bat", default=os.path.join(HERE, "..", "..", "..", "src", "installer",
                                                             "INSTALL.BAT"))
    s = sub.add_parser("check")
    s.add_argument("leg", choices=sorted(LEGS))
    s.add_argument("run")
    a = ap.parse_args()
    if getattr(a, "winwdm", None) and not re.fullmatch(r"[0-9]+(\.[0-9]+)+", a.winwdm_version or ""):
        ap.error("--winwdm needs --winwdm-version, the version of the kit it comes from")
    if a.cmd == "selftest":
        if not a.winwdm:
            raise SystemExit("selftest needs --winwdm")
        return selftest(a)
    if a.cmd == "check":
        c, f, _ = checks(a.leg, os.path.abspath(a.run))
        for w, p in c:
            print("%s  %s" % ("PASS" if p else "FAIL", w))
        print(json.dumps(f, indent=1))
        return 0 if all(p for _, p in c) else 1
    rc = 2
    hashes = {}
    try:
        rc, hashes = go(a)
    finally:
        rc = finish(a, rc, hashes)
    return rc


if __name__ == "__main__":
    sys.exit(main())
