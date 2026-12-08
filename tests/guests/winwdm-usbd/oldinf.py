"""The older systems' INF readings: what a package's INF is expected to do
and the pure checks of what a guest showed (run_oldinf.py drives the guests;
test_oldinf.py is the host test). Python 3, standard library only; no QEMU,
no guest.

Design record 0053, section 11 (the INFs rdcuxhcw.inf, rdcuehcw.inf and
rdcucmw.inf of the folders out\\pkg\\<flavour>\\95\\ and nt3-4\\, rdcucmw.inf in their cm\\ since
roadmap task 18.10), design record 0052,
section 9.2 and design record 0057, step 3. rdc-winwdm's HOSTCTL reads such an
INF on Windows NT 3.1 to 4.0 (its src/qa/hostctl.c: infIds, infModels,
infInstall, infValue, infAddReg, infFunction, importId, importInf); this
module repeats what that reading yields, in Python, so that a guest's
output can be held to it:

  - inf_import(): the hardware IDs of the undecorated models section, the
    install section HOSTCTL takes for each (.NTX86, then .NT, then the
    undecorated one), the HKR values of its AddReg sections, and the
    AddService flag that makes HOSTCTL write Function 1 or 0;
  - raw_scan_ids(): the IDs HOSTCTL takes from anywhere in the text, comments
    included, and hostctl_id_list(): the list "installed" prints;
  - the checks of an NT reading (nt_checks) and of a Windows 95 reading
    (w95_checks), each over the texts the guest made.

Each check answers (name, verdict, detail), the verdict "PASS", "FAIL" or
"NOT READ" (the evidence is not in the reading).
"""

import re

PASS, FAIL, NOT_READ = "PASS", "FAIL", "NOT READ"

# A device node behind a root hub: USB\VID_..., or an external hub this
# project's driver names with its own prefix (USB\RDCUEHCI_HUB&VID_...).
USB_DEV_ID = re.compile(r"USB\\(?:RDCU[A-Z0-9]+_HUB&)?VID_")

# ---------------------------------------------------------------- controllers

# What each leg's machine offers and what each older-systems INF is expected to
# start for it. 'pci' is the id Windows lists a controller under (a prefix of
# the id with its subsystem and revision), 'hub' the root hub id this
# project's driver makes under it (design record 0052, section 5.6).
CTL = {
    "xhci": dict(pci="PCI\\VEN_1B36&DEV_000D", hub="USB\\RDCUXHCI_ROOT_HUB", cls="PCI\\CC_0C0330"),
    "ehci": dict(pci="PCI\\VEN_8086&DEV_293A", hub="USB\\RDCUEHCI_ROOT_HUB", cls="PCI\\CC_0C0320"),
    "uhci1": dict(pci="PCI\\VEN_8086&DEV_2934", hub="USB\\RDCUUHCI_ROOT_HUB", cls="PCI\\CC_0C0300"),
    "uhci2": dict(pci="PCI\\VEN_8086&DEV_2935", hub="USB\\RDCUUHCI_ROOT_HUB", cls="PCI\\CC_0C0300"),
    "uhci3": dict(pci="PCI\\VEN_8086&DEV_2936", hub="USB\\RDCUUHCI_ROOT_HUB", cls="PCI\\CC_0C0300"),
    "piix3": dict(pci="PCI\\VEN_8086&DEV_7020", hub="USB\\RDCUUHCI_ROOT_HUB", cls="PCI\\CC_0C0300"),
    "ohci": dict(pci="PCI\\VEN_106B&DEV_003F", hub="USB\\RDCUOHCI_ROOT_HUB", cls="PCI\\CC_0C0310"),
}

ICH9_DEVICES = ["ich9-usb-ehci1,id=xh,addr=1d.7,multifunction=on",
                "ich9-usb-uhci1,masterbus=xh.0,firstport=0,addr=1d.0,multifunction=on",
                "ich9-usb-uhci2,masterbus=xh.0,firstport=2,addr=1d.1,multifunction=on",
                "ich9-usb-uhci3,masterbus=xh.0,firstport=4,addr=1d.2,multifunction=on"]

# leg name -> machine devices (QEMU -device values; a "-drive" entry is
# written "-drive:" + value), controllers started, devices that must be
# found behind a root hub, the INF a leg reads. 'kbd' is a full-speed
# keyboard, 'stick' a high-speed Bulk-Only stick (usb-storage on the EHCI).
LEGS = {
    "xhci": dict(devices=["qemu-xhci,id=xh,addr=0x5,p2=4,p3=0", "usb-kbd,id=kbd1,bus=xh.0,port=1,display=rdvga",
                          "-drive:if=none,id=st0,format=raw,file=@STICK@",
                          "usb-storage,id=stk1,drive=st0,bus=xh.0,port=2"],
                 ctl=["xhci"], behind={"xhci": ["kbd", "stick"]}, inf="rdcuxhcw.inf", service="rdcuxhci"),
    "ich9": dict(devices=ICH9_DEVICES + ["usb-kbd,id=kbd1,bus=xh.0,port=1,usb_version=1,display=rdvga",
                                          "-drive:if=none,id=st0,format=raw,file=@STICK@",
                                          "usb-storage,id=stk1,drive=st0,bus=xh.0,port=2"],
                 ctl=["ehci", "uhci1", "uhci2", "uhci3"], behind={"ehci": ["stick"], "uhci1": ["kbd"]},
                 inf="rdcuehcw.inf", service="rdcuehci"),
    "ohci": dict(devices=["pci-ohci,id=oh,addr=0x5", "usb-kbd,id=kbd1,bus=oh.0,port=1,display=rdvga"],
                 ctl=["ohci"], behind={"ohci": ["kbd"]}, inf="rdcuehcw.inf", service="rdcuehci",
                 outpackets=32),
    "uhci": dict(devices=["piix3-usb-uhci,id=uh,addr=0x5", "usb-kbd,id=kbd1,bus=uh.0,port=1,display=rdvga"],
                 ctl=["piix3"], behind={"piix3": ["kbd"]}, inf="rdcuehcw.inf", service="rdcuehci"),
}


# The standard VGA every machine of this rig has, with the id the legs'
# keyboards name (display=rdvga): a USB keyboard bound to the console would
# take the keys QMP's sendkey sends before its driver exists.
RDVGA_DEVICE = "VGA,id=rdvga,addr=0x2"


def with_rdvga(args):
    """QEMU's ARGS with "-vga std" replaced by "-vga none" and the device
    RDVGA_DEVICE; ARGS that already have it are returned as they are, and ARGS
    with neither are refused (ValueError)."""
    args = list(args)
    if RDVGA_DEVICE in args:
        return args
    for i in range(len(args) - 1):
        if args[i] == "-vga" and args[i + 1] == "std":
            return args[:i] + ["-vga", "none", "-device", RDVGA_DEVICE] + args[i + 2:]
    raise ValueError("no -vga std in the arguments")


def unbound_keyboards(leg):
    """The usb-kbd devices of LEG's machine not bound to the VGA's console."""
    return [d for d in LEGS[leg]["devices"]
            if d.startswith("usb-kbd") and "display=rdvga" not in d.split(",")]


def required_ids(leg):
    """The ids a leg's INF must list on a models line, taken from CTL and not
    from the INF: each controller's class id and each root hub id, each once,
    in the order the leg's controllers give them."""
    out = []
    for c in LEGS[leg]["ctl"]:
        for k in ("cls", "hub"):
            if CTL[c][k] not in out:
                out.append(CTL[c][k])
    return out


def model_checks(leg, inf_text):
    """[(name, verdict, detail)]: each id of required_ids(LEG) is on a models
    line of INF_TEXT, and the install section HOSTCTL takes for it has an
    AddService line naming the leg's service with flag 0x2 (Function 1). Held
    apart from what the INF itself lists, so an INF that lost a controller or
    root hub line fails here even where the other checks count from the INF."""
    spec = LEGS[leg]
    exp = inf_import(inf_text, spec["service"])
    res = []
    for ident in required_ids(leg):
        per = exp["per_id"].get(ident.upper())
        if per is None:
            res.append(("the INF's models list %s" % ident, FAIL, "no models line names it"))
            continue
        res.append(("the INF's models list %s" % ident, PASS, ""))
        res.append(("%s is installed with %s as its function (AddService flag 0x2)" % (ident, spec["service"]),
                    PASS if per["function"] == 1 else FAIL,
                    "Function %d" % per["function"]))
    return res


def inf_source_disks(inf):
    disks = {}
    for l in inf.section("SourceDisksNames") or []:
        if "=" in l:
            k, v = l.split("=", 1)
            f = inf.fields(v)
            disks[inf.expand(k).lower()] = f[3] if len(f) > 3 else ""
    srcfiles = {}
    for l in inf.section("SourceDisksFiles") or []:
        if "=" in l:
            k, v = l.split("=", 1)
            f = inf.fields(v)
            srcfiles[inf.expand(k).lower()] = (f[0].lower() if f else "", f[1] if len(f) > 1 else "")
    return disks, srcfiles


def inf_disk_problem(src, disks, srcfiles):
    """An empty string when the source belongs at the INF disk's root."""
    if src.lower() not in srcfiles:
        return "%s is not in [SourceDisksFiles]" % src
    disk, sub = srcfiles[src.lower()]
    if sub.strip("\\. "):
        return "%s is in the subfolder %s" % (src, sub)
    if disk not in disks:
        return "%s is on disk %s, which [SourceDisksNames] has not" % (src, disk)
    if disks[disk].strip("\\. "):
        return "disk %s's files are in the folder %s" % (disk, disks[disk])
    return ""


def w95_copy_sources(inf_text):
    """Source names for the undecorated Windows 95 model and class installs."""
    inf = Inf(inf_text)
    disks, srcfiles = inf_source_disks(inf)
    sources = {}
    installs = dict.fromkeys(["classinstall"] + [sec.lower() for sec, _ in models(inf)])
    for sec in installs:
        for line in inf.section(sec) or []:
            key, _, value = line.partition("=")
            if inf.expand(key).lower() != "copyfiles":
                continue
            for item in inf.fields(value):
                if item.startswith("@"):
                    entries = [[item[1:]]]
                else:
                    rows = inf.section(item)
                    if rows is None:
                        raise ValueError("[%s] CopyFiles names missing section [%s]" % (sec, item))
                    entries = [inf.fields(row) for row in rows]
                for entry in entries:
                    src = entry[1] if len(entry) > 1 and entry[1] else entry[0]
                    problem = inf_disk_problem(src, disks, srcfiles)
                    if problem:
                        raise ValueError(problem)
                    sources.setdefault(src.lower(), src)
    return list(sources.values())


def w95_copy_checks(leg, inf_text):
    """[(name, verdict, detail)]: what makes Windows 95 copy the image, read
    from the INF itself and not from a reading. For each controller class id
    of the leg the undecorated install section (the one Windows 95 runs) has
    a CopyFiles section with a line whose destination file is the image the
    INF's service names, whose [DestinationDirs] line (else DefaultDestDir)
    is dirid 10 with System32\\Drivers (the folder the 95 reading looks for
    the image in), and whose source file (the line's second field, else the
    destination's name) is the image itself, as the INF disk holds it: listed
    in [SourceDisksFiles] on a disk of [SourceDisksNames] with no subfolder
    on either."""
    inf = Inf(inf_text)
    name, image = inf_service(inf_text)
    if not image:
        return [("the INF names an image to copy", FAIL, "no AddService with flag 0x2")]
    res = []
    disks, srcfiles = inf_source_disks(inf)

    installs = dict((i, s) for s, i in models(inf))
    for cls_id in leg_cls_ids(leg):
        sec = installs.get(cls_id.upper())
        lst = inf.value(sec, "CopyFiles") if sec else None
        ok, detail = False, "no CopyFiles in [%s]" % sec
        for cf in (inf.fields(lst) if lst else []):
            if cf.startswith("@"):
                entries, dest = [[cf[1:]]], inf.value("DestinationDirs", "DefaultDestDir")
            else:
                entries = [inf.fields(l) for l in inf.section(cf) or []]
                dest = inf.value("DestinationDirs", cf) or inf.value("DestinationDirs", "DefaultDestDir")
            mine = [e for e in entries if e and e[0].lower() == image.lower()]
            if not mine:
                detail = "[%s] does not list %s" % (cf, image)
                continue
            d = inf.fields(dest) if dest else []
            if not (len(d) >= 2 and strtoul(d[0]) == 10 and
                    d[1].replace("/", "\\").strip("\\").lower() == "system32\\drivers"):
                detail = "[%s] to %s" % (cf, dest)
                continue
            src = mine[0][1] if len(mine[0]) > 1 and mine[0][1] else mine[0][0]
            why = (inf_disk_problem(src, disks, srcfiles) if src.lower() == image.lower()
                   else "its source is %s, not the image" % src)
            ok, detail = not why, why or "[%s] to %s" % (cf, dest)
            if ok:
                break
        res.append(("the install section of %s copies %s from the INF disk to SYSTEM32\\DRIVERS" % (cls_id, image),
                    PASS if ok else FAIL, detail))
    return res


def leg_cls_ids(leg):
    """The distinct controller class IDs a leg uses, in the order its
    controllers introduce them (the ICH9 set has EHCI and one UHCI id shared
    by its three UHCI controllers)."""
    out = []
    for c in LEGS[leg]["ctl"]:
        cls = CTL[c]["cls"]
        if cls not in out:
            out.append(cls)
    return out


# ---------------------------------------------------------------- INF reading

def strtoul(s, base=0):
    """C's strtoul(s, NULL, base): the digits it reads, 0 where none."""
    s = s.strip()
    m = re.match(r"(0[xX][0-9a-fA-F]*|0[0-7]*|[0-9]+)" if base == 0 else r"(0[xX])?[0-9a-fA-F]*", s)
    t = m.group(0) if m else ""
    if base == 16:
        t = re.sub(r"^0[xX]", "", t)
        return int(t, 16) if t else 0
    if t[:2].lower() == "0x":
        return int(t[2:], 16) if t[2:] else 0
    if t.startswith("0") and len(t) > 1:
        return int(re.match(r"[0-7]*", t).group(0) or "0", 8)
    return int(t) if t else 0


class Inf:
    """An INF as HOSTCTL's infLoad has it: a comment (a ';' outside quotes)
    cut, the ends of each line trimmed, empty lines gone."""

    def __init__(self, text):
        self.lines = []
        for raw in text.replace("\r\n", "\n").split("\n"):
            quoted, cut = False, len(raw)
            for i, ch in enumerate(raw):
                if ch == '"':
                    quoted = not quoted
                if ch == ";" and not quoted:
                    cut = i
                    break
            line = raw[:cut].rstrip(" \t\r").lstrip(" \t")
            if line:
                self.lines.append(line)
        self.sections = {}
        cur = None
        for line in self.lines:
            if line.startswith("["):
                end = line.find("]")
                cur = line[1:end].lower() if end > 0 else line[1:].lower()
                self.sections.setdefault(cur, [])
            elif cur is not None:
                self.sections[cur].append(line)
        # the names of the first section of that name (infSection takes the first)
        self.strings = {}
        for line in self.sections.get("strings", []):
            if "=" in line:
                k, v = line.split("=", 1)
                self.strings.setdefault(k.strip().lower(), v.strip().replace('"', ""))

    def section(self, name):
        return self.sections.get(name.lower())

    def expand(self, s):
        out, i = [], 0
        while i < len(s):
            if s[i] == '"':
                i += 1
                continue
            if s[i] == "%":
                j = s.find("%", i + 1)
                if j > i + 1 and s[i + 1:j].lower() in self.strings:
                    out.append(self.strings[s[i + 1:j].lower()])
                    i = j + 1
                    continue
            out.append(s[i])
            i += 1
        return "".join(out).strip(" \t")

    def fields(self, line):
        """infFields: split at commas outside quotes, each field expanded."""
        out, quoted, start = [], False, 0
        for i, ch in enumerate(line + ","):
            if ch == '"':
                quoted = not quoted
            if ch == "," and not quoted:
                out.append(self.expand(line[start:i]))
                start = i + 1
        return out

    def value(self, section, key):
        """infValue: the first 'key = value' of the section, expanded."""
        for line in self.section(section) or []:
            if "=" in line:
                k, v = line.split("=", 1)
                if self.expand(k).lower() == key.lower():
                    return self.expand(v)
        return None

    def install(self, base, suffix=""):
        """infInstall: the section HOSTCTL takes: .NTX86, .NT, then none."""
        for deco in (".NTX86", ".NT", ""):
            if self.section(base + deco + suffix) is not None:
                return base + deco + suffix
        return None


def add_reg(inf, lst, fields=6):
    """infAddReg over the AddReg list 'a,b': [(name, kind, value)] in the
    order written, one per HKR line of three fields or more (that is the
    count HOSTCTL prints), a value the way the host stores it: ('dword', n),
    ('binary', bytes), ('sz', text), ('multi', [text]) or 'delete'. FIELDS
    is how many fields of a line are read: HOSTCTL reads 6 (a binary value of
    at most two bytes); Windows 95's setup reads them all (None)."""
    out = []
    for sec in [f for f in inf.fields(lst)][:16]:
        for line in inf.section(sec) or []:
            f = inf.fields(line)[:fields] if fields else inf.fields(line)
            if len(f) < 3 or f[0].lower() != "hkr":
                continue
            flags = strtoul(f[3]) if len(f) > 3 and f[3] else 0
            sub, name = f[1], f[2]
            if flags & 4:
                out.append((sub, name, "delete", None))
            elif flags & 0x10001 == 0x10001:
                v = 0
                if len(f) == 5 and " " not in f[4]:
                    v = strtoul(f[4])
                for b in range(4, min(len(f), 8)):
                    v |= strtoul(f[b], 16) << (8 * (b - 4))
                if len(f) == 5:
                    v = strtoul(f[4])
                out.append((sub, name, "dword", v & 0xFFFFFFFF))
            elif flags & 1:
                data = bytes(strtoul(x, 16) & 0xFF for x in f[4:][:64])
                out.append((sub, name, "binary", data))
            elif flags & 0x10000:
                out.append((sub, name, "multi", f[4:]))
            else:
                out.append((sub, name, "sz", f[4] if len(f) > 4 else ""))
    return out


def models(inf):
    """infModels: [(install section, ID upper-cased)] of the undecorated
    models section each [Manufacturer] line names (the first field after '=')."""
    out = []
    for line in inf.section("Manufacturer") or []:
        if "=" not in line:
            continue
        name = inf.fields(line.split("=", 1)[1])[0]
        for m in inf.section(name) or []:
            if "=" not in m:
                continue
            f = inf.fields(m.split("=", 1)[1])
            for i in f[1:]:
                if i:
                    out.append((f[0], i.upper()))
    return out


def function_of(inf, install, name):
    """infFunction: 1 when an AddService line of the install section's
    .Services names NAME with flag 0x2, 0 when it names NAME without, -1 when
    no line does."""
    sec = inf.install(install, ".Services")
    function = -1
    for line in (inf.section(sec) if sec else []) or []:
        if "=" not in line:
            continue
        k, v = line.split("=", 1)
        if inf.expand(k).lower() != "addservice":
            continue
        f = inf.fields(v)[:3]
        if not f or f[0].lower() != name.lower():
            continue
        if len(f) > 1 and strtoul(f[1]) & 2:
            function = 1
        elif function < 0:
            function = 0
    return function


def inf_import(text, name):
    """What HOSTCTL's importInf makes of the INF for driver NAME:
    {'ids': [(id, install)], 'values': N (the count of the 'INF settings'
    line), 'function': {1: n, 0: n}, 'per_id': {id: {'driver': {name: (kind,
    value)}, 'function': 1|0|-1}}}. A later model line of an id replaces its
    values, as HOSTCTL's key is the id's (the count adds both)."""
    inf = Inf(text)
    ids, total = [], 0
    func = {1: 0, 0: 0}
    per = {}
    for install, ident in models(inf):
        ids.append((ident, install))
        sec = inf.install(install, "")
        vals = []
        if sec is not None:
            lst = inf.value(sec, "AddReg")
            if lst:
                vals = add_reg(inf, lst)
        # the .HW and .Interfaces parts count too (HOSTCTL writes them below
        # Hardware and Interfaces); the older systems' INFs have none, and a
        # reading that has one must say so
        hw = inf.install(install, ".HW")
        hw_vals = add_reg(inf, inf.value(hw, "AddReg")) if hw is not None and inf.value(hw, "AddReg") else []
        total += len(vals) + len(hw_vals)
        f = function_of(inf, install, name)
        if f >= 0:
            func[f] += 1
        per[ident] = dict(driver={n: (k, v) for s, n, k, v in vals if s == ""}, function=f, hardware=len(hw_vals))
    return dict(ids=ids, values=total, function=func, per_id=per)


NEXT_ID = re.compile(r"PCI\\VEN_|USB\\VID_|USB\\CLASS_")


def raw_scan_ids(text):
    """infIds: every PCI\\VEN_, USB\\VID_ or USB\\CLASS_ id spelled anywhere in
    the text, comments included, upper-cased, in order, each once."""
    out = []
    for line in text.replace("\r\n", "\n").split("\n"):
        line = line.upper()
        pos = 0
        while True:
            m = NEXT_ID.search(line, pos)
            if not m:
                break
            end = m.start()
            n = 0
            while end + n < len(line) and line[end + n] not in ",; \t\r\n" and n < 127:
                n += 1
            ident = line[end:end + n]
            if ident not in out:
                out.append(ident)
            pos = end + max(n, 1)
    return out


def hostctl_id_list(text):
    """The 'hardware ID' lines HOSTCTL prints after 'installed': the raw
    scan's ids, then the models' not already in it (infAllIds)."""
    out = raw_scan_ids(text)
    for _, ident in models(Inf(text)):
        if ident not in out:
            out.append(ident)
    return out


def inf_service(text):
    """The service NAME of the INF's first AddService with flag 0x2, and the
    image file its ServiceBinary names: (name, 'rdcuxhci.sys')."""
    inf = Inf(text)
    for sec, lines in inf.sections.items():
        for line in lines:
            if "=" not in line:
                continue
            k, v = line.split("=", 1)
            if k.strip().lower() == "addservice":
                f = inf.fields(v)
                if len(f) > 1 and strtoul(f[1]) & 2:
                    svc = inf.section(f[2]) if len(f) > 2 else None
                    binary = None
                    for l in svc or []:
                        if l.lower().startswith("servicebinary"):
                            binary = inf.fields(l.split("=", 1)[1])[0].replace("%12%\\", "").split("\\")[-1]
                    return f[0], binary or (f[0] + ".sys")
    return None, None


# ---------------------------------------------------------------- reading text

def parse_regfile(text):
    """REGEDIT4 text (as REGEDIT /E writes it on Windows NT 4.0 and Windows
    95): {key (upper-cased): {value name: ('dword', n) | ('binary', bytes) |
    ('sz', text) | ('expand', text) | ('multi', [text])}}, line continuations
    of hex values joined, the key's own value named '@'."""
    text = text.replace("\r\n", "\n").replace("\\\n", "")
    out, cur = {}, None
    for line in text.split("\n"):
        line = line.strip()
        if line.startswith("[") and line.endswith("]"):
            cur = out.setdefault(line[1:-1].upper(), {})
            continue
        m = re.match(r'^(?:"((?:[^"\\]|\\.)*)"|(@))=(.*)$', line)
        if not m or cur is None:
            continue
        name = "@" if m.group(2) else re.sub(r"\\(.)", r"\1", m.group(1))
        v = m.group(3)
        if v.startswith("dword:"):
            cur[name] = ("dword", int(v[6:], 16))
        elif v.startswith("hex(2):"):
            data = bytes(int(x, 16) for x in v[7:].replace(" ", "").split(",") if x)
            cur[name] = ("expand", decode_sz(data))
        elif v.startswith("hex(7):"):
            cur[name] = ("multi", decode_multi(bytes(int(x, 16) for x in v[7:].replace(" ", "").split(",") if x)))
        elif v.startswith("hex:"):
            cur[name] = ("binary", bytes(int(x, 16) for x in v[4:].replace(" ", "").split(",") if x))
        elif v.startswith('"'):
            cur[name] = ("sz", re.sub(r"\\(.)", r"\1", v.strip('"')))
    return out


def decode_sz(data):
    """A REG_SZ's hex bytes as text: REGEDIT writes such a value (hex(2)) as
    UTF-16LE, up to the first NUL."""
    return data.decode("utf-16-le", "replace").split("\0")[0]


def decode_multi(data):
    """A REG_MULTI_SZ's hex bytes (hex(7), UTF-16LE) as its strings, with no
    empty last one."""
    # NT 4.0's REGEDIT writes the bytes the host stored: HOSTCTL's HardwareIds
    # are ANSI there (one NUL between strings), NT 5 and later UTF-16LE.
    if len(data) > 1 and data[1] != 0:
        out = data.decode("latin-1").split("\0")
    else:
        out = data.decode("utf-16-le", "replace").split("\0")
    while out and not out[-1]:
        out.pop()
    return out


def reg_value(key, name):
    """The value NAME of a parse_regfile key, its name matched without regard
    to case (the registry's own rule): (kind, value) or None."""
    if not key:
        return None
    for n, v in key.items():
        if n.lower() == name.lower():
            return v
    return None


def host_id_key(ident):
    """HOSTCTL's registry key name of an id: the backslashes made '#'."""
    return ident.upper().replace("\\", "#")


HOST_KEY = "HKEY_LOCAL_MACHINE\\SYSTEM\\CURRENTCONTROLSET\\SERVICES\\WDMHOST"


def host_driver_key(name, ident=None, sub=None):
    k = "%s\\DRIVERS\\%s" % (HOST_KEY, name.upper())
    if ident:
        k += "\\ADDREG\\" + host_id_key(ident)
    if sub:
        k += "\\" + sub.upper()
    return k


def parse_tree(text):
    """HOSTCTL tree: [(indent, node, state, driver, id)], one per node line:
    '  2 started rdcuxhci USB\\RDCUXHCI_ROOT_HUB [0] \\Device\\RDCURH1'."""
    out = []
    for line in text.replace("\r\n", "\n").split("\n"):
        m = re.match(r"^( *)(\d+) (\S+) (\S+) (\S+)(.*)$", line)
        if m:
            out.append((len(m.group(1)), int(m.group(2)), m.group(3), m.group(4), m.group(5)))
    return out


def ohci_budget_check(log, nodes, want):
    """The OHCI OUT packet budget at every start of an OHCI controller node.
    The host logs "host: node N [NAME ]start device -> S" after the driver's
    start; the core logs "ohci: N ports, revision R" then, with a budget,
    "ohci: OUT transfers in parts of at most N packets" in that start
    (rdc-usb-core hcohci.c, OhciStartUp). Each successful start of a node
    the tree shows as an OHCI controller (the first start and the restart
    RUN.CMD asks) owns the log from that node's previous AddDevice, stop or
    start line up to its start line; that part holds at least one banner,
    as many budget lines as banners (a console may carry each line twice),
    and every budget line of the value WANT. NODES is parse_tree's list.
    Returns one (what, verdict, detail)."""
    what = "every OHCI start with the OUT packet budget %d (RdcUsbOhciOutPackets)" % want
    ctl = [n[1] for n in nodes if n[0] == 0 and n[4].upper().startswith(CTL["ohci"]["pci"])]
    if not ctl:
        return (what, FAIL, "no OHCI controller node in the tree")
    bound = re.compile(r"^host: node (\d+) .*?(AddDevice|start device|stop) -> (\S+)\r?$")
    lines = log.replace("\r\n", "\n").split("\n")
    since, starts = {}, []
    for i, ln in enumerate(lines):
        m = bound.match(ln)
        if not m or int(m.group(1)) not in ctl:
            continue
        node, kind, status = int(m.group(1)), m.group(2), m.group(3)
        if kind == "start device" and status == "0":
            part = "\n".join(lines[since.get(node, 0):i])
            banners = len(re.findall(r"ohci: \d+ ports, revision", part))
            budgets = re.findall(r"ohci: OUT transfers in parts of at most (\d+) packets$", part, re.M)
            starts.append((node, banners, budgets))
        since[node] = i + 1
    good = bool(starts) and all(b > 0 and len(g) == b and all(v == str(want) for v in g) for _, b, g in starts)
    return (what, PASS if good else FAIL,
            "; ".join("node %d start: %d banner(s), budget %s" % s for s in starts) or "no start of an OHCI node")


def tree_under(nodes, i):
    """The nodes below nodes[i]: those after it that are indented deeper, up
    to the next node at its depth or less."""
    out = []
    for n in nodes[i + 1:]:
        if n[0] <= nodes[i][0]:
            break
        out.append(n)
    return out


# ---------------------------------------------------------------- NT checks

def nt_checks(leg, inf_text, texts, system="nt40"):
    """The checks of an NT reading. LEG is a key of LEGS; INF_TEXT the INF
    given to HOSTCTL; TEXTS {'inst': INST.TXT, 'tree': TREE.TXT, 'log': the
    debug console, 'reg': {class id: registry export} of each distinct
    controller class id the leg uses (or None on a system with no export),
    'reg2': the export after RdcUsbOhciOutPackets was set (or None)}.
    Returns [(name, verdict, detail)]."""
    spec = LEGS[leg]
    name, image = inf_service(inf_text)
    exp = inf_import(inf_text, name) if name else None
    res = []

    def add(n, ok, d=""):
        res.append((n, PASS if ok else FAIL, d))

    def nr(n, d):
        res.append((n, NOT_READ, d))

    inst = texts.get("inst") or ""
    tree = texts.get("tree") or ""
    log = texts.get("log") or ""
    add("the INF names a service and an image", bool(name), "service %r image %r" % (name, image))
    if not name:
        return res
    add("the INF's service is the one the leg expects (%s)" % spec["service"], name == spec["service"], name)
    res.extend(model_checks(leg, inf_text))
    m = re.search(r"^INF settings: (\d+) value\(s\) for (\d+) hardware ID\(s\) of (\S+); Function 1 for (\d+), "
                  r"Function 0 for (\d+)", inst, re.M)
    if not m:
        res.append(("HOSTCTL printed the INF settings line", FAIL, "no 'INF settings:' line in INST.TXT"))
    else:
        want_ids = len(set(i for i, _ in exp["ids"]))
        res.append(("HOSTCTL printed the INF settings line", PASS, m.group(0)))
        add("values for %d hardware ID(s), as the INF's models give" % want_ids, int(m.group(2)) == want_ids,
            "printed %s" % m.group(2))
        add("%d value(s), as the INF's AddReg lines give" % exp["values"], int(m.group(1)) == exp["values"],
            "printed %s" % m.group(1))
        add("Function 1 for every id (every AddService of the image has flag 0x2)",
            int(m.group(4)) == exp["function"][1] == len(exp["ids"]) and int(m.group(5)) == 0,
            "printed 1 for %s, 0 for %s; INF gives %s" % (m.group(4), m.group(5), exp["function"]))
    add("HOSTCTL installed %s from the system folder" % name,
        re.search(r"^installed %s: \\SystemRoot\\System32\\drivers\\%s$" % (re.escape(name), re.escape(image)),
                  inst, re.M | re.I) is not None)
    printed = re.findall(r"^  hardware ID (\S+)$", inst, re.M)
    want = hostctl_id_list(inf_text)
    add("the HardwareIds list is the raw scan's ids and the models' (%d)" % len(want), printed == want,
        "printed %d" % len(printed))
    models_set = set(i for i, _ in exp["ids"])
    stray = [i for i in printed if i not in models_set]
    add("no id in the list that is not on a models line (the raw scan finds none)", not stray, ", ".join(stray[:5]))
    # registry values of each distinct controller class id the leg uses
    regs = texts.get("reg")
    for cls_id in leg_cls_ids(leg):
        key_ids = [i for i, _ in exp["ids"] if i == cls_id] or [i for i, _ in exp["ids"] if i.startswith(cls_id)]
        reg = regs.get(cls_id) if isinstance(regs, dict) else None
        if not key_ids:
            add("the INF has an id for %s" % cls_id, False, cls_id)
        elif reg is None:
            nr("the host's key of %s holds the .NT section's values" % cls_id,
               "no registry export (NT 3.51 and 3.1 have no REGEDIT /E)")
        else:
            want_vals = exp["per_id"][key_ids[0]]["driver"]
            got = parse_regfile(reg).get(host_driver_key(name, key_ids[0], "Driver"), {})
            missing = [n for n in want_vals if n not in got]
            wrong = [n for n in want_vals if n in got and got[n] != want_vals[n]]
            extra = [n for n in got if n not in want_vals]
            add("the host's key of %s holds the .NT section's %d value(s) exactly" % (key_ids[0], len(want_vals)),
                bool(want_vals) and not (missing or wrong or extra),
                "missing %s, different %s, extra %s" % (missing[:3], wrong[:3], extra[:3]))
            # the values the record names, held whether or not the INF has them
            for n, v in (("RdcUsbLogVerbosity", ("dword", 1)), ("RdcUsbResumeKeepBot", ("dword", 1))):
                if name == "rdcuxhci":
                    add("%s is %d" % (n, v[1]), got.get(n) == v, str(got.get(n)))
            if name == "rdcuehci" and cls_id == CTL["ohci"]["cls"]:
                n = "RdcUsbOhciOutPackets"
                want_n = spec.get("outpackets", 0)
                reg2 = texts.get("reg2")
                add("%s is 0 as installed" % n, got.get(n) == ("dword", 0), str(got.get(n)))
                if spec.get("outpackets"):
                    if reg2 is None:
                        nr("%s set to %d after the install is in the host's key" % (n, want_n), "no second export")
                    else:
                        g2 = parse_regfile(reg2).get(host_driver_key(name, key_ids[0], "Driver"), {})
                        add("%s set to %d after the install is in the host's key" % (n, want_n),
                            g2.get(n) == ("dword", want_n), str(g2.get(n)))
    # the host's start
    nodes = parse_tree(tree)
    for c in spec["ctl"]:
        ctl = CTL[c]
        idx = [i for i, n in enumerate(nodes) if n[0] == 0 and n[4].upper().startswith(ctl["pci"]) ]
        ok = bool(idx) and nodes[idx[0]][2] == "started" and nodes[idx[0]][3] == name
        add("the controller %s started by %s" % (ctl["pci"], name), ok,
            str(nodes[idx[0]] if idx else "no node"))
        if not idx:
            continue
        below = tree_under(nodes, idx[0])
        hubs = [(j, n) for j, n in enumerate(below) if n[4].upper() == ctl["hub"]]
        add("its root hub %s hosted by the same image (%s) as this project's id" % (ctl["hub"], name),
            bool(hubs) and hubs[0][1][2] == "started" and hubs[0][1][3] == name,
            str(hubs[0][1] if hubs else "no node"))
        # each device of the leg behind the root hub has a node of its own:
        # the k-th one wants k + 1 device nodes there (USB_DEV_ID)
        for k, what in enumerate(spec["behind"].get(c, [])):
            if not hubs:
                add("a %s behind %s given its node" % (what, ctl["hub"]), False, "no root hub")
                continue
            dev = [n for n in below[hubs[0][0] + 1:] if n[0] > hubs[0][1][0] and USB_DEV_ID.match(n[4].upper())]
            add("a device (%s) behind %s given its node" % (what, ctl["hub"]), len(dev) > k,
                str(dev[k] if len(dev) > k else "%d USB\\VID_ node(s) under the root hub" % len(dev)))
    # the controllers matched, DriverEntry, no failure
    add("%s DriverEntry returned 0" % name, re.search(r"^host: %s DriverEntry -> 0$" % name, log, re.M) is not None)
    order = re.findall(r"^host: %s matches PCI (\d+:[0-9a-f]+\.\d+)" % name, log, re.M)
    add("the host matched %d controller(s) to %s" % (len(spec["ctl"]), name), len(order) == len(spec["ctl"]),
        "matched %s" % order)
    # the leg's OUT packet budget in force at the controller's start, on every
    # system (NT 4.0 by SETPKT.REG, the older ones by the floppy's INF):
    # without it QEMU's OHCI stops the controller at the first write of more
    # than 33 packets (rdc-usb-core record 0009)
    if spec.get("outpackets"):
        res.append(ohci_budget_check(log, parse_tree(tree), spec["outpackets"]))
    # the host writes "node N function NAME", "node N upper filter NAME" or
    # "node N NAME" before AddDevice, and "node N (raw)" or "node N NAME"
    # before start device: the rest of the line is read, not one word of it
    add("no node's AddDevice or start failed",
        re.search(r"^host: node \d+ .*?(AddDevice|start device) -> (?!0$)", log, re.M) is None)
    if len(order) > 1:
        res.append(("the start order of the controllers (a reading, not a check)", PASS, "PCI address order %s" % order))
    # RUN.CMD's HOSTCTL restart 0 and eject 0: the first controller stopped,
    # started again and removed; the host's log has one stop and one remove of
    # node 0, each answered 0, and the remove after the stop, so a later or
    # interleaved failure is not hidden by an earlier success
    stops = re.findall(r"^host: node 0 stop -> (\S+)$", log, re.M)
    removes = re.findall(r"^host: node 0 remove -> (\S+)$", log, re.M)
    add("the first controller (node 0) stopped and removed by HOSTCTL, the host's log saying 0 for each, "
        "the remove after the stop",
        stops == ["0"] and removes == ["0"] and
        log.index("host: node 0 stop ->") < log.index("host: node 0 remove ->"))
    return res


def verdict(res):
    """'PASS' when no check failed and none was not read; 'FAIL' when one
    failed; 'NOT READ' otherwise."""
    if any(v == FAIL for _, v, _ in res):
        return FAIL
    if any(v == NOT_READ for _, v, _ in res):
        return NOT_READ
    return PASS


# ---------------------------------------------------------------- Windows 95 checks

# The keys the collector exports (run_oldinf.py COLLECT.BAT): the class the
# INF installs into, and the two enumerators' branches, never a branch that
# holds a product key (README.md, "What the guests may read from the registry").
CLASS_KEY = "HKEY_LOCAL_MACHINE\\SYSTEM\\CURRENTCONTROLSET\\SERVICES\\CLASS\\USB"
ENUM_KEY = "HKEY_LOCAL_MACHINE\\ENUM\\"


VXD_KEY_END = "\\VXD\\WDMKIT"
VXD_PATH = "c:\\windows\\winwdm\\winwdm.386"


def import_evidence(serial):
    """(True, what) when the first start from the disk's serial text (COM1)
    shows the SETUP.REG import took effect: the import's start and end lines,
    WDMKIT's key read back with StaticVxD naming WINWDM.386 under
    C:\\WINDOWS\\WINWDM, and no refusal of the DOS version; (False, why)
    otherwise. Only the read-back of the registry counts, not that a command
    ran."""
    if serial is None:
        return False, "no serial text"
    if re.search(r"Incorrect MS-DOS version", serial, re.I):
        return False, "REGEDIT refused the DOS version"
    if not re.search(r"^RD REG import\s*$", serial, re.M):
        return False, "no import start line"
    m = re.search(r"^RD LOG-BEGIN 0-reg-wdmkit\s*$(.*?)^RD LOG-END 0-reg-wdmkit\s*$", serial, re.M | re.S)
    if not m:
        return False, "no read-back of WDMKIT's key"
    vals = parse_regfile(m.group(1))
    v = None
    for k, kv in vals.items():
        if k.endswith(VXD_KEY_END):
            v = reg_value(kv, "StaticVxD")
    if v is None or v[0] != "sz" or v[1].lower() != VXD_PATH:
        return False, "WDMKIT's StaticVxD read back as %s" % (v,)
    if not re.search(r"^RD REG end\s*$", serial, re.M):
        return False, "no import end line"
    return True, "StaticVxD read back"


def w95_values(inf_text, ident):
    """The values a Windows 95 installation writes into the device's software
    key for IDENT: the HKR lines of the undecorated install section's AddReg
    lists (Windows 95 reads no .NT decoration), {name: (kind, value)}."""
    inf = Inf(inf_text)
    for install, i in models(inf):
        if i != ident.upper():
            continue
        lst = inf.value(install, "AddReg")
        vals = add_reg(inf, lst, None) if lst else []
        return {n: (k, v) for s, n, k, v in vals if s == ""}
    return {}


def instances(reg, branch):
    """The keys of one enumerator branch: [(instance name, {values})] for
    BRANCH (upper case), the branch itself not counted."""
    pre = ENUM_KEY + branch.upper() + "\\"
    return [(k[len(pre):], v) for k, v in reg.items() if k.startswith(pre) and "\\" not in k[len(pre):]]


def class_subkey(reg, instance):
    """The class key's subkey an Enum devnode's 'Driver' value names ('USB\\0001'
    -> Services\\Class\\USB\\0001), or None."""
    if not instance:
        return None
    driver = reg_value(instance, "Driver")
    if not driver or driver[0] != "sz":
        return None
    driver = driver[1]
    if "\\" in driver:
        driver = driver.split("\\")[-1]
    return reg.get(CLASS_KEY + "\\" + driver.upper())


def w95_checks(leg, inf_text, texts, system="osr2"):
    """The checks of a Windows 95 reading (the controller started by
    WINWDM.386 after the wizard installed the INF). TEXTS {'log': the debug
    console of the wizard's start, 'class': the REGEDIT export of
    Services\\Class\\USB, 'enum_pci' and 'enum_usb': the exports of
    Enum\\PCI and Enum\\USB, 'drivers': the DIR listing of
    SYSTEM32\\DRIVERS (any of the last four None when the collector did not
    run)}. Returns [(name, verdict, detail)]."""
    spec = LEGS[leg]
    log = texts.get("log") or ""
    name, image = inf_service(inf_text)
    res = []

    def add(n, ok, d=""):
        res.append((n, PASS if ok else FAIL, d))

    def nr(n, d):
        res.append((n, NOT_READ, d))

    add("the INF's service is the one the leg expects (%s)" % spec["service"], name == spec["service"], str(name))
    res.extend(model_checks(leg, inf_text))
    res.extend(w95_copy_checks(leg, inf_text))
    serial = texts.get("serial")
    if serial is None:
        nr("the SETUP.REG import read back before Windows", "no serial text of the wizard's start")
    else:
        ok, why = import_evidence(serial)
        add("the SETUP.REG import read back before Windows (WDMKIT's StaticVxD)", ok, why)
    add("WINWDM.386 loaded: WINWDM: stage 2 started", re.search(r"^WINWDM: stage 2 started", log, re.M) is not None)
    for c in spec["ctl"]:
        x = re.escape(CTL[c]["pci"] + "\\")
        add("the controller %s started: START_DEVICE 00000000" % CTL[c]["pci"],
            re.search(r"^WINWDM PnP: %s[^:]*: START_DEVICE 00000000" % x, log, re.M) is not None)
    if image:
        # WINWDM.386 says where it loads a hosted driver from ("WINWDM PnP: loading <path>"); an older build said it
        # as a library's read ("WINWDM loader: library <name> read from <path>"): either names the folder
        path = r"C:\\WINDOWS\\SYSTEM32\\DRIVERS\\%s" % re.escape(image)
        add("the image %s was read from SYSTEM32\\DRIVERS" % image,
            re.search(r"^(WINWDM PnP: loading %s|WINWDM loader: library %s read from %s)\r?$"
                      % (path, re.escape(image), path), log, re.M | re.I) is not None)
    cls = texts.get("class")
    enum_pci = texts.get("enum_pci")
    enum_usb = texts.get("enum_usb")
    drivers = texts.get("drivers")
    if cls is not None:
        key = cls.get(CLASS_KEY)
        if key is None:
            add("the USB class key is there", False, "no Services\\Class\\USB in the export")
        else:
            got = reg_value(key, "@")
            want = Inf(inf_text).strings.get("classname")
            if system == "rtm":
                add("the class key the INF made is named %r" % want, got is not None and got[0] == "sz" and
                    got[1].lower() == (want or "").lower(), str(got))
            else:
                add("the USB class key is there with a name", got is not None and got[0] == "sz" and bool(got[1]),
                    str(got))
    else:
        nr("the USB class key is there", "no registry export: the collector did not run")
    if enum_pci is not None and cls is not None and image:
        for c in spec["ctl"]:
            ctl = CTL[c]
            found = []
            for inst, vals in instances(enum_pci, ctl["pci"]):
                sub = class_subkey(cls, vals)
                if sub is not None and reg_value(sub, "NTMPDriver") == ("sz", image):
                    found.append((inst, sub))
            add("the controller %s is installed by *WDMKIT with %s (its software key)" % (ctl["pci"], image),
                bool(found) and reg_value(found[0][1], "DevLoader") == ("sz", "*WDMKIT"),
                "instances %s" % [i for i, _ in found] if found else "no Enum\\%s instance with that driver"
                % ctl["pci"])
            want_vals = w95_values(inf_text, ctl["cls"])
            for inst, sub in found:
                missing = [n for n in want_vals if reg_value(sub, n) is None]
                wrong = [n for n in want_vals if reg_value(sub, n) is not None and reg_value(sub, n) != want_vals[n]]
                add("the software key of %s holds the INF's %d undecorated value(s)" % (ctl["pci"], len(want_vals)),
                    bool(want_vals) and not (missing or wrong),
                    "instance %s: missing %s, different %s" % (inst, missing[:4], wrong[:4]))
                if image.lower() == "rdcuxhci.sys":
                    # the value the record names, held whether or not the INF has it
                    # Windows 95's setup has no DWORD type: its sections write the value as 4 bytes of
                    # REG_BINARY, little-endian, which the drivers take as the DWORD
                    add("the software key of %s has RdcUsbLogVerbosity 1" % ctl["pci"],
                        reg_value(sub, "RdcUsbLogVerbosity") in (("dword", 1), ("binary", b"\x01\x00\x00\x00")),
                        "instance %s: %s" % (inst, reg_value(sub, "RdcUsbLogVerbosity")))
    else:
        nr("each controller's software key is *WDMKIT's with the image", "no registry export: the collector did not run")
    if enum_usb is not None and cls is not None and image:
        used = set()
        for c in spec["ctl"]:
            hub = CTL[c]["hub"]
            ok = False
            detail = "no Enum\\%s instance with that driver" % hub
            for inst, vals in instances(enum_usb, hub):
                if (hub, inst) in used:
                    continue
                sub = class_subkey(cls, vals)
                if sub is not None and reg_value(sub, "NTMPDriver") == ("sz", image):
                    ok = reg_value(sub, "DevLoader") == ("sz", "*WDMKIT")
                    detail = "instance %s" % inst
                    if ok:
                        used.add((hub, inst))
                        break
            add("the root hub %s is a devnode installed by *WDMKIT with %s" % (hub, image), ok, detail)
    else:
        nr("each controller's root hub devnode is installed by *WDMKIT", "no registry export: the collector did not run")
    if drivers is not None and image:
        add("%s is in the SYSTEM32\\DRIVERS listing" % image,
            re.search(r"^\s*%s\s*$" % re.escape(image), drivers, re.M | re.I) is not None, drivers.strip()[:200])
    else:
        nr("%s is in the SYSTEM32\\DRIVERS listing" % image, "no DIR listing: the collector did not run")
    return res
