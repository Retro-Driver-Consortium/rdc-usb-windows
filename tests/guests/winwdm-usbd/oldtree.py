"""Pure checks for design record 0065's older-system Tree readings.

The missing NT driver keys are expected (section 4, What is not there).
They do not excuse a controller whose service is 'driver not read'.
"""
import os
import re
import struct
import sys

import oldinf as O

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "cmdline"))
import cl_check as C

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))
from rigcore import tree_report

PASS, FAIL, NOT_READ = O.PASS, O.FAIL, O.NOT_READ
STICK = C.STICK_HW
# The old stock image refuses the window on NT 3.1 and 3.5; design record
# 0232 (question 2150) decided the early image RDCUTR31.EXE shows it there.
# the titles the Tree's own boxes carry (usb_confirm: "Stop a USB device"; the others the bare name)
BOX_TITLES = ("Stop a USB device", "RDC USB Tree")
REFUSAL = "The RDC USB Tree's window needs Windows NT 3.51 or later."
CAPTION_BYTES = 65536
# The main window is titled "RDC USB Tree <version>" (TR_MAIN_TITLE); every
# message box and the tray window carry the bare "RDC USB Tree". The runner
# writes each caption as one record "<kind>|<length>|<text>" and CR LF, kind T
# for a top-level window, C for a control, M for a marker, the length four
# decimal digits counting the text's characters: a control's text that holds
# line ends or a "T|" cannot make a record of its own.
MAIN_TITLE = re.compile(r"RDC USB Tree \d+(\.\d+){1,3}")
CAPTION_RECORD = re.compile(r"([TCM])\|(\d{4})\|")
PORT_ROW = re.compile(r"^( +)\[Port (\d{1,3})(?:, [^\]]*)?\] ?(.*)$")
BAR_LINE = re.compile(r"^\s+\|")
VIDPID_LINE = re.compile(r"^[ |]*VID:PID:[ \t]+([0-9A-Fa-f]{4}:[0-9A-Fa-f]{4})[ \t]*$", re.M)
# the devices each leg's machine puts behind a controller: port and VID:PID
EXPECT = {
    "ich9": {"ehci": [(2, "46F4:0001")], "uhci1": [(1, "0627:0001")]},
    "ohci": {"ohci": [(1, "0627:0001"), (2, "46F4:0001")]},
}
LIMIT_VALUES = ("(not reported)", "not read on this version of Windows.")
TAB_HEADINGS = ("USB (rdcuxhci)", "Thunderbolt / USB4 (rdcucm)", "USB 2.0 and 1.1 (rdcuehci)")
EHCI_TAB = "USB 2.0 and 1.1 (rdcuehci)"
EHCI_ROWS = ("RdcUsbForceBulkOnly", "RdcUsbBulkOnlyOwnId", "RdcUsbVendorConfig", "RdcUsbUsb3Hubs",
             "RdcUsbHubMultiTt", "RdcUsbIsoBeforeInterrupt", "RdcUsbDisableControllers", "RdcUsbOhciOutPackets", "RdcUsbInterruptMode")
# a row's key as the Tree prints it (trs_row_key): a row whose name the USB
# tab has too goes by "ehci:" or "cm:" on its own tab
# a row's start; the Tree wraps a long row after its colon, the space gone
ROW_START = re.compile(r"^    (?:ehci:|cm:|uas:)?RdcUsb\w+( \(advanced\))?:(?: |$)")
# the rdcuehci tab's rows that are twins of the USB tab's (rdcu_tr_set.c
# trsRows), so named "ehci:<name>"
EHCI_TWINS = ("RdcUsbForceBulkOnly", "RdcUsbBulkOnlyOwnId", "RdcUsbInterruptMode", "RdcUsbLogVerbosity")
# the runner's Windows 95 settings steps (design record 0255)
EHCI_STEPS = ["setehci", "settings2", "setback", "settings3", "settings4", "setfb", "seton"]
# a value may hold a semicolon of its own (the stored-text row): the row
# ends at its last "; default ", whose text (the driver's own, set_default_text)
# holds no tab and ends in a printing character
SETTINGS_ROW = re.compile(r"^    (?:ehci:|cm:|uas:)?RdcUsb\w+( \(advanced\))?: [^\r\n]*; default [^\t\r\n]*[^\s]$")
OUTPUTS = ("REPORT.TXT", "DEVICES.TXT", "SETTINGS.TXT", "EXITS.TXT",
           "GUI1.TXT", "GUI2.TXT", "EJECT.ID", "EJECT.TXT", "AFTER.TXT", "DONE.TXT", "PHASE.TXT", "REPLOG.TXT",
           "RUNOK.TXT", "HANDLES.TXT", "VETO.ID", "VETO.TXT", "VETOCAP.TXT", "VETODEV.TXT", "EJCAP.TXT",
           "REPORT2.TXT", "REPLOG2.TXT", "INST2.TXT", "SWAP.TXT", "REPLUG.TXT", "REPLUGF.TXT",
           "HOLD.TXT", "GONE.TXT", "SETEHCI.TXT", "TSET2.TXT", "SETBACK.TXT", "TSET3.TXT", "REG0.TXT", "REG1.TXT", "REG2.TXT", "REG3.TXT",
           "REGF.TXT", "REG4.TXT", "TSET4.TXT", "SETFB.TXT", "REG5.TXT", "ON.TXT", "SETON.TXT", "REG6.TXT",
           # the settings leg (task 12.12, oldtree.c nt_settings)
           "NTREG1.TXT", "NTREG2.TXT", "NTREG3.TXT", "NTREG4.TXT", "NSDMA.TXT", "NSCMIRQ.TXT", "NSCMAP.TXT",
           "NSVEND.TXT", "NSLOG.TXT", "NSSHOW.TXT", "NSBACK.TXT", "NSWLOG.TXT",
           "NSW1.TXT", "NSW2.TXT", "NSW3.TXT", "NSW4.TXT", "NSW5.TXT", "NSW6.TXT", "NSW7.TXT",
           "NSLEVEL.TXT", "NSLVBACK.TXT", "NSCMRST.TXT", "NSCMLV.TXT", "NSCMLVB.TXT", "NTREG5.TXT", "NTREG6.TXT")
REPLUG_TAG = "rdc nteject replug"


def decode_captions(raw):
    """The guest runner writes captions as UTF-16LE after a byte order mark
    (it asks for wide text). Anything else is read as Windows-1252. At most
    CAPTION_BYTES are read."""
    raw = raw[:CAPTION_BYTES]
    if raw[:2] == b"\xff\xfe":
        return raw[2:len(raw) & ~1].decode("utf-16-le", "replace")
    return raw.decode("cp1252", "replace")


def caption_records(raw):
    """([(kind, text)], well formed): the runner's caption records read from
    the decoded file. A record that does not start with "<T|C|M>|dddd|" or
    whose text is not followed by CR LF ends the reading: the records before it
    stand, the file is not well formed. Control characters in a text show as
    "?"."""
    if (raw[:2] == b"\xff\xfe" and len(raw) % 2) or len(raw) > CAPTION_BYTES:
        return [], False
    if raw[:2] == b"\xff\xfe":
        # UTF-16LE: lengths count 16-bit units, as the guest runner counts them
        units = struct.unpack("<%dH" % ((len(raw) - 2) // 2), raw[2:])
        text = "".join(chr(u) if u < 0xD800 or u > 0xDFFF else "?" for u in units)
    else:
        text = raw.decode("cp1252", "replace")
    recs, pos = [], 0
    while pos < len(text):
        m = CAPTION_RECORD.match(text, pos)
        if not m:
            return recs, False
        start = m.end()
        end = start + int(m.group(2))
        if text[end:end + 2] != "\r\n":
            return recs, False
        body = "".join(c if 32 <= ord(c) < 127 else "?" for c in text[start:end])
        recs.append((m.group(1), body))
        pos = end + 2
    return recs, True


INSTANCE_LINE = re.compile(r"^\s+\|\s+Instance ID:\s+(PCI\\\S+)\s*$")


def controller_sections(report):
    """[(pci id, service, lines)] for each controller: from its heading
    ('    <name>  (service) - ...', its first detail line "USB host
    controller (") to the next heading or two-space group. The Tree names
    a controller by its Device Manager description where it read one (on
    Windows 95 it does) and by its hardware id otherwise: the id is the
    section's "Instance ID:" line, or the heading where that is a PCI id."""
    out, cur = [], None
    for line in report.replace("\r\n", "\n").split("\n"):
        m = re.match(r"^    (\S.*?)  \((\S+)\)(?: - .*)?$", line)
        if m:
            cur = (m.group(1), m.group(2), [])
            out.append(cur)
        elif re.match(r"^  \S", line):
            cur = None
        elif cur is not None:
            cur[2].append(line)
    secs = []
    for name, service, lines in out:
        first = next((ln for ln in lines if ln.strip()), "")
        if not re.match(r"^\s+\| USB host controller \(", first):
            continue
        inst = [m.group(1) for m in (INSTANCE_LINE.match(ln) for ln in lines) if m]
        pci = inst[0] if inst else name if re.match(r"^PCI\\\S+$", name) else None
        if pci is not None:
            secs.append((pci, service, lines))
    return secs


def port_blocks(lines):
    """[(indent, port, label, body)] for each port row of LINES: the row's
    text after its heading and the bar lines (the port's details) that follow
    it up to the first line that is not one. Headings carry a tag ('[Port 2,
    USB 3]') and a name or '(empty)' as the Tree gives them; nothing here
    depends on the label."""
    rows = []
    for i, line in enumerate(lines):
        m = PORT_ROW.match(line)
        if not m:
            continue
        body = []
        for nxt in lines[i + 1:]:
            if not BAR_LINE.match(nxt):
                break
            body.append(nxt)
        rows.append((len(m.group(1)), int(m.group(2)), m.group(3), "\n".join(body)))
    return rows


def port_fault(port, label, body, top):
    """Why a port's row and details are not a readable port; '' when they
    are. An '(empty)' port says no device is connected; a device port says a
    device is connected and gives its VID:PID; neither says the hub did not
    report it."""
    if "did not report this port" in body:
        return "the hub did not report the port"
    conn = re.search(r"^[ |]*Connection:[ \t]+(.*?)[ \t]*$", body, re.M)
    if not conn:
        return "no connection line"
    if top:
        usb = re.search(r"^[ |]*USB port (\S+) on ", body, re.M)
        if not usb or usb.group(1) != str(port):
            return "details are for another port"
    if label.startswith("(empty)"):
        if conn.group(1) != "no device connected" or VIDPID_LINE.search(body):
            return "an empty port whose details show a device or another state"
        return ""
    if conn.group(1) != "device connected" or not VIDPID_LINE.search(body):
        return "a device port with no connected device and VID:PID in its details"
    return ""


def hub_faults(lines):
    """Why a controller section lacks a readable root hub with its subtree
    and one readable row for each root port; '' when it has them. The root
    port rows are those at the first row's indent (a hub's ports sit deeper);
    each one's details are read too."""
    text = "\n".join(lines)
    ports = re.search(r"^[ |]*Root ports:[ \t]+(\d{1,3})[ \t]*$", text, re.M)
    name = re.search(r"^[ |]*Root hub:[ \t]+(\S+)[ \t]*$", text, re.M)
    sub = re.search(r"^\s+Root hub - (\d{1,3}) ports?\s*$", text, re.M)
    if not ports or not name or name.group(1).startswith("("):
        return "root hub name or port count missing"
    if not sub:
        return "no root hub subtree"
    rows = port_blocks(text[sub.end():].split("\n"))
    if not rows:
        return "no port rows"
    top = [r for r in rows if r[0] == rows[0][0]]
    n = int(ports.group(1))
    if int(sub.group(1)) != n or [r[1] for r in top] != list(range(1, n + 1)):
        return "port rows %s do not match %d root ports" % ([r[1] for r in top], n)
    for _, k, label, body in top:
        why = port_fault(k, label, body, True)
        if why:
            return "port %d: %s" % (k, why)
    return ""


def root_devices(lines):
    """{root port: VID:PID} of the connected devices on a section's root
    ports, from the ports' details."""
    text = "\n".join(lines)
    sub = re.search(r"^\s+Root hub - (\d+) ports?\s*$", text, re.M)
    if not sub:
        return {}
    rows = port_blocks(text[sub.end():].split("\n"))
    top = [r for r in rows if rows and r[0] == rows[0][0]]
    out = {}
    for _, k, _, body in top:
        m = VIDPID_LINE.search(body)
        if m:
            out[k] = m.group(1).upper()
    return out


def device_blocks(lines):
    """The text of each connected device's port row and details of a
    controller section, at any depth."""
    return ["%s\n%s" % (label, body) for _, _, label, body in port_blocks(lines)
            if VIDPID_LINE.search(body)]


def hosted_key(block, instances=None):
    """A device block whose driver key the Tree read (the node's own key, as
    the host forms it: the device id with each backslash a '#', then '#' and
    the instance id) and whose function driver is rdcumsc: the device a
    hosted disk class driver serves."""
    keys = re.findall(r"^[\s|]*Driver key:\s*(.*?)\s*$", block, re.M)
    drv = re.findall(r"^[\s|]*Driver:\s*(\S+)\s*$", block, re.M)
    real = [k for k in keys if re.fullmatch(r"USB#VID_46F4&PID_0001#\S+", k) and
            (instances is None or k.split("#", 2)[2] in instances)]
    return (bool(real) and drv == ["rdcumsc"] and
            all(k in real or k in LIMIT_VALUES for k in keys))


def key_limit_stated(block):
    """A device block has at least one 'Driver key:' line and every such
    line states the NT limit; other text in the block does not count."""
    values = re.findall(r"^[\s|]*Driver key:\s*(.*?)\s*$", block, re.M)
    return bool(values) and all(v in LIMIT_VALUES for v in values)


TR_FIT_LABEL = 24   # src/tree/rdcu_tr_core.c: the longest label a value is put under
# the one setting whose value is stored text (rdcu_inst_core.c INST_VK_TEXT),
# shown as stored (rdcu_tr_set.c), so the only row whose value may begin
# with spaces of its own
TEXT_ROW = re.compile(r"^    (?:cm:)?RdcUsbCmTunnelBridge( \(advanced\))?:$")
TEXT_CHARS = 63     # rdcu_inst_core.h INST_TEXT_CHARS, its NUL not counted


def colon_wrap(prev, line, after=()):
    """1 when the row start prev, ending at its colon, and the line after
    it are one row tr_fit_line broke there: fitting the row again gives
    prev as its first line and line's indent as its hang. The format puts
    one space after the colon; the stored-text row's value may begin with
    spaces of its own, as many as its stored text can hold besides the
    value shown (read up to its "; default" across line and the lines
    after it)."""
    # only ASCII spaces, as tr_fit_put and tr_fit_line trim and break
    lead = len(line) - len(line.lstrip(" "))
    rest = line.strip(" ")
    spaces = [1]
    if TEXT_ROW.match(prev):
        whole = " ".join([rest] + [a.strip(" ") for a in after])
        shown = whole.rsplit("; default ", 1)[0]
        if shown.endswith(" (machine-wide)"):
            shown = shown[:-len(" (machine-wide)")]
        spaces = range(1, TEXT_CHARS - len(shown) + 2)
    return any(fit_first_line(prev + " " * m + rest) == prev and lead == fit_hang(prev + " " * m + rest)
               for m in spaces)


def fit_hang(s, width=79):
    """tr_fit_hang (src/tree/rdcu_tr_core.c): the column a wider line's
    further lines start at."""
    n, half = len(s), width // 2
    lead = len(s) - len(s.lstrip(" "))
    hang = lead if lead < half else half
    for k in range(lead, min(n, lead + TR_FIT_LABEL + 1)):
        if s[k] in ',;."':
            break
        if s[k] == ":" and k > lead and k + 1 < n and s[k + 1] == " ":
            v = k + 1
            while v < n and s[v] == " ":
                v += 1
            if v < n and v <= half:
                hang = v
            break
    return hang


def fit_first_line(s, width=79):
    """The first line tr_fit_line (src/tree/rdcu_tr_core.c) makes of the
    one line s wider than width: tr_fit_hang's value column, then the last
    clause-end break at or past half the width, else the last space that
    fits, else the first space past a word wider than the line; trailing
    spaces trimmed as tr_fit_put trims them."""
    n, w, half = len(s), width, width // 2
    lead = len(s) - len(s.lstrip(" "))

    def quoted(k):
        return s[:k].count('"') % 2 == 1

    if n <= w:
        return s
    hang = fit_hang(s, width)
    low = hang if hang > lead else lead
    best = 0
    for k in range(1, min(w, n - 1) + 1):
        if s[k] == " " and k > low and k >= half and s[k - 1] in ",;.:" and not quoted(k):
            best = k
    k = w
    while best == 0 and k > low:
        if k < n and s[k] == " " and not quoted(k):
            best = k
        k -= 1
    for k in range(w + 1, n):
        if best:
            break
        if s[k] == " " and k > low and not quoted(k):
            best = k
    return s[:best].rstrip(" ") if best else s.rstrip(" ")


def joined_lines(text, row=None):
    """/set /show's lines with the Tree's wraps undone (tr_fit_text, 79
    columns): a line goes on at its value's column, or at its own indent
    where that column is past half the width. A line after a row or a
    controller's line that is neither a row (4 spaces and a name), a
    controller's line (6 spaces), a heading (2) nor blank continues it, and
    only where it would not have fitted on the line before (79 columns).
    ROW: the form of a row's start (ROW_START when None)."""
    out = []
    cont = False
    prev = ""
    row = row or ROW_START
    lines = text.replace("\r\n", "\n").split("\n")
    for at, line in enumerate(lines):
        lead = len(line) - len(line.lstrip(" "))
        new = not line.strip(" ") or lead in (0, 2, 6) or (lead == 4 and row.match(line))
        # a row ending at its colon goes on only where tr_fit_line broke it
        # there (colon_wrap; that refit is the width test, the stored text's
        # own spaces counted); any other line where it would not have fitted
        if prev.endswith(":") and row.match(prev) and line.strip(" "):
            after = []
            for nxt in lines[at + 1:at + 4]:
                if not nxt.startswith("    ") or nxt.startswith("     ") or row.match(nxt):
                    break
                after.append(nxt)
            goes_on = colon_wrap(prev, line, after)
        else:
            goes_on = len(prev) + 1 + len(line.strip(" ")) > 79
        if cont and not new and goes_on:
            # only ASCII spaces trimmed: a tab is the value's own
            out[-1] = out[-1] + " " + line.strip(" ")
            prev = line
            continue
        out.append(line)
        prev = line
        # a line that is no row and no controller's line (a refused
        # continuation among them) is never one to go on
        cont = bool(row.match(line)) or (lead == 6 and bool(line.strip(" ")) and new)
    return out


def tab_rows(text, tab=EHCI_TAB, dups=None, details=None, misnamed=None):
    """Rows under one tab's heading: name -> the value shown; a name met
    twice under the tab is added to dups, and a row followed by a
    controller's line (6 spaces; the Tree adds them only where the
    controllers differ) to details. Under the rdcuehci tab a twin of a USB
    tab row is keyed "ehci:<name>" and no other row is: a row keyed
    otherwise is added to misnamed by its key."""
    rows = {}
    inside = False
    last = None
    for line in joined_lines(text or ""):
        if line.startswith("  ") and not line.startswith("   ") and line.strip():
            inside = line.strip() == tab
            last = None
            continue
        m = re.match(r"^    ((?:ehci:|cm:|uas:)?)(RdcUsb\w+)(?: \(advanced\))?: (.*?); default ", line)
        if inside and m:
            prefix, name = m.group(1), m.group(2)
            want = "ehci:" if tab == EHCI_TAB and name in EHCI_TWINS else ""
            if prefix != want and misnamed is not None:
                misnamed.append(prefix + name)
            if name in rows and dups is not None:
                dups.append(name)
            rows[name] = m.group(3)
            last = name
        elif inside and last and line.startswith("      ") and line.strip() and details is not None:
            details.append(last)
    return rows


# The two watched rows' choices as the Tree names them (trsEhciValues and
# the rdcuehci tab's transport rows): a row's value must be its number with
# exactly its choice's text, "N - text" or "N (text)", so that a line whose
# text says another value is in force is not taken for the number.
WATCHED_CHOICES = {("RdcUsbVendorConfig", 0): "keep the first configuration",
                   ("RdcUsbVendorConfig", 1): "choose the vendor-specific one",
                   ("RdcUsbForceBulkOnly", 0): "UAS where supported",
                   ("RdcUsbForceBulkOnly", 1): "Bulk-Only"}


def watched_number(name, now):
    """The number a watched row shows, only where its text is exactly that
    number's choice; None otherwise."""
    m = re.match(r"^(\d+)(?: - (.*)| \((.*)\))$", (now or "").strip())
    if not m:
        return None
    n = int(m.group(1))
    return n if WATCHED_CHOICES.get((name, n)) == (m.group(2) or m.group(3)) else None


def row_number(now):
    """The number a row shows as its value now ("1 - on", "1 (on)", "8"), or
    None for any other text (absent, not a number, not the same on every
    controller, a machine-wide note)."""
    m = re.match(r"^(\d+)(?: |$)", now or "")
    return int(m.group(1)) if m and "machine-wide" not in now else None


# The two values the lists show: before (the INF's), after the set, after
# the put-back, and in the fallback phase (VendorConfig gone from the
# controller keys, 0 machine-wide: the list shows the machine-wide 0).
EHCI_WANT = ({"RdcUsbVendorConfig": 1, "RdcUsbForceBulkOnly": 0},
             {"RdcUsbVendorConfig": 0, "RdcUsbForceBulkOnly": 1},
             {"RdcUsbVendorConfig": 1, "RdcUsbForceBulkOnly": 0},
             {"RdcUsbVendorConfig": 0, "RdcUsbForceBulkOnly": 0})
EHCI_LISTS = ("SETTINGS.TXT", "TSET2.TXT", "TSET3.TXT", "TSET4.TXT")


CTL_DESCS = ("USB Universal Host Controller (RDC)", "USB Open Host Controller (RDC)",
             "USB 2.0 Enhanced Host Controller (RDC)")


def reg_dump(text):
    """The runner's reg_dump file: ({key: {name: (type, value) or None}} of
    rdcuehci's controller driver keys, the machine line's text), or None
    when it is not whole (no "end" line)."""
    lines = (text or "").replace("\r\n", "\n").split("\n")
    if "end" not in lines:
        return None
    keys = {}
    machine = None
    # a key line, a value within it or the machine line given twice is not
    # one reading: the file counts as not whole
    seen = [m.group(1) for m in (re.match(r"^key (\S+) ", ln) for ln in lines) if m]
    if len(seen) != len(set(seen)) or sum(ln.startswith("machine;") for ln in lines) > 1:
        return None
    for ln in lines:
        if ln.startswith("key ") or ln.startswith("machine;"):
            names = re.findall(r" (RdcUsb\w+)=", ln)
            if len(names) != len(set(names)):
                return None
    for ln in lines:
        m = re.match(r"^key (\S+) desc=([^;]*);(.*)$", ln)
        if m and m.group(2) in CTL_DESCS:
            vals = {}
            for name, val in re.findall(r" (RdcUsb\w+)=(\S+)", m.group(3)):
                # (type, number); None only for "-", the value absent; any
                # other token (t:big, t:lenN, errN) kept as text, which no
                # check takes for a number or for absence
                v = re.match(r"^(\d+):(\d+)$", val)
                vals[name] = (int(v.group(1)), int(v.group(2))) if v else None if val == "-" else val
            keys[m.group(1)] = vals
        elif ln.startswith("machine;"):
            machine = ln
    return keys, machine


# Each registry reading: the two values in every controller key (types
# allowed: 3 binary or 4 DWORD in the INF's baseline, 4 after a write;
# None: absent) and the machine line.
SEEDED = "machine; RdcUsbVendorConfig=4:1 RdcUsbForceBulkOnly=4:0"
FALLBACK = "machine; RdcUsbVendorConfig=4:0 RdcUsbForceBulkOnly=4:0"
EHCI_REGS = (("REG1.TXT", {"RdcUsbVendorConfig": 1, "RdcUsbForceBulkOnly": 0}, (3, 4), SEEDED),
             ("REG2.TXT", {"RdcUsbVendorConfig": 0, "RdcUsbForceBulkOnly": 1}, (4,), SEEDED),
             ("REG3.TXT", {"RdcUsbVendorConfig": 1, "RdcUsbForceBulkOnly": 0}, (4,), SEEDED),
             ("REG4.TXT", {"RdcUsbVendorConfig": None, "RdcUsbForceBulkOnly": 0}, (4,), FALLBACK),
             ("REG5.TXT", {"RdcUsbVendorConfig": 0, "RdcUsbForceBulkOnly": 0}, (4,), FALLBACK))


def reg_others(text):
    """The runner's reg_dump file: {key: the rest of its line} of every
    rdcuehci driver key that is not a controller's (the root hubs'), whose
    values no step may change."""
    out = {}
    for ln in (text or "").replace("\r\n", "\n").split("\n"):
        m = re.match(r"^key (\S+) desc=([^;]*);(.*)$", ln)
        if m and m.group(2) not in CTL_DESCS:
            out[m.group(1)] = m.group(2) + ";" + m.group(3)
    return out


def ehci_reg_faults(dumps, want_keys=None, mapping=None):
    """Design record 0255: the two values in every rdcuehci controller's
    driver key, read apart from the Tree before (the INF's 1 and 0), after
    the set (0 and 1), after the put-back (1 and 0), with VendorConfig gone
    and the machine-wide 0 (absent), and after setting that 0 for every
    controller (0 in each key); a value a write made is a DWORD; the
    machine-wide key as seeded, then as the fallback phase set it. "" when
    so."""
    read = [reg_dump(t) for t in dumps]
    if any(r is None for r in read):
        return "a registry reading is not whole"
    errs = [ln for t in dumps for ln in (t or "").splitlines() if ln.startswith("error")]
    if errs:
        return "a registry step failed: " + errs[0][:60]
    if not read[0][0]:
        return "no rdcuehci controller key in the registry reading"
    if want_keys is not None and len(read[0][0]) != want_keys:
        return "%d rdcuehci controller keys, the leg has %d controllers" % (len(read[0][0]), want_keys)
    if mapping is not None and set(read[0][0]) != set(mapping):
        return "the rdcuehci controller keys %s are not the PCI controllers' (%s)" % (
            ",".join(sorted(read[0][0])), ",".join(sorted(mapping)))
    for (keys, machine), (name, want, types, mw), text in zip(read, EHCI_REGS, dumps):
        if set(keys) != set(read[0][0]):
            return "%s: other controller keys" % name
        if reg_others(text) != reg_others(dumps[0]):
            return "%s: a root hub's rdcuehci key changed (%s, was %s)" % (name, reg_others(text), reg_others(dumps[0]))
        if machine != mw:
            return "%s: the machine-wide key read as %s, not %s" % (name, machine, mw)
        for key, vals in sorted(keys.items()):
            for n, v in want.items():
                got = vals.get(n)
                if v is None:
                    if n not in vals or got is not None:
                        return "%s: key %s %s %s, not absent" % (name, key, n, got)
                elif not isinstance(got, tuple) or got[0] not in types or got[1] != v:
                    return "%s: key %s %s %s, not %d (type %s)" % (name, key, n, got, v, "/".join(map(str, types)))
    return ""


ON_LINE = re.compile(r"^on (\d{4}) (PCI\\\S+)$")
MAP_LINE = re.compile(r"^map (\d{4}) (PCI\\\S+)$")


def on_map(text):
    """ON.TXT: ({driver key: PCI instance id} of every PCI controller whose
    driver key is rdcuehci's, the runner's "map" lines, or None where a key
    or an id is there twice, a line is of no known form, or the file does
    not end with one "on" line; the "on" match)."""
    lines = [ln for ln in (text or "").replace("\r\n", "\n").split("\n") if ln.strip()]
    mapping, ids = {}, set()
    for ln in lines[:-1]:
        m = MAP_LINE.match(ln)
        if not m or m.group(1) in mapping or m.group(2).upper() in ids:
            return None, None
        mapping[m.group(1)] = m.group(2)
        ids.add(m.group(2).upper())
    on = ON_LINE.match(lines[-1]) if lines else None
    return (mapping if on else None), on


def ehci_on_faults(on, before, after, result, code, want_keys=None):
    """Design record 0255: the scoped write. The runner named one rdcuehci
    controller (ON.TXT: its driver key and instance id) and ran /set
    RdcUsbForceBulkOnly=1 /on <id> by the plain shared name, with no
    rdcuxhci controller: the Tree took it as the rdcuehci tab's row (its
    result names ehci:RdcUsbForceBulkOnly set for one controller), ended 0,
    3 or 4, and the registry read apart from the Tree after it (REG6.TXT)
    holds 1 in that key alone, every other key as before it (REG5.TXT) and
    the machine-wide key unchanged. "" when so."""
    mapping, m = on_map(on)
    if not m or not mapping:
        return "no controller named for the scoped write (ON.TXT %r)" % (on or "")[:40]
    key = m.group(1)
    if mapping.get(key, "").upper() != m.group(2).upper():
        return "ON.TXT: the named key %s and id %s are not a pair of its map" % (key, m.group(2))
    if set(mapping) != set(reg_dump(before)[0] if reg_dump(before) else ()):
        return "ON.TXT: its map's keys are not the rdcuehci controller keys of REG5.TXT"
    if code not in ("0", "3", "4"):
        return "seton exit %s" % code
    d = re.search(r"^key %s desc=([^;\r\n]*);" % key, before or "", re.M)
    desc = d.group(1) if d else None
    # the Tree wraps its console text at 79 columns (say, tr_wrap): the
    # result is read with its line ends and indents folded to single spaces
    flat = " ".join((result or "").split())
    if not desc or not re.search(r"\behci:RdcUsbForceBulkOnly set to 1 (?:- Bulk-Only|\(Bulk-Only\)) for %s\.(?: |$)"
                                 % re.escape(" ".join(desc.split())), flat):
        return "the scoped write's result does not name ehci:RdcUsbForceBulkOnly set for the named controller (%s)" % desc
    if re.search(r"(?<!ehci:)\bRdcUsbForceBulkOnly ", flat):
        return "the scoped write's result names the USB tab's row"
    b, a = reg_dump(before), reg_dump(after)
    if b is None or a is None:
        return "a registry reading is not whole"
    errs = [ln for ln in (after or "").splitlines() if ln.startswith("error")]
    if errs:
        return "a registry step failed: " + errs[0][:60]
    if set(a[0]) != set(b[0]):
        return "REG6.TXT: other controller keys"
    if want_keys is not None and len(a[0]) != want_keys:
        return "REG6.TXT: %d rdcuehci controller keys, the leg has %d controllers" % (len(a[0]), want_keys)
    if key not in a[0]:
        return "REG6.TXT: the named key %s is not an rdcuehci controller's" % key
    if a[1] != b[1]:
        return "REG6.TXT: the machine-wide key read as %s, not %s" % (a[1], b[1])
    if reg_others(after) != reg_others(before):
        return "REG6.TXT: a root hub's rdcuehci key changed (%s, was %s)" % (reg_others(after), reg_others(before))
    for k, vals in sorted(a[0].items()):
        if k == key:
            want = dict(b[0][k])
            want["RdcUsbForceBulkOnly"] = (4, 1)
            if vals != want:
                return "REG6.TXT: the named key %s holds %s, not %s" % (k, vals, want)
        elif vals != b[0][k]:
            return "REG6.TXT: key %s changed (%s, was %s)" % (k, vals, b[0][k])
    return ""


def ehci_tab_faults(listings, codes):
    """Design record 0255 on Windows 95: each list (before, after the set,
    after the put-back, in the fallback phase) has the list's form and holds
    every listed rdcuehci row once (not the logging level, which the
    Logging level window sets), the two values as numbers (EHCI_WANT); the
    set, the put-back and the fallback's set ended 0, 3 or 4. "" when so."""
    for name, text, want in zip(EHCI_LISTS, listings, EHCI_WANT):
        fault = settings_faults(text, False)
        if fault:
            return "%s: %s" % (name, fault)
        dups = []
        details = []
        misnamed = []
        rows = tab_rows(text, EHCI_TAB, dups, details, misnamed)
        if misnamed:
            return "%s: %s is not the key the Tree gives that row (trs_row_key)" % (name, misnamed[0])

        split = [n for n in want if n in details]
        if split:
            return "%s: %s listed with a line for each controller (the rig sets every one alike)" % (name, split[0])
        if not rows:
            return "%s: no '%s' tab" % (name, EHCI_TAB)
        if dups:
            return "%s: %s listed twice" % (name, dups[0])
        lacking = [n for n in EHCI_ROWS if n not in rows]
        if lacking:
            return "%s: rows missing: %s" % (name, ", ".join(lacking))
        if "RdcUsbLogVerbosity" in rows:
            return "%s: RdcUsbLogVerbosity listed (the Logging level window sets it)" % name
        extra = [n for n in rows if n not in EHCI_ROWS]
        if extra:
            return "%s: rows not rdcuehci's listed under its tab: %s" % (name, ", ".join(extra))
        got = dict((n, watched_number(n, rows[n])) for n in want)
        if got != want:
            return "%s: %s" % (name, "; ".join("%s %s" % (n, rows[n]) for n in sorted(want)))
    for step in ("setehci", "setback", "setfb"):
        if codes.get(step) not in ("0", "3", "4"):
            return "%s exit %s" % (step, codes.get(step))
    return ""


def settings_faults(text, nt):
    """Faults of /set /show output: the heading, then only tab headings,
    rows and controller sub-rows, ending in a complete line. NT before 5.0
    has no driver keys (0065 section 4) and offers no controller row."""
    if not text.endswith("\n"):
        return "truncated (no final line end)"
    lines = joined_lines(text)[:-1]
    if not lines or lines[0] != "Settings":
        return "heading is not 'Settings'"
    rows = 0
    tab = False
    last = None
    for line in lines[1:]:
        # only a line of spaces is blank: a tab is text (joined_lines)
        if not line.strip(" "):
            continue
        if SETTINGS_ROW.match(line):
            if nt:
                return "setting row where NT offers none: " + line.strip()[:40]
            if not tab:
                return "setting row under no tab heading: " + line.strip()[:40]
            rows += 1
            last = "row"
        elif re.match(r"^      \S.*: \S", line):
            if nt:
                return "controller row where NT offers none: " + line.strip()[:40]
            if last != "row":
                return "controller row under no setting: " + line.strip()[:40]
        elif line.strip() in TAB_HEADINGS and line.startswith("  ") and not line.startswith("   "):
            tab = True
            last = None
        elif re.match(r'^  No setting matches "[^"\r\n]*"\.$', line):
            last = None
        elif re.match(r"^  Changed by this RDC USB Tree and waiting for a restart: (ehci:)?\w+(, (ehci:)?\w+)*$", line):
            last = None
        else:
            return "unrecognised line: " + line.strip()[:40]
    if not nt and not rows:
        return "no setting rows"
    return ""


def pick_stick(lst, hw=None):
    """The rig's stick as the runner's eject_stick picks it: the first entry
    for it that can be stopped, else the first entry for it."""
    mine = [e for e in lst["entries"] if e.get("id") and (hw or STICK).upper() in e["id"].upper()]
    return next((e for e in mine if e["stop"]), mine[0] if mine else None)


def footer_faults(lst):
    """A list's footer must agree with its entries (tr_devices_end): 'No
    device to stop.' only for an empty list, the 'To stop one' line only for
    a list with at least one entry."""
    n = len(lst["entries"])
    if lst["end"] == "none" and n:
        return ["'No device to stop.' with %d entr%s listed" % (n, "y" if n == 1 else "ies")]
    if lst["end"] in ("stop", "stop?") and not n:
        return ["a stop is offered at the end but no entry is listed"]
    return []


def driver_log_ok(lines, unified=False):  # (ok, holds the driver's own lines)
    """Check the controller's own EHCI log or its reference to the shared log."""
    text = "\n".join(lines)
    if unified:
        heading = re.search(r"^rdcuehci driver log\r?$", text, re.M)
        part = text[heading.start():] if heading else ""
    else:
        if not re.search(r"^      Driver log \(rdcuehci\)[ \t]*$", text, re.M):
            return False, False
        part = tree_report.nested_log(text.split("Driver log (rdcuehci)", 1)[1], "rdcuehci driver log")
    own = ("The driver's lines, oldest first:" in part and
           re.search(r"^usbnt: ", part, re.M) is not None)
    # the driver's lines are one log for all its controllers: the first
    # controller's node holds them, the others give the ring's state and say so
    shared = ("Text ring:" in part and "one log for all its controllers" in part)
    return ("rdcuehci driver log" in part and (own or shared) and
            not re.search(r"did not answer|could not be read|cannot be read", part)), own


def identical_faults(report):
    """([faults], count): the rig's stick blocks of a report (VID:PID
    46F4:0001) must differ in their instance ids and their driver keys."""
    blocks = [b for s_ in controller_sections(report) for b in device_blocks(s_[2]) if "VID:PID:       46F4:0001" in b]
    inst = [m.group(1) for b in blocks for m in [re.search(r"Instance ID:\s*(\S+)", b)] if m]
    keys = [m.group(1) for b in blocks for m in [re.search(r"^[\s|]*Driver key:\s*(USB#\S+)", b, re.M)] if m]
    faults = []
    if len(inst) != len(blocks) or len(set(inst)) != len(inst):
        faults.append("instance ids %s" % inst)
    if len(keys) != len(blocks) or len(set(keys)) != len(keys):
        faults.append("driver keys %s" % keys)
    return faults, len(blocks)


def eject_lines(lines, letter):
    """The driver's own lines for the refusal and the removal (FD record
    0097, section 6): "rdcumsnp: eject slot N refused at L: status c0000022"
    for the stick's letter, then, in one removal attempt on the same slot
    after the last such refusal, the volume's open ("open L: HarddiskD
    PartitionP status 0", or "status c00000a2" or "c0000022" followed by
    "open L read-only: HarddiskD PartitionP status 0" of the same
    partition), "lock L: tries T status 0" (T 1 to 20), "dismount L: status
    0", "cache flush SRB status 1" (the device's cache written while the
    volume is locked, before the query succeeds) and "remove SRB status 1"
    (internal request 3 succeeded), in that order. An attempt ends at a
    failed open, lock, dismount or cache flush, an unlock, another open of
    the letter, another SRB status, another refusal, or the slot's close
    before the SRB: lines of separate attempts do not add up. Returns
    (refused, removed, detail); the detail says which open the removal had
    (on a write-protected stick NT 4.0's FAT was read to grant the
    write-access open of the volume, so either is the driver's)."""
    if letter is None:
        return False, False, "no letter for the stick"
    pre = r"rdcumsnp: eject slot (\d+) "
    refused, slot, state, removed, how = False, None, 0, False, None
    opened, part, via = None, None, None
    for ln in lines:
        m = re.fullmatch(pre + r"refused at %s: status c0000022\s*" % letter, ln)
        if m:
            refused, slot, state, removed, opened = True, m.group(1), 0, False, None
            continue
        m = re.fullmatch(pre + r"(.*?)\s*", ln)
        if slot is None or not m or m.group(1) != slot:
            continue
        rest = m.group(2)
        o = re.fullmatch(r"open %s: (Harddisk\d+ Partition\d+) status (\w+)" % letter, rest)
        r = re.fullmatch(r"open %s read-only: (Harddisk\d+ Partition\d+) status (\w+)" % letter, rest)
        if o:
            state, part = 0, o.group(1)
            opened = "open" if o.group(2) == "0" else "asked" if o.group(2) in ("c00000a2", "c0000022") else None
            via = "for writing" if opened == "open" else None
        elif r:
            state = 0
            opened = "open" if opened == "asked" and r.group(1) == part and r.group(2) == "0" else None
            via = "read-only after the write-access open was refused" if opened == "open" else None
        elif rest.startswith("open %s" % letter):
            state, opened = 0, None
        elif rest.startswith("refused") or rest.startswith("unlock "):
            state, opened = 0, None
        elif rest.startswith("lock %s: " % letter):
            state = 1 if opened == "open" and re.fullmatch(r"lock %s: tries ([1-9]|1\d|20) status 0" % letter, rest) else 0
            opened = opened if state else None
        elif rest.startswith("dismount %s: " % letter):
            state = 2 if state == 1 and rest == "dismount %s: status 0" % letter else 0
            opened = opened if state else None
        elif rest.startswith("cache flush SRB status "):
            state = 3 if state == 2 and rest == "cache flush SRB status 1" else 0
            opened = opened if state else None
        elif rest.startswith("remove SRB status "):
            if state == 3 and rest == "remove SRB status 1":
                removed, how = True, via
            state, opened = 0, None
        elif rest.startswith("close "):
            state, opened = 0, None
    if not refused:
        return False, False, "no line 'eject slot N refused at %s: status c0000022'" % letter
    return True, removed, "slot %s refused at %s; a removal after it with the volume opened, lock status 0, " \
        "dismount status 0, cache flush SRB status 1 and remove SRB status 1 in one attempt: %s" % (
            slot, letter, ("read, the volume opened " + how) if removed else "missing")


def disk_rows(add, files, codes, lst, host_tree, debug, claims, missing, replug=None, readonly=False):
    """The rows of the run with a hosted disk class driver (rdcumsc). The
    stick is hosted: the host's tree shows its node started by rdcumsc, the
    report gives its driver key and driver, and the driver's own lines show
    the disk it made (READONLY: the stick attached write-protected, the
    runner's write to it refused and the file held its own STICK.TAG, opened
    for reading). Whether the Tree then offers the removal is read from
    the report's 'Safely Remove' line and /devices; the steps that follow
    (the refusal with the drives open, the removal, the list after it) exist
    only where the list offered the stick, and are held to what ran."""
    nodes = O.parse_tree(host_tree or "")
    mine = [n for n in nodes if STICK.upper() in n[4].upper()]
    hosted = [n for n in mine if n[2] == "started" and n[3] == "rdcumsc"]
    # the instance ids of the stick's nodes in the host's own tree: the report's driver key ends with one
    inst = {m.group(1) for ln in (host_tree or "").splitlines() if STICK.upper() in ln.upper()
            for m in [re.search(r"\[([^\]\s]+)\]", ln)] if m}
    add("stick hosted by rdcumsc", None if not nodes and not claims else bool(hosted) and len(hosted) == len(mine),
        "the host's tree before the Tree: " + "; ".join("%s %s %s" % (n[2], n[3], n[4]) for n in mine))
    lines = debug.splitlines()
    inst2 = files.get("INST2.TXT", b"").decode("latin-1")
    add("hosted disk driver installed", None if "INST2.TXT" not in files and not claims else
        re.search(r"^installed rdcumsc: \S+rdcumsc\.sys\s*$", inst2, re.M) is not None and
        re.search(r"^INF settings: .* Function 1 for \d+, Function 0 for 0\s*$", inst2, re.M) is not None,
        "HOSTCTL's answer for rdcumsc")
    bad = [ln for ln in lines if ln.startswith("rdcumsnp:") and re.search(r"(?i)\bfail|cannot|could not|\berror\b|no disk", ln)]
    add("hosted disk driver made a disk", None if not debug and not claims else
        any("DOS letter" in ln for ln in lines if ln.startswith("rdcumsnp:")) and
        any(ln.startswith("rdcumsnp: Harddisk") for ln in lines) and not bad,
        "the debug console: rdcumsnp's disk rescan, Harddisk and drive letter lines" + ("; " + bad[0] if bad else ""))
    handles = files.get("HANDLES.TXT")
    hm = re.fullmatch(rb"PhysicalDrive1 \d+\r\nPhysicalDrive2 \d+\r\nSTICK ([D-H]|-):\r\nEFILE (\d+)\r\n(?:WPROT (\d+)\r\n)?",
                      handles or b"")
    if hm is not None and (hm.group(3) is not None) != readonly:
        hm = None   # the write probe's line only in the write-protected run
    letter = hm.group(1).decode("ascii") if hm and hm.group(1) != b"-" else None
    add("physical drive handles read", None if handles is None and not claims else hm is not None,
        (handles or b"missing").decode("latin-1").replace("\r\n", "; "))
    if readonly:
        # ERROR_WRITE_PROTECT (19): the system refused the write itself
        add("write to the write-protected stick refused", None if handles is None and not claims else
            hm is not None and letter is not None and hm.group(3) == b"19",
            "HANDLES.TXT WPROT: the error of a file created on the stick (19 = write-protected)")
    stick = pick_stick(lst, STICK)
    r = files.get("REPORT.TXT", b"").decode("latin-1")
    r2 = files.get("REPORT2.TXT", b"")
    add("second report written", None if "REPORT2.TXT" not in files and not claims else
        re.match(rb"RDC USB Tree [0-9]+(\.[0-9]+){1,3} - report\r\n", r2) is not None and
        tree_report.complete(r2.decode("latin-1")) and
        [x[0] for x in controller_sections(r2.decode("latin-1"))] == [x[0] for x in controller_sections(r)],
        "REPORT2.TXT: the Tree's header, its one end line and the first report's controllers")
    blocks = [b for s_ in controller_sections(r) for b in device_blocks(s_[2]) if "VID:PID:       46F4:0001" in b]
    safe = [re.search(r"Safely Remove:\s*(.*)", b) for b in blocks]
    safe = [m.group(1).strip() for m in safe if m]
    offered = stick is not None and stick["stop"]
    if not r:
        add("stick's report block", missing(0), "REPORT.TXT missing")
    else:
        # the report and the list must agree: offered in both, or a reason in both
        add("stick's report block", len(blocks) >= 1 and all(hosted_key(b, inst or None) for b in blocks) and len(safe) == len(blocks) and
            all(re.match(r"can be stopped here( \(Action > Safely Remove\))?$" if offered else r"(not offered|not now) - \S", x) for x in safe),
            "driver key and driver rdcumsc read; Safely Remove: %s; /devices %s" % ("; ".join(safe), "offers it" if offered else "does not offer it"))
    twins = [e for e in lst["entries"] if e.get("id") and STICK.upper() in e["id"].upper()]
    if len(twins) > 1 and readonly:
        # the write-protected run has one stick: two in the list is not that run
        add("one stick in the write-protected run", False, "%d entries of the stick's make in the list" % len(twins))
        return
    if len(twins) > 1:
        # two sticks of one make (the identical-devices reading): the runner
        # asks no removal, as it cannot tell which list entry holds the file
        for step in ("eject-veto", "devices2", "eject", "after", "replug"):
            add(step + " not run", step not in codes, "two sticks share the id: no removal is asked")
        return
    if not offered:
        # record 0246: under the host, the stick's disk node (RDCUMS\NtDisk)
        # makes the stick removable here; a finished run that does not offer
        # it fails, and the steps after it were not run
        why = "; ".join(safe)
        add("stick removal offered", None if "DEVICES.TXT" not in files and not claims else False,
            "not offered (/devices: %s); report: %s" % (
                "no entry for the stick" if stick is None else "not now: " + (stick["why"] or ""), why or "no Safely Remove line"))
        for step in ("eject-veto", "devices2", "eject", "after", "replug"):
            add(step + " not run", step not in codes, "the list did not offer the stick, so the runner did not run it")
        for f in ("VETO.TXT", "EJECT.TXT", "VETODEV.TXT", "AFTER.TXT", "REPLUG.TXT", "REPLUGF.TXT", "HOLD.TXT", "GONE.TXT"):
            if f in files:
                add(f + " only for an offered stick", False, "on the medium though the list did not offer the stick")
        return
    add("stick removal offered", True, "/devices offers %s; report: %s" % (stick["id"], "; ".join(safe)))
    # offered: the refusal with a file open on the stick's volume, then the removal
    hdesc = (handles or b"").decode("latin-1").replace("\r\n", "; ")
    held = hm is not None and letter is not None and hm.group(2) == b"0"
    add("stick offered with its id", bool(stick["id"]), stick["id"] or "")
    veto = files.get("VETO.TXT", b"")
    add("eject-veto id", missing(0) if "VETO.ID" not in files else files["VETO.ID"].decode("latin-1") == stick["id"],
        "VETO.ID is the id the list gave")
    add("eject-veto exit", missing(0) if "eject-veto" not in codes else codes["eject-veto"] in ("0", "4"),
        "%s (a refusal ends 4, a removal that went through 0)" % codes.get("eject-veto", "missing"))
    add("a file held open on the stick for the veto", held if claims or handles is not None else None,
        "HANDLES.TXT: %s (the stick's letter is the one whose root holds STICK.TAG)" % hdesc)
    hold = files.get("HOLD.TXT")
    hmatch = re.fullmatch(rb"HOLD ([D-H]): (same|differs) (tag|notag)\r\n", hold or b"")
    kept = hmatch is not None and letter is not None and hmatch.group(1).decode("ascii") == letter and \
        hmatch.group(2) == b"same" and hmatch.group(3) == b"tag"
    if held:
        add("held file intact after the veto", missing(0) if hold is None else kept,
            "HOLD.TXT %r: read back through its handle, the stick's tag still there" % (hold or b"")[:40])
    vlist = C.devices_list(files.get("VETODEV.TXT"))
    still = pick_stick(vlist, STICK)
    went = b"Windows has stopped" in veto or codes.get("eject-veto") == "0"
    if went:
        # the removal went through with a file open on the stick: the driver did not refuse it
        add("driver veto", False if held else None,
            "the removal with a file open went through (%s, exit %s)" % (hdesc, codes.get("eject-veto", "missing")))
    else:
        # the refusal must be the driver's own: its lock refused at the stick's letter
        refused, _, ldesc = eject_lines(lines, letter)
        add("driver veto", missing(0) if "VETO.TXT" not in files or "VETODEV.TXT" not in files else
            held and kept and codes.get("eject-veto") == "4" and refused and
            bool(re.search(rb"(?i)refus|in use|could not|cannot|not stopped|veto", veto)) and
            bool(still and still["stop"] and still["id"] == stick["id"]),
            "the removal with a file open (%s), exit %s: %r; the list after it offers the stick again: %s; driver: %s" % (
                hdesc, codes.get("eject-veto", "missing"), veto[:120], bool(still and still["stop"]), ldesc))
    recs, formed = caption_records(files["VETOCAP.TXT"]) if files.get("VETOCAP.TXT") else ([], False)
    add("eject-veto confirmation captions", missing(0) if "VETOCAP.TXT" not in files else
        formed and any(k == "T" and t in BOX_TITLES for k, t in recs),
        "the confirmation box's own caption, read by the runner (%d record(s))" % len(recs))
    add("list after the veto", missing(0) if "VETODEV.TXT" not in files else
        codes.get("devices2") == "0" and not (C.list_faults(vlist, ("stop", "none")) + footer_faults(vlist)) and not vlist["incomplete"],
        "the list the runner chose the removal's id from")
    retry = "eject" in codes or "EJECT.TXT" in files
    again = still if still and still["stop"] else None
    if retry:
        add("eject retry id", files.get("EJECT.ID", b"").decode("latin-1") == (again["id"] if again else None) and
            codes.get("eject") == "0", "EJECT.ID is the id the list after the veto gave; exit %s" % codes.get("eject", "missing"))
    else:
        # after a refusal the stick must still be offered and removed with nothing open
        add("removal with nothing open run", missing(0),
            "no removal was run after the veto (the list after it offers the stick: %s)" % bool(again))
        return
    add("eject output written", None if "EJECT.TXT" not in files and not claims else
        re.match(rb"Windows has stopped [^\r\n]+[.]\r\n", files.get("EJECT.TXT", b"")) is not None,
        "the removal with nothing open (tr /eject)")
    # the removal must be the driver's safe removal: lock, dismount, request 3
    refused, removed, ldesc = eject_lines(lines, letter)
    add("driver locked and dismounted the stick's volume", None if not debug and not claims else refused and removed,
        "the debug console: " + ldesc)
    ejcap, ok = caption_records(files["EJCAP.TXT"]) if files.get("EJCAP.TXT") else ([], False)
    add("eject captions", missing(0) if "EJCAP.TXT" not in files else ok and any(k == "T" and t in BOX_TITLES for k, t in ejcap),
        "the removal's box captions read by the runner (%d record(s))" % len(ejcap))
    after = files.get("AFTER.TXT")
    alist = C.devices_list(after)
    ejected = files.get("EJECT.ID", b"").decode("latin-1")
    add("stick after eject", missing(0) if after is None else bool(ejected) and not alist["incomplete"] and codes.get("after") == "0" and
        not (C.list_faults(alist, ("stop", "none")) + footer_faults(alist)) and
        not [e for e in alist["entries"] if e.get("id") == ejected],
        "the list after the removal has no entry for the stick that was removed")
    gonef = files.get("GONE.TXT")
    gm = re.fullmatch(rb"GONE ([D-H]|-): (yes|no)\r\n", gonef or b"")
    # the runner's own reading, held to the list after the removal: it ended 0 and names no stick of this make
    vanished = gm is not None and letter is not None and gm.group(1).decode("ascii") == letter and gm.group(2) == b"yes" and \
        codes.get("after") == "0" and not alist["incomplete"] and \
        not [e for e in alist["entries"] if e.get("id") and STICK.upper() in e["id"].upper()]
    add("stick's volume gone after eject", missing(0) if gonef is None else vanished,
        "GONE.TXT %r: the stick's STICK.TAG no longer read from its letter" % (gonef or b"")[:30])
    if codes.get("eject") == "0" and vanished:
        replug_rows(add, files, codes, replug, claims, missing, readonly)
    else:
        add("replug not run", "replug" not in codes and "REPLUGF.TXT" not in files and not replug,
            "the runner asks for the replug only after a removal that ended 0 with the volume gone")


def replug_rows(add, files, codes, replug, claims, missing, readonly=False):
    """The stick plugged in again after its removal (record 0246): the host's
    replug.txt says the stick (device stk1) left QEMU's device list and its
    drive was closed, REPLUG.TAG was added to its image with a nonce while it
    was out, and the stick came back as stk1r on port 2; the runner then read
    that file from a drive letter (REPLUGF.TXT) and the list offers the stick
    again (REPLUG.TXT, step "replug"). READONLY: the drive put back was
    added write-protected as well (readonly=on)."""
    rl = (replug or "").splitlines()
    tag = [ln.split(" ", 1)[1] for ln in rl if re.fullmatch(r"tag [0-9a-f]{8}", ln)]
    order = ("gone yes", "closed yes", "tag " + (tag[0] if tag else "?"), "back yes")
    # the record is of this stick: stk1 taken out, stk1r added on OHCI port 2
    asked = any(x.startswith("device_del stk1 ->") for x in rl) and \
        any(x.startswith("device_add usb-storage,id=stk1r,") and ",port=2 ->" in x for x in rl) and \
        (not readonly or any(x.startswith("drive_add 0 if=none,id=st0r,") and ",readonly=on ->" in x for x in rl))
    host = len(tag) == 1 and asked and all(x in rl for x in order) and \
        [rl.index(x) for x in order] == sorted(rl.index(x) for x in order) and not any(x.startswith("abort") for x in rl)
    add("stick taken out and put back", missing(0) if replug is None else host,
        "the host's replug.txt: " + "; ".join(x for x in rl if not x.startswith(("info ", "drive_", "device_"))))
    got = files.get("REPLUGF.TXT")
    read = host and got is not None and \
        re.fullmatch(rb"TAG [D-H]: " + re.escape(("%s %s" % (REPLUG_TAG, tag[0])).encode("ascii")) + rb"\r\n", got) is not None
    add("stick read after it was put back", missing(0) if got is None else read,
        "REPLUGF.TXT %r; the nonce the host wrote: %s" % ((got or b"")[:60], tag[0] if tag else "none"))
    rlist = C.devices_list(files.get("REPLUG.TXT"))
    back = pick_stick(rlist, STICK)
    add("stick offered after it was put back", missing(0) if "REPLUG.TXT" not in files else
        host and read and codes.get("replug") == "0" and not rlist["incomplete"] and
        not (C.list_faults(rlist, ("stop", "none")) + footer_faults(rlist)) and bool(back and back["stop"] and back["id"]) and
        len([e for e in rlist["entries"] if e.get("id") and STICK.upper() in e["id"].upper()]) == 1,
        "the list after the stick was put back offers it (exit %s), after the host's and the runner's readings" % codes.get("replug", "missing"))


# ---- the settings leg (task 12.12; oldtree.c nt_settings) -------------------
#
# NT 4.0 under rdc-winwdm with rdcuehci on the leg's controllers and no
# rdcuxhci or rdcucm device. Every expectation is the Tree's own code's
# (src/tree/rdcutree.c and rdcu_tr_set.c); each is cited where it is held.

NTSET_STEPS = ["ntdma", "ntcmirq", "ntcmap", "ntvend", "ntlevel", "ntshow", "ntwin", "ntback", "ntlvback",
               "ntcmreset", "ntcmlevel", "ntcmlvback"]
NTSET_FILES = ("NTREG1.TXT", "NTREG2.TXT", "NTREG3.TXT", "NTREG4.TXT", "NTREG5.TXT", "NTREG6.TXT",
               "NSDMA.TXT", "NSCMIRQ.TXT", "NSCMAP.TXT", "NSVEND.TXT", "NSLEVEL.TXT", "NSSHOW.TXT",
               "NSBACK.TXT", "NSLVBACK.TXT", "NSCMRST.TXT", "NSCMLV.TXT", "NSCMLVB.TXT",
               "NSWLOG.TXT", "NSW1.TXT", "NSW2.TXT", "NSW3.TXT", "NSW4.TXT", "NSW5.TXT", "NSW6.TXT", "NSW7.TXT")
NT_VALUES = ("RdcUsbDmaStaging", "RdcUsbCmApprove", "RdcUsbInterruptMode", "RdcUsbLogVerbosity",
             "RdcUsbCmLogVerbosity", "RdcUsbVendorConfig", "RdcUsbForceBulkOnly")
NT_MACHINE = "System\\CurrentControlSet\\Services\\RdcUsb"
NT_DEVICES = "SYSTEM\\CurrentControlSet\\Services\\WDMHOST\\Devices"
NT_TOKEN = re.compile(r"^(?:absent|\d+:\d+|\d+:len\d+|\d+:big|err-?\d+)$")
NT_WINDOW_PHASES = ("ntwin-open", "ntwin-found", "ntwin-picked", "ntwin-box", "ntwin-after",
                    "ntwin-level", "ntwin-levelbox")

# The exit each step must end with and the whole text it must print, a
# pattern held to the text with its white space folded (the Tree wraps its
# console text).
# - ntdma, ntcmap: rows the legacy machine-wide route takes on NT 3.1 to 4.0
#   (rdcu_tr_set.c trs_legacy_machine: loc TRS_LOC_DRIVER, the xHCI and CM
#   values inst_value_older_apply admits); set_check gives them
#   Services\RdcUsb, set_write_plan creates the key, and set_apply sets
#   sum->Restart for a legacy machine row: trs_sum_exit -> inst_exit_code
#   -> INST_EXIT_RESTART, 3, with set_apply's "set to" line and
#   trs_sum_text's restart line.
# - ntcmirq: cm:RdcUsbInterruptMode, CM's machine-wide input
#   (TRS_LOC_CM_MACHINE, fixed key Services\RdcUsb), offered on legacy NT
#   without a hosted NHI as record 0278 has it; set_apply's machineIrq takes
#   a restart: 3. Its value's text is the row's choice (trs_value_text).
# - ntvend: an ordinary rdcuehci row on legacy NT (set_legacy_ehci_ordinary)
#   is refused by set_route_limit with hosted controllers present: 1, one of
#   its two texts (NT_VEND_WHY), the row named by trs_row_key: plain
#   RdcUsbVendorConfig, as the USB tab has no row of that name.
# - ntlevel, ntlvback, ntcmreset, ntcmlevel, ntcmlvback: /setlevel
#   (run_setlevel, lv_set) writes each requested driver's level
#   machine-wide on legacy NT, with or without a hosted device: rdcuxhci's
#   and rdcuehci's the one TR_LV_NAME_XHCI98, rdcucm's TR_LV_NAME_XHCICM,
#   one line for each driver asked ("<name> set to <n> - <text>,
#   machine-wide (Services\RdcUsb)."); every level written and none
#   failed: INST_EXIT_DONE, 0.
# - ntshow: run_set's /set /show returns INST_EXIT_DONE, 0.
# - ntback: "default" is the row's installation value (trs_parse,
#   trs_install_def):
#   RdcUsbDmaStaging 0, already there after the window (set_write_plan
#   skips it, set_apply's "stays" line), RdcUsbCmApprove 1 and
#   cm:RdcUsbInterruptMode 0, written: Restart, 3. A machine row's default
#   is written, never deleted.
NT_RESTART = r"Restart Windows for this to take effect: %s\."


def nt_level(name, n, times=1):
    """lv_set's legacy NT line for a level, once for each driver asked."""
    text = {1: "normal (default)", 2: "diagnostic"}[n]
    return re.escape(" ".join(["%s set to %d - %s, machine-wide (Services\\RdcUsb)." % (name, n, text)] * times))


NT_STEP_WANT = {
    "ntdma": ("3", re.escape("RdcUsbDmaStaging set to 1 - yes. ") + NT_RESTART % "RdcUsbDmaStaging"),
    "ntcmirq": ("3", r"cm:RdcUsbInterruptMode set to 1\b[^.]*\. " + NT_RESTART % "cm:RdcUsbInterruptMode"),
    "ntcmap": ("3", re.escape("RdcUsbCmApprove set to 0 - no. ") + NT_RESTART % "RdcUsbCmApprove"),
    "ntlevel": ("0", nt_level("RdcUsbLogVerbosity", 2, 2)),
    "ntback": ("3", re.escape("RdcUsbDmaStaging stays 0 - no: the programs' own memory, no copy: it already is. "
                              "RdcUsbCmApprove set to 1 - yes. ") +
                    r"cm:RdcUsbInterruptMode set to 0\b[^.]*\. " +
                    NT_RESTART % "RdcUsbCmApprove, cm:RdcUsbInterruptMode"),
    "ntlvback": ("0", nt_level("RdcUsbLogVerbosity", 1, 2)),
    "ntcmreset": ("0", nt_level("RdcUsbCmLogVerbosity", 1)),
    "ntcmlevel": ("0", nt_level("RdcUsbCmLogVerbosity", 2)),
    "ntcmlvback": ("0", nt_level("RdcUsbCmLogVerbosity", 1)),
}
NT_STEP_FILE = {"ntdma": "NSDMA.TXT", "ntcmirq": "NSCMIRQ.TXT", "ntcmap": "NSCMAP.TXT",
                "ntvend": "NSVEND.TXT", "ntlevel": "NSLEVEL.TXT", "ntback": "NSBACK.TXT",
                "ntlvback": "NSLVBACK.TXT", "ntcmreset": "NSCMRST.TXT", "ntcmlevel": "NSCMLV.TXT",
                "ntcmlvback": "NSCMLVB.TXT"}
# set_route_limit's two refusals of an ordinary rdcuehci row on legacy NT:
# a hosted controller whose key the Tree could not confirm, or every one
# confirmed (the host can replay the INF's values over it).
NT_VEND_WHY = {"unresolved": "Tree could not confirm every hosted EHCI controller's driver key.",
               "replay": "The host can restore EHCI installation defaults at restart. "
                         "Per-controller changes are unavailable."}
# What the machine-wide key holds after each reading's steps; a name not
# here holds what it held before the first step.
NT_REG1 = {"RdcUsbDmaStaging": "absent", "RdcUsbCmApprove": "absent", "RdcUsbInterruptMode": "absent",
           "RdcUsbLogVerbosity": "absent", "RdcUsbCmLogVerbosity": "absent"}
NT_REG2 = dict(NT_REG1, RdcUsbDmaStaging="4:1", RdcUsbCmApprove="4:0", RdcUsbInterruptMode="4:1",
               RdcUsbLogVerbosity="4:2")
# the window: RdcUsbDmaStaging 0, rdcucm's level 2 (the Logging level window)
NT_REG3 = dict(NT_REG2, RdcUsbDmaStaging="4:0", RdcUsbCmLogVerbosity="4:2")
NT_REG4 = dict(NT_REG3, RdcUsbCmApprove="4:1", RdcUsbInterruptMode="4:0", RdcUsbLogVerbosity="4:1",
               RdcUsbCmLogVerbosity="4:1")
NT_REG_WANT = (("NTREG1.TXT", NT_REG1), ("NTREG2.TXT", NT_REG2), ("NTREG3.TXT", NT_REG3),
               ("NTREG4.TXT", NT_REG4), ("NTREG5.TXT", dict(NT_REG4, RdcUsbCmLogVerbosity="4:2")),
               ("NTREG6.TXT", NT_REG4))
NT_REG_WHAT = ("machine key before the writes", "machine rows written by /set",
               "the window wrote RdcUsbDmaStaging and rdcucm's level", "put-back written",
               "rdcucm's level written by /setlevel", "rdcucm's level put back")
# The values no step writes: the refused rdcuehci row's and one it shares
# the controller keys with.
NT_REFUSED = ("RdcUsbVendorConfig", "RdcUsbForceBulkOnly")
NT_TABS = ("USB (rdcuxhci)", "USB 2.0 and 1.1 (rdcuehci)", "Class drivers", "Network adapters",
           "Thunderbolt / USB4 (rdcucm)")
# a row's start with a twin's key as the Tree names it (trs_row_key)
NT_ROW_START = re.compile(r"^    (?:ehci:|cm:|uas:)?\w+( \(advanced\))?:(?: |$)")
NT_ROW = re.compile(r"^    ((?:ehci:|cm:|uas:)?\w+)(?: \(advanced\))?: ([^\r\n]*); default [^\t\r\n]*[^\s]$")
# the settings window's texts (rdcutree.rc IDD_SETTINGS; set_fill_choice's
# note "<Name>: <Meaning>."; trs_value_text's "0 - <choice>")
NT_DIALOG_TITLE = "RDC USB Settings"
NT_NOTE = "RdcUsbDmaStaging: pass every transfer's data through the driver's own memory"
NT_CHOICE0 = "0 - no: the programs' own memory, no copy"
# set_apply_window's restart question after a write that takes a restart
# (code INST_EXIT_RESTART with sum.Restart): set_apply's text, then
# "Save your work first: ... Restart Windows now?", MB_YESNO
NT_BOX_PARTS = ("RdcUsbDmaStaging set to 0 - no: the programs' own memory, no copy.",
                "Restart Windows for this to take effect: RdcUsbDmaStaging.",
                "Save your work first: every USB device stops while Windows restarts. Restart Windows now?")
IDNO = 7
# the Logging level window (rdcutree.rc IDD_LEVEL) and lv_apply's restart
# question after lv_set wrote rdcucm's level: lv_set's line, then
# tr_level_restart_question
NT_LEVEL_TITLE = "Logging level"
# lv_fill's lines for the two drivers with no hosted device on the leg, as
# tr_level_line gives them after "Now: ", each read by the runner from its
# own control (oldtree.c level_now): rdcuxhci's (not installed there) the
# shared value /setlevel wrote, 2, and rdcucm's (no NHI) no value yet
NT_LEVEL_NOW = (("rdcuxhci", "Now: 2 - diagnostic (machine-wide)"),
                ("rdcucm", "Now: 1 - normal (default) (no value set)"))
NT_LEVEL_BOX_PARTS = ("RdcUsbCmLogVerbosity set to 2 - diagnostic, machine-wide (Services\\RdcUsb).",
                      "The drivers read the logging level only when they start, so the new level takes "
                      "effect after a restart.",
                      "Restart Windows now?")


def flat(data):
    """A text with every run of white space one space, ends trimmed."""
    if isinstance(data, bytes):
        data = data.decode("latin-1")
    return " ".join((data or "").split())


def nt_dump(text):
    """The runner's nt_dump file: {"machine": None (no key), "errN" or
    {name: token}, "devices": None (no Devices key) or {subkey: {name:
    token}}, "errors": [lines]}, or None when it is not one whole reading:
    the machine line first and once, each value line with every name of
    NT_VALUES once in that order, each subkey once with its own path, "end"
    last."""
    lines = (text or "").replace("\r\n", "\n").split("\n")
    if lines and lines[-1] == "":
        lines = lines[:-1]
    if not lines or lines[-1] != "end" or lines.count("end") != 1:
        return None
    head = "machine [%s];" % NT_MACHINE

    errors = []

    def values(rest, where):
        got = re.findall(r" (\w+)=(\S+)", rest)
        if " ".join("%s=%s" % g for g in got) != rest.strip() or [g[0] for g in got] != list(NT_VALUES):
            return None
        if not all(NT_TOKEN.match(v) for _, v in got):
            return None
        # a value that could not be read is no reading of it: an error,
        # never a value two readings could agree on
        errors.extend("error read %s %s %s" % (where, n, v) for n, v in got if v.startswith("err"))
        return dict(got)

    if not lines[0].startswith(head):
        return None
    rest = lines[0][len(head):]
    if rest == " nokey":
        machine = None
    elif re.fullmatch(r" err-?\d+", rest):
        machine = rest.strip()
    else:
        machine = values(rest, "machine")
        if machine is None:
            return None
    devices = {}
    body = lines[1:-1]
    if body == ["devices nokey"]:
        devices = None
    else:
        for ln in body:
            m = re.fullmatch(r"device (\S+) \[([^\]]+)\];(.*)", ln)
            if m:
                vals = values(m.group(3), m.group(1))
                if vals is None or m.group(1) in devices or m.group(2) != NT_DEVICES + "\\" + m.group(1):
                    return None
                devices[m.group(1)] = vals
            elif ln.startswith("error "):
                errors.append(ln)
            else:
                return None
    return {"machine": machine, "devices": devices, "errors": errors}


def nt_controller_keys(dump):
    """The rdcuehci controller keys of a reading: the host's Devices
    subkeys that hold the INF's RdcUsbVendorConfig ([Ehci.Settings.AddReg];
    the root hubs' sections write none)."""
    return {k: v for k, v in (dump["devices"] or {}).items() if v["RdcUsbVendorConfig"] != "absent"}


def nt_reg_rows(add, files, leg, claims, missing):
    """The four registry readings the runner took apart from the Tree."""
    texts = [files.get(n) for n, _ in NT_REG_WANT]
    dumps = [nt_dump(t.decode("latin-1")) if t is not None else None for t in texts]
    names = [n for n, _ in NT_REG_WANT]
    have = all(t is not None for t in texts)
    bad = [n for n, t, d in zip(names, texts, dumps) if t is not None and d is None]
    errs = ["%s: %s" % (n, d["errors"][0]) for n, d in zip(names, dumps) if d and d["errors"]]
    machine_err = [n for n, d in zip(names, dumps) if d and isinstance(d["machine"], str)]
    nctl = len(O.LEGS[leg]["ctl"])
    whole = have and not bad and not errs and not machine_err
    ctl = nt_controller_keys(dumps[0]) if whole else {}
    why = ("not whole: " + ", ".join(bad) if bad else errs[0] if errs else
           "the machine-wide key not read: " + ", ".join(machine_err) if machine_err else
           "no Devices key under the host" if whole and dumps[0]["devices"] is None else
           "%d rdcuehci controller keys (RdcUsbVendorConfig in the host's Devices key), the leg has %d" % (len(ctl), nctl)
           if whole and len(ctl) != nctl else
           "a controller key's RdcUsbVendorConfig is not a DWORD: %s" % sorted(ctl.items())[0][0]
           if whole and any(not re.fullmatch(r"4:\d+", v["RdcUsbVendorConfig"]) for v in ctl.values()) else "")
    ok = have and not why
    add("settings leg registry readings", missing(0) if not have and not bad else ok,
        "NTREG1 to NTREG6.TXT: the machine-wide key and the host's Devices keys, read apart from the Tree; "
        "%s" % (why or "%d rdcuehci controller keys: %s" % (len(ctl), ", ".join(sorted(ctl)))))
    if not ok:
        for what in NT_REG_WHAT + ("values no step writes left alone", "rdcuehci controller keys unchanged"):
            add(what, missing(0) if not bad else False, "the registry readings are not whole")
        return

    def mvals(d):
        # no key: every value absent
        return dict((n, "absent") for n in NT_VALUES) if d["machine"] is None else d["machine"]

    base = mvals(dumps[0])
    for (name, want), d, what in zip(NT_REG_WANT, dumps, NT_REG_WHAT):
        got = mvals(d)
        if name != "NTREG1.TXT" and d["machine"] is None:
            add(what, False, "%s: the machine-wide key is not there (set_write_plan creates it)" % name)
            continue
        wrong = ["%s %s, not %s" % (n, got[n], v) for n, v in want.items() if got[n] != v]
        add(what, not wrong, "%s [%s]: %s" % (name, NT_MACHINE, "; ".join(wrong) or
                                             ", ".join("%s=%s" % (n, got[n]) for n in want)))
    moved = ["%s %s %s, was %s" % (n_, v, mvals(d)[v], base[v]) for (n_, _), d in zip(NT_REG_WANT[1:], dumps[1:])
             for v in NT_REFUSED if mvals(d)[v] != base[v]]
    add("values no step writes left alone", not moved,
        "the machine-wide %s as before the first step%s" % (", ".join(NT_REFUSED), "; " + moved[0] if moved else ""))
    changed = []
    for (n_, _), d in zip(NT_REG_WANT[1:], dumps[1:]):
        if d["devices"] != dumps[0]["devices"]:
            subs = sorted(set(d["devices"] or {}) ^ set(dumps[0]["devices"] or {})) or sorted(
                k for k in d["devices"] if d["devices"][k] != dumps[0]["devices"][k])
            changed.append("%s: %s" % (n_, ", ".join(subs)))
    add("rdcuehci controller keys unchanged", not changed,
        "every subkey of %s as before the first step%s" % (NT_DEVICES, "; changed: " + changed[0] if changed else ""))


def nt_list_faults(text):
    """/set /show's form on NT 3.1 to 4.0, where it lists rows (design
    record 0278): the heading, then only tab headings (set_tab_name), rows
    by their keys (a twin's with its "ehci:" or "cm:"), a row's controller
    or fallback lines (6 spaces), and the Tree's two notes; at least one
    row; a complete last line. "" when so."""
    if not text.endswith("\n"):
        return "truncated (no final line end)"
    lines = joined_lines(text, NT_ROW_START)[:-1]
    if not lines or lines[0] != "Settings":
        return "heading is not 'Settings'"
    rows, tab, last = 0, False, None
    for line in lines[1:]:
        # only a line of spaces is blank: a tab is text (joined_lines)
        if not line.strip(" "):
            continue
        if NT_ROW.match(line):
            if not tab:
                return "setting row under no tab heading: " + line.strip()[:40]
            rows += 1
            last = "row"
        elif re.match(r"^      \S.*: \S", line):
            if last != "row":
                return "controller row under no setting: " + line.strip()[:40]
        elif line.strip() in NT_TABS and line.startswith("  ") and not line.startswith("   "):
            tab, last = True, None
        elif re.match(r'^  No setting matches "[^"\r\n]*"\.$', line) or \
                re.match(r"^  Changed by this RDC USB Tree and waiting for a restart: \S", line):
            last = None
        else:
            return "unrecognised line: " + line.strip()[:40]
    return "" if rows else "no setting rows"


def nt_rows(text):
    """{(tab, key): the value shown} of a /set /show list."""
    out, tab = {}, None
    for line in joined_lines(text or "", NT_ROW_START):
        if line.startswith("  ") and not line.startswith("   ") and line.strip():
            tab = line.strip()
            continue
        m = NT_ROW.match(line)
        if m and tab:
            out[(tab, m.group(1))] = m.group(2).strip(" ")
    return out


def nt_step_rows(add, files, codes, claims, missing):
    """Each /set and /setlevel step's exit and text, as the code gives them
    (NT_STEP_WANT, NT_VEND_WHY)."""
    for step in ("ntdma", "ntcmirq", "ntcmap", "ntvend", "ntlevel", "ntback", "ntlvback", "ntcmreset",
                 "ntcmlevel", "ntcmlvback"):
        name = NT_STEP_FILE[step]
        got = flat(files.get(name))
        if step == "ntvend":
            which = [k for k, why in NT_VEND_WHY.items()
                     if got == "RdcUsbVendorConfig: %s Nothing was changed." % why]
            add("ntvend refused (rdcuehci on legacy NT)", missing(0) if step not in codes or name not in files else
                codes[step] == "1" and len(which) == 1,
                "exit %s (set_check: set_route_limit refuses, 1); %s; %r" % (
                    codes.get(step, "missing"), "the route limit read: " + which[0] if which else "neither route limit",
                    got[:160]))
            continue
        exit_, text = NT_STEP_WANT[step]
        fits = re.fullmatch(text, got) is not None
        add(step + " exit and text", missing(0) if step not in codes or name not in files else
            codes[step] == exit_ and fits,
            "exit %s, want %s; %r%s" % (codes.get(step, "missing"), exit_, got[:200],
                                        "" if fits else ", want /%s/" % text))
    add("ntshow exit", missing(0) if "ntshow" not in codes else codes["ntshow"] == "0",
        "%s (run_set /set /show: INST_EXIT_DONE)" % codes.get("ntshow", "missing"))


def nt_show_rows(add, files, claims, missing):
    """The lists before the steps (SETTINGS.TXT) and after them
    (NSSHOW.TXT): their form, the two written driver-like machine rows as
    the machine reading shows them (trs_now_text_held: "<value>
    (machine-wide)"), CM's machine input listed with no NHI and, after the
    write, its number (a fixed-key row: set_now's trs_raw_text, no
    suffix), and the rdcuehci logging row not listed (TRS_VIEW_OUT: the
    Logging level window and /setlevel set it)."""
    usb, cm, ehci = NT_TABS[0], NT_TABS[4], NT_TABS[1]
    for name, dma, cmap in (("SETTINGS.TXT", None, None),
                            ("NSSHOW.TXT", r"1 - yes \(machine-wide\)", r"0 - no \(machine-wide\)")):
        text = files.get(name)
        if text is None:
            add(name + " settings rows", missing(0), "missing")
            continue
        text = text.decode("latin-1")
        fault = nt_list_faults(text)
        rows = nt_rows(text)
        why = fault
        now = rows.get((usb, "RdcUsbDmaStaging"))
        if not why and now is None:
            why = "no RdcUsbDmaStaging row under '%s' (trs_legacy_machine shows it)" % usb
        if not why and (cm, "RdcUsbCmApprove") not in rows:
            why = "no RdcUsbCmApprove row under '%s'" % cm
        if not why and dma is None and now.endswith("(machine-wide)"):
            why = "RdcUsbDmaStaging %s before any write" % now
        if not why and dma is not None and not re.fullmatch(dma, now):
            why = "RdcUsbDmaStaging %r, not %s" % (now, dma.replace("\\", ""))
        if not why and cmap is not None and not re.fullmatch(cmap, rows[(cm, "RdcUsbCmApprove")]):
            why = "RdcUsbCmApprove %r, not %s" % (rows[(cm, "RdcUsbCmApprove")], cmap.replace("\\", ""))
        irq = rows.get((cm, "cm:RdcUsbInterruptMode"))
        if not why and irq is None:
            why = "no cm:RdcUsbInterruptMode row under '%s' (offered without an NHI)" % cm
        if not why and cmap is not None and not re.match(r"^1\b", irq):
            why = "cm:RdcUsbInterruptMode %r, not 1" % irq
        if not why and cmap is None and irq.endswith("(machine-wide)"):
            why = "cm:RdcUsbInterruptMode %s before any write" % irq
        # under any tab: a hidden row is not to be listed at all
        hidden = [k for t, k in rows if k == "ehci:RdcUsbLogVerbosity" or (t == ehci and k == "RdcUsbLogVerbosity")]
        if not why and hidden:
            why = "%s listed, which trs_state hides here" % hidden[0]
        add(name + " settings rows", not why,
            "%d rows%s" % (len(rows), "; " + why if why else
                           "; RdcUsbDmaStaging %s, RdcUsbCmApprove %s, cm:RdcUsbInterruptMode %s" % (
                               now, rows[(cm, "RdcUsbCmApprove")], irq)))



def nt_window_rows(add, files, codes, screens, claims, missing):
    """The window route (oldtree.c nt_window): the Settings window opened
    from the main window's command, the row found by Find and selected,
    value 0 picked, the restart question answered No; then the Logging
    level window from the Settings window's button, rdcucm's level 2 set
    and its restart question answered No; the windows closed; a screen at
    each stage. The runner's log is read in two parts: the Settings
    window's lines, and the Logging level window's from "level found"."""
    whole = (files.get("NSWLOG.TXT") or b"").decode("latin-1").replace("\r\n", "\n").split("\n")
    cut = whole.index("level found") if "level found" in whole else len(whole)
    log, lvlog = whole[:cut], whole[cut:]

    def recs(name):
        raw = files.get(name)
        if not raw:
            return None
        r, formed = caption_records(raw)
        return r if formed else None

    def stage(what, name, phase, test, detail):
        r = recs(name)
        if files.get(name) is None or "NSWLOG.TXT" not in files:
            add(what, missing(0), "%s missing" % name)
            return
        ok = r is not None and test(r)
        shown = phase in screens
        add(what, ok and shown, "%s; %s; screen %s %s" % (
            detail, "captions: " + " | ".join(t for _, t in (r or [])[:8])[:200] if r is not None else "captions malformed",
            phase, "retained" if shown else "not retained"))

    title = lambda r: any(k == "T" and t == NT_DIALOG_TITLE for k, t in r)
    stage("ntwin settings window opened", "NSW1.TXT", "ntwin-open",
          lambda r: title(r) and "main found" in log and "settings found" in log,
          "IDM_SETTINGS posted to the main window; the dialog titled %r (rdcutree.rc IDD_SETTINGS)" % NT_DIALOG_TITLE)
    stage("ntwin row selected by Find", "NSW2.TXT", "ntwin-found",
          lambda r: title(r) and any(k == "C" and t == "RdcUsbDmaStaging" for k, t in r) and
          any(k == "C" and t.startswith(NT_NOTE) for k, t in r) and
          any(ln.startswith("selected yes") for ln in log),
          "Find RdcUsbDmaStaging; the note names the selected row (set_fill_choice)")
    zero = [re.fullmatch(r"choices (\d+) current (-?\d+) zero (-?\d+)", ln) for ln in log]
    zero = [m for m in zero if m]
    stage("ntwin value 0 picked", "NSW3.TXT", "ntwin-picked",
          lambda r: title(r) and len(zero) == 1 and int(zero[0].group(3)) >= 0 and "picked 0" in log and
          not any(ln.startswith("pick ") for ln in log) and
          zero[0].group(2) != zero[0].group(3) and any(k == "C" and t.startswith(NT_CHOICE0) for k, t in r),
          "the choice whose item data is 0 (trs_choices), shown as %r; %s" % (
              NT_CHOICE0, zero[0].group(0) if zero else "no choice line"))
    boxes = recs("NSW4.TXT")
    marks = [i for i, (k, _) in enumerate(boxes or []) if k == "M"]
    first = (boxes or [])[marks[0] + 1:marks[1] if len(marks) > 1 else None] if marks else []
    text = " ".join(t for k, t in first if k == "C")
    stage("ntwin restart question answered No", "NSW4.TXT", "ntwin-box",
          lambda r: len(marks) == 1 and any(k == "T" and t == NT_DIALOG_TITLE for k, t in first) and
          all(p in text for p in NT_BOX_PARTS) and "box 1 answered %d" % IDNO in log and "boxes 1" in log,
          "Apply: set_apply_window's one box, the restart question (set_apply ends INST_EXIT_RESTART), "
          "answered No; %d box(es)" % len(marks))
    stage("ntwin settings window after Apply", "NSW5.TXT", "ntwin-after",
          lambda r: title(r), "the window stays open after the box")
    # the Logging level window: rdcucm's radio buttons enabled with no
    # hosted NHI on legacy NT (lv_fill), level 2 checked and read back
    lvtitle = lambda r: any(k == "T" and t == NT_LEVEL_TITLE for k, t in r)
    stage("ntwin Logging level window set rdcucm 2", "NSW6.TXT", "ntwin-level",
          lambda r: lvtitle(r) and "level rdcucm 2 checked yes enabled yes" in lvlog and
          all(lvlog.count("level now %s %s" % (d, now)) == 1 and
              len([ln for ln in lvlog if ln.startswith("level now %s " % d)]) == 1 and
              any(k == "C" and t == now for k, t in r) for d, now in NT_LEVEL_NOW),
          "the Settings window's Logging level button; rdcucm's level 2 checked (rdcutree.rc IDD_LEVEL); "
          "each driver's own line: %s" % "; ".join("%s %r" % dn for dn in NT_LEVEL_NOW))
    lboxes = recs("NSW7.TXT")
    lmarks = [i for i, (k, _) in enumerate(lboxes or []) if k == "M"]
    lfirst = (lboxes or [])[lmarks[0] + 1:] if len(lmarks) == 1 else []
    ltext = " ".join(t for k, t in lfirst if k == "C")
    stage("ntwin Logging level restart question answered No", "NSW7.TXT", "ntwin-levelbox",
          lambda r: len(lmarks) == 1 and any(k == "T" and t == NT_LEVEL_TITLE for k, t in lfirst) and
          all(p in ltext for p in NT_LEVEL_BOX_PARTS) and "RdcUsbLogVerbosity set to" not in ltext and
          "box 1 answered %d" % IDNO in lvlog and "level boxes 1" in lvlog,
          "Set: lv_apply asks for rdcucm alone (the other two already hold the machine-wide value), lv_set "
          "writes RdcUsbCmLogVerbosity machine-wide and ends INST_EXIT_DONE, the restart question answered No; "
          "%d box(es)" % len(lmarks))
    add("ntwin window closed", missing(0) if "ntwin" not in codes or "NSWLOG.TXT" not in files else
        codes["ntwin"] == "0" and "settings closed" in log + lvlog and "level closed" in lvlog and
        "terminated" not in whole and not any(ln.endswith("not closed") or "post failed" in ln for ln in whole),
        "exit %s; %s" % (codes.get("ntwin", "missing"), "; ".join(ln for ln in whole if ln)[:300]))


def checks(system, leg, files, screens=(), host_tree=None, disk=False, debug="", sticks=1, replug=None,
           readonly=False, settings=False):
    """Files are bytes from this run's medium; screens are host observations
    (confirmed captures); host_tree is HOSTCTL's tree text before the Tree.
    Missing evidence is NOT READ until the runner claims completion (a DONE.TXT
    on the medium); after that, anything the run needs that is missing or
    malformed is a FAIL. A supplied but wrong answer is FAIL.

    DISK is the run with a hosted disk class driver (rdcumsc) installed beside
    the controller driver (task 19.3-R step d); DEBUG is the debug console's
    text (the drivers' own lines). In that run the runner also keeps the
    list before and after a removal, a second report and the handle readings.

    SETTINGS is the settings leg (task 12.12, NT 4.0): the runner's
    nt_settings steps after the list, read by the nt_*_rows checks.
    """
    out = []
    nt = system.startswith("nt")
    old_nt = system in ("nt31", "nt35")
    # the older NT's runs list only the report, except the run with a hosted disk driver
    report_only = old_nt and not disk

    def add(what, ok, detail=""):
        out.append((what, NOT_READ if ok is None else PASS if ok else FAIL, detail))

    def txt(name):
        return files.get(name, b"").decode("latin-1")

    codes = dict(re.findall(r"^([\w-]+) (-?\d+)\r?$", txt("EXITS.TXT"), re.M))
    lines = txt("EXITS.TXT").splitlines()
    known = ("report", "devices", "settings", "gui1", "gui2", "eject", "after", "eject-veto", "devices2", "report2",
             "replug") + tuple(EHCI_STEPS) + (tuple(NTSET_STEPS) if settings else ())
    # (a step name may hold a hyphen: the exit lines are read as "<name> <code>")
    # The runner's own step order (oldtree.c main): report, devices,
    # settings, then on the 95 leg the eject and its list, then the window
    # step(s). The log must be one of these or a start of one (a run that
    # is not done); a reversed, repeated or extra step is not the runner's.
    order = [ln.split()[0] for ln in lines if ln.split()]
    seq = ["report"] if report_only else ["report", "devices", "settings"]
    # Windows 95 without the hosted disk driver: the runner's settings steps
    # after the list (design record 0255)
    seq += EHCI_STEPS if not nt and not disk else []
    # the settings leg: oldtree.c nt_settings, after the list, before the window
    seq += NTSET_STEPS if settings and nt and not disk and not report_only else []
    tail = ["gui1", "gui2"] if system == "nt351" else ["gui1"]
    allowed = [seq + tail]
    if disk:
        offered = pick_stick(C.devices_list(files.get("DEVICES.TXT")), STICK)
        # the runner's disk_steps: the removal with a file open on the
        # stick (a refusal read), the list after it, then the removal with
        # nothing open, its list and the second report, then (after a removal
        # that ended 0 with the volume gone) the stick plugged in again and
        # its list; each only where the list before it offered the stick
        base = seq + ["eject-veto", "devices2"]
        plain = [seq + ["report2"] + tail]
        removal = [base + ["report2"] + tail, base + ["eject", "after", "report2"] + tail,
                   base + ["eject", "after", "report2", "replug"] + tail]
        if "DEVICES.TXT" not in files:
            allowed = plain + removal
        else:
            allowed = removal if offered and offered["stop"] else plain
    if not nt and not report_only:
        # the eject and its list belong to a run whose list offered the stick
        # (the runner's eject_stick), and only to such a run
        offered = pick_stick(C.devices_list(files.get("DEVICES.TXT")), STICK)
        withe = seq + ["eject", "after"] + tail
        if "DEVICES.TXT" not in files:
            allowed.append(withe)
        else:
            allowed = [withe] if offered and offered["stop"] else allowed
    in_order = any(order == a[:len(order)] for a in allowed)
    add("exit log format", None if "EXITS.TXT" not in files else
        in_order and bool(lines) and len(lines) == len(codes) and all(k in known for k in codes) and
        txt("EXITS.TXT").endswith("\r\n") and txt("EXITS.TXT").count("\n") == txt("EXITS.TXT").count("\r\n") and
        not (nt and not disk and ("eject" in codes or "after" in codes)), "one numeric exit per known step, each line ended with CR LF")
    steps = ("report",) if report_only else ("report", "devices", "settings") + (("report2",) if disk else ())
    gui = ("gui1", "gui2") if system == "nt351" else ("gui1",)
    mandatory = steps + gui + (("settings2", "settings3", "settings4") if not nt and not disk else ())
    # The runner's last words: "DONE <n>" with n the exit records it wrote.
    # A run that lost a record or a write says so, or the marker is not valid.
    # RUN.CMD (NT) and COLLECT.BAT (95) add RUNOK.TXT only when the runner's own exit status was 0.
    done = files.get("DONE.TXT")
    claims = done is not None

    def missing(ok):
        """An answer a finished run must hold: a FAIL once the runner has
        claimed completion, else not read."""
        return False if claims else None
    m = re.fullmatch(rb"DONE (\d{1,6})\r\n", done) if done is not None else None
    runok = files.get("RUNOK.TXT")
    exit_ok = (runok is not None and re.fullmatch(rb"RUNOK ?\r\n", runok) is not None)
    required = mandatory + (tuple(NTSET_STEPS) if settings else ())
    complete = bool(m) and int(m.group(1)) == len(lines) and all(s in codes for s in required) and exit_ok
    add("runner complete", None if done is None else complete,
        "DONE marker %r; %d exit records; all of %s needed; runner exit status %s" % (
            done[:30] if done else b"", len(lines), "/".join(required),
            "ok" if exit_ok else "not 0 or not written"))
    needed = ["REPORT.TXT"] + ([] if report_only else ["DEVICES.TXT", "SETTINGS.TXT"]) + [g.upper() + ".TXT" for g in gui]
    if disk:
        needed += ["REPORT2.TXT", "HANDLES.TXT", "INST2.TXT"]
    if settings:
        needed += list(NTSET_FILES)
    if claims:
        gone = [n for n in needed if n not in files]
        add("output files written", not gone, ("missing after DONE: " + ", ".join(gone)) if gone else "all present")
    for step in mandatory:
        # a finished run that lacks a mandatory record is a failure, not a gap
        add(step + " exit", None if step not in codes and done is None else
            codes.get(step) == "0", codes.get(step, "missing"))
    r = txt("REPORT.TXT")
    first = r.split("\r\n", 1)[0] if "\r\n" in r else r.split("\n", 1)[0]
    add("report written", None if "REPORT.TXT" not in files else
        re.fullmatch(r"RDC USB Tree [0-9]+(\.[0-9]+){1,3} - report", first) is not None,
        "the first line is the Tree's header, 'RDC USB Tree <version> - report'")
    if "REPORT.TXT" in files and claims:
        add("report complete", tree_report.complete(r),
            "the report's final line is its single complete end marker")
    sections = controller_sections(r)
    for ctl in O.LEGS[leg]["ctl"]:
        pci = O.CTL[ctl]["pci"]
        hits = [s for s in sections if s[0].upper().startswith(pci.upper())]
        ok = len(hits) == 1 and hits[0][1] == "rdcuehci"
        why = "" if ok else "%d section(s) for %s" % (len(hits), pci)
        if ok:
            why = hub_faults(hits[0][2])
            ok = not why
        add(ctl + " service and root hub", None if not r else ok, why or pci)
    if r:
        # the devices the leg's machine has, on the controller and port it gave them
        lacking = []
        for ctl, want in EXPECT.get(leg, {}).items():
            pci = O.CTL[ctl]["pci"]
            hits = [s for s in sections if s[0].upper().startswith(pci.upper())]
            found = root_devices(hits[0][2]) if len(hits) == 1 else {}
            lacking += ["%s port %d %s" % (ctl, port, vp) for port, vp in want if found.get(port) != vp]
        if leg in EXPECT:
            add("rig devices on their ports", not lacking,
                ("not found: " + "; ".join(lacking)) if lacking else "each device on its controller's root port")
        blocks = [b for s in sections for b in device_blocks(s[2])]
        bad = [b.splitlines()[0].strip() for b in blocks if not key_limit_stated(b) and not (disk and hosted_key(b))] if nt else []
        if nt:
            add("device blocks hold the NT driver-key limit", bool(blocks) and not bad,
                "0065 section 4, each device block; %d block(s)%s" % (len(blocks), "; without it: " + "; ".join(bad) if bad else ""))
    if nt:
        add("NT driver settings rows", None, "the host gives no driver keys; /setlevel is not run")
    if not report_only:
        s = txt("SETTINGS.TXT")
        if nt:
            # NT 3.1 to 4.0 list the machine-wide rows and rdcuehci's
            # (design record 0278; record 0065 section 4's empty list is
            # gone): every NT leg holds the list to that form
            faults = nt_list_faults(s) if "SETTINGS.TXT" in files else None
            rows = list(nt_rows(s))
        else:
            faults = settings_faults(s, nt) if "SETTINGS.TXT" in files else None
            rows = [ln for ln in joined_lines(s) if SETTINGS_ROW.match(ln)]
        add("settings list", None if faults is None else not faults, "%d settings%s" % (
            len(rows), "; " + faults if faults else ""))

        if settings:
            nt_step_rows(add, files, codes, claims, missing)
            nt_show_rows(add, files, claims, missing)
            nt_reg_rows(add, files, leg, claims, missing)
            nt_window_rows(add, files, codes, screens, claims, missing)

        if not nt and not disk:
            ready = all(n in files for n in EHCI_LISTS) and all(c in codes for c in ("setehci", "setback", "setfb"))
            ef = ehci_tab_faults([txt(n) for n in EHCI_LISTS], codes) if ready else None
            add("rdcuehci settings tab", missing(0) if ef is None else not ef,
                "design record 0255: four lists, every listed row once, two values as the INF wrote them, as set, as put back, the fallback's 0; set exit %s, put back exit %s, fallback set exit %s%s" % (
                    codes.get("setehci", "missing"), codes.get("setback", "missing"), codes.get("setfb", "missing"), "; " + ef if ef else ""))
            regs = tuple(r[0] for r in EHCI_REGS)
            omap = on_map(txt("ON.TXT"))[0] if "ON.TXT" in files else None
            rf = (("ON.TXT holds no map of the PCI controllers' driver keys" if not omap else
                   ehci_reg_faults([txt(n) for n in regs], len(O.LEGS[leg]["ctl"]), omap))
                  if all(n in files for n in regs) else None)
            if rf == "" and txt("REG0.TXT").strip() != "SEED 0":
                rf = "the machine-wide values were not seeded (REG0.TXT %r)" % txt("REG0.TXT")[:20]
            if rf == "" and txt("REGF.TXT").strip() != "FALLBACK 0":
                rf = "the fallback phase was not set up (REGF.TXT %r)" % txt("REGF.TXT")[:24]
            add("rdcuehci settings in the driver keys", missing(0) if rf is None else not rf,
                "design record 0255: the two values read from each rdcuehci controller's driver key apart from the Tree, "
                "before, after the set, after the put-back, in the fallback phase and after its set; a written value a DWORD; the machine-wide key as seeded (1 and 0), then the fallback's 0" +
                ("; " + rf if rf else ""))
            ready = all(n in files for n in ("ON.TXT", "REG5.TXT")) and (
                not on_map(txt("ON.TXT"))[1] or all(n in files for n in ("SETON.TXT", "REG6.TXT")))
            of = ehci_on_faults(txt("ON.TXT"), txt("REG5.TXT"), txt("REG6.TXT"), txt("SETON.TXT"),
                                codes.get("seton"), len(O.LEGS[leg]["ctl"])) if ready else None
            on = on_map(txt("ON.TXT"))[1]
            add("rdcuehci scoped write by the shared name", missing(0) if of is None else not of,
                "design record 0255: /set RdcUsbForceBulkOnly=1 /on one rdcuehci controller%s, taken as ehci:RdcUsbForceBulkOnly; "
                "its driver key 1, every other key and the machine-wide key as before; seton exit %s%s" % (
                    " (key %s)" % on.group(1) if on else "", codes.get("seton", "missing"), "; " + of if of else ""))
        d = files.get("DEVICES.TXT")
        lst = C.devices_list(d)
        dfaults = C.list_faults(lst, ("stop", "none")) + footer_faults(lst)
        add("devices format", None if d is None else not dfaults, "; ".join(dfaults))
        add("devices whole", (False if claims else None) if lst["incomplete"] and d is not None else None if d is None else True,
            "the Tree says the walk may be incomplete" if lst["incomplete"] else "")
        if disk:
            disk_rows(add, files, codes, lst, host_tree, debug, claims, missing, replug, readonly)
        else:
            stick = pick_stick(lst, STICK)
            # A stick no hosted driver started has no node the Tree can find (the
            # door gives no key, rdcuehci's PnpStarted is false). That is the
            # known limit only when the host's own tree shows the stick's node
            # (not the keyboard's) in the no-driver state; otherwise the stick is
            # missing and that fails.
            unhosted = stick is None and any(
                STICK.upper() in n[4].upper() and n[2] == "no-driver" for n in O.parse_tree(host_tree or ""))
            add("stick listed with removal reason", missing(0) if d is None or (stick is None and lst["incomplete"] and not unhosted) else None if unhosted else
                stick is not None and stick["stop"] is not None and (stick["stop"] or bool(stick["why"])),
                "the host tree shows the stick's own node with no driver; the Tree lists none (limit)" if unhosted else
                "no entry for the stick in the list and none in the host tree" if stick is None else "")
            if stick and not stick["stop"]:
                add("stick removal", None, "not offered: " + (stick["why"] or "reason missing"))
                if nt:
                    add("NT stick without hosted disk", "no disk on it" in (stick["why"] or ""),
                        "0065 section 5; this rig installs no disk class driver")
            elif stick and not nt:
                # the list offers the stick: its removal and the list after it are
                # then part of the run, and missing once the runner is done is a FAIL
                ident = txt("EJECT.ID")
                add("eject uses list id", missing(0) if not ident else ident == stick["id"], ident)
                add("eject exit", missing(0) if "eject" not in codes else codes["eject"] == "0", codes.get("eject", "missing"))
                after = files.get("AFTER.TXT")
                alist = C.devices_list(after)
                again = pick_stick(alist, STICK)
                if after is None:
                    add("stick after eject", missing(0), "AFTER.TXT missing")
                else:
                    add("stick after eject", missing(0) if alist["incomplete"] else
                        codes.get("after") == "0" and not (C.list_faults(alist, ("stop", "none")) + footer_faults(alist)) and
                        not [e for e in alist["entries"] if e.get("id") and STICK.upper() in e["id"].upper() and e["stop"]])
                add("eject confirmation screen", missing(0) if "eject" not in screens else True, "retained before Enter")
                ej = files.get("EJECT.TXT", b"")
                add("eject output written", (bool(re.search(rb"[A-Za-z]{3}", ej)) and b"\0" not in ej and
                                             re.match(rb"Windows has stopped [^\r\n]+[.]\r\n|[^\r\n]+ is stopped already: you can unplug it[.]\r\n", ej) is not None and
                                             not re.search(rb"(?i)cancel|nothing was stopped|not stopped|could not|not running", ej)) if claims or "EJECT.TXT" in files else None,
                    "the eject step's output file says Windows stopped the device (tr /eject), and holds no refusal or cancel")
            elif stick and nt:
                add("NT unexpected offered stick", False, "no disk class driver installed by this rig")
            if "EJECT.TXT" in files and not (stick and stick["stop"] and not nt):
                add("eject output only for an offered stick", False,
                    "EJECT.TXT is on the medium but the run's list did not offer the stick to a runner that ejects")
    for step in gui:
        add(step + " screen after 40 seconds", missing(0) if step not in screens else True,
            "screen retained (both captures on NT 3.1 and 3.5); window contents require a visual reading")
        # Captions are read across processes. The main window's own title
        # ("RDC USB Tree <version>") is the evidence; a message box's bare
        # "RDC USB Tree" is not. The retained screen is the visual reading.
        raw = files.get(step.upper() + ".TXT")
        if claims and step.upper() + ".TXT" in files and not raw:
            add(step + " captions written", False, "the caption file is empty")
        recs, formed = caption_records(raw) if raw else ([], True)
        if raw and not formed:
            add(step + " captions well formed", missing(0), "a caption record is cut or malformed after %d good record(s)" % len(recs))
        main = any(kind == "T" and MAIN_TITLE.fullmatch(text) for kind, text in recs)
        refused = any(REFUSAL in text or "needs Windows NT 3.51" in text for _, text in recs)
        ok = False if refused else (True if main and step in screens else (False if claims else None))
        shown = " | ".join(text for _, text in recs[:6])[:80]
        if old_nt:
            add("old NT window not refused", ok, "captions: " + shown + "; the window is a visual reading")
        else:
            add(step + " window contents", ok,
                ("main window caption read: " if ok else "read the retained screen; captions: ") + shown)
    rep = txt("REPORT.TXT")
    if nt and rep:
        secs = [x for x in controller_sections(rep) if any(x[0].upper().startswith(O.CTL[c]["pci"].upper()) for c in O.LEGS[leg]["ctl"])]
        part = tree_report.controller_part(rep)
        if part is None:
            ans = [driver_log_ok(lines) for _, _, lines in secs]
        else:
            entries = list(tree_report.controller_entries(part))
            hits = [[entry for instance, entry in entries if instance == pci.upper()] for pci, _, _ in secs]
            ans = [driver_log_ok(hit[0].splitlines(), unified=True) if len(hit) == 1 else (False, False)
                   for hit in hits]
        bad = [x[0] for x, a in zip(secs, ans) if not a[0]]
        add("driver log", bool(secs) and not bad and any(a[1] for a in ans),
            "each controller's rdcuehci log: the driver's own lines in one, the shared log named in the others" +
            ("; not in: " + ", ".join(bad) if bad else ""))
    else:
        add("driver log", None, "a separate reading of 0065 section 8")
    twins = identical_faults(rep) if nt and rep and disk else None
    seen = len([n for n in O.parse_tree(host_tree or "") if STICK.upper() in n[4].upper()])
    if disk and rep and twins is not None and twins[1] < max(sticks, seen) and max(sticks, seen) >= 2:
        add("identical devices listed apart", False, "the run has %d sticks (host tree %d) and the report shows %d" % (sticks, seen, twins[1]))
    elif twins is None or twins[1] < 2:
        add("identical devices listed apart", None, "needs two sticks with one device id (the run's --sticks 2)")
    else:
        add("identical devices listed apart", not twins[0],
            "; ".join(twins[0]) or "%d devices with one VID:PID, each with its own instance id and driver key in the report" % twins[1])
    for what in ("icon removal", "driver veto"):
        if what in [w for w, _, _ in out]:
            continue
        add(what, None, "the Tree offers no removal for the stick here" if disk and "EJECT.TXT" not in files and "VETO.TXT" not in files else "a separate reading of 0065 section 8")
    return settle(out, claims)


# Rows that stay NOT READ after the runner is done: what this rig cannot read
# on these systems (design record 0065, sections 4, 5 and 8), not missing evidence.
KNOWN_LIMITS = ("stick removal", "NT driver settings rows", "stick listed with removal reason", "identical devices listed apart",
                "driver log", "icon removal", "driver veto")


def settle(out, claims):
    """Once the runner has claimed completion, every row still NOT READ that
    is not one of the known limits is a FAIL: its evidence was required and is
    missing or unreadable."""
    if not claims:
        return out
    return [(w, FAIL if v == NOT_READ and w not in KNOWN_LIMITS and "REGEDIT" not in d else v, d)
            for w, v, d in out]
