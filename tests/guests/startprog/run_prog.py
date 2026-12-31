"""The start-a-program rig: named programs started in a Windows NT 3.1 to 4.0
or Windows 95 guest, and what each said kept: the loader's message when it
refuses the program, or the program's own (design record 0057, section 3;
roadmap tasks 11.15 and 19.2; roadmap question 1190).

  run_prog.py nt   --system nt31|nt35|nt351|nt40 --progs A.EXE,B.EXE
                   --progdir DIR --helper rdcumsg.exe --base IMG --run DIR
                   [--expect none|winwdm] [--qemu EXE] [--port N]
                   [--seconds S] [--hold S]
  run_prog.py w95  --system osr2|rtm ... --boot IMG (the rest as nt)
  run_prog.py check --expect none|winwdm DIR
                   the checks again over a run folder
  run_prog.py selftest [--work DIR]
                   host only: the report parser, the checks over made-up
                   reports and the media each system makes

The package --progdir is copied whole, its layout kept, to the guest's second
disk (D:); each program of --progs, a file of --progdir, is started by
rdcumsg.exe (rdcumsg.c, built by build-rdcumsg.cmd; a
console program of version 3.10 that every system here loads), which writes a
report (A:\\Rn.TXT: the dialog boxes that appeared with their texts and
buttons, the exit status, or why CreateProcess failed), keeps what the
program printed (A:\\On.TXT) and answers each dialog so the program ends. On
Windows NT the programs run from a command prompt opened as run_wwusbd.py
does it; on Windows 95 from a Run value the set-up start (DOS) writes, in a
batch file on the floppy. The host takes a screen every few seconds, keeps
the ones that differ, and holds each dialog up --hold seconds so that one is
taken of it.

--expect none: each program's outcome is kept and a message found (question
1190: what the system says). --expect winwdm: each program loaded and its
message is design record 0054's, "This Windows needs rdc-winwdm" (task 11.15).
The exit code: 0 no check failed, 1 a check failed, 2 the run did not finish,
3 the guest stopped (a blue screen).
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import struct
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "winwdm-usbd"))
sys.path.insert(0, os.path.join(HERE, "..", "nt"))
import run_wwusbd as W  # noqa: E402

floppy = W.floppy
PASS, FAIL, NOT_READ = "PASS", "FAIL", "NOT READ"
NT_SYSTEMS = ("nt31", "nt35", "nt351", "nt40")
W95_SYSTEMS = ("osr2", "rtm")
W95_STARTUP_SYSTEMS = ("rtm",)   # the real-mode REGEDIT of these refuses the DOS 7.1 boot floppy
WINWDM_MESSAGE = r"needs\s+rdc-winwdm"
# A dialog or output of the loader refusing a program: what the systems say
# (NT: "Unable to Locate DLL", "not a valid Windows NT application"; 95: "A
# required .DLL file ... was not found", "Cannot find the file"), kept as a
# test of an outcome that is not the program's own message.
LOADER = re.compile(r"unable to locate|dynamic link library|not a valid (windows )?(nt )?application|"
                    r"required \.dll|failed to initialize|subsystem needed|cannot find the file|"
                    r"the system cannot find", re.I)


# ---------------------------------------------------------------- the helper's imports

# What rdcumsg.exe may import: calls Windows NT 3.1 and Windows 95 both export,
# so that every system the readings use loads it. A helper importing anything
# else is refused before a run (helper_imports, check_helper).
HELPER_IMPORTS = {
    "KERNEL32.DLL": {"CloseHandle", "CreateFileA", "CreateProcessA", "ExitProcess", "GetCommandLineA",
                     "GetExitCodeProcess", "GetLastError", "GetTickCount", "OpenProcess", "Sleep",
                     "TerminateProcess", "WaitForSingleObject", "WriteFile", "lstrcatA", "lstrcmpA",
                     "lstrcmpiA", "lstrcpyA", "lstrlenA"},
    "USER32.DLL": {"EnumChildWindows", "EnumWindows", "GetClassNameA", "GetDlgCtrlID", "GetWindowLongA",
                   "GetWindowTextA", "GetWindowThreadProcessId", "IsWindow", "IsWindowVisible",
                   "PostMessageA", "wsprintfA"},
}


def helper_imports(data):
    """{DLL name upper case: {function names}} of a PE32 image's import table
    (an import by ordinal as '#n')."""
    def u16(o): return struct.unpack_from("<H", data, o)[0]
    def u32(o): return struct.unpack_from("<I", data, o)[0]
    pe = u32(0x3C)
    if data[pe:pe + 4] != b"PE\0\0":
        raise ValueError("not a PE image")
    nsec, optsize = u16(pe + 6), u16(pe + 20)
    opt = pe + 24
    if u16(opt) != 0x10B:
        raise ValueError("not a PE32 image")
    imp = u32(opt + 104)
    secs = [(u32(sh + 12), max(u32(sh + 8), u32(sh + 16)), u32(sh + 20))
            for sh in (opt + optsize + 40 * i for i in range(nsec))]

    def off(rva):
        for va, size, raw in secs:
            if va <= rva < va + size:
                return raw + rva - va
        raise ValueError("RVA %08X in no section" % rva)

    def name(rva):
        o = off(rva)
        return data[o:data.index(b"\0", o)].decode("ascii")
    out = {}
    d = off(imp) if imp else None
    while d is not None and any(data[d:d + 20]):
        dll = name(u32(d + 12)).upper()
        t = off(u32(d) or u32(d + 16))
        names = out.setdefault(dll, set())
        while u32(t):
            v = u32(t)
            names.add("#%d" % (v & 0xFFFF) if v & 0x80000000 else name(v + 2))
            t += 4
        d += 20
    return out


def check_helper(path):
    """Refuses a helper that imports a call not in HELPER_IMPORTS."""
    with open(path, "rb") as f:
        got = helper_imports(f.read())
    extra = sorted("%s!%s" % (d, n) for d, ns in got.items() for n in ns - HELPER_IMPORTS.get(d, set()))
    if extra:
        raise SystemExit("%s imports what NT 3.1 or Windows 95 may lack: %s" % (path, ", ".join(extra)))


# ---------------------------------------------------------------- the report

def parse_report(text):
    """rdcumsg.exe's report: {'command', 'created': True|False|None, 'error':
    n|None, 'dialogs': [{'class', 'title', 'texts', 'buttons'}], 'exit': n|
    None, 'timeout', 'ended'}."""
    r = dict(command=None, created=None, error=None, dialogs=[], exit=None, timeout=False, ended=False, full=False)
    for line in text.replace("\r\n", "\n").split("\n"):
        m = re.match(r"^RDCUMSG 1 (.*)$", line)
        if m:
            r["command"] = m.group(1)
        elif line == "CREATE ok":
            r["created"] = True
        elif line.startswith("CREATE failed"):
            r["created"] = False
            m = re.search(r"(\d+)\s*$", line)
            r["error"] = int(m.group(1)) if m else None
        elif line.startswith("DIALOG "):
            c, _, t = line[7:].partition(" ")
            r["dialogs"].append(dict(**{"class": c, "title": t, "texts": [], "buttons": []}))
        elif line.startswith("  TEXT ") and r["dialogs"]:
            r["dialogs"][-1]["texts"].append(line[7:])
        elif line.startswith("  BUTTON ") and r["dialogs"]:
            r["dialogs"][-1]["buttons"].append(line[9:])
        elif line.startswith("EXIT "):
            try:
                r["exit"] = int(line[5:].strip(), 16)
            except ValueError:
                pass
        elif line == "TIMEOUT":
            r["timeout"] = True
        elif line == "TOO MANY WINDOWS":
            r["full"] = True
        elif line == "END":
            r["ended"] = True
    return r


def messages(rep, out):
    """Every message the program's run kept: each dialog's title and texts,
    each non-empty line of what it printed."""
    out_lines = [l.strip() for l in (out or "").replace("\r\n", "\n").split("\n") if l.strip()]
    msgs = ["%s: %s" % (d["title"], " ".join(d["texts"])) if d["title"] else " ".join(d["texts"])
            for d in rep["dialogs"]]
    return msgs + out_lines


def prog_checks(prog, report_text, out_text, expect):
    """[(name, verdict, detail)] of one program's run."""
    res = []
    if report_text is None:
        return [("%s: the helper's report is on the floppy" % prog, FAIL, "no report file")]
    rep = parse_report(report_text)
    res.append(("%s: the helper's report is whole (ends with END)" % prog, PASS if rep["ended"] else FAIL,
                "no END line" if not rep["ended"] else ""))
    if not rep["ended"]:
        return res
    res.append(("%s: the helper kept every window on the screen" % prog, FAIL if rep["full"] else PASS,
                "more windows than the helper keeps" if rep["full"] else ""))
    if rep["full"]:
        return res
    msgs = messages(rep, out_text)
    outcome = []
    if rep["created"] is False:
        outcome.append("CreateProcess failed, error %s" % rep["error"])
    if rep["exit"] is not None:
        outcome.append("exit status %08X" % rep["exit"])
    if rep["timeout"]:
        outcome.append("still running at the timeout")
    outcome += msgs
    res.append(("%s: what the system said is kept" % prog,
                PASS if (outcome and (msgs or rep["created"] is False or rep["exit"] is not None or rep["timeout"])) else FAIL,
                " | ".join(outcome)[:600] or "nothing: no dialog, no output, no exit status"))
    loaded = rep["created"] is True and not any(LOADER.search(m) for m in msgs[:len(rep["dialogs"])]) and \
        (rep["exit"] is None or rep["exit"] < 0xC0000000)
    if expect == "winwdm":
        res.append(("%s: loaded (no loader message, no failing exit status)" % prog, PASS if loaded else FAIL,
                    " | ".join(outcome)[:300]))
        res.append(("%s: its message is design record 0054's (This Windows needs rdc-winwdm ...)" % prog,
                    PASS if any(re.search(WINWDM_MESSAGE, m, re.I) for m in msgs) else FAIL, " | ".join(msgs)[:300]))
    else:
        res.append(("%s: %s" % (prog, "loaded" if loaded else "refused or did not load"), PASS, "a reading, not a check"))
    return res


# ---------------------------------------------------------------- media

def split_prog(p):
    """'FILE|ARGUMENTS' -> (FILE, ARGUMENTS); a program with no '|' has none.
    rdcumsg passes the arguments on, but they travel in a batch file and in the
    comma-separated --progs list: no comma, and no character the command
    interpreter reads (| & < > ^ %), may be in them."""
    f, _, args = p.partition("|")
    return f, args.strip()


def prog_line(i, p, secs, hold):
    f, args = split_prog(p)
    return "a:\\rdcumsg.exe a:\\r%d.txt %d:%d d:\\%s%s > a:\\o%d.txt" % (
        i, secs, hold, f, (" " + args) if args else "", i)


def nt_run_cmd(progs, secs, hold, wwhost=False, post=()):
    """wwhost: rdc-winwdm's host registered first (HOSTCTL host register,
    which copies WDMHOST.SYS from its own folder, A:, and makes the
    WDMHOST service); the answer is kept in A:\\WWREG.TXT."""
    lines = ["@echo off"]
    if wwhost:
        lines.append("a:\\hostctl host register > a:\\wwreg.txt")
        lines.append("echo exit %errorlevel% >> a:\\wwreg.txt")
    for i, p in enumerate(progs, 1):
        lines.append(prog_line(i, p, secs, hold))
    lines += list(post)
    lines.append("echo DONE > a:\\done.txt")
    return "\n".join(lines) + "\n"


def w95_run_bat(progs, secs, hold, wwreg=False, post=()):
    """wwreg: the registry file A:\\WW.REG imported by Windows' own REGEDIT first
    (the first release, whose real-mode REGEDIT refuses the DOS 7.1 boot floppy)."""
    lines = ["@echo off"]
    if wwreg:
        lines.append("regedit /s a:\\ww.reg")
    for i, p in enumerate(progs, 1):
        lines.append(prog_line(i, p, secs, hold))
    lines += list(post)
    lines.append("echo DONE > a:\\done.txt")
    return "\n".join(lines) + "\n"


W95_SETUP_REG = ("REGEDIT4\n\n[HKEY_LOCAL_MACHINE\\Software\\Microsoft\\Windows\\CurrentVersion\\Run]\n"
                 "\"RdcuProg\"=\"A:\\\\RUN.BAT\"\n")


def w95_ww_reg(version):
    """rdc-winwdm as its Setup registers it: the VxD, and the kit's version,
    which this project's Setup asks for on Windows 95 (record 0054, section 9)."""
    if not re.fullmatch(r"[0-9]+(\.[0-9]+)+", version or ""):
        raise SystemExit("--ww on Windows 95 needs --ww-version, the version of the kit it comes from")
    return ("[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\VxD\\WDMKIT]\n"
            "\"StaticVxD\"=\"C:\\\\WINDOWS\\\\WINWDM\\\\WINWDM.386\"\n\n"
            "[HKEY_LOCAL_MACHINE\\Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\WdmKit]\n"
            "\"DisplayVersion\"=\"%s\"\n" % version)


def w95_setup_autoexec(ww=False, startup=False):
    """startup: the first release. Its real-mode REGEDIT says 'Incorrect MS-DOS
    version' on the DOS 7.1 boot floppy, so no Run value is written; a batch
    file in the Startup folder (STARTM~1\\PROGRAMS\\STARTUP) starts A:\\RUN.BAT
    instead, and RUN.BAT imports the registry file itself."""
    lines = ["@ECHO OFF", "C:", "ECHO ##SETUP## > COM1"]
    if ww:
        # rdc-winwdm's VxD placed; registered by REGEDIT here or, with startup, by RUN.BAT
        lines += ["MD C:\\WINDOWS\\WINWDM", "COPY B:\\WINWDM.386 C:\\WINDOWS\\WINWDM\\WINWDM.386"]
    if startup:
        lines += ["COPY B:\\RDCURUN.BAT C:\\WINDOWS\\STARTM~1\\PROGRAMS\\STARTUP\\RDCURUN.BAT"]
    else:
        lines += ["C:\\WINDOWS\\REGEDIT.EXE /L:C:\\WINDOWS\\SYSTEM.DAT /R:C:\\WINDOWS\\USER.DAT B:\\SETUP.REG"]
    lines += ["ECHO ##DONE## > COM1"]
    return "\n".join(lines) + "\n"


def stage_progs(progdir, progs, work):
    """The package copied into a folder of its own (the guest's D:): the whole
    of PROGDIR, its layout kept, so that a program that reads files beside
    itself (SETUP.EXE's tools\\rdcuinst\\RDCUWIZ.EXE) finds them; a program
    named is a file of PROGDIR, or it is missing. A run folder inside PROGDIR
    is refused: the copy would take in its own destination."""
    d = os.path.join(work, "progs")
    for p in progs:
        if not os.path.isfile(os.path.join(progdir, split_prog(p)[0])):
            raise SystemExit("%s is not a file of %s" % (split_prog(p)[0], progdir))
    top = os.path.normcase(os.path.abspath(progdir))
    run = os.path.normcase(os.path.abspath(work))
    if os.path.splitdrive(top)[0] == os.path.splitdrive(run)[0] and os.path.commonpath([top, run]) == top:
        raise SystemExit("the run folder %s is inside %s" % (work, progdir))
    shutil.copytree(progdir, d)
    return d


def out_floppy(kind, helper, progs, secs, hold, out, work, wwdir=None, startup=False, post=(), wwver=None):
    stage = os.path.join(work, "floppy-files")
    os.makedirs(stage, exist_ok=True)
    files = []
    shutil.copyfile(helper, os.path.join(stage, "RDCUMSG.EXE"))
    files.append(os.path.join(stage, "RDCUMSG.EXE"))
    name = "RUN.CMD" if kind == "nt" else "RUN.BAT"
    wwreg = bool(wwdir) and startup
    text = nt_run_cmd(progs, secs, hold, bool(wwdir), post) if kind == "nt" else w95_run_bat(progs, secs, hold, wwreg, post)
    if wwreg:
        with open(os.path.join(stage, "WW.REG"), "wb") as f:
            f.write(W.crlf("REGEDIT4\n\n" + w95_ww_reg(wwver)))
        files.append(os.path.join(stage, "WW.REG"))
    if wwdir and kind == "nt":
        for n in ("WDMHOST.SYS", "HOSTCTL.EXE"):
            shutil.copyfile(os.path.join(wwdir, n), os.path.join(stage, n))
            files.append(os.path.join(stage, n))
    with open(os.path.join(stage, name), "wb") as f:
        f.write(W.crlf(text))
    files.append(os.path.join(stage, name))
    floppy.make(out, files, label="STARTPRG")
    return files


# ---------------------------------------------------------------- the runs

class Shots:
    """Screens at intervals, the ones identical to the one before dropped."""

    def __init__(self, g, run):
        self.g, self.run, self.n, self.last = g, run, 0, None

    def take(self, label):
        self.n += 1
        p = os.path.join(self.run, "%03d-%s.png" % (self.n, label))
        self.g.shot(p)
        try:
            h = hashlib.sha256(open(p, "rb").read()).hexdigest()
        except OSError:
            return
        if h == self.last:
            os.remove(p)
        else:
            self.last = h


def key_due(elapsed, keys, keys_after, keys_gap, sent):
    return sent < len(keys) and elapsed >= keys_after + sent * keys_gap


class ProgNtRun(W.NtRun):
    def go(self):
        a = self.a
        os.makedirs(self.run, exist_ok=True)
        disk = os.path.join(self.run, "disk.qcow2")
        fl = os.path.join(self.run, "floppy.img")
        progs = a.progs.split(",")
        out_floppy("nt", a.helper, progs, a.per, a.hold, fl, self.run, a.ww, False, a.post.split("||") if a.post else ())
        d = stage_progs(a.progdir, progs, self.run)
        W.overlay(W.qemu_img_for(a.qemu), a.base, disk)
        W.say(self.run, "overlay on %s" % a.base)
        import ntvm
        args = ntvm.qemu_command(a.system, disk, 0, floppy=fl, boot="c", srcdir=d, srcindex=1,
                                 log=os.path.join(self.run, "com1.log"))[1:]
        i = args.index("-qmp")
        del args[i:i + 2]
        self.g = W.Guest(a.qemu, args, self.run, a.port, "nt")
        rc = 2
        try:
            rc = self.steps()
        finally:
            self.g.quit()
            W.say(self.run, "QEMU ended")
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
            W.say(self.run, "FAILED at boot: " + r)
            return 3
        q.key("ctrl-alt-delete", 3)
        q.key("alt-u", 1)
        q.type("Administrator")
        q.key("ret")
        self.settle("logon", 30, 300)
        if self.shell == "explorer":
            q.key("ret", 3)
            q.key("ctrl-esc", 2)
            q.key("r", 2)
        else:
            q.key("alt-f", 1)
            q.key("r", 2)
        q.type("cmd\n")
        self.settle("cmd", 5, 60, 3)
        r = self.dead("cmd")
        if r:
            W.say(self.run, "FAILED before the command: " + r)
            return 3
        q.type("a:\\run\n")
        shots = Shots(self.g, self.run)
        r = self.wait_for_done(shots)
        if r:
            return r
        W.say(self.run, "DONE.TXT arrived")
        time.sleep(3)
        shots.take("done")
        q.key("ctrl-alt-delete", 3)
        q.key("alt-s", 3)
        q.key("ret", 2)
        self.settle("shutdown-end", 30, 240, 10)
        r = self.dead("shutdown-end")
        if r and not r.startswith("guest status shutdown"):
            W.say(self.run, "GUEST STOPPED in shutdown: " + r)
            return 3
        return 0

    def wait_for_done(self, shots):
        a, q = self.a, self.g.q
        t0 = time.time()
        fl = os.path.join(self.run, "floppy.img")
        keys = [k for k in a.keys.split(",") if k]
        sent = 0
        while time.time() - t0 < a.timeout * self.scale:
            try:
                floppy.get(fl, "DONE.TXT")
                return 0
            except (KeyError, OSError, ValueError):
                pass
            # --keys: one key every --keys-gap seconds from --keys-after, a screen after each,
            # to walk a wizard's pages without answering the last one
            if key_due(time.time() - t0, keys, a.keys_after, a.keys_gap, sent):
                q.key(keys[sent])
                W.say(self.run, "key %d: %s" % (sent + 1, keys[sent]))
                time.sleep(2)
                shots.take("key%02d" % (sent + 1))
                sent += 1
                continue
            r = self.dead("wait")
            if r:
                W.say(self.run, "GUEST STOPPED during the command: " + r)
                return 3
            shots.take("run")
            time.sleep(3)
        W.say(self.run, "TIMEOUT: no DONE.TXT after %d s" % a.timeout)
        self.shot("timeout")
        return 2


def w95_go(a):
    if a.ww:
        w95_ww_reg(a.ww_version)    # refused before the run folder is written
    run = os.path.abspath(a.run)
    os.makedirs(run, exist_ok=True)
    disk = os.path.join(run, "disk.qcow2")
    progs = a.progs.split(",")
    # the set-up start: A: the boot floppy with this rig's AUTOEXEC.BAT, B: the registry file
    fs = W.Fat12(open(a.boot, "rb").read())
    for n in W.BOOT_DROP:
        fs.delete(n)
    startup = a.system in W95_STARTUP_SYSTEMS
    fs.add("AUTOEXEC.BAT", W.crlf(w95_setup_autoexec(bool(a.ww), startup)))
    fs.add("CONFIG.SYS", W.crlf("FILES=30\n"))
    fa = os.path.join(run, "boot-a.img")
    with open(fa, "wb") as f:
        f.write(fs.img)
    stage = os.path.join(run, "reg-files")
    os.makedirs(stage, exist_ok=True)
    with open(os.path.join(stage, "SETUP.REG"), "wb") as f:
        f.write(W.crlf(W95_SETUP_REG + ("\n" + w95_ww_reg(a.ww_version) if a.ww else "")))
    bfiles = [os.path.join(stage, "SETUP.REG")]
    if startup:
        with open(os.path.join(stage, "RDCURUN.BAT"), "wb") as f:
            f.write(W.crlf("@echo off\nA:\\RUN.BAT\n"))
        bfiles.append(os.path.join(stage, "RDCURUN.BAT"))
    if a.ww:
        shutil.copyfile(os.path.join(a.ww, "WINWDM.386"), os.path.join(stage, "WINWDM.386"))
        bfiles.append(os.path.join(stage, "WINWDM.386"))
    fb = os.path.join(run, "data-b.img")
    floppy.make(fb, bfiles, label="STARTPRG")
    fl = os.path.join(run, "floppy.img")
    out_floppy("w95", a.helper, progs, a.per, a.hold, fl, run, a.ww, startup, a.post.split("||") if a.post else (),
               a.ww_version)
    d = stage_progs(a.progdir, progs, run)
    W.overlay(W.qemu_img_for(a.qemu), a.base, disk)
    W.say(run, "overlay on %s" % a.base)
    drive = ["-drive", "file=%s,format=qcow2,if=ide,index=0" % disk]
    try:
        ok = W.w95_boot(a, run, "setup", drive + ["-drive", "file=%s,format=raw,if=floppy,index=0" % fa,
                                                   "-drive", "file=%s,format=raw,if=floppy,index=1" % fb,
                                                   "-boot", "a"], 600, lambda s, dbg: b"##DONE##" in s)
        if not ok:
            W.say(run, "the set-up start did not end with ##DONE##")
            return 2
        serial = os.path.join(run, "run-serial.log")
        debug = os.path.join(run, "run-debugcon.log")
        for f in (serial, debug):
            open(f, "wb").close()
        g = W.Guest(a.qemu, W.W95_ARGS + drive + ["-boot", "c", "-drive", "file=%s,format=raw,if=floppy,index=0" % fl,
                                                   "-drive", "if=ide,index=1,driver=vvfat,dir=%s,fat-type=16,snapshot=on" % d,
                                                   "-serial", "file:" + serial, "-debugcon", "file:" + debug],
                    run, a.port, "run")
        shots = Shots(g, run)
        t0 = time.time()
        finished = False
        try:
            while time.time() - t0 < a.seconds:
                time.sleep(3)
                if g.p.poll() is not None:
                    with open(os.path.join(run, "run-exited.txt"), "w") as f:
                        f.write("QEMU ended by itself, exit %s\n" % g.p.returncode)
                    break
                shots.take("run")
                try:
                    floppy.get(fl, "DONE.TXT")
                    finished = True
                    break
                except (KeyError, OSError, ValueError):
                    pass
            time.sleep(3)
            shots.take("done")
        finally:
            g.quit()
        W.say(run, "run start: %.0f s, %s" % (time.time() - t0, "DONE.TXT" if finished else "limit reached"))
        out = os.path.join(run, "floppy")
        os.makedirs(out, exist_ok=True)
        try:
            for name, _, _, _ in floppy.entries(fl)[1]:
                if name.upper().endswith(".TXT"):
                    with open(os.path.join(out, name), "wb") as f:
                        f.write(floppy.get(fl, name))
        except Exception as e:
            W.say(run, "floppy unreadable: %s" % e)
        if not finished:
            return 3 if os.path.exists(os.path.join(run, "run-exited.txt")) else 2
        return 0
    finally:
        try:
            os.remove(disk)
        except OSError:
            pass


# ---------------------------------------------------------------- results

def read(path):
    if not os.path.isfile(path):
        return None
    return open(path, "rb").read().decode("latin-1").replace("\r\n", "\n")


def ww_checks(text):
    """The NT registration step's answer (A:\\WWREG.TXT, HOSTCTL host register): made, or already there."""
    ok = text is not None and re.search(r"registered the WDMHOST service|WDMHOST service is already there", text) is not None
    return [("rdc-winwdm's host registered before the programs (HOSTCTL host register)", PASS if ok else FAIL,
             (text or "no WWREG.TXT").strip()[:200])]


def evaluate(run, progs, expect, ww_nt=False):
    res, kept = [], []
    if ww_nt:
        res += ww_checks(read(os.path.join(run, "floppy", "WWREG.TXT")))
    for i, p in enumerate(progs, 1):
        rt = read(os.path.join(run, "floppy", "R%d.TXT" % i))
        ot = read(os.path.join(run, "floppy", "O%d.TXT" % i))
        res += prog_checks(p, rt, ot, expect)
        kept.append(dict(program=p, report=rt, output=ot))
    return res, kept


def verdict(res):
    if any(v == FAIL for _, v, _ in res):
        return FAIL
    return NOT_READ if any(v == NOT_READ for _, v, _ in res) else PASS


def finish(a, rc):
    run = os.path.abspath(a.run)
    progs = a.progs.split(",")
    res, kept = evaluate(run, progs, a.expect, a.op == "nt" and bool(a.ww)) if rc in (0, 1) else ([], [])
    if rc == 0 and (any(v == FAIL for _, v, _ in res) or not res):
        rc = 1
    result = {"kind": a.op, "system": a.system, "base": a.base, "expect": a.expect, "programs": kept,
              "helper_sha256": W.sha256(a.helper),
              "winwdm_sha256": ({n: W.sha256(os.path.join(a.ww, n)) for n in ("WDMHOST.SYS", "HOSTCTL.EXE", "WINWDM.386")}
                                if a.ww else None), "harness_exit": rc, "verdict": verdict(res) if res else NOT_READ,
              "checks": [{"what": w, "verdict": v, "detail": d} for w, v, d in res], "exit": rc}
    for p in progs:
        result.setdefault("program_sha256", {})[split_prog(p)[0]] = W.sha256(os.path.join(a.progdir, split_prog(p)[0]))
    with open(os.path.join(run, "result.json"), "w") as f:
        json.dump(result, f, indent=1)
    for w, v, d in res:
        W.say(run, "%s  %s%s" % (v, w, "  [%s]" % d if d else ""))
    W.say(run, "exit %d" % rc)
    return rc


def selftest(a):
    from test_prog import selftest as st
    return st(a, sys.modules[__name__])


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    sub = ap.add_subparsers(dest="op", required=True)
    for name in ("nt", "w95"):
        p = sub.add_parser(name)
        p.add_argument("--system", required=True, choices=NT_SYSTEMS if name == "nt" else W95_SYSTEMS)
        p.add_argument("--progs", required=True)
        p.add_argument("--progdir", required=True)
        p.add_argument("--helper", required=True)
        p.add_argument("--base", required=True)
        p.add_argument("--run", required=True)
        p.add_argument("--expect", choices=("none", "winwdm"), default="none")
        p.add_argument("--qemu", default="qemu-system-i386")
        p.add_argument("--port", type=int, default=0)
        p.add_argument("--per", type=int, default=60, help="seconds the helper gives each program")
        p.add_argument("--ww", default="", help="folder with rdc-winwdm's WDMHOST.SYS, HOSTCTL.EXE and WINWDM.386: "
                       "registered in the guest before the programs start")
        p.add_argument("--ww-version", default="", help="Windows 95: the version of the kit --ww comes from (1.9)")
        p.add_argument("--post", default="", help="batch lines, '||' between them, run after the programs and "
                       "before DONE (to copy a log of the guest to A:, whose .TXT files come back)")
        p.add_argument("--keys", default="", help="NT only: QMP key names, comma separated, sent to the guest while "
                       "the programs run (a wizard's Next, as 'ret')")
        p.add_argument("--keys-after", type=int, default=30, help="seconds after the command before the first key")
        p.add_argument("--keys-gap", type=int, default=8, help="seconds between keys")
        p.add_argument("--hold", type=int, default=4, help="seconds a dialog stays up before it is answered")
        if name == "nt":
            p.add_argument("--timeout", type=int, default=900)
        else:
            p.add_argument("--boot", required=True)
            p.add_argument("--seconds", type=int, default=900)
    c = sub.add_parser("check")
    c.add_argument("--expect", choices=("none", "winwdm"), default="none")
    c.add_argument("--progs", required=True)
    c.add_argument("dir")
    s = sub.add_parser("selftest")
    s.add_argument("--work", default="selftest-work")
    a = ap.parse_args()
    if a.op == "selftest":
        return selftest(a)
    if a.op == "check":
        res, _ = evaluate(a.dir, a.progs.split(","), a.expect)
        for w, v, d in res:
            print("%s  %s%s" % (v, w, "  [%s]" % d if d else ""))
        return 1 if verdict(res) == FAIL else 0
    check_helper(a.helper)
    if not a.port:
        a.port = int(os.environ.get("GUESTQ_PORTBASE") or 0) or (45000 + os.getpid() % 1000)
    if os.path.exists(a.run) and os.listdir(a.run):
        raise SystemExit("run folder %s is not empty" % a.run)
    os.makedirs(a.run, exist_ok=True)
    W.say(a.run, "%s %s, programs %s, expect %s, port %d" % (a.op, a.system, a.progs, a.expect, a.port))
    try:
        rc = ProgNtRun(a).go() if a.op == "nt" else w95_go(a)
    except Exception as e:
        W.say(a.run, "harness error: %r" % e)
        rc = 2
    return finish(a, rc)


if __name__ == "__main__":
    sys.exit(main())
