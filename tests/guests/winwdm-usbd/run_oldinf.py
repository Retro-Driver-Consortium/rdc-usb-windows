"""The older systems' INF rig: a package's INF installed on Windows NT 3.1,
3.51 and 4.0 by HOSTCTL /inf and on Windows 95 by its Add New Hardware wizard, the
controllers started under rdc-winwdm, and the readings held to what the INF
says (oldinf.py).

  run_oldinf.py nt   --system nt40|nt351|nt35|nt31 --leg xhci|ich9|ohci|uhci --inf NAME
                     --base IMG --pkg DIR --run DIR [--qemu EXE] [--port N]
                     [--timeout S]
  run_oldinf.py w95  --system osr2|rtm --leg xhci|ich9|uhci|ohci --inf NAME
                     --base IMG --boot IMG --pkg DIR --run DIR [--qemu EXE]
                     [--port N] [--seconds S]
  run_oldinf.py check nt|w95 --leg LEG --inf FILE DIR
                     the checks again over a run folder
  run_oldinf.py selftest --pkg DIR [--boot IMG] [--work DIR]
                     host only: the media each leg makes and the checks over
                     the package's own INFs

--pkg is a folder holding WDMHOST.SYS, HOSTCTL.EXE and WINWDM.386 (rdc-winwdm's
build) and the INF named by --inf with the image it installs
(out\\pkg\\<flavour>\\95\\ or nt3-4\\: rdcuxhcw.inf and rdcuxhci.sys, or rdcuehcw.inf
and rdcuehci.sys). For Windows 95 it also holds every file its Windows 95
install sections copy.
It is used as a package folder: nothing is written to it.
--base is the installed system's disk, only read: the run works on a qcow2
overlay in --run, deleted at the end. The exit code: 0 no check failed (a check
whose evidence the system cannot give is NOT READ and says so), 1 a check
failed, 2 the run did not finish, 3 the guest stopped (a blue screen).

This is run_wwusbd.py's rig (its Guest, NtRun and media) with the INF's own
files in place of the usbd.sys test drivers; README.md says what each leg
proves.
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
sys.path.insert(0, HERE)
import oldinf as O  # noqa: E402
import run_wwusbd as W  # noqa: E402

floppy = W.floppy
HOST_FILES = ["WDMHOST.SYS", "HOSTCTL.EXE", "WINWDM.386"]
NT_SYSTEMS = ("nt40", "nt351", "nt35", "nt31")
W95_SYSTEMS = ("osr2", "rtm")
WRITE_REG = "HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\WDMHOST\\Drivers"


def read_text(path):
    with open(path, "rb") as f:
        return f.read().decode("latin-1").replace("\r\n", "\n")


# ---------------------------------------------------------------- the package

def package(pkg, inf, *, w95=False):
    """(inf text, service, image file name, {name: sha256}) of --pkg for the
    INF; stops when a file is missing."""
    need = HOST_FILES + [inf]
    miss = [n for n in need if not os.path.isfile(os.path.join(pkg, n))]
    if miss:
        raise SystemExit("package %s lacks %s" % (pkg, ", ".join(miss)))
    text = read_text(os.path.join(pkg, inf))
    name, image = O.inf_service(text)
    if not name:
        raise SystemExit("%s names no service with flag 0x2" % inf)
    if not os.path.isfile(os.path.join(pkg, image)):
        raise SystemExit("package %s lacks %s, the image %s installs" % (pkg, image, inf))
    paths = {n: os.path.join(pkg, n) for n in need + [image]}
    if w95:
        try:
            sources = w95_inf_files(pkg, inf)
        except (OSError, ValueError) as e:
            raise SystemExit(str(e)) from e
        recorded = {n.lower() for n in paths}
        for path in sources:
            basename = os.path.basename(path)
            if basename.lower() not in recorded:
                paths[basename] = path
    return text, name, image, {n: W.sha256(path) for n, path in paths.items()}


# ---------------------------------------------------------------- NT media

def nt_run_cmd(system, leg, inf, name, image):
    """RUN.CMD: the install by HOSTCTL /inf, the host's start, a pause, the
    tree and the log, the registry export of each distinct controller class
    id's key (NT 4.0 only: NT 3.51's REGEDIT has no /E), and, on the leg
    whose INF sets RdcUsbOhciOutPackets, a second export after a registry
    file sets it (NT 4.0; on the older systems the floppy's INF sets it,
    nt_inf_bytes)."""
    spec = O.LEGS[leg]
    cls_ids = O.leg_cls_ids(leg)
    lines = ["@echo off",
             "a:\\hostctl install %s a:\\%s /inf a:\\%s > a:\\inst.txt" % (name, image, inf)]
    if system == "nt40":
        for i, cls in enumerate(cls_ids):
            key = "%s\\%s\\AddReg\\%s\\Driver" % (WRITE_REG, name, cls.replace("\\", "#"))
            lines.append("regedit /e a:\\reg%d.txt \"%s\"" % (i, key))
        if spec.get("outpackets"):
            first = "%s\\%s\\AddReg\\%s\\Driver" % (WRITE_REG, name, cls_ids[0].replace("\\", "#"))
            lines.append("regedit /s a:\\setpkt.reg")
            lines.append("regedit /e a:\\reg2.txt \"%s\"" % first)
    lines += ["a:\\hostctl start > a:\\start.txt",
              "a:\\hostctl hold NUL 20 > nul",
              "a:\\hostctl tree > a:\\tree.txt",
              "a:\\hostctl log > a:\\log.txt",
              # a stop and a remove of the first controller (node 0, the
              # host's first match), after the tree the checks read
              "a:\\hostctl restart 0 > a:\\restart.txt",
              "a:\\hostctl hold NUL 10 > nul",
              "a:\\hostctl eject 0 > a:\\eject.txt",
              "a:\\hostctl hold NUL 10 > nul",
              "a:\\hostctl tree > a:\\tree2.txt",
              "echo DONE > a:\\done.txt"]
    return "\n".join(lines) + "\n"


def nt_setpkt_reg(name, leg):
    spec = O.LEGS[leg]
    first = O.CTL[spec["ctl"][0]]["cls"].replace("\\", "#")
    return ("REGEDIT4\n\n[%s\\%s\\AddReg\\%s\\Driver]\n\"RdcUsbOhciOutPackets\"=dword:%08x\n"
            % (WRITE_REG, name, first, spec["outpackets"]))


# the older systems whose floppy INF carries the budget (nt_inf_bytes)
OUTPACKETS_SYSTEMS = ("nt351", "nt35", "nt31")
OUTPACKETS_LINE = re.compile(rb"(?im)^(HKR,,RdcUsbOhciOutPackets,0x00010003,)0(\r?)$")
# any DWORD line of the setting, as the package writes it (0x00010003) or as
# --inf-value sets it (0x00010001, set_inf_values)
OUTPACKETS_ANY = re.compile(rb"(?im)^HKR,,RdcUsbOhciOutPackets,0x000100[0-9a-f]{2},")
OUTPACKETS_GIVEN = re.compile(rb"(?im)^HKR,,RdcUsbOhciOutPackets,0x00010001,\d+\r?$")


OUTPACKETS_95 = re.compile(rb"^HKR,,RdcUsbOhciOutPackets,[13],[0-9A-Fa-f]{2},[0-9A-Fa-f]{2},"
                           rb"[0-9A-Fa-f]{2},[0-9A-Fa-f]{2}$")
OUTPACKETS_NT = re.compile(rb"^HKR,,RdcUsbOhciOutPackets,(0x00010003,0|0x00010001,\d+)$")


def outpackets_rows(data, leg):
    """Every row of the INF that names RdcUsbOhciOutPackets (case, spacing
    and indentation aside; comments after ';' left out) is either the one
    DWORD row the rewrite reads, written exactly as the package (or
    --inf-value) writes it, or a Windows 95 binary row in a section whose
    name says 95. Anything else, a second NT row above all (HOSTCTL applies
    the last row it reads), refuses the floppy."""
    section, nt = b"", 0
    for raw in data.split(b"\n"):
        line = raw.split(b";", 1)[0].strip()
        m = re.match(rb"^\[([^\]]+)\]$", line)
        if m:
            section = m.group(1).strip().lower()
            continue
        if b"rdcusbohcioutpackets" not in line.lower():
            continue
        # the row as written before any comment: no indentation, no spacing
        pre = raw.split(b";", 1)[0].rstrip(b" \t\r")
        if b"95" in section and OUTPACKETS_95.match(line) and pre == line:
            continue
        if OUTPACKETS_NT.match(line) and pre == line and b"95" not in section:
            nt += 1
            continue
        raise SystemExit("%s: the INF defines RdcUsbOhciOutPackets in an unexpected form: %r" % (leg, raw.strip()))
    if nt != 1:
        raise SystemExit("%s: the INF has %d RdcUsbOhciOutPackets DWORD rows, not one" % (leg, nt))


def nt_inf_bytes(data, system, leg):
    """The INF as the floppy holds it. On a leg with an OUT packet budget
    (the test setting RdcUsbOhciOutPackets, rdc-usb-core record 0009: QEMU's
    OHCI stops the controller, "Too many endpoint descriptors in loop", on
    an OUT transfer of more than 33 packets in one pass) on NT 3.51, 3.5 and
    3.1, whose REGEDIT imports no registry file, the INF's own settings line
    at the package's default 0 writes the budget instead, and HOSTCTL /inf
    puts it in the host's key before the start. A value a run set with
    --inf-value (a 0x00010001 line) is kept as given. NT 4.0, any other
    system and every other leg keep the INF as it is (NT 4.0 sets the budget
    with SETPKT.REG after the install). The INF must hold exactly one DWORD
    line of that setting, else no floppy is made."""
    n = O.LEGS[leg].get("outpackets")
    if n:
        outpackets_rows(data, leg)      # on every system of the leg
    if not n or system not in OUTPACKETS_SYSTEMS:
        return data
    if len(OUTPACKETS_ANY.findall(data)) != 1:
        raise SystemExit("%s: the INF has not one RdcUsbOhciOutPackets DWORD line" % leg)
    if OUTPACKETS_GIVEN.search(data):
        return data
    if not OUTPACKETS_LINE.search(data):
        raise SystemExit("%s: the INF's RdcUsbOhciOutPackets line is neither the default 0 nor --inf-value's" % leg)
    return OUTPACKETS_LINE.sub(lambda m: m.group(1) + str(n).encode("ascii") + m.group(2), data)


def nt_floppy(pkg, system, leg, inf, name, image, out, work):
    stage = os.path.join(work, "floppy-files")
    os.makedirs(stage, exist_ok=True)
    files = []
    for n in ("WDMHOST.SYS", "HOSTCTL.EXE", image, inf):
        dst = os.path.join(stage, n.upper())
        shutil.copyfile(os.path.join(pkg, n), dst)
        files.append(dst)
    dst = os.path.join(stage, inf.upper())
    with open(dst, "rb") as f:
        data = f.read()
    with open(dst, "wb") as f:
        f.write(nt_inf_bytes(data, system, leg))
    with open(os.path.join(stage, "RUN.CMD"), "wb") as f:
        f.write(W.crlf(nt_run_cmd(system, leg, inf, name, image)))
    files.append(os.path.join(stage, "RUN.CMD"))
    if O.LEGS[leg].get("outpackets") and system == "nt40":
        with open(os.path.join(stage, "SETPKT.REG"), "wb") as f:
            f.write(W.crlf(nt_setpkt_reg(name, leg)))
        files.append(os.path.join(stage, "SETPKT.REG"))
    floppy.make(out, files, label="OLDINF")
    return files


def machine_args(leg, work):
    """QEMU's -device and -drive arguments of a leg's machine; the stick's
    image is made in WORK."""
    out = []
    for d in O.LEGS[leg]["devices"]:
        if d.startswith("-drive:"):
            stick = os.path.join(work, "stick.img")
            out += ["-drive", d[7:].replace("@STICK@", stick.replace("\\", "/"))]
        else:
            out += ["-device", d]
    return out


def needs_stick(leg):
    """The leg's machine has the stick's drive."""
    return any(d.startswith("-drive:") and "@STICK@" in d for d in O.LEGS[leg]["devices"])


def make_stick(work):
    p = os.path.join(work, "stick.img")
    with open(p, "wb") as f:
        f.truncate(8 * 1024 * 1024)
    return p


def nt_qemu_args(system, disk, fl, run, leg):
    import ntvm
    args = ntvm.qemu_command(system, disk, 0, floppy=fl, boot="c",
                             extra=["-debugcon", "file:%s" % os.path.join(run, "debugcon.log"),
                                    "-global", "isa-debugcon.iobase=0xe9"] + machine_args(leg, run),
                             log=os.path.join(run, "com1.log"))
    args = O.with_rdvga(args[1:])
    i = args.index("-qmp")
    del args[i:i + 2]
    return args


class OldNtRun(W.NtRun):
    """One NT reading of an INF: run_wwusbd's harness steps with this rig's
    floppy and machine."""

    def go(self):
        a = self.a
        os.makedirs(self.run, exist_ok=True)
        disk = os.path.join(self.run, "disk.qcow2")
        fl = os.path.join(self.run, "floppy.img")
        if needs_stick(a.leg):
            make_stick(self.run)
        getattr(a, "nt_media", nt_floppy)(a.pkg, a.system, a.leg, a.inf, a.name, a.image, fl, self.run)
        W.overlay(W.qemu_img_for(a.qemu), a.base, disk)
        W.say(self.run, "overlay on %s" % a.base)
        # a leg with two media starts with the first one (a.first_floppy)
        first = os.path.join(self.run, getattr(a, "first_floppy", "") or "floppy.img")
        self.g = W.Guest(a.qemu, nt_qemu_args(a.system, disk, first, self.run, a.leg)
                         + getattr(a, "extra_machine", []), self.run, a.port, "nt")
        rc = 2
        try:
            rc = self.steps()
        finally:
            self.g.quit()
            W.say(self.run, "QEMU ended")
            self.collect(fl)
            for f in (disk, os.path.join(self.run, "vram.bin"), os.path.join(self.run, "settle.ppm"),
                      os.path.join(self.run, "stick.img"), os.path.join(self.run, "stick2.img")):
                try:
                    os.remove(f)
                except OSError:
                    pass
        return rc


def nt_texts(run, system, leg):
    """The texts a finished NT run left in RUN."""
    fl = os.path.join(run, "floppy")

    def get(n):
        p = os.path.join(fl, n)
        return read_text(p) if os.path.isfile(p) else None
    t = {"inst": get("INST.TXT") or "", "tree": get("TREE.TXT") or "",
         "log": read_text(os.path.join(run, "debugcon.log")) if os.path.isfile(os.path.join(run, "debugcon.log")) else ""}
    # NT 4.0's REGEDIT /E, one export per distinct controller class id; a
    # missing file there is a missing key, not a system without it
    if system == "nt40":
        t["reg"] = {cls: (get("REG%d.TXT" % i) or "") for i, cls in enumerate(O.leg_cls_ids(leg))}
        t["reg2"] = get("REG2.TXT") or ""
    else:
        t["reg"] = None
        t["reg2"] = None
    return t


# ---------------------------------------------------------------- results

def set_inf_values(text, values):
    """The INF's text with each NAME of values (NAME -> decimal string) set
    in both of the older systems' forms: "HKR,,NAME,3,b0,b1,b2,b3" (a binary
    DWORD, Windows 95 and HOSTCTL /inf) becomes "HKR,,NAME,1,..." with the
    value's four bytes, and "HKR,,NAME,0x000100nn,v" a plain REG_DWORD
    (0x00010001) of the value. A name with no line is an error."""
    import re as _re
    for name, value in values.items():
        v = int(value, 0)
        le = ",".join("%02x" % ((v >> (8 * i)) & 0xFF) for i in range(4))
        n_all = 0
        pat = _re.compile(r"(?im)^(HKR,,%s,)[0-9]+,[0-9A-Fa-f]{2},[0-9A-Fa-f]{2},[0-9A-Fa-f]{2},[0-9A-Fa-f]{2}(?=[ \t]*\r?$)"
                          % _re.escape(name))
        text, n = pat.subn(lambda m: m.group(1) + "1," + le, text)
        n_all += n
        pat = _re.compile(r"(?im)^(HKR,,%s,)0x000100[0-9A-Fa-f]{2},[^\r\n]*" % _re.escape(name))
        text, n = pat.subn(lambda m: m.group(1) + "0x00010001,%d" % v, text)
        n_all += n
        if not n_all:
            raise SystemExit("the INF has no HKR,,%s line to set (--inf-value)" % name)
    return text


# The interrupt notes on port 0xE9 (RdcUsbLogDebugView 1): rdc-usb-core's
# intr.delivery (XHCI_POLL_DELIVERY_*: 0 none, 1 line, 2 poll, 3 MSI,
# 4 MSI-X, 5 message), intr.reason and msi4nt's msg4.* (msg4.status, and on a
# refusal before the library msg4.system / msg4.init / intr.reason 22).
INTR_NOTES = ("intr.mode.read", "intr.mode", "intr.delivery", "intr.reason", "msg4.status", "msg4.system",
              "msg4.init", "msg4.kernel", "msg4.refused", "msg4.connect.live", "log.debugview")


def interrupt_notes(text):
    import re as _re
    got = {}
    for m in _re.finditer(r"(?m)\b(" + "|".join(_re.escape(n) for n in INTR_NOTES) + r")=([0-9A-Fa-f]{8})\b", text):
        got.setdefault(m.group(1), []).append(int(m.group(2), 16))
    return got


def refusal_checks(notes, mode):
    """Mode 4 under WDMHOST.SYS (NT 3.1 to 4.0): the start read the mode
    asked for, was refused before anything was programmed (no message
    delivery, no msg4.connect.live), and the refusal is in the log
    (msg4.refused, msg4.system or msg4.init, or an intr.reason)."""
    out = []
    read = notes.get("intr.mode.read") or notes.get("intr.mode") or []
    out.append(("mode %s read from the driver key (intr.mode.read)" % mode,
                O.PASS if int(mode) in read else O.FAIL, "intr.mode.read %s" % read))
    dl = notes.get("intr.delivery", [])
    out.append(("no message-signalled delivery under WDMHOST.SYS (the last intr.delivery is not 3, 4 or 5; the first note is the tentative 5, capability not read)",
                O.PASS if dl and dl[-1] not in (3, 4, 5) else O.FAIL, "intr.delivery %s" % dl))
    out.append(("nothing connected (no msg4.connect.live)",
                O.PASS if not notes.get("msg4.connect.live") else O.FAIL, "%s" % notes.get("msg4.connect.live")))
    why = {k: notes[k] for k in ("msg4.refused", "msg4.system", "msg4.init", "msg4.kernel", "msg4.status",
                                 "intr.reason") if k in notes}
    out.append(("the refusal logged (msg4.refused / msg4.system / msg4.init / intr.reason)",
                O.PASS if any(k in why for k in ("msg4.refused", "msg4.system", "msg4.init")) or
                notes.get("intr.reason") else O.FAIL, "%s" % why))
    return out


def floppy_inf(run, inf):
    """The INF the NT floppy held and its SHA-256 (it differs from the
    package's where the budget was written on it), read back from the built
    image (floppy.img in the run folder). Where no image was built (the
    floppy's files did not fit, or the run stopped before), or the image has
    no such file, or the image cannot be read (a write cut short by a full
    disk), the hash is "unavailable": the staged copy in floppy-files is not
    taken for the floppy's, and result.json is written all the same."""
    image = os.path.join(run, "floppy.img")
    name = str(inf).upper()
    try:
        # a whole 1.44 MB image only: a write cut short in the data area
        # would read back as a shorter file without an error
        if os.path.getsize(image) != floppy.SECTOR * floppy.SECTORS:
            raise ValueError("not a whole floppy image")
        size = [e[2] for e in floppy.entries(image)[1] if e[0].upper() == name]
        data = floppy.get(image, name)
        if size != [len(data)]:
            raise ValueError("the file reads back short")
    except Exception:   # any failure to read it back (a missing, partly written or bad image)
        data = None
    return {"name": name, "sha256": hashlib.sha256(data).hexdigest() if data is not None else "unavailable"}


def finish(kind, a, rc, hashes, inf_text):
    run = os.path.abspath(a.run)
    res = []
    if kind == "w95":
        w95_collect_files(run)
    if rc in (0, 1):
        t = nt_texts(run, a.system, a.leg) if kind == "nt" else w95_texts(run)
        res = O.nt_checks(a.leg, inf_text, t, a.system) if kind == "nt" else O.w95_checks(a.leg, inf_text, t, a.system)
    observed = []
    if getattr(a, "expect_refusal", False) and rc in (0, 1):
        # Mode 4 under WDMHOST.SYS is refused by design (record 0009, section 13): the controller is not
        # served in this start, so the device checks are kept as observed only and the verdict is the refusal's.
        observed = [{"what": w, "verdict": v, "detail": d} for w, v, d in res]
        log = read_text(os.path.join(run, "debugcon.log")) if os.path.isfile(os.path.join(run, "debugcon.log")) else ""
        mode = dict(x.split("=", 1) for x in (a.inf_value or [])).get("RdcUsbInterruptMode", "4")
        res = refusal_checks(interrupt_notes(log), mode)
    failed = any(v == O.FAIL for _, v, _ in res)
    if rc == 0 and (failed or not res):
        rc = 1
    result = {"kind": kind, "leg": a.leg, "system": a.system, "inf": a.inf, "base": a.base,
              "base_sha256": W.sha256(a.base) if a.hash_base else "not read", "package": hashes,
              "harness_exit": rc, "verdict": O.verdict(res) if res else "NOT READ",
              "checks": [{"what": w, "verdict": v, "detail": d} for w, v, d in res], "exit": rc,
              "inf_values": getattr(a, "inf_value", None) or [], "observed": observed,
              "floppy_inf": floppy_inf(run, a.inf) if kind == "nt" else None}
    with open(os.path.join(run, "result.json"), "w") as f:
        json.dump(result, f, indent=1)
    for w, v, d in res:
        W.say(run, "%s  %s%s" % (v, w, "  [%s]" % d if v != O.PASS and d else ""))
    W.say(run, "exit %d" % rc)
    return rc


# ---------------------------------------------------------------- Windows 95

# The standard VGA with an id, as tests/guests/installer/inst_w95.py has it:
# every keyboard of oldinf.LEGS is bound to it (display=rdvga), so that keys
# sent by QMP's sendkey reach the PS/2 keyboard and not a USB keyboard that has
# no driver before the install. Both the NT and the Windows 95 machines.
W.W95_ARGS = O.with_rdvga(W.W95_ARGS)

W95_SETUP_REG = ("REGEDIT4\n\n[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\VxD\\WDMKIT]\n"
                 "\"StaticVxD\"=\"C:\\\\WINDOWS\\\\WINWDM\\\\WINWDM.386\"\n\n"
                 "[HKEY_LOCAL_MACHINE\\Software\\Microsoft\\Windows\\CurrentVersion\\Run]\n"
                 "\"RdcuCollect\"=\"A:\\\\COLLECT.BAT\"\n")


def w95_collect_bat(image):
    """A:\\COLLECT.BAT, run at every logon by the Run value SETUP.REG writes:
    when the image is installed, the two registry branches the 95 checks read
    (Services\\Class\\USB and Enum, never a branch that holds a product key)
    and SYSTEM32\\DRIVERS' listing are exported to the floppy, then DONE.TXT
    ends the rig's wait. Before the wizard has installed the image it does
    nothing, so the first logon is not disturbed."""
    return ("@echo off\n"
            "C:\n"
            "IF NOT EXIST C:\\WINDOWS\\SYSTEM32\\DRIVERS\\%s GOTO done\n"
            "start /w regedit /e A:\\CLS.REG \"HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\USB\"\n"
            "start /w regedit /e A:\\ENUMUSB.REG \"HKEY_LOCAL_MACHINE\\Enum\\USB\"\n"
            "start /w regedit /e A:\\ENUMPCI.REG \"HKEY_LOCAL_MACHINE\\Enum\\PCI\"\n"
            "dir /b C:\\WINDOWS\\SYSTEM32\\DRIVERS\\*.SYS > A:\\DRIVERS.TXT\n"
            "echo DONE > A:\\DONE.TXT\n"
            ":done\n"
            "exit\n" % image.upper())


def w95_setup_autoexec():
    """The set-up start (DOS, the boot floppy's MS-DOS 7.1): WINWDM.386 where
    rdc-winwdm's installer puts it, SETUP.REG at the root of C:, and CAUTO.BAT
    as C:\\AUTOEXEC.BAT. The registry import is not made here: the release's
    real-mode REGEDIT refuses the floppy's MS-DOS ("Incorrect MS-DOS
    version"); the disk's own DOS makes it at the first start from the disk
    (w95_disk_autoexec). The controller and its driver are the wizard's. A
    marker or export a base disk might hold is deleted, so that neither can
    stand for this run's."""
    lines = ["@ECHO OFF", "C:", "ECHO ##SETUP## > COM1",
             "MD C:\\WINDOWS\\SYSTEM32", "MD C:\\WINDOWS\\SYSTEM32\\DRIVERS", "MD C:\\WINDOWS\\WINWDM",
             "COPY B:\\WINWDM.386 C:\\WINDOWS\\WINWDM\\WINWDM.386",
             "IF EXIST C:\\REG.DON DEL C:\\REG.DON",
             "IF EXIST C:\\WINDOWS\\WDMKIT.REG DEL C:\\WINDOWS\\WDMKIT.REG",
             "COPY B:\\SETUP.REG C:\\SETUP.REG",
             "COPY B:\\CAUTO.BAT C:\\AUTOEXEC.BAT",
             "TYPE C:\\AUTOEXEC.BAT > COM1",
             "ECHO ##DONE## > COM1"]
    return "\n".join(lines) + "\n"


# The longest command line the DOS of Windows 95 takes is 127 characters; the
# export's arguments are held under this, with room (a test reads it).
DOS_ARGS_MAX = 120


def w95_disk_autoexec():
    """C:\\AUTOEXEC.BAT the set-up start leaves: at the first start from the
    disk, before Windows loads, the disk's own MS-DOS imports SETUP.REG and
    sends back on COM1 what the import left (WDMKIT's key, exported from
    C:\\WINDOWS so that the command line stays short, and only when the export
    file exists, after the one a base disk might hold was deleted); at later
    starts it does nothing. The base's own AUTOEXEC.BAT is "@ECHO OFF"."""
    rr = "REGEDIT.EXE /L:SYSTEM.DAT /R:USER.DAT"
    return "\n".join([
        "@ECHO OFF",
        "IF EXIST C:\\REG.DON GOTO end",
        "ECHO RD REG import>COM1",
        "CD \\WINDOWS",
        "IF EXIST WDMKIT.REG DEL WDMKIT.REG",
        rr + " C:\\SETUP.REG",
        rr + " /E WDMKIT.REG HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\VxD\\WDMKIT",
        "IF NOT EXIST WDMKIT.REG GOTO noexp",
        "ECHO RD LOG-BEGIN 0-reg-wdmkit>COM1", "TYPE WDMKIT.REG>COM1", "ECHO RD LOG-END 0-reg-wdmkit>COM1",
        ":noexp",
        "ECHO done>C:\\REG.DON",
        "ECHO RD REG end>COM1",
        ":end",
    ]) + "\n"


def w95_inf_files(pkg, inf):
    """Paths to the INF and its Windows 95 copy sources in the package."""
    files = {name.lower(): os.path.join(pkg, name) for name in os.listdir(pkg)}
    inf_path = files.get(inf.lower())
    if not inf_path or not os.path.isfile(inf_path):
        raise FileNotFoundError("package %s lacks %s" % (pkg, inf))
    try:
        sources = O.w95_copy_sources(read_text(inf_path))
    except ValueError as e:
        raise ValueError("%s: %s" % (inf_path, e)) from e
    paths = [inf_path]
    for name in sources:
        path = files.get(name.lower())
        if not path or not os.path.isfile(path):
            raise FileNotFoundError("package %s lacks %s required by %s for Windows 95" % (pkg, name, inf))
        if name.lower() == "collect.bat":
            raise ValueError("%s requires %s, the rig's collector filename" % (inf_path, name))
        paths.append(path)
    return paths


def w95_media(pkg, boot, inf, image, work):
    """A: the boot floppy with this rig's AUTOEXEC.BAT and CONFIG.SYS; B: the
    VxD and its registry file; and the wizard disk with the INF, its copy
    sources and the collector."""
    sources = w95_inf_files(pkg, inf)
    with open(boot, "rb") as f:
        fs = W.Fat12(f.read())
    for n in W.BOOT_DROP:
        fs.delete(n)
    fs.add("AUTOEXEC.BAT", W.crlf(w95_setup_autoexec()))
    fs.add("CONFIG.SYS", W.crlf("FILES=30\n"))
    a = os.path.join(work, "boot-a.img")
    with open(a, "wb") as f:
        f.write(fs.img)
    stage = os.path.join(work, "floppy-files")
    os.makedirs(stage, exist_ok=True)
    files = []
    shutil.copyfile(os.path.join(pkg, "WINWDM.386"), os.path.join(stage, "WINWDM.386"))
    files.append(os.path.join(stage, "WINWDM.386"))
    with open(os.path.join(stage, "SETUP.REG"), "wb") as f:
        f.write(W.crlf(W95_SETUP_REG))
    files.append(os.path.join(stage, "SETUP.REG"))
    with open(os.path.join(stage, "CAUTO.BAT"), "wb") as f:
        f.write(W.crlf(w95_disk_autoexec()))
    files.append(os.path.join(stage, "CAUTO.BAT"))
    b = os.path.join(work, "data-b.img")
    floppy.make(b, files, label="OLDINF")
    disk = os.path.join(work, "inf-disk")
    os.makedirs(disk, exist_ok=True)
    dfiles = []
    for src in sources:
        dst = os.path.join(disk, os.path.basename(src).upper())
        shutil.copyfile(src, dst)
        dfiles.append(dst)
    with open(os.path.join(disk, "COLLECT.BAT"), "wb") as f:
        f.write(W.crlf(w95_collect_bat(image)))
    dfiles.append(os.path.join(disk, "COLLECT.BAT"))
    c = os.path.join(work, "inf-c.img")
    floppy.make(c, dfiles, label="RDCUINF")
    return a, b, c


def w95_wizard_boot(a, run, label, args, limit, steps, done):
    """One Windows start: screens every a.shot seconds, the keys of STEPS
    ([(seconds from the start, key or 'type:text')]) sent, ended when
    done(debug console text) once the last key is sent, or after LIMIT
    seconds. A device starts before its wizard ends (the root hubs' wizards
    are still on the screen when they start), so every key is sent first."""
    serial = os.path.join(run, "%s-serial.log" % label)
    debug = os.path.join(run, "%s-debugcon.log" % label)
    for f in (serial, debug):
        open(f, "wb").close()
    g = W.Guest(a.qemu, W.W95_ARGS + args + ["-serial", "file:" + serial, "-debugcon", "file:" + debug],
                run, a.port, label)
    t0 = time.time()
    n, last, sent, finished = 0, -999, 0, False
    try:
        while time.time() - t0 < limit:
            time.sleep(2)
            t = time.time() - t0
            if g.p.poll() is not None:
                with open(os.path.join(run, "%s-exited.txt" % label), "w") as f:
                    f.write("QEMU ended by itself, exit %s\n" % g.p.returncode)
                break
            while sent < len(steps) and steps[sent][0] <= t:
                k = steps[sent][1]
                try:
                    if k.startswith("type:"):
                        g.q.type(k[5:])
                    else:
                        g.q.key(k)
                except Exception as e:
                    W.say(run, "key %r: %r" % (k, e))
                W.say(run, "%s t=%d key %s" % (label, t, k))
                sent += 1
            if t - last >= a.shot:
                last = t
                n += 1
                g.shot(os.path.join(run, "%s-%03d.png" % (label, n)))
            if sent == len(steps) and done(open(debug, "rb").read().decode("latin-1")):
                finished = True
                time.sleep(20)
                break
        g.shot(os.path.join(run, "%s-final.png" % label))
    finally:
        g.quit()
    W.say(run, "%s boot: %.0f s, %s" % (label, time.time() - t0, "ended as expected" if finished else "limit reached"))
    return finished


def w95_done(fc):
    """DONE.TXT on the INF disk: the collector finished."""
    try:
        floppy.get(fc, "DONE.TXT")
        return True
    except (KeyError, OSError, ValueError):
        return False


def w95_collect_boot(a, run, args, fc, limit):
    """One Windows start whose only job is the Run value's collector: waits
    for DONE.TXT on the INF disk."""
    serial = os.path.join(run, "collect-serial.log")
    debug = os.path.join(run, "collect-debugcon.log")
    for f in (serial, debug):
        open(f, "wb").close()
    g = W.Guest(a.qemu, W.W95_ARGS + args + ["-serial", "file:" + serial, "-debugcon", "file:" + debug],
                run, a.port, "collect")
    t0 = time.time()
    done = False
    sent = 0
    try:
        while time.time() - t0 < limit:
            time.sleep(3)
            if g.p.poll() is not None:
                break
            active = a.collect_poll(g, fc) if getattr(a, "collect_poll", None) else False
            # the wizard's start was ended by quitting QEMU, so this start may stop at the real-mode prompt that
            # offers ScanDisk ("Windows was not properly shut down"): Enter answers it, every 20 s in the first
            # 3 minutes (an Enter at the desktop later opens nothing)
            if not active and time.time() - t0 > 20 * (sent + 1) and sent < 9:
                sent += 1
                try:
                    g.q.key("ret")
                except Exception as e:
                    W.say(run, "collect: Enter not sent: %r" % e)
            if w95_done(fc):
                done = True
                time.sleep(5)
                break
        g.shot(os.path.join(run, "collect-final.png"))
    finally:
        g.quit()
    W.say(run, "collect start: %.0f s, %s" % (time.time() - t0, "DONE.TXT" if done else "limit reached"))
    return done


def w95_go(a):
    run = os.path.abspath(a.run)
    os.makedirs(run, exist_ok=True)
    disk = os.path.join(run, "disk.qcow2")
    fa, fb, fc = getattr(a, "w95_media", w95_media)(a.pkg, a.boot, a.inf, a.image, run)
    W.overlay(W.qemu_img_for(a.qemu), a.base, disk)
    W.say(run, "overlay on %s" % a.base)
    if needs_stick(a.leg):
        make_stick(run)
    drive = ["-drive", "file=%s,format=qcow2,if=ide,index=0" % disk]
    try:
        ok = W.w95_boot(a, run, "setup", drive + ["-drive", "file=%s,format=raw,if=floppy,index=0" % fa,
                                                   "-drive", "file=%s,format=raw,if=floppy,index=1" % fb,
                                                   "-boot", "a"], 600, lambda s, d: b"##DONE##" in s)
        if not ok:
            W.say(run, "the set-up start did not end with ##DONE##")
            return 2
        steps = [(float(x.split(":", 1)[0]), x.split(":", 1)[1]) for x in a.keys.split(",") if x]
        # the wizard start ends when every controller of the leg has started: a controller found before its image
        # was copied says "not started (no image)" while the wizard is still on its pages, and the start after the
        # wizard's restart is the one that starts it
        # and each root hub id of the leg has started, so that the wizard its root hub brings after the restart is
        # driven by the same keys
        pats = [re.compile(r"^WINWDM PnP: " + re.escape(O.CTL[c]["pci"] + "\\") + r"[^:]*: START_DEVICE", re.M)
                for c in O.LEGS[a.leg]["ctl"]]
        pats += [re.compile(r"^WINWDM PnP: " + re.escape(h + "\\") + r"[^:]*: START_DEVICE", re.M)
                 for h in sorted(set(O.CTL[c]["hub"] for c in O.LEGS[a.leg]["ctl"]))]
        w95_wizard_boot(a, run, "wizard", drive + ["-boot", "c", "-drive", "file=%s,format=raw,if=floppy,index=0" % fc]
                        + machine_args(a.leg, run) + getattr(a, "extra_machine", []),
                        a.seconds, steps, lambda d: all(p.search(d) for p in pats))
        ok, why = O.import_evidence(read_text(os.path.join(run, "wizard-serial.log")))
        W.say(run, "the SETUP.REG import read back: %s" % why)
        if not ok:
            return 2
        had_done = getattr(a, "recollect", w95_recollect)(fc)
        if had_done:
            # the collector ran at a logon of the wizard start, maybe before
            # the root hubs' wizards ended: its exports are taken again in a
            # start of their own, where every wizard has ended.
            W.say(run, "DONE.TXT after the wizard start: collecting again in a start of its own")
        else:
            # the wizard did not restart into a logon that ran the collector
            W.say(run, "no DONE.TXT after the wizard start: collecting in a start of its own")
        if not w95_collect_boot(a, run, drive + ["-boot", "c", "-drive", "file=%s,format=raw,if=floppy,index=0" % fc]
                                + machine_args(a.leg, run) + getattr(a, "extra_machine", []), fc, a.collect):
            W.say(run, "the collector wrote no DONE.TXT")
            return 2
        return 0
    finally:
        for f in (disk, os.path.join(run, "stick.img")):
            try:
                os.remove(f)
            except OSError:
                pass


W95_FLOPPY_TEXTS = ("CLS.REG", "ENUMPCI.REG", "ENUMUSB.REG", "DRIVERS.TXT", "DONE.TXT", "COLLECT.BAT")


# What the collector writes on the INF disk, DONE.TXT included (COLLECT.BAT
# is the script itself, put there by the media, not by the collector).
W95_COLLECTED = ("CLS.REG", "ENUMPCI.REG", "ENUMUSB.REG", "DRIVERS.TXT", "DONE.TXT")


def w95_clear_collected(fs):
    """The collector's every output deleted from the FAT12 image FS: each
    registry export, the drivers listing and DONE.TXT, so a recollection
    whose later export fails is read as not read, not as the wizard start's
    earlier export."""
    for n in W95_COLLECTED:
        fs.delete(n)


def w95_recollect(fc):
    """Every collector output on the INF disk FC is deleted, and whether the
    wizard start's collector had reached DONE.TXT is returned. The clear is
    made before every recollection, whether or not the first collection
    reached DONE.TXT: a partial export the wizard start wrote before it was
    interrupted is no evidence for a recollection whose later export fails."""
    had_done = w95_done(fc)
    fs = W.Fat12(open(fc, "rb").read())
    w95_clear_collected(fs)
    with open(fc, "wb") as f:
        f.write(fs.img)
    return had_done


def w95_collect_files(run):
    """The collector's files, from the INF disk image into RUN\\floppy\\, as
    the NT texts are kept; a file it did not write is left out."""
    c = os.path.join(run, "inf-c.img")
    if not os.path.isfile(c):
        return
    out = os.path.join(run, "floppy")
    os.makedirs(out, exist_ok=True)
    for n in W95_FLOPPY_TEXTS:
        try:
            data = floppy.get(c, n)
        except (KeyError, OSError, ValueError):
            continue
        with open(os.path.join(out, n), "wb") as f:
            f.write(data)


def w95_texts(run):
    def get(n):
        p = os.path.join(run, n)
        return read_text(p) if os.path.isfile(p) else None

    def fl(op):
        p = os.path.join(run, "floppy", op)
        return read_text(p) if os.path.isfile(p) else None
    cls = fl("CLS.REG")
    pci = fl("ENUMPCI.REG")
    usb = fl("ENUMUSB.REG")
    # The collector's own start (the fallback) is a later boot of the same
    # disk: what the driver printed there counts with the wizard start's.
    return {"log": (get("wizard-debugcon.log") or "") + (get("collect-debugcon.log") or ""),
            "serial": get("wizard-serial.log"),
            "class": O.parse_regfile(cls) if cls is not None else None,
            "enum_pci": O.parse_regfile(pci) if pci is not None else None,
            "enum_usb": O.parse_regfile(usb) if usb is not None else None,
            "drivers": fl("DRIVERS.TXT")}


def selftest(a):
    from test_oldinf import selftest_package
    return selftest_package(a, sys.modules[__name__])


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    sub = ap.add_subparsers(dest="op", required=True)
    for name in ("nt", "w95"):
        p = sub.add_parser(name)
        p.add_argument("--system", required=True, choices=NT_SYSTEMS if name == "nt" else W95_SYSTEMS)
        p.add_argument("--leg", required=True, choices=sorted(O.LEGS))
        p.add_argument("--inf", required=True)
        p.add_argument("--base", required=True)
        p.add_argument("--pkg", required=True)
        p.add_argument("--run", required=True)
        p.add_argument("--qemu", default="qemu-system-i386")
        p.add_argument("--port", type=int, default=0)
        p.add_argument("--hash-base", action="store_true")
        p.add_argument("--inf-value", action="append", metavar="NAME=VALUE",
                       help="a value set in a copy of the package's INF (repeatable), e.g. RdcUsbInterruptMode=4")
        p.add_argument("--expect-refusal", action="store_true",
                       help="mode 4 under WDMHOST.SYS: judge the refusal from port 0xE9 (needs RdcUsbLogDebugView=1)")
        if name == "nt":
            p.add_argument("--timeout", type=int, default=600)
        else:
            p.add_argument("--boot", required=True)
            p.add_argument("--seconds", type=int, default=900)
            p.add_argument("--collect", type=int, default=600, help="seconds the collector's start may take")
            p.add_argument("--shot", type=int, default=30, help="seconds between screens")
            p.add_argument("--keys", default="", help="SECONDS:KEY,... sent to the wizard start")
    c = sub.add_parser("check")
    c.add_argument("kind", choices=["nt", "w95"])
    c.add_argument("--leg", required=True)
    c.add_argument("--inf", required=True)
    c.add_argument("--system", default=None,
                   help="the system the reading was made on; taken from the folder's result.json when left out")
    c.add_argument("dir")
    s = sub.add_parser("selftest")
    s.add_argument("--pkg", required=True)
    s.add_argument("--boot")
    s.add_argument("--work", default="selftest-work")
    a = ap.parse_args()
    if a.op == "selftest":
        return selftest(a)
    if a.op == "check":
        systems = NT_SYSTEMS if a.kind == "nt" else W95_SYSTEMS
        if a.system is None:
            try:
                with open(os.path.join(a.dir, "result.json")) as f:
                    a.system = json.load(f).get("system")
            except (OSError, ValueError):
                a.system = None
            if a.system is None:
                print("check: --system is needed, the folder has no result.json saying it")
                return 2
        if a.system not in systems:
            print("check: system %s is not one of %s for kind %s" % (a.system, "/".join(systems), a.kind))
            return 2
        text = read_text(a.inf)
        t = nt_texts(a.dir, a.system, a.leg) if a.kind == "nt" else w95_texts(a.dir)
        res = O.nt_checks(a.leg, text, t, a.system) if a.kind == "nt" else O.w95_checks(a.leg, text, t, a.system)
        for w, v, d in res:
            print("%s  %s%s" % (v, w, "  [%s]" % d if v != O.PASS and d else ""))
        return 1 if O.verdict(res) == O.FAIL else 0
    if O.LEGS[a.leg]["inf"] != a.inf:
        print("note: leg %s is read with %s; %s was given" % (a.leg, O.LEGS[a.leg]["inf"], a.inf))
    if not a.port:
        a.port = int(os.environ.get("GUESTQ_PORTBASE") or 0) or (45000 + os.getpid() % 1000)
    if os.path.exists(a.run) and os.listdir(a.run):
        raise SystemExit("run folder %s is not empty" % a.run)
    os.makedirs(a.run, exist_ok=True)
    if getattr(a, "inf_value", None):
        # The INF values onto a copy of the package in the run folder; the staged package is not written.
        cp = os.path.join(os.path.abspath(a.run), "pkg-inf")
        shutil.copytree(a.pkg, cp)
        p_inf = os.path.join(cp, a.inf)
        with open(p_inf, "rb") as f:
            raw = f.read().decode("latin-1")
        with open(p_inf, "wb") as f:
            f.write(set_inf_values(raw, dict(v.split("=", 1) for v in a.inf_value)).encode("latin-1"))
        a.pkg = cp
    inf_text, a.name, a.image, hashes = package(a.pkg, a.inf, w95=a.op == "w95")
    W.say(a.run, "leg %s %s %s, INF %s, port %d, package %s" % (a.op, a.system, a.leg, a.inf, a.port, a.pkg))
    try:
        rc = OldNtRun(a).go() if a.op == "nt" else w95_go(a)
    except Exception as e:
        W.say(a.run, "harness error: %r" % e)
        rc = 2
    return finish(a.op, a, rc, hashes, inf_text)


if __name__ == "__main__":
    sys.exit(main())
