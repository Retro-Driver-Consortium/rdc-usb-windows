"""Task 25.5-R: the keyboard, mouse and stick classes on NT 3.1 to 4.0 under rdc-winwdm.

This is the installer legs of inst_ntw.py (NT 4.0 j1, NT 3.51 j2) and of
inst_ntwin31.py (NT 3.5 j3, NT 3.1 j4, console mode) with the machine's devices
widened, and with checks added that read what the install's run left:

  python inst_ntcls.py TARGET.py leg LEG [the target's own arguments]

TARGET is inst_ntw.py or inst_ntwin31.py. The machine gets, beside its
qemu-xhci and keyboard, a usb-mouse on port 3 and a usb-storage stick on port 2
whose drive is an 8 MB disk with one FAT16 partition holding STICK.TAG. The guest waits longer before it reads
the host's tree, and then looks for STICK.TAG on the drive letters C to L.

Added checks (over the floppy files of start 1): the host's tree shows the
keyboard and the mouse each as a started node of rdcuhdu (class HIDClass) and
the stick as a started node of rdcumsc; STICK.TAG is read from a drive letter
the guest found (STKLET.TXT and STKTAG.TXT). A check whose evidence is missing
fails; nothing is read by eye. Typing and pointer movement are not read here:
see the test record of the reading for what this reading does and
does not show.
"""
import os
import re
import runpy
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "winwdm-usbd"))
sys.path.insert(0, os.path.join(HERE, "..", "nt"))
sys.path.insert(0, os.path.join(HERE, "..", "winwdm"))
import inst_ntw as N  # noqa: E402

TAG = "STICK.TAG"
TAG_TEXT = "rdc class reading stick volume"


def make_stick(run):
    """An 8 MB disk image with one FAT16 partition (a hard disk to NT) holding STICK.TAG."""
    import ntboot  # tests/guests/winwdm/ntboot.py
    path = os.path.join(run, "stick.img")
    ntboot.format_fat16(path, 8)
    fs = ntboot.Fat16(path)
    try:
        fs.add_file("", TAG, (TAG_TEXT + chr(13) + chr(10)).encode("ascii"))
    finally:
        fs.close()
    return path


_orig_qemu_args = N.qemu_args


def qemu_args(leg, disk, fl, medium, run, start):
    args = _orig_qemu_args(leg, disk, fl, medium, run, start)
    if start != 1:
        # start 2 reads the state the uninstall left, on the leg's own machine (the added devices are not attached)
        return args
    only = os.environ.get("RDCU_CLS_ONLY", "")
    if only != "mouse":
        stick = make_stick(run)
        # the controller's id is the leg's own (xh): ports 1 keyboard, 2 stick, 3 mouse
        args += ["-drive", "if=none,id=st0,format=raw,file=%s" % stick.replace("\\", "/"),
                 "-device", "usb-storage,id=stk1,drive=st0,bus=xh.0,port=2",
                 ]
    if not os.environ.get("RDCU_CLS_NET") and only != "stick":
        args += ["-device", "usb-mouse,id=mouse1,bus=xh.0,port=3"]
    if os.environ.get("RDCU_CLS_NET"):
        # task 17.1-R and 17.2-R probes: a serial adapter and a network adapter on the same controller (the mouse is left out: the controller has four ports)
        args += ["-chardev", "null,id=ser0", "-device", "usb-serial,id=ser1,chardev=ser0,bus=xh.0,port=3",
                 "-netdev", "user,id=net0", "-device", "usb-net,id=net1,netdev=net0,bus=xh.0,port=4"]
    return args


_orig_collect_to = N.NtwRun.collect_to


def collect_to(self, fl, name):
    _orig_collect_to(self, fl, name)
    if name == "floppy1" and os.environ.get("WIN14_KEEP"):
        # diagnosis: the overlay as start 1 left it (the leg deletes its overlay at the end)
        import shutil
        shutil.copyfile(os.path.join(self.run, "disk.qcow2"), os.path.join(self.run, "after1.qcow2"))


_orig_run_cmd = N.run_cmd


def run_cmd(leg, start):
    text = _orig_run_cmd(leg, start)
    if start != 1:
        return text
    if "hold NUL 20 > nul" not in text:
        raise ValueError("the leg's RUN.CMD has no hold NUL 20 line to lengthen")
    text = text.replace("hold NUL 20 > nul", "hold NUL 45 > nul")
    find = ("for %%d in (C D E F G H I J K L) do if exist %%d:\\" + TAG +
            " echo %%d> a:\\STKLET.TXT\n"
            "for %%d in (C D E F G H I J K L) do if exist %%d:\\" + TAG +
            " type %%d:\\" + TAG + " > a:\\STKTAG.TXT\n")
    out = []
    for line in text.split("\n"):
        out.append(line)
        if line.endswith("log > a:\\HLOG.TXT"):
            out.append(find.rstrip("\n"))
    if not any("STKLET" in l for l in out):
        raise ValueError("the leg's RUN.CMD has no HLOG line to put the drive-letter search after")
    return "\n".join(out)


_orig_checks = N.checks


def _read(run, name):
    for sub in ("floppy1", "floppy-files1"):
        p = os.path.join(run, sub, name)
        if os.path.isfile(p):
            with open(p, "rb") as f:
                return f.read().decode("latin-1").replace("\r\n", "\n")
    return None


def class_checks(run):
    tree = _read(run, "TREE.TXT")
    c = []
    if tree is None:
        return [("class: the host's tree was read", False)]
    # the QEMU devices by their ids; the instance text ends with the xHCI port (00:05.0): 1 keyboard, 2 stick, 3 mouse
    hdu = sorted(re.findall(r"^\s*\d+ started rdcuhdu USB\\VID_0627&PID_0001 \[[^\]]*:00:05[.]0-(\d+)\] .*? class:HIDClass(?: |$)", tree, re.M))
    msc = re.findall(r"^\s*\d+ started rdcumsc USB\\VID_46F4&PID_0001 \[[^\]]*:00:05[.]0-(\d+)\]", tree, re.M)
    want = ["1"] if os.environ.get("RDCU_CLS_NET") else ["1", "3"]
    c.append(("class: rdcuhdu started on port(s) %s (keyboard%s), HIDClass: found %s" %
              ("+".join(want), "" if len(want) == 1 else " and mouse", "+".join(hdu) or "none"), hdu == want))
    c.append(("class: rdcumsc started on port 2 (the stick): found %s" % ("+".join(msc) or "none"), msc == ["2"]))
    let = (_read(run, "STKLET.TXT") or "").strip()
    tag = (_read(run, "STKTAG.TXT") or "").strip()
    c.append(("class: the stick's volume has a drive letter (%s)" % (let or "none"), re.fullmatch("[C-L]", let) is not None))
    c.append(("class: STICK.TAG read from that drive", tag == TAG_TEXT))
    if os.environ.get("RDCU_CLS_NET"):
        ser = re.findall(r"^\s*\d+ started rdcuser (\S+)", tree, re.M)
        net = re.findall(r"^\s*\d+ started rdcunet (\S+)", tree, re.M)
        c.append(("class: a started node of rdcuser (the serial adapter): %d" % len(ser), len(ser) >= 1))
        c.append(("class: a started node of rdcunet (the network adapter): %d" % len(net), len(net) >= 1))
    return c


def checks(leg, run):
    c, t = _orig_checks(leg, run)
    return list(c) + class_checks(run), t


def main():
    if len(sys.argv) < 2 or not sys.argv[1].endswith(".py"):
        print(__doc__)
        return 2
    target = sys.argv[1]
    if not os.path.isabs(target):
        target = os.path.join(HERE, target)
    N.qemu_args = qemu_args
    N.run_cmd = run_cmd
    N.checks = checks
    N.NtwRun.collect_to = collect_to
    sys.argv = [target] + sys.argv[2:]
    if os.path.basename(target) == "inst_ntw.py":
        # run inst_ntw's own main, not a second copy of its module as __main__
        return N.main()
    runpy.run_path(target, run_name="__main__")
    return 0


if __name__ == "__main__":
    sys.exit(main())
