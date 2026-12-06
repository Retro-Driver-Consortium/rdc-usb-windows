"""check-f6-oem.py - the checks of the F6 floppy's txtsetup.oem files
(src/wdm/txtsetup.oem, the 32-bit package, and src/wdm/txtsetup-amd64.oem,
the 64-bit one), for the two F6 issues xHCI98's txtsetup.oem fixed with a
"files from CD" option (xHCI98 docs/issues/10 and 16): text-mode Setup lays
down hidusb.sys and usbstor.sys for a USB keyboard, mouse or stick but not
the three files they import, usbd.sys, hidclass.sys and hidparse.sys, which
on Windows 2000 stops the first GUI-mode boot with STOP c000026c and on
32-bit XP leaves the USB keyboard dead at GUI-mode Setup's unsigned-driver
question. The import copies are carried on driver lines of a second disk
d2 (the floppy, once the user has copied the files from their own CD) and
declared Start 3 by [Config.*] sections, and the option that carries them
is the default.

    python -I scripts/check-f6-oem.py [--self-test]

Always:
  - src/wdm/txtsetup.oem: [Defaults] names RDCUXW2K, the option that
    carries the three import copies (usbd.sys, hidclass.sys, hidparse.sys)
    on disk d2 and usbstor.sys beside them (the 32-bit entry's addition for
    a first boot from a USB disk), with [Config.usbd], [Config.hidclass]
    and [Config.hidparse] each `value = "", Start, REG_DWORD, 3`; the other
    option, RDCUXHCI, carries none of them (the first entry keeps the
    limitation, as xHCI98's does).
  - src/wdm/txtsetup-amd64.oem: [Defaults] names RDCUXHCI, the only option;
    it carries none of the three imports and has none of the [Config.*]
    sections (XP x64 keeps the limitation, as xHCI98's does).

Exit 0 when every check passes; 1 otherwise, each failure on its own line.
Standard library only; the files are read as data, nothing in them run.
A tree with neither file passes with a note (a scratch tree of the checks'
own self-tests). --self-test runs the altered-copy cases alone.
"""

import os
import re
from pathlib import Path
import argparse
import runpy
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

OEM32 = os.path.join("src", "wdm", "txtsetup.oem")
OEM64 = os.path.join("src", "wdm", "txtsetup-amd64.oem")

IMPORTS = ("usbd.sys", "hidclass.sys", "hidparse.sys")
CONFIG_START = 'value = "", Start, REG_DWORD, 3'
# The (disk, service) each import copy and usbstor.sys must carry on its
# driver line: the exact triple, so a line that drops or changes the service
# key is a fault (setupldr refuses a driver line without a service key).
WANTED_DRIVERS = {
    "usbd.sys": ("d2", "usbd"),
    "hidclass.sys": ("d2", "hidclass"),
    "hidparse.sys": ("d2", "hidparse"),
    "usbstor.sys": ("d2", "usbstor"),
}


def read(path):
    """The file's text, or None when it is not in the tree (a scratch tree
    of the checks' own self-tests has no F6 files, so the check passes with
    a note rather than fault there)."""
    p = os.path.join(ROOT, path)
    if not os.path.isfile(p):
        return None
    with open(p, "rb") as f:
        return f.read().decode("ascii", "replace")


def strip_comment(line):
    """A line of a txtsetup.oem without its comment, trimmed: a semicolon
    outside a double-quoted string starts a comment that runs to the end of
    the line, and a line whose first character is '#' is a comment too (a
    rule of txtsetup.oem alone), as scripts/make-packages.ps1 reads it."""
    q = False
    for i, c in enumerate(line):
        if c == '"':
            q = not q
        elif c == ";" and not q:
            line = line[:i]
            break
    t = line.strip()
    if t.startswith("#"):
        return ""
    return t


def sections(text):
    """{section-name: [line, ...]} in file order, each line stripped of its
    comment and trimmed, blank lines left out; section names lower-cased."""
    out = {}
    cur = None
    for raw in text.splitlines():
        t = strip_comment(raw)
        if not t:
            continue
        m = re.match(r"^\[(.+)\]$", t)
        if m:
            cur = m.group(1).strip().lower()
            out.setdefault(cur, [])
        elif cur is not None:
            out[cur].append(t)
    return out


def scsi_options(s):
    """The F6 option names [scsi] lists, in order."""
    out = []
    for line in s.get("scsi", []):
        m = re.match(r"^([A-Za-z0-9_]+)\s*=", line)
        if m:
            out.append(m.group(1))
    return out


def driver_lines(s, option):
    """The [driver = disk, file, service] triples of [Files.scsi.<option>],
    the disk, file and service lower-cased; the directive is exactly
    `driver`, so a line that begins "driverfoo" is no driver line."""
    out = []
    for line in s.get("files.scsi.%s" % option.lower(), []):
        if "=" not in line:
            continue
        if line.split("=", 1)[0].strip().lower() != "driver":
            continue
        parts = [p.strip() for p in line.split("=", 1)[1].split(",")]
        if len(parts) >= 3:
            out.append((parts[0].lower(), parts[1].lower(), parts[2].lower()))
    return out


def import_copies(drivers):
    """Whether the three import copies are among the driver lines, each the
    exact (disk, file, service) triple it must carry, and usbstor.sys beside
    them."""
    by_file = {}
    for disk, f, svc in drivers:
        by_file.setdefault(f, (disk, svc))
    for f, want in WANTED_DRIVERS.items():
        if f not in by_file:
            return "no driver line for %s" % f
        if by_file[f] != want:
            return "%s is %s, not %s" % (f, by_file[f], want)
    return None


def disk_declarations(s):
    """{disk-name: (tag, directory)} of [Disks], each name, tag and directory
    lower-cased; a line whose form is not disk = "description", tag,
    directory is left out."""
    out = {}
    for line in s.get("disks", []):
        m = re.match(r'^([A-Za-z0-9_]+)\s*=\s*(.+)$', line)
        if not m:
            continue
        rest = m.group(2).strip()
        if not rest.startswith('"'):
            continue
        end = rest.find('"', 1)
        if end < 0:
            continue
        tail = rest[end + 1:].strip()
        if tail.startswith(","):
            tail = tail[1:].strip()
        parts = [p.strip() for p in tail.split(",")]
        if len(parts) >= 2:
            out[m.group(1).lower()] = (parts[0].lower(), parts[1].lower())
    return out


def disk_d2(s):
    """Whether [Disks] declares d2 with the tag usbd.sy_ (backslash-tagged)
    and the root directory (a lone backslash), so Setup finds the import
    copies on the floppy's root (issue 16's floppy-root tag arrangement)."""
    disks = disk_declarations(s)
    if "d2" not in disks:
        return "no disk d2 declared in [Disks]"
    tag, dirn = disks["d2"]
    if tag != "\\usbd.sy_":
        return "[Disks] d2's tag is %s, not \\usbd.sy_" % tag
    if dirn != "\\":
        return "[Disks] d2's directory is %s, not \\" % dirn
    return None


def config_declared(s):
    """The three [Config.*] sections, each exactly Start 3."""
    for f in IMPORTS:
        stem = f[:-4]  # usbd, hidclass, hidparse
        got = s.get("config.%s" % stem)
        if got is None:
            return "no [Config.%s] section" % stem
        if got != [CONFIG_START]:
            return "[Config.%s] is not %r: %s" % (stem, CONFIG_START, got)
    return None


def check_oem32(text):
    fails = []
    s = sections(text)
    opts = scsi_options(s)
    defaults = s.get("defaults", [])
    m = [re.match(r"^scsi\s*=\s*(\S+)$", d, re.I) for d in defaults]
    default = next((x.group(1) for x in m if x), None)
    if default is None:
        fails.append("txtsetup.oem: [Defaults] names no scsi option")
    elif default != "RDCUXW2K":
        fails.append("txtsetup.oem: the default option is %s, not RDCUXW2K, "
                     "the one with the import copies" % default)
    for want in ("RDCUXHCI", "RDCUXW2K"):
        if want not in opts:
            fails.append("txtsetup.oem: [scsi] lists no %s" % want)
    if opts and opts[0] != "RDCUXHCI":
        fails.append("txtsetup.oem: [scsi] does not list RDCUXHCI first: %s" % opts)
    w2k = driver_lines(s, "RDCUXW2K")
    bad = import_copies(w2k)
    if bad:
        fails.append("txtsetup.oem: [Files.scsi.RDCUXW2K] " + bad)
    bad = config_declared(s)
    if bad:
        fails.append("txtsetup.oem: " + bad)
    bad = disk_d2(s)
    if bad:
        fails.append("txtsetup.oem: " + bad)
    # The first entry keeps the limitation: none of the d2 imports there.
    for f in IMPORTS + ("usbstor.sys",):
        if any(d[1] == f for d in driver_lines(s, "RDCUXHCI")):
            fails.append("txtsetup.oem: [Files.scsi.RDCUXHCI] carries %s, but "
                         "the first entry must lack the import copies" % f)
    return fails


def check_oem64(text):
    fails = []
    s = sections(text)
    opts = scsi_options(s)
    defaults = s.get("defaults", [])
    m = [re.match(r"^scsi\s*=\s*(\S+)$", d, re.I) for d in defaults]
    default = next((x.group(1) for x in m if x), None)
    if default is None:
        fails.append("txtsetup-amd64.oem: [Defaults] names no scsi option")
    elif default != "RDCUXHCI":
        fails.append("txtsetup-amd64.oem: the default option is %s, not "
                     "RDCUXHCI" % default)
    if opts != ["RDCUXHCI"]:
        fails.append("txtsetup-amd64.oem: [scsi] is not RDCUXHCI alone: %s" % opts)
    # XP x64 keeps the limitation, as xHCI98's does: no import copies, no
    # [Config.*] sections.
    for f in IMPORTS + ("usbstor.sys",):
        if any(d[1] == f for d in driver_lines(s, "RDCUXHCI")):
            fails.append("txtsetup-amd64.oem: [Files.scsi.RDCUXHCI] carries %s, "
                         "but XP x64 must lack the import copies" % f)
    for f in IMPORTS:
        if s.get("config.%s" % f[:-4]) is not None:
            fails.append("txtsetup-amd64.oem: it has a [Config.%s] section, "
                         "but XP x64 must lack them" % f[:-4])
    return fails


def self_test(oem32, oem64):
    """Each check made to fail by an altered copy of its input. The copies
    are made on LF-normalised text, so a mutation spanning lines matches."""
    oem32 = oem32.replace("\r\n", "\n")
    oem64 = oem64.replace("\r\n", "\n")
    cases = [
        ("the default not the import-carrying option",
         check_oem32(oem32.replace("scsi = RDCUXW2K", "scsi = RDCUXHCI"))),
        ("an import copy dropped",
         check_oem32(oem32.replace("driver = d2, usbd.sys, usbd",
                                   "driver = d2, usbd0.sys, usbd"))),
        ("an import copy moved off d2",
         check_oem32(oem32.replace("driver = d2, hidclass.sys, hidclass",
                                   "driver = d1, hidclass.sys, hidclass"))),
        ("a Start declaration raised",
         check_oem32(oem32.replace('value = "", Start, REG_DWORD, 3',
                                   'value = "", Start, REG_DWORD, 4'))),
        ("a [Config.*] section removed",
         check_oem32(oem32.replace("[Config.usbd]\nvalue = \"\", Start, REG_DWORD, 3\n", ""))),
        ("usbstor.sys dropped",
         check_oem32(oem32.replace("driver = d2, usbstor.sys, usbstor",
                                   "driver = d2, usbstor0.sys, usbstor"))),
        ("the first entry given the imports",
         check_oem32(oem32.replace("dll    = d1, rdcuhlpr.sys",
                                   "dll    = d1, rdcuhlpr.sys\ndriver = d2, usbd.sys, usbd"))),
        ("an import copy's service key changed",
         check_oem32(oem32.replace("driver = d2, usbd.sys, usbd",
                                   "driver = d2, usbd.sys, usbd0"))),
        ("an import copy's service key empty",
         check_oem32(oem32.replace("driver = d2, hidclass.sys, hidclass",
                                   "driver = d2, hidclass.sys,"))),
        ("the disk d2 not declared",
         check_oem32(oem32.replace("d2 = ", "d3 = "))),
        ("disk d2's tag wrong",
         check_oem32(oem32.replace("\\usbd.sy_", "\\usbd0.sy_"))),
        ("disk d2's directory not the root",
         check_oem32(oem32.replace("\\usbd.sy_, \\", "\\usbd.sy_, \\subdir"))),
        ("the 64-bit default changed",
         check_oem64(oem64.replace("scsi = RDCUXHCI", "scsi = RDCUXW2K"))),
        ("the 64-bit entry given an import copy",
         check_oem64(oem64.replace("inf    = d1, rdcuxhci.inf",
                                   "inf    = d1, rdcuxhci.inf\ndriver = d2, usbd.sys, usbd"))),
        ("the 64-bit file given a [Config.usbd]",
         check_oem64(oem64.replace("[HardwareIds.scsi.RDCUXHCI]",
                                   "[Config.usbd]\nvalue = \"\", Start, REG_DWORD, 3\n[HardwareIds.scsi.RDCUXHCI]"))),
    ]
    bad = [n for n, f in cases if not f]
    good = check_oem32(oem32) + check_oem64(oem64)
    print("check-f6-oem self-test: %d altered copies, %d not caught; the tree's own inputs %s"
          % (len(cases), len(bad), "pass" if not good else "FAIL"))
    for n in bad:
        print("  not caught: %s" % n)
    return not bad and not good


def main(argv):
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--release-scope", choices=("full", "98-up", "noboot"), default="full")
    cli.add_argument("--package", type=Path)
    cli.add_argument("--self-test", action="store_true")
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
    oem32 = read(OEM32)
    oem64 = read(OEM64)
    if test:
        if oem32 is None or oem64 is None:
            print("check-f6-oem: --self-test needs %s and %s, and neither is "
                  "in the tree" % (OEM32, OEM64))
            return 1
        if not self_test(oem32, oem64):
            return 1
    if oem32 is None and oem64 is None:
        print("NOTE: check-f6-oem: no %s or %s in the tree, nothing checked"
              % (OEM32, OEM64))
        return 0
    fails = []
    if oem32 is not None:
        fails += check_oem32(oem32)
    else:
        print("NOTE: check-f6-oem: %s not in the tree, not checked" % OEM32)
    if oem64 is not None:
        fails += check_oem64(oem64)
    else:
        print("NOTE: check-f6-oem: %s not in the tree, not checked" % OEM64)
    for f in fails:
        print("FAIL: %s" % f)
    if fails:
        return 1
    print("OK: check-f6-oem: the 32-bit default carries the import copies and "
          "their Start declarations, the amd64 option excludes them")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
