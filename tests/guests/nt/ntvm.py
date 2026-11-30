"""Start a Windows NT guest in QEMU, headless, and drive it over QMP.

Library for the other scripts here, and a command line of its own:

  ntvm.py newdisk FILE MB              an empty raw disk image of MB megabytes
  ntvm.py start --system S --disk FILE --port N [--floppy IMG] [--cdrom ISO]
                [--boot a|c|d] [--mem MB] [--hdb IMG]
                [--srcdir DIR [--srcindex 1|2|3]] [--cdbus ide|lsi53c810]
                [--cpu MODEL]
                                       starts QEMU, detached, and prints its
                                       command line
  ntvm.py --port N shot FILE.png       screendump, PNG
  ntvm.py --port N text [SCRATCH]      VGA text memory (text mode only)
  ntvm.py --port N keys K1 K2 ...      QEMU key names (sendkey), one by one
  ntvm.py --port N type TEXT           types TEXT (\n is Enter)
  ntvm.py --port N floppy FILE         changes the floppy in drive A:
  ntvm.py --port N eject               ejects the floppy
  ntvm.py --port N hmp 'LINE'          any monitor command
  ntvm.py --port N quit                stops QEMU

QMP is on TCP 127.0.0.1:N, so that it works on a Windows host. QEMU serves
one client at a time; a script holds its connection for its whole run.
A guest restart stops the guest (-action reboot=shutdown with -no-shutdown):
the status reads "shutdown" and the scripts start QEMU again, so that a
restart is never missed.
"""
import argparse
import json
import os
import socket
import subprocess
import sys
import time

KEYMAP = {
    " ": "spc", "\n": "ret", "\t": "tab", "\\": "backslash", "/": "slash",
    ".": "dot", ",": "comma", "-": "minus", "=": "equal", ";": "semicolon",
    "'": "apostrophe", "[": "bracket_left", "]": "bracket_right",
    "`": "grave_accent", ":": "shift-semicolon", "_": "shift-minus",
    "\"": "shift-apostrophe", "*": "shift-8", ">": "shift-dot",
    "<": "shift-comma", "?": "shift-slash", "|": "shift-backslash",
    "!": "shift-1", "@": "shift-2", "#": "shift-3", "$": "shift-4",
    "%": "shift-5", "&": "shift-7", "(": "shift-9", ")": "shift-0",
    "+": "shift-equal",
}

# Machine options per system. NT 3.1 Setup recognises no processor newer than
# the original Pentium (the media's own note), so every system gets one.
# NT 3.51: -icount as WINUSB 1.4's README records; and no local APIC, without
# which its text-mode Setup stopped with STOP 0x50 after the second floppy
# (docs/testing/nt31-msvc6-nt4ddk-load.md). "cd" is the CD's IDE index.
SYSTEMS = {
    "nt31": dict(cpu="pentium", mem=64, extra=[]),
    "nt35": dict(cpu="pentium", mem=64, extra=[]),
    "nt351": dict(cpu="pentium,-apic", mem=64, extra=["-icount", "shift=auto,sleep=on"]),
    "nt40": dict(cpu="pentium", mem=64, extra=[]),
}


def qemu_command(system, disk, port, floppy=None, cdrom=None, boot="c",
                 log=None, vnc=None, mem=None, srcdir=None, srcindex=1,
                 hdb=None, cdbus="ide", cpu=None, machine="pc", extra=None):
    """EXTRA: further QEMU arguments, put before the system's own (the USB
    controllers and devices of tests/guests/nt/usbnt-baseline). A disk named
    .qcow2 is opened as qcow2 (an overlay on an installed disk), any other
    as raw."""
    s = SYSTEMS[system]
    fmt = "qcow2" if disk.lower().endswith(".qcow2") else "raw"
    cmd = ["qemu-system-i386", "-machine", machine, "-cpu", cpu or s["cpu"],
           "-m", str(mem or s["mem"]), "-display", "none",
           "-vga", "std", "-rtc", "base=localtime",
           "-action", "reboot=shutdown", "-no-shutdown",
           "-net", "none",
           "-qmp", "tcp:127.0.0.1:%d,server=on,wait=off" % port,
           "-drive", "file=%s,format=%s,if=ide,index=0" % (disk, fmt),
           "-boot", boot]
    if floppy:
        cmd += ["-drive", "file=%s,format=raw,if=floppy,index=0" % floppy]
    else:
        cmd += ["-drive", "if=floppy,index=0"]
    if cdrom and cdbus == "lsi53c810":
        # The CD on an NCR 53C810 SCSI adapter, which NT 3.5 drives with its
        # own NCRC810.SYS: a CD path that does not go through ATAPI.SYS.
        cmd += ["-device", "lsi53c810,id=scsi0",
                "-drive", "file=%s,if=none,id=cd0,media=cdrom,readonly=on" % cdrom,
                "-device", "scsi-cd,drive=cd0,bus=scsi0.0,scsi-id=2"]
    elif cdrom:
        cmd += ["-drive", "file=%s,media=cdrom,if=ide,index=%d,readonly=on"
                % (cdrom, s.get("cd", 2))]
    if hdb:
        cmd += ["-drive", "file=%s,format=raw,if=ide,index=1" % hdb]
    if srcdir:
        # A host folder as a FAT16 disk on IDE 1 (QEMU's vvfat): Setup's
        # files where the CD cannot be read. snapshot=on: guest writes go to
        # a temporary overlay, never to the folder.
        cmd += ["-drive", "if=ide,index=%d,driver=vvfat,dir=%s,fat-type=16,"
                "snapshot=on" % (srcindex, srcdir)]
    if vnc is not None:
        cmd += ["-vnc", "127.0.0.1:%d" % vnc]
    if log:
        cmd += ["-serial", "file:%s" % log]
    return cmd + list(extra or []) + s["extra"]


def start(system, disk, port, **kw):
    """Starts QEMU in the background; returns the Popen and the command."""
    cmd = qemu_command(system, disk, port, **kw)
    cmd += ["-d", "cpu_reset,guest_errors", "-D", disk + ".qemu-debug.log"]
    out = open(disk + ".qemu.log", "wb")
    flags = 0
    if os.name == "nt":
        # Detached, so that QEMU outlives the shell that started it.
        flags = subprocess.DETACHED_PROCESS | subprocess.CREATE_NEW_PROCESS_GROUP
    p = subprocess.Popen(cmd, stdout=out, stderr=subprocess.STDOUT,
                         stdin=subprocess.DEVNULL, creationflags=flags)
    return p, cmd


class Qmp:
    def __init__(self, port, timeout=30):
        # QEMU serves one QMP client at a time: a second one waits, without
        # a greeting, until the first has gone. So retry until the greeting.
        end = time.time() + timeout
        while True:
            try:
                self.s = socket.create_connection(("127.0.0.1", port), 5)
                self.s.settimeout(5)
                self.f = self.s.makefile("rwb")
                if self.f.readline():
                    break
                self.s.close()
            except OSError:
                try:
                    self.s.close()
                except (OSError, AttributeError):
                    pass
            if time.time() > end:
                raise OSError("no QMP greeting on port %d" % port)
            time.sleep(0.5)
        self.s.settimeout(120)
        self.cmd("qmp_capabilities")

    def cmd(self, name, /, **args):
        self.f.write((json.dumps({"execute": name, "arguments": args}) + "\n").encode())
        self.f.flush()
        while True:
            line = self.f.readline()
            if not line:
                raise RuntimeError("QMP closed")
            r = json.loads(line)
            if "error" in r:
                raise RuntimeError("%s: %s" % (name, r["error"]))
            if "return" in r:
                return r["return"]

    def hmp(self, line):
        return self.cmd("human-monitor-command", **{"command-line": line})

    def close(self):
        try:
            self.s.close()
        except OSError:
            pass

    def shot(self, path):
        self.cmd("screendump", filename=os.path.abspath(path), format="png")
        return path

    def text(self, scratch):
        """Rows of VGA text memory, 80 columns, 50 rows (text mode only)."""
        f = os.path.abspath(scratch)
        self.cmd("pmemsave", val=0xB8000, size=80 * 50 * 2, filename=f)
        time.sleep(0.2)
        b = open(f, "rb").read()
        rows = []
        for r in range(50):
            line = b[r * 160:(r + 1) * 160]
            rows.append("".join(chr(c) if 32 <= c < 127 else " " for c in line[0::2]).rstrip())
        return rows

    def key(self, k, wait=0.15):
        self.hmp("sendkey %s" % k)
        time.sleep(wait)

    def type(self, text, wait=0.12):
        for ch in text:
            if ch in KEYMAP:
                k = KEYMAP[ch]
            elif ch.isupper():
                k = "shift-" + ch.lower()
            else:
                k = ch
            self.key(k, wait)

    def floppy(self, img):
        if img:
            self.hmp("change floppy0 %s raw" % os.path.abspath(img).replace("\\", "/"))
        else:
            self.hmp("eject -f floppy0")
        time.sleep(0.5)


def main():
    if len(sys.argv) >= 2 and sys.argv[1] == "newdisk":
        if len(sys.argv) != 4:
            sys.exit(__doc__)
        with open(sys.argv[2], "wb") as f:
            f.truncate(int(sys.argv[3]) * 1024 * 1024)
        return
    if len(sys.argv) >= 2 and sys.argv[1] == "start":
        ap = argparse.ArgumentParser(prog="ntvm.py start")
        ap.add_argument("--system", required=True, choices=sorted(SYSTEMS))
        ap.add_argument("--disk", required=True)
        ap.add_argument("--port", type=int, required=True)
        ap.add_argument("--floppy")
        ap.add_argument("--cdrom")
        ap.add_argument("--boot", default="c")
        ap.add_argument("--mem", type=int)
        ap.add_argument("--srcdir", help="a host folder as a FAT disk on IDE 1")
        ap.add_argument("--srcindex", type=int, default=1, help="its IDE index")
        ap.add_argument("--hdb", help="a second disk image on IDE 1")
        ap.add_argument("--cdbus", default="ide", choices=["ide", "lsi53c810"])
        ap.add_argument("--cpu", help="in place of the system's CPU model")
        a = ap.parse_args(sys.argv[2:])
        p, cmd = start(a.system, a.disk, a.port, floppy=a.floppy, cdrom=a.cdrom,
                       boot=a.boot, mem=a.mem, srcdir=a.srcdir,
                       srcindex=a.srcindex, hdb=a.hdb, cdbus=a.cdbus,
                       cpu=a.cpu)
        print(" ".join(cmd))
        return
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", type=int, required=True)
    ap.add_argument("op")
    ap.add_argument("args", nargs="*")
    a = ap.parse_args()
    q = Qmp(a.port, timeout=90)
    if a.op == "shot":
        q.shot(a.args[0])
    elif a.op == "text":
        rows = q.text(a.args[0] if a.args else "vram.bin")
        while rows and not rows[-1]:
            rows.pop()
        print("\n".join(rows))
    elif a.op == "keys":
        for k in a.args:
            q.key(k, 0.4)
    elif a.op == "type":
        q.type(" ".join(a.args).replace("\\n", "\n"))
    elif a.op == "floppy":
        q.floppy(a.args[0])
    elif a.op == "eject":
        q.floppy(None)
    elif a.op == "hmp":
        print(q.hmp(" ".join(a.args)))
    elif a.op == "quit":
        try:
            q.cmd("quit")
        except (RuntimeError, OSError):
            pass
    else:
        sys.exit("unknown op " + a.op)
    q.close()


if __name__ == "__main__":
    main()
