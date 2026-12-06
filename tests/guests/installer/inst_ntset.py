"""Task 19.4-R: the installer's /set on NT 3.51 and 4.0 under rdc-winwdm.

The installer legs of inst_ntw.py (NT 4.0 j1) and inst_ntwin.py (NT 3.51 j2),
with the second half changed so that the install stays in place over a restart:

  python inst_ntset.py TARGET.py leg LEG [the target's own arguments]

Start 1: rdc-winwdm's setup, RDCUINST /yes, the host started (the controller's
driver logs "RdcUsbDmaStaging, effective=00000000" on the debug console), then
RDCUINST /set RdcUsbDmaStaging=1 /yes, RDCUINST /set /show, and the machine-wide
key Services\\RdcUsb exported. No uninstall. Start 2 (after the restart): the key
exported again, the host started (the driver should log effective=00000001),
RDCUINST /uninstall /yes, the key exported once more.

The leg's own checks are not carried over (they expect the uninstall in start 1);
the checks here are the whole judgement. Checks: the value is written (start 1 export), listed by /show, still there after
the restart, read by the driver after the restart (debug console of start 2), and
removed by the uninstall (last export). Nothing is read by eye.
"""
import os
import re
import runpy
import shutil
import sys

BS = chr(92)
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "winwdm-usbd"))
sys.path.insert(0, os.path.join(HERE, "..", "nt"))
import inst_ntw as N  # noqa: E402
import ntparity_judge as J  # noqa: E402

BS = chr(92)

KEY = N.SVC + "\\RdcUsb"
# the setting and the number /set writes (task 19.1-R: RdcUsbFastPollFsLs 2, 3, 4 as well as RdcUsbDmaStaging 1)
VALUE = os.environ.get("RDCU_SET_NAME", "RdcUsbDmaStaging")
NUM = int(os.environ.get("RDCU_SET_NUM", "1"))
# RDCU_SET_MOUSE=1 adds a USB mouse (an interrupt IN endpoint for the HCD's interval path) beside the keyboard
MOUSE = os.environ.get("RDCU_SET_MOUSE", "") == "1"
# RDCU_SET_DBGVIEW=1 also sets RdcUsbLogDebugView=1, so that the controller's log (its settings notes among it) reaches the
# hosted debug output of start 2; RdcUsbLogDebugView as the setting itself is the capture reading (task 19.1-R)
# (a fast-poll run always asks for it: its judgement is the counter block of the controller's restart flush on that console)
DBGV = os.environ.get("RDCU_SET_DBGVIEW", "") == "1" or VALUE in ("RdcUsbLogDebugView", "RdcUsbFastPollFsLs")
LOGMARK = "hc.version="
# RDCU_SET_RELEASE=1 declares the release flavour (its drivers print no settings trace); without it the trace is required
RELEASE = os.environ.get("RDCU_SET_RELEASE", "") == "1"
# RDCU_SET_SNAP=1: in start 2 the USB Tree's snapshot (RDCUTR32 /snapshot, the driver's own report through its door) is
# written (its T0 and D0 files are kept and judged for data; the release snapshot carries no fast-poll text)
SNAP = os.environ.get("RDCU_SET_SNAP", "") == "1"
# the controller restart (and the tree read after it) runs in a fast-poll run and in a snapshot run
RESTARTS = SNAP or VALUE == "RdcUsbFastPollFsLs"
_orig_media = N.media
# the package's file hashes of this run (set by media; a rerun over a retained folder reads them from its result.json)
_PKG = {}


def media(a, leg, run):
    m, hashes = _orig_media(a, leg, run)
    if SNAP:
        src = os.path.join(a.pkg, "tools", "rdcutree", "RDCUTR32.EXE")
        if not os.path.isfile(src):
            raise SystemExit("package %s lacks tools\\rdcutree\\RDCUTR32.EXE" % a.pkg)
        d = os.path.join(m, "PKG", "TOOLS", "RDCUTREE")
        os.makedirs(d, exist_ok=True)
        shutil.copyfile(src, os.path.join(d, "RDCUTR32.EXE"))
        hashes["tools\\rdcutree\\RDCUTR32.EXE"] = N.sha256(src)
    _PKG.clear()
    _PKG.update(hashes)
    return m, hashes

if MOUSE:
    N.LEGS["j1"]["devices"] = list(N.LEGS["j1"]["devices"]) + ["usb-mouse,id=mou1,bus=xh.0,port=2"]
if VALUE == "RdcUsbFastPollFsLs":
    # QEMU's HID devices are high speed by default; fast polling is offered only to a Low- or Full-Speed endpoint
    # (XhciPipeFastPoll), so the keyboard and mouse are made full speed (usb_version=1)
    N.LEGS["j1"]["devices"] = [d + ",usb_version=1" if d.startswith(("usb-kbd", "usb-mouse")) else d
                               for d in N.LEGS["j1"]["devices"]]

_orig_run_cmd = N.run_cmd


def _cut_at(lines, marker):
    """The index of the line that is MARKER (a label, whole line) or starts with it."""
    for i, l in enumerate(lines):
        if l.strip() == marker or (marker != ":end" and l.startswith(marker)):
            return i
    raise ValueError("the leg's RUN.CMD has no line %r" % marker)


def run_cmd(leg, start):
    text = _orig_run_cmd(leg, start)
    lines = text.split("\n")
    if start == 1:
        # everything up to the uninstall step, then the /set steps; the closing lines stay
        unin = N.tool_lines("UNIN", "/uninstall /yes")
        i = _cut_at(lines, unin[0])
        end = _cut_at(lines, ":end")
        extra = N.tool_lines("SETD", "/set RdcUsbLogDebugView=1 /yes") if DBGV and VALUE != "RdcUsbLogDebugView" else []
        mine = (extra + N.tool_lines("SETV", "/set %s=%d /yes" % (VALUE, NUM)) + N.tool_lines("SHOW", "/set /show") +
                N.export("R5RDC", KEY))
        return "\n".join(lines[:i] + mine + lines[end:])
    end = _cut_at(lines, ":end")
    # the leg's own start 2 has started the host and read its tree already
    snap = []
    if RESTARTS:
        tr = "%M%" + BS + "PKG" + BS + "TOOLS" + BS + "RDCUTREE" + BS + "RDCUTR32.EXE"
        # a restart of the controller (node 0) makes it stop: the stop's flush appends the counter block (fastpoll.mode,
        # fastpoll.opened among it) to the log, which RdcUsbLogDebugView sends to the debug console; the restarted
        # controller reads the setting again and the mouse's pipe is opened again, so the tree is read once more
        hc = N.HOSTCTL
        snap = [hc + " restart 0 > a:" + BS + "RESTART.TXT 2>&1"] + N.exit_lines("RESTART") + [
                hc + " hold NUL 25 > nul",
                hc + " tree > a:" + BS + "TREE5.TXT 2>&1"] + N.exit_lines("TREE5")
        if SNAP:
            snap += ["cd /d C:" + BS,
                     tr + " /snapshot FPSNAP > a:" + BS + "SNAP.TXT 2>&1"] + N.exit_lines("SNAP") + [
                     "dir C:" + BS + "FPSNAP* > a:" + BS + "SNAPDIR.TXT 2>&1",
                     "copy C:" + BS + "FPSNAP.T0 a:" + BS + "FPSNAPT0.TXT > nul",
                     "copy C:" + BS + "FPSNAP.D0 a:" + BS + "FPSNAPD0.TXT > nul"]
    mine = snap + N.export("R6RDC", KEY) + N.tool_lines("UNIN", "/uninstall /yes") + N.export("R7RDC", KEY)
    return "\n".join(lines[:end] + mine + lines[end:])


def _read(run, sub, name):
    p = os.path.join(run, sub, name)
    if not os.path.isfile(p):
        return None
    raw = open(p, "rb").read()
    if raw[:2] in (b"\xff\xfe", b"\xfe\xff"):
        return raw.decode("utf-16").replace("\r\n", "\n")
    return raw.decode("latin-1").replace("\r\n", "\n")


def _num(run, sub, name):
    """The decimal exit code a step saved, or None when the file is missing or is not one number."""
    t = _read(run, sub, name)
    if t is None:
        return None
    t = t.strip()
    return int(t) if re.fullmatch(r"[0-9]+", t) else None


SVCKEY = "HKEY_LOCAL_MACHINE" + BS + "SYSTEM" + BS + "CurrentControlSet" + BS + "Services" + BS + "RdcUsb"


def _has_value(text):
    """VALUE is NUM in the Services\\RdcUsb key of an export (not in another key): the name is assigned once over every
    section of the key, as a DWORD, and is NUM."""
    return J.dword(text, SVCKEY, VALUE) == NUM


def _absent(text):
    """No section of the Services\\RdcUsb key of an export assigns VALUE at all (of any type or number). An export with no
    such key, or no export file (NT 4.0 leaves none for a key the uninstall emptied and removed), is absent too; the
    uninstall's own log line is the positive evidence."""
    return not any(re.match(r'^"' + re.escape(VALUE) + r'"=', x, re.I) for sec in J.key_lines(text, SVCKEY) for x in sec)


def _pkg_hash(run, name):
    """The package's SHA-256 of the file NAME (this run's media, or the result.json of a retained run folder), or None."""
    h = _PKG.get(name)
    if h is None:
        try:
            import json
            h = json.loads(open(os.path.join(run, "result.json"), "rb").read().decode("utf-8")).get("package", {}).get(name)
        except (IOError, OSError, ValueError):
            h = None
    return h


def _traced(text, fast, num):
    """The driver's trace line (the debug console) shows the setting read as NUM."""
    if fast:
        return re.search(r"fastpoll[.]value=0*%x(?![0-9a-fA-F])" % num, text) is not None
    return re.search(r"%s, effective=0*%x(?![0-9a-fA-F])" % (VALUE, num), text) is not None


_HID_ROW = re.compile(r"^\s*([0-9]+) started rdcuhdu (lower:[^ ]+ )?USB" + re.escape(BS) + r"VID_0627&PID_0001 \[([^\]]+)\]", re.M)


def _hid_rows(text):
    """The started rdcuhdu rows of a host tree: (node number as an int, filter or empty, instance id)."""
    return [(int(m.group(1)), m.group(2) or "", m.group(3)) for m in _HID_ROW.finditer(text)]


def _t0_facts(t0, ndev):
    """What FPSNAP.T0 must hold, as (ok, why): the driver's snapshot text with its header and sections, the port table with
    one row per port numbered 1 to N (N from the header, each number once, PORTSC's power, connect and enable bits equal to
    the row's PP, CCS and PED columns), as many ports reporting a device as the tool counts and as devices were attached
    (NDEV), the slot table with NDEV unique slots numbered 1 to NDEV, each on a different connected port and configured, and
    the coherence footer with the header's tear detector."""
    why = []

    def need(label, cond):
        if not cond:
            why.append(label)
    need("first line", t0.lstrip().startswith("rdcuxhci snapshot"))
    sch = re.search(r"^\s*schema\s+([0-9]+),\s*([0-9]+)-byte header\s*$", t0, re.M)
    need("schema line", sch is not None and int(sch.group(1)) > 0 and int(sch.group(2)) > 0)
    need("build flavour", re.search(r"^\s*build flavour\s+\S+\s*$", t0, re.M) is not None)
    need("registry values", re.search(r"^\s*registry values, as the driver read them at its last start:\s*$", t0, re.M) is not None and
         re.search(r"^\s*RdcUsbLogDebugView\s+read\b", t0, re.M) is not None)
    need("sections: root ports and controller counters",
         re.search(r"^root ports, as the driver's enumeration holds them", t0, re.M) is not None and
         re.search(r"^controller counters [(]XHCIHC_COUNTERS[)], nonzero only:\s*$", t0, re.M) is not None)
    need("port table heading",
         re.search(r"^\s+port\s+PORTSC\s+PP CCS PED\s+PR PLS spd \| CSC PEC WRC OCC PRC PLC CEC\s*$", t0, re.M) is not None)
    need("slot table heading", re.search(r"^\s+slot\s+port\s+route\s+tier\s+state\s+PSIV\s+speed\s*$", t0, re.M) is not None)
    need("decoded state", re.search(r"^Decoded state:\s*$", t0, re.M) is not None and
         re.search(r"^\s*EventCounts\[0\] \(TRB type 32\)=[0-9]+$", t0, re.M) is not None)
    np_ = re.search(r"^\s*ports\s+([0-9]+)\s*$", t0, re.M)
    nports = int(np_.group(1)) if np_ else 0
    need("ports line", nports >= max(ndev, 1))
    rows = re.findall(r"^\s+([0-9]+)\s+([0-9A-Fa-f]{8})\s+([01])\s+([01])\s+([01])\s+[01]\s+[0-9]+\s+[0-9]+\s+\|(?:\s+[01]){7}\s*$", t0, re.M)
    need("port rows numbered 1..%d once each (read %s)" % (nports, " ".join(r[0] for r in rows)),
         [int(r[0]) for r in rows] == list(range(1, nports + 1)))
    need("PORTSC bits agree with the PP, CCS and PED columns",
         all((int(r[1], 16) >> 9) & 1 == int(r[2]) and int(r[1], 16) & 1 == int(r[3]) and (int(r[1], 16) >> 1) & 1 == int(r[4]) for r in rows))
    conn = [int(r[0]) for r in rows if r[3] == "1"]
    cnt = re.search(r"^\s*\(([0-9]+) of ([0-9]+) ports report a device connected[.]\)\s*$", t0, re.M)
    need("%d ports report a device connected (the tool counts %s of %s)" % (ndev, cnt and cnt.group(1), cnt and cnt.group(2)),
         cnt is not None and int(cnt.group(1)) == ndev == len(conn) and int(cnt.group(2)) == nports)
    slots = re.findall(r"^\s+([0-9]+)\s+([0-9]+)\s+[0-9]+\s+[0-9]+\s+configured\s+[0-9]+\s+\S[^\n]*$", t0, re.M)
    need("slot rows numbered 1..%d once each on distinct connected ports (read %s)" % (ndev, " ".join("%s:%s" % s for s in slots)),
         [int(x[0]) for x in slots] == list(range(1, ndev + 1)) and len(set(x[1] for x in slots)) == ndev and
         sorted(int(x[1]) for x in slots) == sorted(conn))
    sc = re.search(r"^\s*\(([0-9]+) device[(]s[)] hold a slot[.]", t0, re.M)
    need("%d device(s) hold a slot" % ndev, sc is not None and int(sc.group(1)) == ndev)
    tear = re.search(r"^\s*tear detector\s+([0-9]+)\s*$", t0, re.M)
    foot = re.search(r"^coherence: tear detector ([0-9]+), unchanged across every window[.] ", t0, re.M)
    need("coherence footer with the header's tear detector",
         tear is not None and foot is not None and tear.group(1) == foot.group(1))
    # the footer is the driver's whole closing paragraph (its field set), to the end of the file
    need("the footer's full text to the end of the snapshot",
         " ".join(t0.split()).endswith("Nothing this driver counts moved while the dump was taken, which is strong evidence the dump is "
                                       "coherent - it is not a proof, because there is no counter behind every field."))
    return not why, "; ".join(why) or "complete"


def _d0_facts(d0, t0, pkg):
    """What FPSNAP.D0 must hold, as (ok, why): the device report's first line, tool and file lines, its device section, the two
    installed driver files that were installed (rdcuxhci.sys and usbd.sys: present, a size above 0, a version, a SHA-256), the
    rdcuxhci.sys version equal to the one T0 names, and the dump result ending the report. PKG maps the two files' names to the
    package's SHA-256 (rdcuxhci.sys, usbd.sys): each reported hash must be nonzero and equal to it."""
    why = []

    def need(label, cond):
        if not cond:
            why.append(label)
    need("first line", d0.lstrip().startswith("rdcuxhci device report"))
    need("tool line", re.search(r"^\s*tool\s+RDCUTR32 \S+, built \S+", d0, re.M) is not None)
    need("files line", re.search(r"^\s*files\s+FPSNAP[.]DEV \(this\), FPSNAP[.]TXT, FPSNAP[.]BIN, FPSNAP[.]PSC\s*$", d0, re.M) is not None)
    need("devices section", re.search(r"^\s*devices - every PCI xHCI controller", d0, re.M) is not None)
    need("installed files section", re.search(r"^\s*installed files - size, file version and SHA-256", d0, re.M) is not None)
    # the device result: the devices section holds a result line after its "(read through ...)" note, and the USB devices'
    # driver keys section its count line
    dsec = re.search(r"^\s*devices - every PCI xHCI controller.*?drives:[^\n]*\n(.*?)^\s*installed files - ", d0, re.M | re.S)
    body = [x.strip() for x in (dsec.group(1).split(chr(10)) if dsec else []) if x.strip() and not x.strip().startswith("(read ")]
    # the tool's own enumeration-failure output ("configuration manager: not read: ...", "not read: neither cfgmgr32.dll nor ...")
    # is no device result, and neither is a result that looked at no devnode; the genuine result of a host whose hosted devnodes
    # cfgmgr32 does not see is "none found: no PCI xHCI controller and no devnode driven by rdcuxhci.sys or rdcuas.sys (N devnodes
    # looked at)" with N above 0 (or "N device(s) listed, of M devnodes looked at")
    flat = " ".join(" ".join(body).split())
    mres = (re.search(r"none found: no PCI xHCI controller and no devnode driven by rdcuxhci[.]sys or rdcuas[.]sys [(]([0-9]+) devnodes looked at[)]$", flat) or
            re.search(r"^[0-9]+ device[(]s[)] listed, of ([0-9]+) devnodes looked at$", flat))
    need("device result in the devices section: a result that looked at devnodes, no 'not read' line",
         bool(body) and "not read" not in " ".join(d0.split()) and mres is not None and int(mres.group(1)) > 0)
    need("USB devices' driver keys count line", re.search(r"^\s*[0-9]+ USB device[(]s[)] listed, with [0-9]+ devnode[(]s[)] below them,", d0, re.M) is not None)
    vers = {}
    for nm in ("rdcuxhci[.]sys", "usbd[.]sys"):
        m = re.search(r"^\s*%s\s+\S+\n\s+present, ([0-9]+) bytes, version (\S+)\n\s+SHA-256 ([0-9a-f]{64})\s*$" % nm, d0, re.M)
        need("%s present with size, version and SHA-256" % nm, m is not None and int(m.group(1)) > 0)
        vers[nm] = m.group(2) if m else None
        h = m.group(3) if m else None
        want = pkg.get(nm)
        need("%s SHA-256 nonzero and the package's" % nm, h is not None and int(h, 16) != 0 and want is not None and h == want.lower())
    dv = re.search(r"^\s*driver file\s+(\S+) \(file ", t0, re.M)
    need("rdcuxhci.sys version equals T0's driver file version", dv is not None and dv.group(1) == vers["rdcuxhci[.]sys"])
    k = re.search(r"^\s*dump result\s*$", d0, re.M)
    need("dump result taken: FPSNAP.TXT complete",
         k is not None and re.search(r"^\s*dump\s+taken: FPSNAP[.]TXT complete", d0[k.end():], re.M) is not None)
    need("end line", d0.rstrip().endswith("end of device report"))
    return not why, "; ".join(why) or "complete"


def checks(leg, run):
    c = []
    c.append(("the medium was found by its tag (a drive letter)",
              re.fullmatch(r"[C-J]:", (_read(run, "floppy1", "MEDIUM.TXT") or "").strip()) is not None))
    c.append(("/yes exit 0", _num(run, "floppy1", "INSTX.TXT") == 0))
    d1 = _read(run, "", "debugcon1.log") or ""
    d2 = _read(run, "", "debugcon2.log") or ""
    # only the qemu flavour's drivers trace the settings they read (to the debug console); the release flavour's print
    # nothing there. A trace in one start and none in the other is a failure; none in both is the release flavour, and
    # the driver-read checks are then not made (the record says so)
    fast = VALUE == "RdcUsbFastPollFsLs"
    mark = "fastpoll.value=" if fast else "effective="
    t1, t2 = mark in d1, mark in d2
    if DBGV:
        # the controller's log reaches the hosted debug output only once RdcUsbLogDebugView is set and the host restarted
        n2 = len(re.findall(r"^[a-z][a-z0-9.]*=[0-9a-fA-F]{8}$", d2, re.M))
        c.append(("start 1: before the /set, no controller log line in the debug capture", LOGMARK not in d1))
        c.append(("start 2: the controller's log is in the debug capture (%d note lines, %s...)" % (n2, LOGMARK),
                  LOGMARK in d2 and n2 >= 20))
        c.append(("start 2: the capture holds the host's own lines too (host: ... rdcuxhci DriverEntry -> 0)",
                  "host: rdcuxhci DriverEntry -> 0" in d2))
        c.append(("start 1: the capture holds the host's own DriverEntry line (host: rdcuxhci DriverEntry -> 0)",
                  "host: rdcuxhci DriverEntry -> 0" in d1))
        if fast:
            # the controller restart (HOSTCTL restart 0, run with or without the snapshot step) makes the stop flush the
            # counter block (mode, opened, fallbacks: three consecutive lines of one flush) to the debug console. The
            # block must lie inside the restart's own lifecycle: node 0's query stop, then its stop, then its start
            # device, each answered 0 and in that order with no other node 0 state line between them, one block
            # between the query stop and the stop; mode, count and fallbacks are read from that block
            rs = J.restart(d2)
            fl = rs["block"]
            c.append(("start 2: the capture holds the restart's lifecycle with its counter block (%s)" % rs["why"], rs["ok"]))
            c.append(("start 2: that block holds fastpoll.mode=%d (read %s)" % (NUM, fl.group(1) if fl else "absent"),
                      fl is not None and int(fl.group(1), 16) == NUM))
            # the rig installs no filter, so the HCD must have opened no fast pipe (negative control), read from the same
            # block as the mode, with or without the snapshot step
            c.append(("start 2: that block reads fastpoll.opened=0 (negative control; read %s)" % (fl.group(2) if fl else "absent"),
                      fl is not None and int(fl.group(2), 16) == 0))
            c.append(("start 2: that block reads fastpoll.fallbacks=0 (negative control; read %s)" % (fl.group(3) if fl else "absent"),
                      fl is not None and int(fl.group(3), 16) == 0))
        if fast or VALUE == "RdcUsbLogDebugView":
            # the value is judged from the counter block (fast poll) or from the log itself (the capture reading)
            t1 = t2 = False
        else:
            # any other value set with the capture on: the driver's trace of it must be in both captures, and is read below
            c.append(("start 1: the driver's settings trace (%s) is in the debug capture" % mark, t1))
            c.append(("start 2: the driver's settings trace (%s) is in the debug capture" % mark, t2))
    elif RELEASE:
        # declared release flavour (RDCU_SET_RELEASE=1): its drivers print nothing, so both captures must be empty of the trace
        c.append(("release flavour (declared): both debug captures exist and hold no settings trace",
                  _read(run, "", "debugcon1.log") is not None and _read(run, "", "debugcon2.log") is not None and not t1 and not t2))
    else:
        # the qemu flavour's trace must be in both starts; missing debug logs are a failure, never two empties being equal
        c.append(("start 1: the driver's settings trace (%s) is in the debug capture" % mark, t1))
        c.append(("start 2: the driver's settings trace (%s) is in the debug capture" % mark, t2))
    if RESTARTS:
        # the controller restart (HOSTCTL restart 0) of start 2 and the tree read after it, against the tree read before it:
        # the tool's exit and its own status line, the tree's exit, and the same HID instances started again on distinct node
        # numbers (compared as numbers), with no lower filter (the rig installs none)
        nhid = 2 if MOUSE else 1
        c.append(("start 2: HOSTCTL restart 0 exit 0 (the controller stops and starts)", _num(run, "floppy2", "RESTARTX.TXT") == 0))
        st = [x.strip() for x in (_read(run, "floppy2", "RESTART.TXT") or "").split(chr(10)) if x.strip()]
        c.append(("start 2: HOSTCTL restart 0 printed its status line 'restart 0: status 00000000' and nothing else (read %s)" % (st,),
                  st == ["restart 0: status 00000000"]))
        c.append(("start 2: HOSTCTL tree after the restart exit 0", _num(run, "floppy2", "TREE5X.TXT") == 0))
        before = _hid_rows(_read(run, "floppy2", "TREE4.TXT") or "")
        after = _hid_rows(_read(run, "floppy2", "TREE5.TXT") or "")
        c.append(("start 2: after the restart the %s started on rdcuhdu again, the same instances as before it (%d rows before, %d after, %d distinct nodes)" %
                  ("mouse and the keyboard are" if MOUSE else "keyboard is", len(before), len(after), len(set(r[0] for r in after))),
                  len(before) == nhid and len(after) == nhid and len(set(r[0] for r in before)) == nhid and len(set(r[0] for r in after)) == nhid and
                  len(set(r[2] for r in after)) == nhid and sorted(r[2] for r in after) == sorted(r[2] for r in before) and
                  all(r[1] == "" for r in before + after)))
    if SNAP:
        # every run that asked for the snapshot is judged on it, whatever branch it is in: the tool's own list of saved
        # files, the directory rows with sizes equal to the sizes of the copies the guest made, and the files' bodies
        c.append(("start 2: the Tree's snapshot was written (RDCUTR32 /snapshot exit 0)",
                  _num(run, "floppy2", "SNAPX.TXT") == 0))
        sn = _read(run, "floppy2", "SNAP.TXT") or ""
        sd = _read(run, "floppy2", "SNAPDIR.TXT") or ""
        t0 = _read(run, "floppy2", "FPSNAPT0.TXT") or ""
        d0 = _read(run, "floppy2", "FPSNAPD0.TXT") or ""
        c.append(("start 2: the tool named the controller and its saved files (Controller 0 (RDCUXHC0): FPSNAP.D0, .T0 and .P0)",
                  re.search(r"^Snapshot saved in [^\n]*:\nController 0 \(RDCUXHC0\): FPSNAP[.]D0, [.]T0 and [.]P0[.]$", sn, re.M) is not None))
        rows = {}
        for m in re.finditer(r"^\S+\s+\S+\s+([0-9][0-9,]*)\s+(FPSNAP[.][A-Z0-9]+)\s*$", sd, re.M):
            rows[m.group(2)] = int(m.group(1).replace(",", ""))
        rawsz = {}
        for ext, nm in (("D0", "FPSNAPD0.TXT"), ("T0", "FPSNAPT0.TXT")):
            p = os.path.join(run, "floppy2", nm)
            rawsz[ext] = os.path.getsize(p) if os.path.isfile(p) else -1
        c.append(("start 2: the directory rows list FPSNAP.D0, .T0 and .P0 (%s) and the copies have the sizes listed (D0 %d, T0 %d bytes)" %
                  (" ".join("%s=%d" % kv for kv in sorted(rows.items())), rawsz["D0"], rawsz["T0"]),
                  all(("FPSNAP." + e) in rows for e in ("D0", "T0", "P0")) and rows.get("FPSNAP.D0") == rawsz["D0"] and
                  rows.get("FPSNAP.T0") == rawsz["T0"] and rawsz["D0"] > 0 and rawsz["T0"] > 0))
        # FPSNAP.T0 and FPSNAP.D0: the driver's snapshot and the device report, judged on their own structure and values
        t0_ok, t0_why = _t0_facts(t0, 2 if MOUSE else 1)
        pkg = {"rdcuxhci[.]sys": _pkg_hash(run, "nt3-4" + BS + "rdcuxhci.sys"), "usbd[.]sys": _pkg_hash(run, "nt3-4" + BS + "rdcuusbd.sys")}
        d0_ok, d0_why = _d0_facts(d0, t0, {k: v for k, v in pkg.items() if v})
        c.append(("start 2: FPSNAP.T0 is the driver's snapshot text with its header, port table, slot table and footer (%d bytes; %s)" % (len(t0), t0_why), t0_ok))
        c.append(("start 2: FPSNAP.D0 is the device report with its tool, files, installed files and dump result, to its end (%d bytes; %s)" % (len(d0), d0_why), d0_ok))
    if t1 and t2:
        c.append(("start 1: the driver read %s as 0 before the /set" % VALUE, _traced(d1, fast, 0)))
    c.append(("/set %s=%d exit 3 (written, a restart is owed)" % (VALUE, NUM), _num(run, "floppy1", "SETVX.TXT") == 3))
    c.append(("the value is %d in Services\\RdcUsb after /set" % NUM, _has_value(_read(run, "floppy1", "R5RDC.TXT"))))
    show = " ".join((_read(run, "floppy1", "SHOW.TXT") or "").split())
    c.append(("/set /show lists the value as set (Machine-wide: %d)" % NUM,
              re.search(r"%s:(?:(?!Rdc[A-Za-z0-9]+:).)*?Machine-wide: %d[.]" % (VALUE, NUM), show) is not None))
    c.append(("after the restart the host answered (start and tree exit 0)",
              _num(run, "floppy2", "START4X.TXT") == 0 and _num(run, "floppy2", "TREE4X.TXT") == 0))
    c.append(("the value is still %d after the restart" % NUM, _has_value(_read(run, "floppy2", "R6RDC.TXT"))))
    if t1 and t2:
        c.append(("after the restart the driver reads %s as %d" % (VALUE, NUM), _traced(d2, fast, NUM)))
        if fast:
            # the HCD's mode is the value for 1 to 4 (XhciPipeFastMode), 0 otherwise
            c.append(("after the restart the HCD's fast mode is %d" % NUM,
                      re.search(r"fastpoll[.]mode=0*%x(?![0-9a-fA-F])" % NUM, d2) is not None))
    c.append(("the uninstall exit 3 (the host running)", _num(run, "floppy2", "UNINX.TXT") == 3))
    last = _read(run, "floppy2", "R7RDC.TXT")
    log = " ".join(re.sub(r"\[[0-9:.]+\]", " ", _read(run, "floppy2", "UNINLOG.TXT") or "").split())
    # the uninstall's own log line is the positive evidence; an export of the key it emptied and removed leaves
    # no file on NT 4.0 (an absent export is then not read as the value being there)
    c.append(("the uninstall deleted this value (its log line)",
              re.search(r"Services\\RdcUsb\\%s: the saved value (is|was) deleted" % VALUE, log) is not None))
    c.append(("no %s value left in any Services\\RdcUsb section after the uninstall" % VALUE, _absent(last)))
    return c, {}


def main():
    if len(sys.argv) < 2 or not sys.argv[1].endswith(".py"):
        print(__doc__)
        return 2
    target = sys.argv[1]
    if not os.path.isabs(target):
        target = os.path.join(HERE, target)
    N.run_cmd = run_cmd
    N.media = media
    N.checks = checks
    sys.argv = [target] + sys.argv[2:]
    if os.path.basename(target) == "inst_ntw.py":
        return N.main()
    runpy.run_path(target, run_name="__main__")
    return 0


if __name__ == "__main__":
    sys.exit(main())
