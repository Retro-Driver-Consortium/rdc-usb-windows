"""Task 19.1-R: a hosted HID lower filter on NT 4.0 under rdc-winwdm (parity row 31, the filter-attachment case).

The installer leg of inst_ntw.py (NT 4.0 j1), the machine widened with a usb-mouse, and a filter
registered between the package install and the host's start:

  python inst_ntfilt.py inst_ntw.py leg j1 [inst_ntw.py's own arguments]

The filter is SweetLow's hidusbf, the NoPatch NT x86 image of the author's archive (a third-party
program, test media only, never tracked; its path is RDCU_HIDUSBF_SYS and its SHA-256 goes into the
result), registered by `HOSTCTL install hidusbf <image> /inf fixtures\\hidusbf-hosted.inf`. Judged, from
the files the guest wrote: HOSTCTL's install exit 0; the host's tree shows rdcuhdu started with
"lower:hidusbf" on both HID nodes (the keyboard and the mouse share USB\\VID_0627&PID_0001); the
driver host's log shows the filter's DriverEntry answered 0; the hosted key export of
Services\\WDMHOST\\Drivers\\hidusbf holds the INF's ID. Nothing is read by eye. Reports are not timed:
the reading shows the attachment, not a measured polling rate (record 0077, section 2.5).
"""
import hashlib
import os
import re
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "winwdm-usbd"))
sys.path.insert(0, os.path.join(HERE, "..", "nt"))
sys.path.insert(0, os.path.join(HERE, "..", "winwdm"))
import inst_ntw as N  # noqa: E402
import ntparity_judge as J  # noqa: E402

BS = chr(92)

SYS = os.environ.get("RDCU_HIDUSBF_SYS", "")
SYS_SHA256 = "a3cba51dc28b10f7be1a232be0d6cec6d734b6753ab7054169a04ce22335f7d8"  # DRIVER/NTX86/nopatch/hidusbf.sys
INF = os.path.join(HERE, "fixtures", "hidusbf-hosted.inf")
# RDCU_HIDUSBF_SHA256 names another image of the same archive (its 1khz, 2khz-4khz or 4khz-8khz variant) instead of the
# NoPatch one; RDCU_FILT_BINT is the bInterval the INF seeds (the fixture's 2 otherwise); RDCU_FILT_FAST=N (1 to 4)
# also sets RdcUsbFastPollFsLs=N and RdcUsbLogDebugView=1 before the host starts and reads the HCD's own notes
# (fastpoll.open at the pipe's open, fastpoll.mode and fastpoll.opened in the counter block a controller restart flushes)
SYS_SHA256 = os.environ.get("RDCU_HIDUSBF_SHA256", SYS_SHA256)
BINT = os.environ.get("RDCU_FILT_BINT", "2")
FAST = os.environ.get("RDCU_FILT_FAST", "")

N.LEGS["j1"]["devices"] = list(N.LEGS["j1"]["devices"]) + ["usb-mouse,id=mou1,bus=xh.0,port=2"]
if FAST:
    # QEMU's HID devices are high speed by default and fast polling is offered only to a Low- or Full-Speed endpoint
    # (XhciPipeFastPoll): with a fast mode set both devices are made full speed (usb_version=1), as the gate rigs do
    N.LEGS["j1"]["devices"] = [d + ",usb_version=1" if d.startswith(("usb-kbd", "usb-mouse")) else d
                               for d in N.LEGS["j1"]["devices"]]

_orig_media = N.media
_orig_run_cmd = N.run_cmd
_orig_checks = N.checks


def media(a, leg, run):
    m, hashes = _orig_media(a, leg, run)
    if not os.path.isfile(SYS):
        raise SystemExit("RDCU_HIDUSBF_SYS %r is not a file" % SYS)
    with open(SYS, "rb") as f:
        got = hashlib.sha256(f.read()).hexdigest()
    if got != SYS_SHA256:
        raise SystemExit("hidusbf.sys is not the NoPatch NT x86 image (SHA-256 %s)" % got)
    d = os.path.join(m, "FILT")
    os.makedirs(d)
    shutil.copyfile(SYS, os.path.join(d, "HIDUSBF.SYS"))
    with open(INF, "rb") as f:
        inf = f.read().decode("ascii")
    seeded = inf.replace("HKR,,bInterval,0x00010001,2", "HKR,,bInterval,0x00010001,%s" % BINT)
    if seeded == inf and BINT != "2":
        raise SystemExit("the fixture INF has no bInterval line to seed")
    with open(os.path.join(d, "HIDUSBF.INF"), "wb") as f:
        f.write(seeded.encode("ascii"))
    hashes["hidusbf.sys (third party, SHA-256 as run)"] = got
    hashes["bInterval seeded"] = BINT
    hashes["fixtures\\hidusbf-hosted.inf"] = N.sha256(INF)
    return m, hashes


def run_cmd(leg, start):
    text = _orig_run_cmd(leg, start)
    if start != 1:
        return text
    host_start = N.HOSTCTL + " start > a:\\START.TXT"
    if host_start not in text:
        raise ValueError("the leg's RUN.CMD has no HOSTCTL start line to put the filter before")
    mine = ([N.HOSTCTL + " install hidusbf %M%\\FILT\\HIDUSBF.SYS /inf %M%\\FILT\\HIDUSBF.INF > a:\\FINST.TXT 2>&1"] +
            N.exit_lines("FINST") + N.export("RFILT", N.SVC + "\\WDMHOST\\Drivers\\hidusbf") +
            ["dir %SystemRoot%\\system32\\drivers\\hidusbf.sys > a:\\FDIR.TXT 2>&1"])
    if FAST:
        # the machine-wide values are read when the host starts the controller, so they are written before it
        mine += (N.tool_lines("SETD", "/set RdcUsbLogDebugView=1 /yes") +
                 N.tool_lines("SETV", "/set RdcUsbFastPollFsLs=%s /yes" % FAST))
    text = text.replace(host_start, "\n".join(mine) + "\n" + host_start)
    if FAST:
        anchor = None
        for line in text.split("\n"):
            if line.endswith("log > a:\\HLOG.TXT"):
                anchor = line
        if anchor is None:
            raise ValueError("the leg's RUN.CMD has no HLOG line to put the controller restart after")
        # a restart of the controller (node 0) stops it: the stop's flush puts the counter block on the debug console
        more = [anchor, N.HOSTCTL + " restart 0 > a:\\RESTART.TXT 2>&1"] + N.exit_lines("RESTART") + [
            N.HOSTCTL + " hold NUL 25 > nul", N.HOSTCTL + " tree > a:\\TREE5.TXT 2>&1"] + N.exit_lines("TREE5")
        text = text.replace(anchor, "\n".join(more))
    return text


def _read(run, sub, name):
    p = os.path.join(run, sub, name)
    if not os.path.isfile(p):
        return None
    raw = open(p, "rb").read()
    if raw[:2] in (b"\xff\xfe", b"\xfe\xff"):
        return raw.decode("utf-16").replace("\r\n", "\n")
    return re.sub("\r+\n", "\n", raw.decode("latin-1"))


HID_ID = "USB" + BS + "VID_0627&PID_0001"
# a started rdcuhdu row of the host's tree: node, optional lower filter, the model's ID and its instance id
_TREE_ROW = re.compile(r"^\s*([0-9]+) started rdcuhdu (lower:[^ ]+ )?USB" + re.escape(BS) + r"VID_0627&PID_0001 \[([^\]]+)\]", re.M)


def _tree_rows(text):
    """The started rdcuhdu rows of a host tree: (node number as an int, filter token or empty, instance id)."""
    return [(int(m.group(1)), m.group(2) or "", m.group(3)) for m in _TREE_ROW.finditer(text)]


def fast_checks(run, mode, bint):
    """The fast-poll judgement of the debug capture of start 1, tied to the requested controller restart and to the two
    HID devices the capture enumerated."""
    c = []
    d1 = _read(run, "", "debugcon1.log") or ""
    c.append(("fast poll: HOSTCTL restart 0 exit 0", (_read(run, "floppy1", "RESTARTX.TXT") or "").strip() == "0"))
    st = [x.strip() for x in (_read(run, "floppy1", "RESTART.TXT") or "").split(chr(10)) if x.strip()]
    c.append(("fast poll: HOSTCTL restart 0 printed its status line 'restart 0: status 00000000' and nothing else (read %s)" % (st,),
              st == ["restart 0: status 00000000"]))
    c.append(("fast poll: HOSTCTL tree after the restart exit 0", (_read(run, "floppy1", "TREE5X.TXT") or "").strip() == "0"))
    t5 = _read(run, "floppy1", "TREE5.TXT") or ""
    rows5 = _tree_rows(t5)
    rows4 = _tree_rows(_read(run, "floppy1", "TREE.TXT") or "")
    # The restart in the capture: node 0's query stop, then its stop, then its start device, in that order, each answered 0,
    # no other node 0 state line between them, and exactly one counter block (fastpoll.mode, .opened, .fallbacks: three
    # consecutive lines) between the query stop and the stop (the stop's flush). The open notes judged are those of the boot
    # before it: between the controller's last start before the query stop and the query stop.
    rs = J.restart(d1)
    fl = rs["block"]
    q = rs["q"]
    c.append(("fast poll: the capture holds the restart's lifecycle with its counter block (%s)" % rs["why"], rs["ok"]))
    m = fl and fl.group(2)
    fb = fl and fl.group(3)
    c.append(("fast poll: that block holds fastpoll.mode=%d (read %s)" % (mode, fl.group(1) if fl else "absent"),
              fl is not None and int(fl.group(1), 16) == mode))
    pre = d1[:q.start()] if q else ""
    starts = [x.end() for x in re.finditer(r"^host: node 0 rdcuxhci start device -> 0$", pre, re.M)]
    seg = pre[starts[-1]:] if starts else ""
    notes = [tuple(x.upper() for x in n) for n in re.findall(
        r"^fastpoll[.]open=([0-9A-Fa-f]{2})([0-9A-Fa-f]{2})([0-9A-Fa-f]{2})([0-9A-Fa-f]{2})$", seg, re.M)]
    # note = slot, endpoint, spec interval, programmed interval (xHCI units); the HID devices are Full-Speed (usb_version=1)
    # with a seeded interval the mode offers a faster one for (16 ms for modes 2 and 3: 7 -> 1 in mode 2 and 7 -> 0 in
    # mode 3; the code 128 for mode 4: 10 -> 0); any other seed is not judged (the check then fails and says so)
    want = {(2, "16"): ("07", "01"), (3, "16"): ("07", "00"), (4, "128"): ("0A", "00")}.get((mode, bint))
    slots = sorted(set(n[0] for n in notes))
    shown = " ".join("".join(n) for n in notes)
    c.append(("fast poll: the counter block is in the capture (opened=%s, fallbacks=%s) after the controller's start" %
              (m or "absent", fb or "absent"), fl is not None and bool(starts)))
    c.append(("fast poll: the opened count is 2 and the fallback count is 0",
              fl is not None and int(m, 16) == 2 and int(fb, 16) == 0))
    # The two HID children of the root hub (node, instance id and the port at the end of it), the filter's successful
    # AddDevice on exactly those nodes, the slots the controller enumerated for those ports (enum.port.slot is the port
    # (first byte), a speed class, the slot (last two bytes)), the open notes on exactly those slots, and the same two
    # instances started again in the tree after the restart.
    hub = re.findall(r"^host: node ([0-9]+) child of 0: USB" + re.escape(BS) + r"RDCUXHCI_ROOT_HUB ", pre, re.M)
    kids = [(int(k[0]), k[1], k[2]) for k in re.findall(r"^host: node ([0-9]+) child of " + (hub[0] if len(hub) == 1 else "NOHUB") + ": " + re.escape(HID_ID) +
                      r" [^\n]*instance ([^\n ]*-([0-9]+)) -> rdcuhdu$", seg, re.M)]
    knodes = sorted(set(k[0] for k in kids))
    kinst = sorted(set(k[1] for k in kids))
    kports = sorted(set(int(k[2]) for k in kids))
    c.append(("fast poll: two HID children of the controller's root hub (node %s), with distinct nodes (%s), instances (%s) and ports (%s)" %
              (" ".join(hub), " ".join(str(x) for x in knodes), " ".join(kinst), " ".join(str(x) for x in kports)),
              len(hub) == 1 and len(kids) == 2 and len(knodes) == 2 and len(kinst) == 2 and len(kports) == 2))
    fnodes = sorted(set(int(x) for x in re.findall(r"^host: node ([0-9]+) lower filter hidusbf AddDevice -> 0$", seg, re.M)))
    c.append(("fast poll: the filter's AddDevice returned 0 on exactly the two HID nodes before the restart (%s)" % " ".join(str(x) for x in fnodes),
              len(kids) == 2 and fnodes == knodes))
    # the slot assignments in the order the capture holds them: (position, port, slot); the map used for an open note is the
    # one in force at that note (the last assignment of its slot before it, not superseded for the port before it)
    assigns = [(m.start(), int(m.group(1), 16), int(m.group(3), 16)) for m in
               re.finditer(r"^enum[.]port[.]slot=([0-9A-Fa-f]{2})([0-9A-Fa-f]{2})([0-9A-Fa-f]{4})$", seg, re.M)]
    p2s = dict((pp, sl) for _, pp, sl in assigns)
    expect = sorted(p2s[x] for x in kports if x in p2s)
    c.append(("fast poll: those ports are enumerated with distinct slots (%s)" % " ".join("%02X" % x for x in expect),
              len(kports) == 2 and len(expect) == 2 and expect[0] != expect[1]))
    c.append(("fast poll: exactly two fastpoll.open notes of that boot (%d: %s), on the two enumerated HID slots (%s)" %
              (len(notes), shown, " ".join(slots)),
              len(notes) == 2 and len(slots) == 2 and sorted(int(x, 16) for x in slots) == expect))
    # each open note comes after the successful filter AddDevice of the node its slot belongs to, the slot read at the note
    # (slot -> port by the assignment in force before it, port -> node by the HID children)
    port2node = dict((int(k[2]), k[0]) for k in kids)
    apos = dict((int(m.group(1)), m.start()) for m in re.finditer(r"^host: node ([0-9]+) lower filter hidusbf AddDevice -> 0$", seg, re.M))
    ordered = len(notes) == 2
    onodes = []
    for m in re.finditer(r"^fastpoll[.]open=([0-9A-Fa-f]{2})[0-9A-Fa-f]{6}$", seg, re.M):
        slot = int(m.group(1), 16)
        prior = [a for a in assigns if a[0] < m.start()]
        mine = [a for a in prior if a[2] == slot]
        port = mine[-1][1] if mine else None
        # the port must not have been given another slot after that assignment and before the note
        held = port is not None and [a for a in prior if a[1] == port][-1][2] == slot
        node = port2node.get(port) if held else None
        ordered = ordered and node is not None and node in apos and apos[node] < m.start()
        onodes.append(node)
    c.append(("fast poll: each open note comes after the successful filter AddDevice of the node its slot belongs to", ordered))
    c.append(("fast poll: the two opens resolve to the two distinct HID nodes (%s; HID nodes %s)" %
              (" ".join(str(x) for x in onodes), " ".join(str(x) for x in knodes)),
              len(onodes) == 2 and None not in onodes and len(set(onodes)) == 2 and sorted(onodes) == knodes))
    c.append(("fast poll: after the restart the tree shows two started rdcuhdu rows with the filter, on the same two instances as the tree before it and the capture (%s)" %
              " ".join(sorted(r[2] for r in rows5)),
              len(rows5) == 2 and all(r[1] == "lower:hidusbf " for r in rows5) and sorted(r[2] for r in rows5) == kinst and
              sorted(r[2] for r in rows4) == kinst and len(set(r[0] for r in rows5)) == 2 and len(set(r[0] for r in rows4)) == 2))
    c.append(("fast poll: both notes are interrupt endpoint 03 with spec interval %s and programmed interval %s (mode %d, seed %s)" %
              (want[0] if want else "?", want[1] if want else "? (no expectation for this seed)", mode, bint),
              want is not None and len(notes) == 2 and all(n[1] == "03" and (n[2], n[3]) == want for n in notes)))
    return c


def filt_checks(run):
    c = []
    fx = (_read(run, "floppy1", "FINSTX.TXT") or "").strip()
    c.append(("filter: HOSTCTL install hidusbf exit 0 (%s)" % (fx or "no file"), fx == "0"))
    fd = _read(run, "floppy1", "FDIR.TXT") or ""
    fdrow = re.findall(r"^[0-9]{2}/[0-9]{2}/[0-9]{2,4}\s+\S+\s+([0-9][0-9,]*)\s+HIDUSBF[.]SYS\s*$", fd, re.M | re.I)
    c.append(("filter: hidusbf.sys is in System32" + BS + "drivers, one directory row with a size (read %s)" % (fdrow,),
              len(fdrow) == 1 and int(fdrow[0].replace(",", "")) > 0 and re.search(r"^\s*1 File[(]s[)]\s", fd, re.M) is not None and
              re.search(r"^ Directory of .*" + re.escape(BS) + r"system32" + re.escape(BS) + "drivers\\s*$", fd, re.M | re.I) is not None))
    reg = _read(run, "floppy1", "RFILT.TXT")
    key = BS.join(["HKEY_LOCAL_MACHINE", "SYSTEM", "CurrentControlSet", "Services", "WDMHOST", "Drivers", "hidusbf"])
    ids = J.multi_sz(reg, key, "HardwareIds")
    c.append(("filter: the hosted key's HardwareIds is exactly [%s], well formed (read %s)" % (HID_ID, ids), ids == [HID_ID]))
    lf = J.multi_sz(reg, key + BS + "AddReg" + BS + "USB#VID_0627&PID_0001" + BS + "Hardware", "LowerFilters")
    c.append(("filter: the hosted key's LowerFilters is exactly [hidusbf], well formed (read %s)" % (lf,), lf == ["hidusbf"]))
    bi = J.dword(reg, key + BS + "AddReg" + BS + "USB#VID_0627&PID_0001" + BS + "Driver", "bInterval")
    c.append(("filter: the hosted key's Driver bInterval is %s, the seed of this run (read %s)" % (BINT, bi), bi is not None and bi == int(BINT)))
    tree = _read(run, "floppy1", "TREE.TXT") or ""
    allhdu = _tree_rows(tree)
    hdu = [r for r in allhdu if r[1] == "lower:hidusbf "]
    c.append(("filter: both HID nodes (%d found, %d distinct instances) started on rdcuhdu with lower:hidusbf (%d)" %
              (len(allhdu), len(set(r[2] for r in allhdu)), len(hdu)),
              len(allhdu) == 2 and len(hdu) == 2 and len(set(r[2] for r in allhdu)) == 2 and len(set(r[0] for r in allhdu)) == 2))
    both = (_read(run, "floppy1", "HLOG.TXT") or "") + "\n" + (_read(run, "", "debugcon1.log") or "")
    c.append(("filter: the host loaded hidusbf and its DriverEntry returned 0",
              re.search(r"host: hidusbf DriverEntry -> 0", both) is not None))
    # the filter's AddDevice returned 0 on every node the tree shows started with it (read from the host's log or the capture)
    adds = set(int(x) for x in re.findall(r"^host: node ([0-9]+) lower filter hidusbf AddDevice -> 0$", both, re.M))
    c.append(("filter: the filter's AddDevice returned 0 on each of the tree's two HID nodes (nodes %s; AddDevice on %s)" %
              (" ".join(str(x) for x in sorted(r[0] for r in hdu)), " ".join(str(x) for x in sorted(adds))),
              len(hdu) == 2 and set(r[0] for r in hdu) <= adds))
    if FAST:
        c += fast_checks(run, int(FAST), BINT)
    return c


def checks(leg, run):
    c, t = _orig_checks(leg, run)
    # the leg's own keyboard-node check reads a tree line without a filter token ("started rdcuhdu USB\..."); with
    # a lower filter the line reads "started rdcuhdu lower:hidusbf USB\...", so that one check is replaced by
    # this rig's (both HID nodes, with the filter) and is not counted twice
    c = [x for x in c if not x[0].startswith("HOSTCTL tree: a device (the keyboard)")]
    return list(c) + filt_checks(run), t


def main():
    argv = sys.argv[1:]
    if not argv or not argv[0].endswith(".py"):
        print(__doc__)
        return 2
    N.media = media
    N.run_cmd = run_cmd
    N.checks = checks
    sys.argv = [os.path.join(HERE, "inst_ntw.py")] + argv[1:]
    return N.main()


if __name__ == "__main__":
    sys.exit(main())
