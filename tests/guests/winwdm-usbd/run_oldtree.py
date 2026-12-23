"""Tree readings under rdc-winwdm; no guest is started by selftest.

Reuses run_oldinf's installation and machines. NT 3.1 and 3.5 are report
legs (nt31-report and nt35-report); --leg still selects ich9 or ohci.
"""
import argparse
import json
import os
import re
import sys
import time
import unittest
from pathlib import Path

import oldtree as T
import run_oldinf as I

W, O = I.W, I.O


def get_files(image):
    out = {}
    for name in T.OUTPUTS:
        try:
            out[name] = I.floppy.get(image, name)
        except (KeyError, OSError, ValueError):
            pass
    return out


def update(image, changes):
    fs = W.Fat12(Path(image).read_bytes())
    for name, data in changes.items():
        fs.delete(name)
        if data is not None:
            fs.add(name, data)
    with open(image, "wb") as f:
        f.write(fs.img)


def default_tree(pkg, system):
    """NT 3.1 and 3.5 take the early image (record 0232, question 2150); the
    stock image refuses the window there. --tree overrides."""
    early = system.replace("-report", "") in ("nt31", "nt35")
    return os.path.join(pkg, "RDCUTR31.EXE" if early else "RDCUTR32.EXE")


def run_cmd(cmd, system):
    """RUN.CMD for the Tree legs: delete any old C: copy, copy the Tree there
    and compare it with the medium's file; only then take the Tree off the
    full medium and run the rest. A failed copy writes a DONE.TXT that says
    so and runs nothing else."""
    head = ("@echo off\n"
            "del c:\\rdcutr32.exe > nul\n"
            "if exist c:\\rdcutr32.exe goto nocopy\n"
            "copy a:\\rdcutr32.exe c:\\ > nul\n"
            "fc /b a:\\rdcutr32.exe c:\\rdcutr32.exe > nul\n"
            "if errorlevel 1 goto nocopy\n"
            "del a:\\rdcutr32.exe\n"
            "if exist a:\\rdcutr32.exe goto nocopy\n")
    # RUNOK.TXT is written here, by the batch file, only when the runner's
    # own exit status was 0: the host reads the status through it.
    tail = ("a:\\rdcutrun.exe %s\n"
            "if errorlevel 1 goto runbad\n"
            "echo RUNOK > a:\\RUNOK.TXT\n"
            "goto end\n"
            ":runbad\n"
            "echo FAILED run > a:\\RUNOK.TXT\n"
            "goto end\n"
            ":nocopy\n"
            "echo FAILED copy > a:\\DONE.TXT\n"
            ":end\n" % guest_system(system))
    return head + cmd.replace("@echo off\n", "", 1) + tail


def guest_system(system):
    return system + "-report" if system in ("nt31", "nt35") else system


# Disk mode (task 19.3-R step d): the Tree (774 KB) and the hosted drivers do
# not fit one 1.44 MB medium. The first medium (floppy1.img, "TREEDISK") holds
# the Tree, the runner, HOSTCTL.EXE and RUN.CMD; RUN.CMD puts the first three
# on C:, byte-compared, writes SWAP.TXT and waits for RUN2.CMD. The harness
# then changes the medium (QMP) to the data floppy (floppy.img, "OLDINF": the
# host, the controller driver and the hosted disk driver, each with its INF,
# and RUN2.CMD), whose RUN2.CMD installs both drivers, starts the host and
# runs the Tree's runner from C:. Every output belongs to the data floppy.
MSC_FILES = ("rdcumsc.sys", "rdcumscw.inf")


def disk_stub():
    """The first medium's RUN.CMD: cmd.exe reads a batch file from its drive
    line by line, so a file that waits for the medium to change must not be
    read from it (the next medium's RUN.CMD would be read at the same offset).
    The stub copies the real script to C: and runs it from there."""
    return ("@echo off\n"
            "del c:\\treego.cmd > nul\n"
            "copy a:\\treego.cmd c:\\ > nul\n"
            "if not exist c:\\treego.cmd goto bad\n"
            "c:\\treego.cmd\n"
            "goto end\n"
            ":bad\n"
            "echo FAILED copy > a:\\DONE.TXT\n"
            ":end\n")


def disk_run1():
    return ("@echo off\n"
            "del c:\\rdcutr32.exe > nul\n"
            "del c:\\rdcutrun.exe > nul\n"
            "del c:\\hostctl.exe > nul\n"
            "if exist c:\\rdcutr32.exe goto nocopy\n"
            "copy a:\\rdcutr32.exe c:\\ > nul\n"
            "fc /b a:\\rdcutr32.exe c:\\rdcutr32.exe > nul\n"
            "if errorlevel 1 goto nocopy\n"
            "copy a:\\rdcutrun.exe c:\\ > nul\n"
            "fc /b a:\\rdcutrun.exe c:\\rdcutrun.exe > nul\n"
            "if errorlevel 1 goto nocopy\n"
            "copy a:\\hostctl.exe c:\\ > nul\n"
            "fc /b a:\\hostctl.exe c:\\hostctl.exe > nul\n"
            "if errorlevel 1 goto nocopy\n"
            "echo SWAP > a:\\SWAP.TXT\n"
            ":wait\n"
            "c:\\hostctl hold NUL 5 > nul\n"
            "if not exist a:\\run2.cmd goto wait\n"
            "call a:\\run2.cmd\n"
            "goto end\n"
            ":nocopy\n"
            "echo FAILED copy > a:\\DONE.TXT\n"
            ":end\n")


def disk_run2(cmd, system, readonly=False, settings=False):
    """RUN2.CMD: RUN.CMD's installation, the hosted disk driver's install
    after the controller's, the host's start, tree and log, then the runner
    from C: with the 'disk' argument ('disk ro' for a write-protected
    stick). SETTINGS: the settings leg (task 12.12), which installs no disk
    driver and gives the runner the 'ntset' argument. RUNOK.TXT as on the
    other legs."""
    lines = cmd.replace("@echo off\n", "", 1).split("\n")
    out = ["@echo off"]
    for ln in lines:
        if not ln:
            continue
        out.append(ln)
        if ln.startswith("a:\\hostctl install ") and "rdcumsc" not in ln and not settings:
            out.append("a:\\hostctl install rdcumsc a:\\rdcumsc.sys /inf a:\\rdcumscw.inf > a:\\inst2.txt")
    args = "ntset" if settings else "disk%s" % (" ro" if readonly else "")
    out += ["c:\\rdcutrun.exe %s %s" % (guest_system(system), args),
            "if errorlevel 1 goto runbad",
            "echo RUNOK > a:\\RUNOK.TXT",
            "goto end",
            ":runbad",
            "echo FAILED run > a:\\RUNOK.TXT",
            ":end"]
    return "\n".join(out) + "\n"


FIRST = "floppy1.img"


def two_media(a):
    """The legs on two media with the harness's swap: disk mode, and the
    settings leg (task 12.12), whose Tree (about 860 KB) and rdc-winwdm
    1.5's host and rdcuehci (about 1 MB) do not fit one 1.44 MB medium."""
    return getattr(a, "mode", "") == "disk" or bool(getattr(a, "settings", False))


BS = chr(92)
STICK_TAG = "rdc nteject stick"
REPLUG_TAG = T.REPLUG_TAG  # the judge's own text


def ntboot():
    """tests/guests/winwdm/ntboot.py: the FAT16 formatter and writer."""
    here = os.path.join(I.HERE, "..", "winwdm")
    if here not in sys.path:
        sys.path.insert(0, here)
    import ntboot as nb
    return nb


def make_disk_stick(work):
    """Disk mode: the stick is a 40 MB disk image with one FAT16 partition
    holding STICK.TAG (the formatter of tests/guests/winwdm/ntboot.py). An
    unformatted 8 MB image is not mounted by NT 3.1 and 3.5, and a file
    cannot be held open on it for the refusal."""
    nb = ntboot()
    path = os.path.join(work, "stick.img")
    nb.format_fat16(path, 40)
    fs = nb.Fat16(path)
    try:
        fs.add_file("", "STICK.TAG", (STICK_TAG + "\r\n").encode("ascii"))
    finally:
        fs.close()
    return path


def add_replug_tag(path, nonce):
    """The file only the stick put back holds: REPLUG.TAG with NONCE."""
    nb = ntboot()
    fs = nb.Fat16(path)
    try:
        fs.add_file("", "REPLUG.TAG", ("%s %s\r\n" % (REPLUG_TAG, nonce)).encode("ascii"))
    finally:
        fs.close()


class Media:
    def __init__(self, a):
        self.a = a

    def payload(self):
        return {"RDCUTR32.EXE": Path(self.a.tree).read_bytes(),
                "RDCUTRUN.EXE": Path(self.a.runner).read_bytes()}

    def nt(self, pkg, system, leg, inf, name, image, out, work):
        if leg == "ohci" and getattr(self.a, "mode", "") == "disk":
            make_disk_stick(work)
        elif leg == "ohci":
            I.make_stick(work)
        I.nt_floppy(pkg, system, leg, inf, name, image, out, work)
        # Keep the installation's start and initial host tree; omit the
        # old INF leg's restart/eject, which would remove our controllers.
        cmd = I.nt_run_cmd(system, leg, inf, name, image).split("a:\\hostctl restart 0")[0]
        # The Tree (768 KB) and the host fill the 1.44 MB medium: the host's
        # start, tree and log answers were cut short on NT 3.51 and 4.0
        # (0-byte TREE.TXT and LOG.TXT). Move the Tree off the medium before
        # the first answer is written, and only after the copy is verified.
        if two_media(self.a):
            self.nt_disk(pkg, system, cmd, out, work)
            return
        cmd = run_cmd(cmd, system)
        data = self.payload()
        data["RUN.CMD"] = W.crlf(cmd)
        update(out, data)

    def nt_disk(self, pkg, system, cmd, out, work):
        """OUT is the data floppy; the first medium is made beside it. The
        hosted disk driver's files only in disk mode."""
        settings = bool(getattr(self.a, "settings", False))
        # the data floppy has no RUN.CMD: the first medium's stub is the only one
        files = {"RUN2.CMD": W.crlf(disk_run2(cmd, system, getattr(self.a, "readonly", False), settings)),
                 "RUN.CMD": None}
        if not settings:
            for n in MSC_FILES:
                files[n.upper()] = Path(pkg, n).read_bytes()
        update(out, files)
        first = os.path.join(work, FIRST)
        I.floppy.make(first, [], label="TREEDISK")
        data = self.payload()
        data["HOSTCTL.EXE"] = Path(pkg, "HOSTCTL.EXE").read_bytes()
        data["RUN.CMD"] = W.crlf(disk_stub())
        data["TREEGO.CMD"] = W.crlf(disk_run1())
        update(first, data)

    def w95(self, pkg, boot, inf, image, work):
        if self.a.leg == "ohci":
            I.make_stick(work)
        fa, fb, fc = I.w95_media(pkg, boot, inf, image, work)
        # RUNOK.TXT only when the runner's own exit status was 0 (as on NT):
        # a marker the runner could not replace after a failed write stays on
        # the medium, and only this file tells that run from a good one.
        cmd = I.w95_collect_bat(image).replace("echo DONE > A:\\DONE.TXT",
            "IF NOT EXIST A:\\TREEGO.TXT GOTO nogo\n"
            "A:\\RDCUTRUN.EXE osr2\n"
            "IF ERRORLEVEL 1 GOTO runbad\n"
            "echo RUNOK > A:\\RUNOK.TXT\n"
            "GOTO done\n"
            ":runbad\n"
            "echo FAILED run > A:\\RUNOK.TXT\n"
            "GOTO done\n"
            ":nogo\n"
            "echo DONE > A:\\DONE.TXT")
        data = self.payload()
        data["COLLECT.BAT"] = W.crlf(cmd)
        update(fc, data)
        return fa, fb, fc

    def recollect(self, fc):
        done = I.w95_recollect(fc)
        data = dict((n, None) for n in T.OUTPUTS)
        data["TREEGO.TXT"] = b"GO\r\n"
        # The wizard never runs the Tree, so the executable is still here.
        update(fc, data)
        return done


def floppy_names(answer, image):
    """True when HMP's 'info block floppy0' answer names IMAGE (the whole
    path, letter case and slashes aside) as the drive's medium."""
    want = os.path.normcase(os.path.abspath(image)).replace(BS, "/")
    for m in re.finditer(r"(?m)^floppy0[^:]*:\s*(.+?)\s*(?:\([^()]*\))?\s*$", answer):
        got = os.path.normcase(os.path.abspath(m.group(1))).replace(BS, "/")
        if got == want:
            return True
    return False


class GuestStopped(Exception):
    pass


class Monitor:
    """Called only on the run's live guest. Never writes its mounted floppy."""
    def __init__(self, a):
        self.a = a
        self.phase = None
        self.since = 0
        self.closed = set()
        self.screens = []
        self.lost = []
        self.swapped = False
        self.swap_asked = False  # disk mode: the change asked, its answer not yet read
        self.pressed = {}
        self.replugged = None   # disk mode: the lines of the stick's replug, once done

    def capture(self, g, path):
        """True only when the guest's screen was written to PATH. A failed
        capture is kept in .lost; it is never counted as a retained screen."""
        try:
            # a file left by an earlier capture must not confirm this one
            if os.path.exists(path):
                os.remove(path)
            g.q.shot(path)
        except Exception as e:
            self.lost.append("%s: %r" % (os.path.basename(path), e))
            return False
        try:
            ok = os.path.getsize(path) > 0
        except OSError:
            ok = False
        if not ok:
            self.lost.append("%s: no file written" % os.path.basename(path))
        return ok

    def swap(self, g, image):
        """Disk mode: when the first medium says its files are on C: (SWAP.TXT)
        or says the copy failed (DONE.TXT), put the data floppy in the drive;
        a failed copy's DONE.TXT is first written into the data floppy, which
        the harness waits on."""
        first = os.path.join(self.a.run, FIRST)
        try:
            names = {n.upper() for n, _, _, _ in I.floppy.entries(first)[1]}
        except Exception:
            return
        if "DONE.TXT" in names:
            update(image, {"DONE.TXT": I.floppy.get(first, "DONE.TXT")})
        elif "SWAP.TXT" not in names or I.floppy.get(first, "SWAP.TXT").strip() != b"SWAP":
            return
        if not self.swap_asked:
            try:
                g.q.floppy(image)
            except Exception as e:
                # the change did not happen: tried again at the next poll
                self.lost.append("swap: %r" % (e,))
                return
            self.swap_asked = True
        # confirmed only by the drive's own answer naming the image; a query
        # that fails is asked again at the next poll before any new change
        # (the guest may already read the new medium), and an answer that
        # names another medium makes the change again
        try:
            named = floppy_names(str(g.q.hmp("info block floppy0")), image)
        except Exception as e:
            self.lost.append("swap query: %r" % (e,))
            return
        if named:
            self.swapped = True
        else:
            self.lost.append("swap: the drive does not name %s, tried again" % os.path.basename(image))
            self.swap_asked = False
            return
        self.capture(g, os.path.join(self.a.run, "tree-swap.png"))
        time.sleep(5)

    def replug(self, g):
        """Disk mode, once, when the runner says "unplug": the stick (device
        stk1, drive st0, OHCI port 2) taken out of the machine, its drive
        confirmed closed (dropped with drive_del if QEMU kept it), REPLUG.TAG
        added to its image while nothing has it open, then the same image put
        back as drive st0r and device stk1r on the same port. Every monitor
        answer goes to replug.txt with the outcome lines "gone", "closed",
        "tag <nonce>" and "back"; a monitor error or an answer that cannot be
        read ends the replug ("abort ...") with the stick left out. The
        checks read those lines."""
        lines = []
        self.replugged = lines
        stick = os.path.join(self.a.run, "stick.img")

        class Abort(Exception):
            pass

        def ask(cmd):
            try:
                ans = g.q.hmp(cmd)
            except Exception as e:
                lines.append("%s -> error %r" % (cmd, e))
                raise Abort(cmd)
            ans = str(ans).replace("\r", "")
            lines.append("%s -> %s" % (cmd, ans.strip().replace("\n", " | ")))
            if re.search(r"(?im)^\s*error\b|could not|not found|failed", ans):
                raise Abort(cmd)
            return ans

        def usb():
            """The ids on QEMU's USB list; the keyboard must be there, else the answer is not one."""
            ans = ask("info usb")
            devs = re.findall(r"Port (\S+), Speed [^,]+, Product ([^,\n]+)(?:, ID: (\S+))?", ans)
            if not any("Keyboard" in d[1] for d in devs):
                raise Abort("info usb unreadable")
            return {d[2]: d[0] for d in devs if d[2]}

        def drives():
            # the inventory must name the machine's system disk, else it is not one
            ans = ask("info block")
            found = set(re.findall(r"(?m)^(\S+) \(#block", ans)) | set(re.findall(r"(?m)^(\S+): ", ans))
            if "ide0-hd0" not in found:
                raise Abort("info block unreadable")
            return found

        def wait(test, tries=20):
            for _ in range(tries):
                time.sleep(1)
                if test():
                    return True
            return False

        try:
            if self.a.leg != "ohci" or getattr(self.a, "sticks", 1) != 1:
                raise Abort("the replug is for the OHCI leg with one stick")
            ask("device_del stk1")
            gone = wait(lambda: "stk1" not in usb())
            lines.append("gone %s" % ("yes" if gone else "no"))
            if not gone:
                raise Abort("stk1 still listed")
            if "st0" in drives():
                ask("drive_del st0")
            closed = "st0" not in drives()
            lines.append("closed %s" % ("yes" if closed else "no"))
            if not closed:
                raise Abort("st0 still open")
            # the guest sees the port empty for a while before the stick comes back
            time.sleep(10)
            nonce = "%08x" % (int(time.time() * 1000) & 0xffffffff)
            try:
                add_replug_tag(stick, nonce)
            except Exception as e:
                lines.append("tag error %r" % (e,))
                raise Abort("tag")
            lines.append("tag %s" % nonce)
            ask("drive_add 0 if=none,id=st0r,format=raw,file=" + stick.replace("\\", "/") +
                (",readonly=on" if getattr(self.a, "readonly", False) else ""))
            ask("device_add usb-storage,id=stk1r,drive=st0r,bus=oh.0,port=2")
            back = wait(lambda: usb().get("stk1r") == "2") and \
                os.path.basename(stick) in ask("info block st0r")
            lines.append("back %s" % ("yes" if back else "no"))
        except Abort as e:
            lines.append("abort %s" % e)
        with open(os.path.join(self.a.run, "replug.txt"), "w") as f:
            f.write("\n".join(lines) + "\n")
        self.capture(g, os.path.join(self.a.run, "tree-replug.png"))

    def poll(self, g, image):
        if two_media(self.a) and not self.swapped and self.a.op == "nt":
            self.swap(g, image)
            return True
        if self.a.op == "w95":
            if g.p.poll() is not None or g.status() != "running":
                raise GuestStopped("guest stopped during collection")
            rows = g.q.text(os.path.join(self.a.run, "tree-vram.bin"))
            text = "\n".join(rows)
            if "STOP" in text and ("0x" in text or "***" in text):
                self.capture(g, os.path.join(self.a.run, "tree-stop.png"))
                raise GuestStopped(text)
        try:
            phase = I.floppy.get(image, "PHASE.TXT").decode("ascii").strip()
        except (KeyError, OSError, ValueError):
            return False
        if phase != self.phase:
            self.phase, self.since = phase, time.monotonic()
            shot = self.capture(g, os.path.join(self.a.run, "tree-%s-start.png" % phase))
            # the settings leg's window stages: the runner holds each one
            # settled for 15 s, so the screen at its change is the stage's
            if shot and getattr(self.a, "settings", False) and phase.startswith("ntwin-"):
                self.screens.append(phase)
        if phase == "unplug" and getattr(self.a, "mode", "") == "disk" and self.replugged is None:
            self.replug(g)
        if phase.startswith("gui") and phase not in self.closed and time.monotonic() - self.since >= 40:
            shown = self.capture(g, os.path.join(self.a.run, "tree-%s-40s.png" % phase))
            if self.a.system in ("nt31", "nt35"):
                # NT 3.5 shows the Service Control Manager's start-up box
                # (no network adapter) over everything; Enter dismisses it
                # before the window is closed. Both screens are needed: the
                # phase counts as retained only when both captures were made.
                g.q.key("ret")
                time.sleep(2)
                after = self.capture(g, os.path.join(self.a.run, "tree-%s-40s-after-enter.png" % phase))
                shown = shown and after
            if shown:
                self.screens.append(phase)
            g.q.key("alt-f4")
            self.closed.add(phase)
        if phase == "eject" and getattr(self.a, "mode", "") != "disk" and phase not in self.closed and time.monotonic() - self.since >= 40:
            if self.capture(g, os.path.join(self.a.run, "tree-eject-confirm.png")):
                self.screens.append("eject")
            # usb_confirm uses MB_OKCANCEL with OK as the default.
            g.q.key("ret")
            self.closed.add(phase)
        elif phase.startswith("eject") and getattr(self.a, "mode", "") == "disk":
            # NT with a hosted disk: the confirmation box (OK is the default)
            # at 40 s; what the Tree shows after it at 62 s, then Enter every
            # 15 s while the step is still running. Screens: the box before
            # each Enter.
            age = time.monotonic() - self.since
            n = self.pressed.get(phase, 0)
            due = 40 if n == 0 else 62 + 15 * (n - 1)
            if age >= due and n < 8:
                label = "confirm" if n == 0 else "after%d" % n
                if self.capture(g, os.path.join(self.a.run, "tree-%s-%s.png" % (phase, label))):
                    self.screens.append("%s-%s" % (phase, label))
                g.q.key("ret")
                self.pressed[phase] = n + 1
        return True


class TreeNtRun(I.OldNtRun):
    def collect(self, fl):
        super().collect(fl)
        # the first medium's texts too (disk mode): SWAP.TXT
        first = os.path.join(self.run, FIRST)
        if os.path.exists(first):
            out = os.path.join(self.run, "floppy1")
            os.makedirs(out, exist_ok=True)
            try:
                for name, _, _, _ in I.floppy.entries(first)[1]:
                    if name.upper().endswith(".TXT"):
                        with open(os.path.join(out, name), "wb") as f:
                            f.write(I.floppy.get(first, name))
            except Exception as e:
                W.say(self.run, "first floppy unreadable: %s" % e)

    def dead(self, label):
        self.a.monitor.poll(self.g, os.path.join(self.run, "floppy.img"))
        return super().dead(label)


def finish(a, rc, hashes):
    image = os.path.join(a.run, "floppy.img" if a.op == "nt" else "inf-c.img")
    files = get_files(image)
    os.makedirs(os.path.join(a.run, "floppy"), exist_ok=True)
    for name, data in files.items():
        with open(os.path.join(a.run, "floppy", name), "wb") as f:
            f.write(data)
    texts = I.nt_texts(a.run, a.system, a.leg) if a.op != "w95" else None
    disk = getattr(a, "mode", "") == "disk"
    replug = None
    if disk and os.path.exists(os.path.join(a.run, "replug.txt")):
        with open(os.path.join(a.run, "replug.txt")) as f:
            replug = f.read()
    checks = T.checks(a.system, a.leg, files, a.monitor.screens, texts["tree"] if texts else None,
                      disk=disk, debug=texts.get("log", "") if texts else "", sticks=getattr(a, "sticks", 1),
                      replug=replug, readonly=getattr(a, "readonly", False),
                      settings=bool(getattr(a, "settings", False)))
    if a.op == "w95":
        I.w95_collect_files(a.run)
        checks += O.w95_checks(a.leg, a.inf_text, I.w95_texts(a.run), a.system)
        # The upstream collector reports timeouts on an unexpectedly exited
        # emulator too. Preserve this engine's guest-stopped exit contract.
        if any(n.endswith("-exited.txt") for n in os.listdir(a.run)):
            rc = 3
    else:
        # No stop/remove assertions: the Tree needs those nodes still live.
        checks += O.model_checks(a.leg, a.inf_text)
        for ctl in O.LEGS[a.leg]["ctl"]:
            pci = O.CTL[ctl]["pci"]
            nodes = O.parse_tree(texts["tree"])
            started = [n for n in nodes if pci.upper() in n[4].upper() and n[2] == "started" and n[3] == a.name]
            # RUN.CMD takes the tree before the runner starts: once the runner
            # has claimed completion (DONE.TXT), a missing tree is a failure
            gone = T.FAIL if "DONE.TXT" in files else T.NOT_READ
            checks.append((ctl + " host started", T.PASS if started else T.FAIL if texts["tree"] else gone,
                           "HOSTCTL tree before the Tree"))
            below = O.tree_under(nodes, nodes.index(started[0])) if started else []
            hub = O.CTL[ctl]["hub"]
            checks.append((ctl + " host root hub", gone if not texts["tree"] else
                           T.PASS if any(n[4] == hub and n[2] == "started" and n[3] == a.name for n in below) else T.FAIL,
                           hub))
    checks = T.settle(checks, "DONE.TXT" in files)
    if rc == 0 and "DONE.TXT" not in files:
        rc = 2
    if rc == 0 and any(v == T.FAIL for _, v, _ in checks):
        rc = 1
    result = {"kind": a.op, "system": a.system, "leg": a.leg, "reading": "emulator",
              "package": hashes, "harness_exit": rc, "exit": rc,
              "floppy_inf": I.floppy_inf(os.path.abspath(a.run), getattr(a, "inf", "rdcuehcw.inf")) if a.op == "nt" else None,
              "verdict": O.verdict(checks), "screens": a.monitor.screens,
              "screens_lost": a.monitor.lost,
              "checks": [dict(what=w, verdict=v, detail=d) for w, v, d in checks]}
    if getattr(a, "settings", False):
        result["settings"] = True
    with open(os.path.join(a.run, "result.json"), "w") as f:
        json.dump(result, f, indent=1)
    for w, v, d in checks:
        W.say(a.run, "%s  %s  %s" % (v, w, d))
    return rc


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    sub = ap.add_subparsers(dest="op", required=True)
    sub.add_parser("selftest")
    for kind in ("nt", "w95"):
        p = sub.add_parser(kind)
        p.add_argument("--system", required=True,
                       choices=sorted(W.NT_SCALE) + ["nt31-report", "nt35-report"] if kind == "nt" else ["osr2"])
        p.add_argument("--leg", required=True, choices=["ich9", "ohci"])
        for arg in ("base", "pkg", "run", "runner"):
            p.add_argument("--" + arg, required=True)
        p.add_argument("--tree")
        p.add_argument("--mode", default="", choices=["", "disk"])
        p.add_argument("--sticks", type=int, default=1, choices=[1, 2])
        p.add_argument("--readonly", action="store_true",
                       help="disk mode: the stick attached write-protected (QEMU readonly=on)")
        p.add_argument("--qemu", default="qemu-system-i386")
        p.add_argument("--port", type=int, default=0)
        p.add_argument("--timeout", type=int, default=None,
                       help="seconds for the runner (1200; 3000 with --settings)")
        if kind == "nt":
            p.add_argument("--settings", action="store_true",
                           help="NT 4.0: what /set and the Settings window write (task 12.12), on two media")
        if kind == "w95":
            p.add_argument("--boot", required=True)
            p.add_argument("--keys", required=True)
            p.add_argument("--seconds", type=int, default=1800)
            # design record 0255's settings steps (seven Tree runs and five
            # registry readings more) lengthen the collect start under TCG
            p.add_argument("--collect", type=int, default=2700)
            p.add_argument("--shot", type=int, default=40)
    a = ap.parse_args()
    if a.op == "selftest":
        suite = unittest.defaultTestLoader.discover(I.HERE, pattern="test_oldtree.py")
        return 0 if unittest.TextTestRunner(verbosity=2).run(suite).wasSuccessful() else 1
    a.system = a.system.replace("-report", "")
    a.settings = bool(getattr(a, "settings", False))
    if a.settings and (a.system != "nt40" or a.mode or a.sticks != 1 or a.readonly):
        ap.error("--settings is for --system nt40 with one stick, not with --mode disk or --readonly")
    if a.timeout is None:
        # the settings steps (eleven Tree runs, the window route with the
        # Logging level window, and six registry readings) lengthen the
        # runner's part under TCG
        a.timeout = 3000 if a.settings else 1200
    a.run = os.path.abspath(a.run)
    if os.path.exists(a.run) and os.listdir(a.run):
        ap.error("--run must be empty")
    a.inf = "rdcuehcw.inf"
    try:
        a.inf_text, a.name, a.image, hashes = I.package(a.pkg, a.inf, w95=a.op == "w95")
    except SystemExit as e:
        ap.error(str(e))
    a.tree = a.tree or default_tree(a.pkg, a.system)
    a.first_floppy = FIRST if two_media(a) else ""
    if a.mode == "disk":
        if a.op != "nt":
            ap.error("--mode disk is for the NT legs")
        for n in MSC_FILES:
            if not os.path.isfile(os.path.join(a.pkg, n)):
                ap.error("package lacks " + n)
            hashes[n] = W.sha256(os.path.join(a.pkg, n))
    if a.sticks == 2 and (a.leg != "ohci" or a.mode != "disk"):
        ap.error("--sticks 2 is for --leg ohci --mode disk")
    if a.readonly and (a.leg != "ohci" or a.mode != "disk" or a.sticks != 1):
        ap.error("--readonly is for --leg ohci --mode disk with one stick")
    for name, path in (("tree:" + os.path.basename(a.tree).upper(), a.tree), ("RDCUTRUN.EXE", a.runner)):
        if not os.path.isfile(path):
            ap.error("missing " + name)
        hashes[name] = W.sha256(path)
    os.makedirs(a.run, exist_ok=True)
    a.port = a.port or int(os.environ.get("GUESTQ_PORTBASE") or 0) or 45000 + os.getpid() % 1000
    a.monitor = Monitor(a)
    media = Media(a)
    a.nt_media, a.w95_media, a.recollect = media.nt, media.w95, media.recollect
    a.collect_poll = a.monitor.poll
    a.extra_machine = []
    if a.leg == "ohci":
        stick = os.path.join(a.run, "stick.img").replace("\\", "/")
        a.extra_machine = ["-drive", "if=none,id=st0,format=raw,file=" + stick +
                           (",readonly=on" if getattr(a, "readonly", False) else ""),
                           "-device", "usb-storage,id=stk1,drive=st0,bus=oh.0,port=2"]
        if a.sticks == 2:
            # a second stick of the same make: the same VID:PID (QEMU's default) and
            # no serial number, so the two share their device id
            stick2 = os.path.join(a.run, "stick2.img").replace("\\", "/")
            with open(stick2, "wb") as f:
                f.truncate(8 * 1024 * 1024)
            a.extra_machine += ["-drive", "if=none,id=st1,format=raw,file=" + stick2,
                                "-device", "usb-storage,id=stk2,drive=st1,bus=oh.0,port=3"]
    try:
        rc = TreeNtRun(a).go() if a.op == "nt" else I.w95_go(a)
    except GuestStopped as e:
        W.say(a.run, "guest stopped: %s" % e)
        rc = 3
    except Exception as e:
        W.say(a.run, "harness error: %r" % e)
        rc = 2
    return finish(a, rc, hashes)


if __name__ == "__main__":
    sys.exit(main())
