"""Two starts of an installed NT system from a USB disk, with a write across the restart."""
# Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.

import argparse
import os
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import ntboot  # noqa: E402
import ntusbrig as rig  # noqa: E402



BOOT_INSTALL_FILES = ("BOOTINST.EXE", "SCSIDISK.SYS", "WDMHOST.SYS", "RDCUBOOT.SYS")
BOOT_INSTALL_COMMAND = "d:\\bootinst d:\\ /usbsys"


def boot_install_disk(pkg, out):
    """The NT 3.1 source disk, separate from the empty log floppy."""
    ntboot.format_fat16(out)
    volume = ntboot.Fat16(out)
    try:
        for name in BOOT_INSTALL_FILES:
            with open(os.path.join(pkg, name), "rb") as f:
                volume.add_file("", name, f.read())
    finally:
        volume.close()


def say(m):
    line = time.strftime("%H:%M:%S ") + m
    rig.event(m)
    print(line, flush=True)
    with open(LOG, "a") as f:
        f.write(line + "\n")




def qemu_args(n, ide=False, flop=None):
    s = ntvm.SYSTEMS[a.system]
    cmd = [a.qemu, "-machine", "pc,usb=off", "-cpu", s["cpu"], "-m", str(s["mem"]), "-display", "none",
           "-vga", "std", "-rtc", "base=localtime", "-action", "reboot=shutdown", "-no-shutdown",
           "-net", "none", "-qmp", "tcp:127.0.0.1:%d,server=on,wait=off" % a.port,
           "-drive", ("if=floppy,index=0,format=raw,file=%s" % flop) if flop else "if=floppy,index=0",
           ]
    for d in CTL:
        cmd += ["-device", d]
    if ide:
        cmd += ["-drive", "file=%s,if=ide,index=0,format=raw" % disk]
        if NTFS:
            cmd += ["-drive", "file=%s,if=ide,index=1,format=raw" % os.path.join(a.run, "install-source.img")]
    else:
        cmd += ["-blockdev", "driver=raw,node-name=sys,file.driver=file,file.filename=%s" % disk,
                "-device", "usb-storage,id=dev1,bus=x1.0,port=1,drive=sys,removable=off,bootindex=0"]
    cmd += [
           "-debugcon", "file:%s" % os.path.join(a.run, "debugcon-%d.log" % n),
           "-global", "isa-debugcon.iobase=0xe9",
           "-chardev", "file,id=bios,path=%s" % os.path.join(a.run, "seabios-%d.log" % n),
           "-device", "isa-debugcon,iobase=0x402,chardev=bios"] + s["extra"]
    for t in [x for x in a.trace.split(",") if x]:
        cmd += ["-trace", t]
    if a.trace:
        cmd += ["-D", os.path.join(a.run, "trace-%d.log" % n)]
        cmd += ["-d", "guest_errors"]
    return cmd


def qemu(n, ide=False, flop=None):
    cmd = qemu_args(n, ide, flop)
    say("qemu: " + " ".join(cmd))
    out = open(os.path.join(a.run, "qemu-%d.log" % n), "wb")
    proc = subprocess.Popen(cmd, stdout=out, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL)
    with open(os.path.join(a.run, "pids.txt"), "a") as f:
        f.write("%d\n" % proc.pid)
    time.sleep(2)
    return proc, ntvm.Qmp(a.port)


def status(q):
    try:
        return q.cmd("query-status").get("status", "?")
    except Exception as e:
        return "qmp error %s" % e


def stop_text(q, label):
    try:
        rows = q.text(os.path.join(a.run, "vga.bin"))
    except Exception:
        return None
    t = "\n".join(rows)
    if "STOP" in t or "*** " in t:
        with open(os.path.join(a.run, "text-%s.txt" % label), "w") as f:
            f.write(t.rstrip() + "\n")
        return next((r.strip() for r in rows if "STOP" in r), "?")
    return None


def shot(q, label):
    try:
        q.shot(os.path.join(a.run, "%s.png" % label))
    except Exception:
        pass


def settle(q, label, least, most, step=8):
    time.sleep(least * SCALE)
    scratch = os.path.join(a.run, "settle.ppm")
    prev, t0 = None, time.time()
    while time.time() - t0 < most * SCALE:
        if status(q) != "running":
            break
        try:
            q.cmd("screendump", filename=scratch)
        except Exception:
            break
        time.sleep(0.3)
        with open(scratch, "rb") as f:
            cur = f.read()
        if cur == prev:
            break
        prev = cur
        time.sleep(step)
    shot(q, label)


def dead(q, label):
    s = stop_text(q, label)
    if s:
        shot(q, "STOP-" + label)
        return "blue screen: " + s
    st = status(q)
    if st != "running":
        shot(q, "stopped-" + label)
        return "guest status " + st
    return None


def start(n, command, ide=False, flop=None, wait=None):
    """WAIT: (floppy file name, text) the host waits for on FLOP before the shutdown."""
    proc, q = qemu(n, ide, flop)
    try:
        # the boot, watched: a shot every 20 s until the screen settles
        t0 = time.time()
        k = 0
        while time.time() - t0 < 120 * SCALE:
            time.sleep(20)
            k += 1
            shot(q, "%d-boot-%02d" % (n, k))
            r = dead(q, "%d-boot-%02d" % (n, k))
            if r:
                say("start %d: FAILED in the boot: %s" % (n, r))
                return False
        settle(q, "%d-boot" % n, 10, 420)
        r = dead(q, "%d-boot" % n)
        if r:
            say("start %d: FAILED at boot: %s" % (n, r))
            return False
        say("start %d: boot settled (%d s)" % (n, time.time() - t0))
        # the logon box: Ctrl+Alt+Del until the screen changes (a slow controller's boot settles before
        # the Begin Logon box takes keys; read on NT 4.0 behind UHCI)
        for tries in range(6):
            before = os.path.join(a.run, "cad-before.ppm")
            after = os.path.join(a.run, "cad-after.ppm")
            try:
                q.cmd("screendump", filename=before)
            except Exception:
                pass
            q.key("ctrl-alt-delete", 4)
            try:
                q.cmd("screendump", filename=after)
                time.sleep(0.5)
                if open(before, "rb").read() != open(after, "rb").read():
                    break
            except Exception:
                break
            say("start %d: Ctrl+Alt+Del changed nothing; again in 30 s" % n)
            time.sleep(30)
        q.key("alt-u", 1)
        q.type("Administrator")
        q.key("ret")
        settle(q, "%d-logon" % n, 30, 300)
        # the shell after the logon: the screen settles on the bare desktop colour before the shell has come
        # (read on NT 4.0 behind EHCI); a fixed time more before the keys
        time.sleep(240 if a.system == "nt351" else 60 * SCALE)
        shot(q, "%d-shell" % n)
        r = dead(q, "%d-logon" % n)
        if r:
            say("start %d: FAILED at logon: %s" % (n, r))
            return False
        if SHELL == "explorer":
            q.key("ret", 3)
            q.key("ctrl-esc", 2)
            q.key("r", 2)
        else:
            q.key("alt-f", 1)
            q.key("r", 2)
        # the command in the Run box itself, so that no window's focus decides where the keys go
        q.type("cmd /c " + command + "\n")
        time.sleep(20 * SCALE)
        if wait:
            t1 = time.time()
            while time.time() - t1 < 180 * SCALE:
                try:
                    if wait[1].encode() in floppy.get(flop, wait[0]):
                        break
                except (KeyError, OSError, ValueError):
                    pass
                if dead(q, "%d-wait" % n):
                    break
                time.sleep(5)
            say("start %d: waited %d s for %s" % (n, time.time() - t1, wait[0]))
        shot(q, "%d-typed" % n)
        r = dead(q, "%d-typed" % n)
        if r:
            say("start %d: FAILED after the command: %s" % (n, r))
            return False
        say("start %d: logged on, command typed: %s" % (n, command))
        q.key("ctrl-alt-delete", 3)
        q.key("alt-s", 3)
        q.key("ret", 2)
        settle(q, "%d-shutdown" % n, 30, 240, 10)
        say("start %d: shut down, status %s" % (n, status(q)))
        return True
    finally:
        try:
            q.cmd("quit")
        except Exception:
            pass
        try:
            proc.wait(30)
        except Exception:
            proc.kill()


def read_file(name):
    fs = ntboot.Fat16(disk, write=False)
    try:
        return fs.read_file(name)
    except Exception as e:
        return None
    finally:
        fs.close()


def flop_file(path, name):
    try:
        return floppy.get(path, name)
    except (KeyError, OSError, ValueError):
        return None


def boot_keys(controller):
    keys = ntboot.boot_keys("USB\\VID_46F4&PID_0001")
    if controller == "ohci":
        keys += [(r"Services\WDMHOST\Drivers\rdcuehci\AddReg\PCI#CC_0C0310\Driver",
                  [("RdcUsbOhciOutPackets", ntboot.REG_DWORD, 32)])]
    return keys


def configure(args, vm=None, fl=None):
    global a, ntvm, floppy, LOG, SHELL, SCALE, NTFS, HWID, CTL, disk, files, KEYS
    a = args
    ntvm, floppy = (vm, fl) if vm is not None else rig.load_windows(a.windows)
    os.makedirs(a.run, exist_ok=True)
    LOG = os.path.join(a.run, "usbboot.log")
    SHELL = {"nt40": "explorer", "nt351": "progman", "nt35": "progman", "nt31": "progman"}[a.system]
    SCALE = {"nt351": 2.0, "nt35": 1.5, "nt31": 1.5}.get(a.system, 1.0)
    # NT 3.1: its disk is NTFS, which ntboot.py cannot write or read; the boot case is installed
    # from inside the guest (phase 0, BOOTINST.EXE from a FAT16 source disk at D:, the system on IDE), and the
    # starts from usb-storage report through the floppy.
    NTFS = a.system == "nt31"
    HWID = "USB\\VID_46F4&PID_0001"
    # The controller the disk is on (the class rig's NT_CTL devices; UHCI one controller): the disk on x1.0, port 1.
    CTL = {"xhci": ["qemu-xhci,id=x1,addr=0x5"],
           "uhci": ["piix3-usb-uhci,id=x1,addr=0x5"],
           "ohci": ["pci-ohci,id=x1,addr=0x5"],
           "ehci": ["ich9-usb-ehci1,id=x1,addr=1d.7,multifunction=on",
                    "ich9-usb-uhci1,masterbus=x1.0,firstport=0,addr=1d.0,multifunction=on",
                    "ich9-usb-uhci2,masterbus=x1.0,firstport=2,addr=1d.1,multifunction=on",
                    "ich9-usb-uhci3,masterbus=x1.0,firstport=4,addr=1d.2,multifunction=on"]}[a.controller]


def run(args):
    global a, ntvm, floppy, LOG, SHELL, SCALE, NTFS, HWID, CTL, disk, files, KEYS
    configure(args)
    disk = os.path.join(a.run, "sysdisk.img")
    shutil.copyfile(a.base, disk)
    files = {}
    for n in ("WDMHOST.SYS", "rdcuboot.sys"):
        with open(os.path.join(a.pkg, n), "rb") as f:
            files[n.upper()] = f.read()
    # QEMU's OHCI emulation stops a controller ("Too many endpoint descriptors in loop") on an OUT transfer of more
    # than 33 packets in one frame: the test setting RdcUsbOhciOutPackets 32 (rdc-usb-core record 0009, the
    # harness's budget), written where rdcuboot.sys's key list leaves an existing value as it is
    KEYS = boot_keys(a.controller)
    if not NTFS:
        for l in ntboot.prepare(disk, a.system, files, HWID, KEYS):
            say(l)
        if a.system in ("nt351", "nt35"):
            # No IDE disk here: NT 3.5x's Atdisk fails at every start and the Service Control Manager's
            # box takes the keyboard. Atdisk is set disabled (Start 4) in this copy.
            fs = ntboot.Fat16(disk)
            try:
                hp = ntboot.SYSROOT[a.system] + "\\SYSTEM32\\CONFIG\\SYSTEM"
                hv = ntboot.Hive(fs.read_file(hp))
                k = hv.find(hv.current_set() + "\\Services\\Atdisk")
                if k is not None:
                    hv.set_value(k, "Start", ntboot.REG_DWORD, 4)
                    fs.replace_in_place(hp, hv.finish())
                    say("hive: Services/Atdisk Start=4 (no IDE disk)")
                else:
                    say("hive: no Services/Atdisk")
            finally:
                fs.close()
        fs = ntboot.Fat16(disk, write=False)
        try:
            say("BOOT.INI: " + fs.read_file("BOOT.INI").decode("latin1").replace("\r\n", " | "))
        finally:
            fs.close()


    if NTFS:
        f0 = os.path.join(a.run, "install.img")
        stage = os.path.join(a.run, "stage")
        os.makedirs(stage, exist_ok=True)
        srcs = [a.bootinst, os.path.join(os.path.dirname(a.bootinst), "SCSIDISK.SYS"),
                os.path.join(a.pkg, "WDMHOST.SYS"), os.path.join(a.pkg, "rdcuboot.sys")]
        for src in srcs:
            dst = os.path.join(stage, "BOOTINST.EXE" if src == a.bootinst else os.path.basename(src).upper())
            shutil.copyfile(src, dst)
        # NT 3.1 cannot read the 2.88 MB floppy; keep the source on D: and the log on A:.
        boot_install_disk(stage, os.path.join(a.run, "install-source.img"))
        floppy.make(f0, [], label="BOOTINST")
        ok0 = start(0, BOOT_INSTALL_COMMAND, ide=True, flop=f0, wait=("BOOTINST.TXT", "BOOTINST "))
        log0 = flop_file(f0, "BOOTINST.TXT")
        say("phase 0: A:\\BOOTINST.TXT %r" % (log0,))
        if log0:
            open(os.path.join(a.run, "BOOTINST.TXT"), "wb").write(log0)
        ok0 = ok0 and log0 is not None and b"BOOTINST OK" in log0
        ok1 = ok2 = False
        got2 = None
        if ok0:
            f1 = os.path.join(a.run, "starts.img")
            floppy.make(f1, [], label="USBW")
            ok1 = start(1, "echo usbboot first start > c:\\usbw.txt", flop=f1)
            if ok1:
                ok2 = start(2, "copy c:\\usbw.txt a:\\usbw2.txt", flop=f1)
                got2 = flop_file(f1, "USBW2.TXT")
                say("after start 2: A:\\USBW2.TXT %r" % (got2,))
        rig.check("phase 0 installer", ok0 if log0 else None)
        rig.check("first USB start", True if ok1 else None)
        rig.check("second USB start", True if ok2 else None)
        rig.check("write across restart", got2 is not None and b"usbboot first start" in got2 if ok2 else None)
        passed = ok0 and ok1 and ok2 and got2 is not None and b"usbboot first start" in got2
        say("RESULT %s" % ("PASS" if passed else "FAIL"))
        os.remove(disk)
        return rig.finish(a.run)


    ok1 = start(1, "echo usbboot first start > c:\\usbw.txt")
    got1 = read_file("USBW.TXT")
    say("after start 1: C:\\USBW.TXT %r" % (got1,))
    ok2 = False
    got2 = None
    if ok1:
        ok2 = start(2, "copy c:\\usbw.txt c:\\usbw2.txt")
        got2 = read_file("USBW2.TXT")
        say("after start 2: C:\\USBW2.TXT %r" % (got2,))
    rig.check("first USB start", True if ok1 else None)
    rig.check("first write", got1 is not None and b"usbboot first start" in got1 if ok1 else None)
    rig.check("second USB start", True if ok2 else None)
    rig.check("write across restart", got2 == got1 and got2 is not None if ok2 else None)
    passed = ok1 and ok2 and got1 is not None and b"usbboot first start" in got1 and got2 == got1
    say("RESULT %s" % ("PASS" if passed else "FAIL"))
    fs = ntboot.Fat16(disk, write=False)
    try:
        for name in ("SYSEVENT.EVT",):
            try:
                data = fs.read_file(ntboot.SYSROOT[a.system] + "\\SYSTEM32\\CONFIG\\" + name)
                open(os.path.join(a.run, name), "wb").write(data)
                say("kept %s, %d bytes" % (name, len(data)))
            except Exception as e:
                say("no %s: %s" % (name, e))
    finally:
        fs.close()
    os.remove(disk)
    return rig.finish(a.run)

def selftest(args):
    from types import SimpleNamespace
    from unittest.mock import Mock, patch

    suite = rig.Suite(args.work)
    isolated = subprocess.run([sys.executable, "-I", "-B", os.path.abspath(__file__), "selftest", "--help"],
                              capture_output=True, text=True, timeout=30)
    suite.ok("isolated mode imports and selftest help", isolated.returncode == 0 and
             "usage:" in isolated.stdout and "ModuleNotFoundError" not in isolated.stderr)
    rig.common_tests(sys.modules[__name__], suite)
    ntboot.selftest(suite.ok, suite.work)
    pkg = os.path.join(suite.work, "install-pkg")
    os.makedirs(pkg, exist_ok=True)
    contents = {name: (name.encode("ascii") + b"\x00") * 40000 for name in BOOT_INSTALL_FILES}
    for name, data in contents.items():
        with open(os.path.join(pkg, name), "wb") as f:
            f.write(data)
    phase_run = os.path.join(suite.work, "phase-zero")
    base = os.path.join(suite.work, "base.img")
    with open(base, "wb") as f:
        f.write(b"NTFS fixture")
    phase_args = SimpleNamespace(system="nt31", controller="xhci", run=phase_run, windows="",
                                 base=base, pkg=pkg, bootinst=os.path.join(pkg, "BOOTINST.EXE"),
                                 qemu="qemu", port=46100, trace="")
    log_floppy = Mock()
    module = sys.modules[__name__]
    with patch.object(rig, "load_windows", return_value=(ntvm, log_floppy)), \
         patch.object(module, "start", return_value=False) as phase_start, \
         patch.object(module, "flop_file", return_value=None), patch.object(module, "say"), \
         patch.object(rig, "finish", return_value=2):
        run(phase_args)
    log_image = os.path.join(phase_run, "install.img")
    suite.ok("NT 3.1 phase 0 empty log floppy", log_floppy.make.call_args_list == [
             ((log_image, []), {"label": "BOOTINST"})])
    suite.ok("NT 3.1 phase 0 command and log wait", phase_start.call_args_list == [
             ((0, "d:\\bootinst d:\\ /usbsys"), {"ide": True, "flop": log_image,
                                                   "wait": ("BOOTINST.TXT", "BOOTINST ")})])
    cmd = qemu_args(0, ide=True, flop=log_image)
    source = os.path.join(phase_run, "install-source.img")
    suite.ok("NT 3.1 phase 0 IDE source and log floppy", all(arg in cmd for arg in (
             "file=%s,if=ide,index=0,format=raw" % os.path.join(phase_run, "sysdisk.img"),
             "file=%s,if=ide,index=1,format=raw" % source,
             "if=floppy,index=0,format=raw,file=%s" % log_image)))
    volume = ntboot.Fat16(source, write=False)
    try:
        for name, data in contents.items():
            suite.ok("NT 3.1 FAT16 source read-back " + name, volume.read_file(name) == data)
    finally:
        volume.close()
    for ctl in ("xhci", "ehci", "uhci", "ohci"):
        keys = boot_keys(ctl)
        values = {path: {n: (t, v) for n, t, v in vals} for path, vals in keys}
        host = values[r"Services\WDMHOST"]
        suite.ok(ctl + " boot services", all(values["Services\\" + svc]["Start"] == (ntboot.REG_DWORD, 0)
                                             and values["Services\\" + svc]["Group"] == (ntboot.REG_SZ, "SCSI miniport")
                                             for svc in ("rdcuboot", "WDMHOST")))
        suite.ok(ctl + " boot waits", host["BootQuietMs"] == (ntboot.REG_DWORD, 4000) and
                 host["BootWaitMs"] == (ntboot.REG_DWORD, 10000))
        ohci = [p for p in values if "PCI#CC_0C0310" in p]
        suite.ok(ctl + " OHCI test setting only for OHCI", bool(ohci) == (ctl == "ohci") and
                 (not ohci or values[ohci[0]]["RdcUsbOhciOutPackets"] == (ntboot.REG_DWORD, 32)))
        data, said = ntboot.edit_hive(ntboot.tiny_hive(), "USB\\VID_46F4&PID_0001", keys)
        suite.ok(ctl + " boot keys survive hive write", ntboot.keys_hold(data, "USB\\VID_46F4&PID_0001"))
        hv = ntboot.Hive(data)
        k = hv.find(hv.current_set() + r"\Services\WDMHOST\Drivers\rdcuehci\AddReg\PCI#CC_0C0310\Driver")
        suite.ok(ctl + " OHCI hive key", (k is not None) == (ctl == "ohci") and
                 (k is None or ntboot.named(hv.values(k), "RdcUsbOhciOutPackets") == (ntboot.REG_DWORD, 32)))
    return suite.end()


def main():
    if len(sys.argv) > 1 and sys.argv[1] == "selftest":
        p = argparse.ArgumentParser()
        p.add_argument("--work", required=True)
        return selftest(p.parse_args(sys.argv[2:]))
    p = argparse.ArgumentParser()
    p.add_argument("--system", required=True, choices=("nt31", "nt35", "nt351", "nt40"))
    p.add_argument("--base", required=True)
    p.add_argument("--pkg", required=True)
    p.add_argument("--windows", default="")
    p.add_argument("--qemu", required=True)
    p.add_argument("--run", required=True)
    p.add_argument("--port", type=int, default=46100)
    p.add_argument("--trace", default="", help="QEMU -trace patterns, comma separated, to qemu-N.log")
    p.add_argument("--controller", default="xhci", choices=("xhci", "ehci", "uhci", "ohci"))
    p.add_argument("--bootinst", default="")
    a = p.parse_args()
    return rig.execute(a, run, [a.base, a.qemu] + [os.path.join(a.pkg, n) for n in ("WDMHOST.SYS", "rdcuboot.sys")] + ([a.bootinst, os.path.join(os.path.dirname(a.bootinst), "SCSIDISK.SYS")] if a.system == "nt31" else []))


if __name__ == "__main__":
    sys.exit(main())
