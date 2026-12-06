"""check-ntboot.py - the checks of NT 3.1 to 4.0's driver disk under
rdc-winwdm (design record 0068, section 7; roadmap task 19.5).

    python -I scripts/check-ntboot.py [--built <folder>] [--winwdm <folder>]
                                      [--disk <folder>] [--self-test]

Always:
  - scripts/imports/rdcuboot.sys-x86.allow: every row's module and name
    exported by NT 3.1, 3.5, 3.51 and 4.0 SP1, by the columns "kernel NT 3.1"
    to "kernel NT 4.0 SP1" of docs/gap-analysis/usbnt-exports.csv;
  - src/ntboot/txtsetup.oem: disk d1 tagged by \\rdcuboot.tag; one scsi
    option whose files are wdmhost.sys first and rdcuboot.sys last, both
    driver lines on d1; [Config.wdmhost] the host's two wait values alone,
    those of src/ntboot/rdcukeys.h (question 1761); [Config.rdcuboot]
    RdcUsbLendKeyboard 1 and RdcUsbBootLateWaitS 300.
With --built (scripts/build-ntboot.ps1's -Out folder) and --winwdm (the
package's nt3-4\\ it was built from):
  - rdcuboot.sys's RCDATA resources: each carried file of nt3-4\\ under its
    stem in upper case, byte for byte, RDCUKEYS the folder's rdcukeys.txt,
    and nothing else; its imports all rows of the list;
  - rdcukeys.txt: every line of the piece's forms (rdcubtp.h), and the wait
    values its last key's.
With --disk (scripts/make-nt-setup-disk.ps1's folder): txtsetup.oem,
rdcuboot.tag and rdcuboot.sys as --built has them, and WDMHOST.SYS carrying
rdc-winwdm's provider name.
Both provider checks require the section holding the resource directory
to be non-discardable and nonpaged.

Exit 0 when every check passes; 1 otherwise, each failure on its own line.
Standard library only; the files are read as data, nothing in them run.
"""

import os
import re
import struct
import argparse
import runpy
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "scripts", "gap"))
import pe  # noqa: E402

CARRIED = ["rdcuxhci.sys", "rdcuehci.sys", "rdcuhdu.sys", "hidclass.sys", "rdcumsc.sys", "rdcuser.sys"]
DRIVERS = [("rdcuxhci", "rdcuxhcw.inf"), ("rdcuehci", "rdcuehcw.inf"),
           ("rdcuhdu", "rdcuhdu.inf"), ("rdcumsc", "rdcumscw.inf"), ("rdcuser", "rdcuserw.inf")]
KERNEL_COLS = ["kernel NT 3.1", "kernel NT 3.5", "kernel NT 3.51", "kernel NT 4.0 SP1"]
PROVIDER = "\\Device\\WdmHostImages".encode("utf-16-le")
IMAGE_SCN_MEM_DISCARDABLE = 0x02000000
IMAGE_SCN_MEM_NOT_PAGED = 0x08000000


def read(path, mode="rb"):
    with open(path, mode) as f:
        return f.read()


def allow_rows(text):
    rows = []
    for line in text.splitlines():
        t = line.strip()
        if not t or t.startswith("#"):
            continue
        rows.append(t.split()[0])
    return rows


def allowed_imports(text):
    return {(module.lower(), name) for module, _, name
            in (row.partition("!") for row in allow_rows(text))}


def check_allow(allow_text, csv_text):
    fails = []
    lines = csv_text.splitlines()
    head = lines[0].split(",")
    try:
        cols = [head.index(c) for c in KERNEL_COLS]
    except ValueError:
        return ["usbnt-exports.csv: the kernel columns are not in its header"]
    table = {}
    for line in lines[1:]:
        f = line.split(",")
        if len(f) == len(head):
            table[(f[0].lower(), f[1])] = [f[c] for c in cols]
    rows = allow_rows(allow_text)
    if not rows:
        fails.append("rdcuboot.sys-x86.allow: no row")
    for r in rows:
        if "!" not in r:
            fails.append("rdcuboot.sys-x86.allow: %s is not MODULE!NAME" % r)
            continue
        mod, name = r.split("!", 1)
        got = table.get((mod.lower(), name))
        if got is None:
            fails.append("rdcuboot.sys-x86.allow: %s is not in usbnt-exports.csv" % r)
        elif any(v != "yes" for v in got):
            missing = [KERNEL_COLS[i] for i, v in enumerate(got) if v != "yes"]
            fails.append("rdcuboot.sys-x86.allow: %s is not exported by %s" % (r, ", ".join(missing)))
    return fails


def sections(text):
    out = {}
    cur = None
    for line in text.splitlines():
        t = line.split(";", 1)[0].strip() if not line.strip().startswith(";") else ""
        if not t:
            continue
        m = re.match(r"^\[(.+)\]$", t)
        if m:
            cur = m.group(1).strip().lower()
            out.setdefault(cur, [])
        elif cur is not None:
            out[cur].append(t)
    return out


def waits(header_text):
    q = re.search(r"#define\s+RDCUK_QUIET_MS\s+(\d+)UL", header_text)
    w = re.search(r"#define\s+RDCUK_WAIT_MS\s+(\d+)UL", header_text)
    if not q or not w:
        return None
    return int(q.group(1)), int(w.group(1))


def check_oem(oem_text, header_text):
    fails = []
    s = sections(oem_text)
    wv = waits(header_text)
    disks = s.get("disks", [])
    if len(disks) != 1 or not re.fullmatch(r'd1\s*=\s*".*",\s*\\rdcuboot\.tag\s*,\s*\\', disks[0], re.I):
        fails.append("txtsetup.oem: no disk d1 tagged by \\rdcuboot.tag at the root")
    defaults = s.get("defaults", [])
    m = [re.match(r"^scsi\s*=\s*(\S+)$", d, re.I) for d in defaults]
    opt = next((x.group(1) for x in m if x), None)
    if len(defaults) != 1 or opt is None or opt.lower() != "rdcuwdm":
        fails.append("txtsetup.oem: [Defaults] must name rdcuwdm alone")
        return fails
    if len(s.get("scsi", [])) != 1 or not re.match(r"rdcuwdm\s*=", s["scsi"][0], re.I):
        fails.append("txtsetup.oem: [scsi] must offer rdcuwdm alone")
    if {name for name in s if name.startswith("files.scsi.")} != {"files.scsi.rdcuwdm"}:
        fails.append("txtsetup.oem: unexpected Setup file section")
    if any(re.match(r"catalog\s*=", row, re.I) for rows in s.values() for row in rows):
        fails.append("txtsetup.oem: the NT catalog belongs at the disk root, outside the OEM")
    files = s.get("files.scsi.%s" % opt.lower())
    if files is None:
        fails.append("txtsetup.oem: no [Files.scsi.%s]" % opt)
    else:
        drv = [re.split(r"\s*,\s*", f.split("=", 1)[1].strip()) for f in files
               if re.match(r"driver\s*=", f, re.I)]
        want = [["d1", "wdmhost.sys", "wdmhost"], ["d1", "rdcuboot.sys", "rdcuboot"]]
        if [[x.lower() for x in d] for d in drv] != want:
            fails.append("txtsetup.oem: the driver lines are not wdmhost.sys then rdcuboot.sys on d1: %s" % drv)
        # The NT format permits non-driver row types. Their files must
        # still be supplied on d1 by the disk inventory.
        for row in files:
            if not re.match(r"driver\s*=", row, re.I) and not re.fullmatch(
                    r"(?:inf|dll|hal|class|port|detect)\s*=\s*d1\s*,\s*(?:wdmhost|rdcuboot)\.sys(?:\s*,\s*\w+)?",
                    row, re.I):
                fails.append("txtsetup.oem: unsupported NT file row: %s" % row)
    if wv != (4000, 10000):
        fails.append("rdcukeys.h: the NT Setup waits must be 4000 and 10000 ms")
    else:
        want = ['value = "", BootQuietMs, REG_DWORD, %x' % wv[0], 'value = "", BootWaitMs, REG_DWORD, %x' % wv[1]]
        if s.get("config.wdmhost") != want:
            fails.append("txtsetup.oem: [Config.wdmhost] is not the two wait values of rdcukeys.h: %s"
                         % s.get("config.wdmhost"))
    if s.get("config.rdcuboot") != ["value = Parameters, RdcUsbLendKeyboard, REG_DWORD, 1",
                                    "value = Parameters, RdcUsbBootLateWaitS, REG_DWORD, 12c"]:
        fails.append("txtsetup.oem: [Config.rdcuboot] is not the piece's defaults: %s" % s.get("config.rdcuboot"))
    return fails


def check_reg(oem_text, reg_text):
    """src/ntboot/rdcuboot.reg's Parameters values are txtsetup.oem's
    [Config.rdcuboot], value for value."""
    want = []
    cur = None
    for line in reg_text.splitlines():
        t = line.strip()
        m = re.match(r"^\[(.+)\]$", t)
        if m:
            cur = m.group(1).lower()
            continue
        m = re.match(r'^"([^"]+)"=dword:([0-9a-fA-F]{8})$', t)
        if m and cur == "hkey_local_machine\\system\\currentcontrolset\\services\\rdcuboot\\parameters":
            want.append("value = Parameters, %s, REG_DWORD, %x" % (m.group(1), int(m.group(2), 16)))
    got = sections(oem_text).get("config.rdcuboot", [])
    if not want or got != want:
        return ["rdcuboot.reg's Parameters values %s are not txtsetup.oem's [Config.rdcuboot] %s" % (want, got)]
    return []


def check_resource_section(p):
    # The host reads these bytes after NT releases the initialization pages.
    opt_size = struct.unpack_from("<H", p.data, p.pe_off + 20)[0]
    table = p.pe_off + 24 + opt_size
    rva, size = p.dirs[2] if len(p.dirs) > 2 else (0, 0)
    for i, (name, va, span, _, _) in enumerate(p.sections):
        if rva and size and va <= rva and rva + size <= va + span:
            flags = struct.unpack_from("<I", p.data, table + i * 40 + 36)[0]
            fails = []
            if flags & IMAGE_SCN_MEM_DISCARDABLE:
                fails.append("rdcuboot.sys: resource section %s is discardable (0x%08x)" % (name, flags))
            if not flags & IMAGE_SCN_MEM_NOT_PAGED:
                fails.append("rdcuboot.sys: resource section %s is pageable (0x%08x)" % (name, flags))
            return fails
    return ["rdcuboot.sys: no section contains the resource directory"]


def resources(img):
    """The RCDATA resources of a PE32 image, {NAME: bytes}, read by the
    resource directory's three levels, with one language per name."""
    p = pe.Pe(img) if isinstance(img, str) else img
    d = p.data
    opt = p.pe_off + 24
    if struct.unpack_from("<H", d, opt)[0] != 0x10B:
        raise pe.PeError("not PE32")
    rva, size = struct.unpack_from("<II", d, opt + 96 + 16)
    if not rva:
        return {}
    base = p.rva2off(rva)
    if base is None or base + size > len(d):
        raise pe.PeError("RCDATA directory outside the image")

    def bound(off, length):
        if off + length > size:
            raise pe.PeError("RCDATA directory entry out of bounds")
        return base + off

    def entries(off):
        named, ids = struct.unpack_from("<HH", d, bound(off + 12, 4))
        bound(off + 16, (named + ids) * 8)
        for i in range(named + ids):
            key, val = struct.unpack_from("<II", d, base + off + 16 + i * 8)
            yield key, val

    out = {}
    for key, val in entries(0):
        if key != 10 or not (val & 0x80000000):
            continue
        for nkey, nval in entries(val & 0x7FFFFFFF):
            if not (nkey & 0x80000000) or not (nval & 0x80000000):
                raise pe.PeError("an RCDATA resource not named")
            name_off = nkey & 0x7FFFFFFF
            at = bound(name_off, 2)
            n = struct.unpack_from("<H", d, at)[0]
            bound(name_off + 2, n * 2)
            name = d[at + 2:at + 2 + n * 2].decode("utf-16-le")
            if not re.fullmatch(r"[A-Z0-9_]{1,8}", name) or name in out:
                raise pe.PeError("unexpected or duplicate RCDATA name: %s" % name)
            langs = list(entries(nval & 0x7FFFFFFF))
            if len(langs) != 1 or langs[0][1] & 0x80000000:
                raise pe.PeError("resource %s: expected one data entry" % name)
            drva, dsize = struct.unpack_from("<II", d, bound(langs[0][1], 16))
            o = p.rva2off(drva)
            if o is None or o < base or o + dsize > base + size:
                raise pe.PeError("resource %s: data outside the resource directory" % name)
            out[name] = d[o:o + dsize]
    return out


KEYLINE = re.compile(r"^(K .+|D \S+ [0-9a-fA-F]{1,8}|S \S+( .*)?|X \S+( .*)?|M \S+( .*)?|B \S+ ([0-9a-fA-F]{2})+)$")


def check_keys(text, wv, required=("rdcuxhci",), exact=False):
    fails = []
    lines = [l for l in text.split("\r\n") if l and not l.startswith(";")]
    for i, l in enumerate(lines):
        if not KEYLINE.match(l):
            fails.append("rdcukeys.txt: line %d is of no form the piece reads: %s" % (i + 1, l[:80]))
            break
    if wv is not None:
        tail = ["K WDMHOST", "D BootQuietMs %x" % wv[0], "D BootWaitMs %x" % wv[1]]
        if lines[-3:] != tail:
            fails.append("rdcukeys.txt: it does not end with the wait values %s" % tail)
    prefix = "K WDMHOST\\Drivers\\"
    if exact:
        hosted = {line[len(prefix):].split("\\", 1)[0] for line in lines
                  if line.startswith(prefix)}
        if hosted != set(required):
            fails.append("rdcukeys.txt: hosted keys differ from the Setup payload")
    for name in required:
        if prefix + name not in lines:
            fails.append("rdcukeys.txt: no key of %s" % name)
    return fails


def check_built(built, winwdm, allow_text, wv, carried=CARRIED):
    fails = []
    img = os.path.join(built, "rdcuboot.sys")
    keys = os.path.join(built, "rdcukeys.txt")
    for f in (img, keys):
        if not os.path.isfile(f):
            return ["%s is not there" % f]
    try:
        p = pe.Pe(img)
        fails += check_resource_section(p)
    except (pe.PeError, struct.error) as exc:
        return ["rdcuboot.sys: not a PE image (%s)" % exc]
    try:
        res = resources(p)
    except (pe.PeError, struct.error, TypeError, UnicodeError) as exc:
        return fails + ["rdcuboot.sys: malformed resource directory (%s)" % exc]
    try:
        imports = p.imports()
    except (pe.PeError, struct.error, TypeError, UnicodeError) as exc:
        return fails + ["rdcuboot.sys: malformed import directory (%s)" % exc]
    if p.machine != 0x14c or p.is_64():
        fails.append("rdcuboot.sys: the provider must be x86")
    want = {}
    for n in carried:
        f = os.path.join(winwdm, n)
        if os.path.isfile(f):
            want[os.path.splitext(n)[0].upper()] = read(f)
    want["RDCUKEYS"] = read(keys)
    for k in sorted(set(want) | set(res)):
        if k not in res:
            fails.append("rdcuboot.sys: no resource %s" % k)
        elif k not in want:
            fails.append("rdcuboot.sys: a resource %s it should not carry" % k)
        elif res[k] != want[k]:
            fails.append("rdcuboot.sys: resource %s is not the bytes of its file" % k)
    allowed = allowed_imports(allow_text)
    for mod, name in imports:
        if (mod.lower(), name) not in allowed:
            fails.append("rdcuboot.sys imports %s!%s, which its list does not hold" % (mod, name))
    required = [n for n, inf in DRIVERS if n + ".sys" in carried and os.path.isfile(os.path.join(winwdm, n + ".sys"))
                and os.path.isfile(os.path.join(winwdm, inf))]
    fails += check_keys(read(keys).decode("ascii"), wv, required, exact=carried != CARRIED)
    return fails


def check_disk(disk, built):
    fails = []
    names = {n.lower(): n for n in os.listdir(disk)}
    for n in ("txtsetup.oem", "rdcuboot.tag", "rdcuboot.sys", "wdmhost.sys"):
        if n not in names:
            fails.append("the disk holds no %s" % n)
    if fails:
        return fails
    oem = read(os.path.join(disk, names["txtsetup.oem"])).decode("ascii")
    header = read(os.path.join(ROOT, "src", "ntboot", "rdcukeys.h")).decode("ascii")
    fails += check_oem(oem, header)
    try:
        fails += check_resource_section(pe.Pe(os.path.join(disk, names["rdcuboot.sys"])))
    except (pe.PeError, struct.error) as exc:
        fails.append("rdcuboot.sys: not a PE image (%s)" % exc)
    if built:
        for n in ("txtsetup.oem", "rdcuboot.tag", "rdcuboot.sys"):
            if read(os.path.join(disk, names[n])) != read(os.path.join(built, n)):
                fails.append("the disk's %s is not the build's" % n)
    if PROVIDER not in read(os.path.join(disk, names["wdmhost.sys"])):
        fails.append("the disk's WDMHOST.SYS does not carry rdc-winwdm's provider name")
    return fails


def self_test_providers(allow_text, oem_text):
    # A PE32 with a full optional header, a discardable INIT before .rsrc,
    # the linker's discardable .reloc after it, and one named RCDATA entry
    # matching the staged key list.
    data = bytearray(0xa00)
    data[:2] = b"MZ"
    struct.pack_into("<I", data, 0x3c, 0x40)
    struct.pack_into("<4sHHIIIHH", data, 0x40, b"PE\0\0", 0x14c, 3, 0, 0, 0, 224, 0x102)
    opt = 0x58
    table = opt + 224
    resource_dir = opt + 96 + 2 * 8
    struct.pack_into("<H", data, opt, 0x10b)
    struct.pack_into("<I", data, opt + 92, 16)
    struct.pack_into("<II", data, resource_dir, 0x2000, 0x200)
    for i, (name, flags) in enumerate(((b"INIT", 0xe2000020), (b".rsrc", 0x48000040),
                                       (b".reloc", 0x42000040))):
        struct.pack_into("<8sIIII12xI", data, table + i * 40, name, 0x200,
                         0x1000 * (i + 1), 0x200, 0x200 * (i + 1), flags)
    struct.pack_into("<HHII", data, 0x40c, 0, 1, 10, 0x80000020)
    struct.pack_into("<HHII", data, 0x42c, 1, 0, 0x80000060, 0x80000040)
    struct.pack_into("<HHII", data, 0x44c, 0, 1, 1033, 0x80)
    struct.pack_into("<H", data, 0x460, 8)
    data[0x462:0x472] = "RDCUKEYS".encode("utf-16-le")
    keys = b"K WDMHOST\r\n"
    struct.pack_into("<II", data, 0x480, 0x20a0, len(keys))
    data[0x4a0:0x4a0 + len(keys)] = keys

    alterations = (
        (table + 40 + 36, 0x4a000040, "resource section .rsrc is discardable"),
        (table + 40 + 36, 0x40000040, "resource section .rsrc is pageable"),
        (resource_dir, 0x800, "no section contains the resource directory"),
    )
    cases = []
    with TemporaryDirectory() as work:
        folder = Path(work)
        image = folder / "rdcuboot.sys"
        (folder / "rdcukeys.txt").write_bytes(keys)
        (folder / "rdcuboot.tag").touch()
        (folder / "txtsetup.oem").write_bytes(oem_text.encode("ascii"))
        (folder / "WDMHOST.SYS").write_bytes(PROVIDER)

        for label, check in (
            ("built", lambda: check_built(folder, folder, allow_text, None)),
            ("disk", lambda: check_disk(folder, None)),
        ):
            image.write_bytes(data)
            good_faults = check()
            cases.append((label + " valid provider", not good_faults))
            for offset, value, diagnostic in alterations:
                altered = data[:]
                struct.pack_into("<I", altered, offset, value)
                image.write_bytes(altered)
                cases.append((label + " " + diagnostic, any(diagnostic in fault for fault in check())))
            for name, invalid in (("non-PE", b"not a PE file"), ("truncated PE", data[:table + 24])):
                image.write_bytes(invalid)
                cases.append((label + " " + name, any("not a PE image" in fault for fault in check())))
        malformed = data[:]
        struct.pack_into("<I", malformed, table + 40 + 36, 0x42000040)
        struct.pack_into("<I", malformed, 0x414, 0x800001ff)
        image.write_bytes(malformed)
        faults = check_built(folder, folder, allow_text, None)
        cases.append(("built malformed resource directory keeps section findings", faults == [
            "rdcuboot.sys: resource section .rsrc is discardable (0x42000040)",
            "rdcuboot.sys: resource section .rsrc is pageable (0x42000040)",
            "rdcuboot.sys: malformed resource directory (RCDATA directory entry out of bounds)",
        ]))
    return cases


def self_test(allow_text, csv_text, oem_text, header_text):
    """Each check made to fail by an altered copy of its input."""
    cases = [
        ("an import NT 3.1 lacks", check_allow(allow_text + "ntoskrnl.exe!IofCallDriver all\n", csv_text)),
        ("an import not in the table", check_allow(allow_text + "ntoskrnl.exe!NoSuchName all\n", csv_text)),
        ("no row", check_allow("# none\n", csv_text)),
        ("the old order with rdcuboot.sys first", check_oem(oem_text.replace("rdcuboot.sys, rdcuboot", "@X@")
                                               .replace("wdmhost.sys, wdmhost", "rdcuboot.sys, rdcuboot")
                                               .replace("@X@", "wdmhost.sys, wdmhost"), header_text)),
        ("a wait value changed", check_oem(oem_text.replace("REG_DWORD, fa0", "REG_DWORD, fa1"), header_text)),
        ("a key in [Config.wdmhost]", check_oem(oem_text.replace(
            "[Config.wdmhost]", "[Config.wdmhost]\nvalue = Drivers\\x, ImagePath, REG_SZ, \"x\""), header_text)),
        ("the tag changed", check_oem(oem_text.replace("\\rdcuboot.tag", "\\rdcuboot.sys"), header_text)),
        ("the setting off", check_oem(oem_text.replace("RdcUsbLendKeyboard, REG_DWORD, 1", "RdcUsbLendKeyboard, REG_DWORD, 0"),
                                      header_text)),
        ("a key line of no form", check_keys("K WDMHOST\\Drivers\\rdcuxhci\r\nQ x y\r\nK WDMHOST\r\nD BootQuietMs fa0\r\n"
                                             "D BootWaitMs 2710\r\n", (4000, 10000))),
        ("the setting not as the .reg file writes it", check_reg(oem_text.replace(
            "RdcUsbLendKeyboard, REG_DWORD, 1", "RdcUsbLendKeyboard, REG_DWORD, 0"),
            read(os.path.join(ROOT, "src", "ntboot", "rdcuboot.reg")).decode("ascii"))),
        ("late wait default changed", check_oem(oem_text.replace("REG_DWORD, 12c", "REG_DWORD, 12d"), header_text)),
        ("an optional key missing", check_keys("K WDMHOST\\Drivers\\rdcuxhci\r\n", None, ("rdcuser",))),
        ("a longer key is not the required key", check_keys("K WDMHOST\\Drivers\\rdcuserx\r\n", None, ("rdcuser",))),
        ("an extra hosted key in the Setup provider", check_keys(
            "K WDMHOST\\Drivers\\rdcuehci\r\nK WDMHOST\\Drivers\\rdcuser\\Parameters\r\n",
            None, ("rdcuehci",), exact=True)),
        ("a list without the waits", check_keys("K WDMHOST\\Drivers\\rdcuxhci\r\nD x 1\r\n", (4000, 10000))),
    ]
    providers = self_test_providers(allow_text, oem_text)
    bad = [n for n, f in cases if not f] + [n for n, passed in providers if not passed]
    good = check_allow(allow_text, csv_text) + check_oem(oem_text, header_text) + check_keys(
        "K WDMHOST\\Drivers\\rdcuxhci\r\nB Controller 01\r\nK WDMHOST\r\nD BootQuietMs fa0\r\nD BootWaitMs 2710\r\n",
        (4000, 10000))
    print("check-ntboot self-test: %d cases, %d failed; the tree's own inputs %s"
          % (len(cases) + len(providers), len(bad), "pass" if not good else "FAIL"))
    for n in bad:
        print("  failed: %s" % n)
    return not bad and not good


def main(argv):
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--release-scope", choices=("full", "98-up", "noboot"), default="full")
    cli.add_argument("--package", type=Path)
    cli.add_argument("--self-test", action="store_true")
    cli.add_argument("--built")
    cli.add_argument("--winwdm")
    cli.add_argument("--disk")
    args = cli.parse_args(argv[1:])
    if args.release_scope != "full":
        if args.package is None:
            cli.error(f"--release-scope {args.release_scope} requires --package")
        if args.self_test:
            cli.error(f"--self-test cannot be combined with --release-scope {args.release_scope} --package")
        verifier = runpy.run_path(str(Path(__file__).with_name("verify-downloads.py")))
        try:
            verifier["check_scoped_tree"](args.package, args.release_scope)
        except (ValueError, OSError) as error:
            print(f"FAIL: {error}")
            return 1
        print(f"OK: no USB boot payload under {args.release_scope}")
        return 0
    if args.package is not None:
        cli.error("--package requires --release-scope 98-up or noboot")
    test = args.self_test
    built, winwdm, disk = args.built, args.winwdm, args.disk
    if (built is None) != (winwdm is None) and disk is None:
        print("check-ntboot: --built and --winwdm go together")
        return 1
    allow_text = read(os.path.join(ROOT, "scripts", "imports", "rdcuboot.sys-x86.allow")).decode("ascii")
    csv_text = read(os.path.join(ROOT, "docs", "gap-analysis", "usbnt-exports.csv")).decode("ascii")
    oem_text = read(os.path.join(ROOT, "src", "ntboot", "txtsetup.oem")).decode("ascii")
    header_text = read(os.path.join(ROOT, "src", "ntboot", "rdcukeys.h")).decode("ascii")
    if test and not self_test(allow_text, csv_text, oem_text, header_text):
        return 1
    reg_text = read(os.path.join(ROOT, "src", "ntboot", "rdcuboot.reg")).decode("ascii")
    fails = check_allow(allow_text, csv_text) + check_oem(oem_text, header_text) + check_reg(oem_text, reg_text)
    if built is not None and winwdm is not None:
        fails += check_built(built, winwdm, allow_text, waits(header_text))
    if disk is not None:
        fails += check_disk(disk, built)
    for f in fails:
        print("FAIL: %s" % f)
    if fails:
        return 1
    print("OK: check-ntboot: the import list held to NT 3.1 to 4.0's kernels (%d rows), txtsetup.oem%s%s"
          % (len(allow_rows(allow_text)), ", the built piece's resources, imports and key list" if built else "",
             ", the disk" if disk else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
