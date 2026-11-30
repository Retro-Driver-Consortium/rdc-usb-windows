"""The checks of a Thunderbolt and USB4 reading of the installer (README.md,
"The Thunderbolt and USB4 readings"; design record 0002, section 9.4;
design record 0032, section 11.3), read on the host from what the guest
sent: its COM1 lines and its logs by name. Used by inst_run.py --tb
(Windows 2000 to 10, guest/TLEG.CMD, lines "R ...") and tb_9x.py (Windows
98 SE and ME, guest/TLEG9.BAT, lines "E0 ..."). Pure: no guest, no file.
Python 3, standard library only.

  checks(lines, logs, mode, family, tbnet=False)

mode is 'pkg' (the package check: the whole package by /list, then a
copy without XHCIPFW's file, one without the mark service's program and
one without the connection manager, each run as an install) or 'install'
(the install with /thunderbolt, a cold start, the same install again, the
uninstall, a restart); family 'nt' or '9x'; tbnet adds /tbnet to the
install and the two /list runs of E2 before it. E4 reads RDCUPFW.VXD's
values in the cold start's reading; E5 the mark service's image, marks,
log and -selftest at the cold start and its keys after the uninstall; E6
the bus driver's rows at the cold start and after the update; E7 what
/list names, in both modes, and the helper the local copy keeps once.

What each check expects is the installer's own source: the refusals of
src/installer/rdcu_inst_parts.c, the lines of rdcu_inst_eng.c's
tb_question, pfw_question, net_question, the staging of an INF, mk_install
and mk_end_of_run, and the systems of inst_pfw_sys and inst_mk_system in
rdcu_inst_core.c.

Returns a list of [name, ok, detail]; ok is True, False, or None where the
reading has nothing to judge (a phase not reached, a log not sent), which
a verdict counts as not passed.
"""

import re

# The emulator's tunnel ports rdcucmf.inf has a model line for: QEMU's
# pci-bridge (inst_run.py --tb adds one) and pcie-root-port.
BRIDGE = ('PCI\\VEN_1B36&DEV_0001', 'PCI\\VEN_1B36&DEV_000C')

REFUSE_PFW = ("Cannot continue: The Thunderbolt / USB4 driver's PCI-port filter is missing; "
              "unzip this release's package again: ")
REFUSE_MARK = ("Cannot continue: The Thunderbolt / USB4 driver's safe-removal mark service is "
               "missing; unzip this release's package again: ")
REFUSE_UNEXPECTED = ("Cannot continue: This package has no Thunderbolt / USB4 driver (rdcucm.sys), "
                     "but holds a file of its support; unzip this release's package again: ")
NO_CM_NOTE = 'This package has no Thunderbolt / USB4 driver (rdcucm.sys); continuing without it.'
TB_SWITCH = '/thunderbolt: installed without asking.'
NO_NHI = 'No Thunderbolt / USB4 controller found.'
STAGED_NT = 'The Thunderbolt driver is staged: when the controller appears'
STAGED_9X = 'The Thunderbolt driver is in '
MARK_RUNNING = 'The Thunderbolt safe-removal mark service rdcumark is installed and running'
MARK_UPDATED = 'The Thunderbolt safe-removal mark service rdcumark is updated and running'
NET_SWITCH = '/tbnet: turned on without asking.'
NET_ON = 'Thunderbolt networking turned on (RdcUsbCmNet 1)'
NET_NONE = 'Thunderbolt networking: this package has no network driver'
NET_PARTIAL = 'Thunderbolt networking is incomplete'

# The 32-bit family folder and the 64-bit one (make_pkg.py, the package's
# layout).
FAMILY_DIR = {('nt', 'x86'): 'nt-x86', ('nt', 'amd64'): 'nt-x64', ('9x', 'x86'): '98-me'}

# The first build of Windows 10 version 2004 (INST_OS_BUILD_2004).
BUILD_2004 = 19041

# Design record 0017, section 11.3, E4: RDCUPFW.VXD's values in
# Services\VxD\RDCUPFW (rdcu_pfw.c, PfwLog), as E0VAL.VBS sends them. A
# scan that finished alone is the line pass with no NHI: nothing refused,
# parked or across, and no line written.
VXD_DWORDS = ('RdcUsbPfwResult', 'RdcUsbPfwClosed', 'RdcUsbPfwRefused',
              'RdcUsbPfwParked', 'RdcUsbPfwAcross', 'RdcUsbPfwBarsInside',
              'RdcUsbPfwFunctions', 'RdcUsbPfwXhciHigh')
VXD_VERSION = 'RdcUsbPfwVersion'
PFW_RES_DONE = 0x01

# E5: the mark service's log bound (Parameters\RdcUsbMarkLogBytes,
# MK_LOG_DEFAULT in src/wdm/mark/rdcumark.c when the installer wrote none).
MARK_LOG_DEFAULT = 262144
MARK_EXE = {('nt', 'x86'): 'RDCUMARK.EXE', ('nt', 'amd64'): 'RDCUMK64.EXE'}

# reg.exe's answer for a key or value that is not there: XP writes
# "Error:  The system was unable to find the specified registry key or
# value", 7 and 10 "ERROR: ... value." (the words here are shared).
NOT_FOUND = 'unable to find the specified registry key or value'

# E7: what /list names for the system (tb_question, pfw_question and the
# plan's rows in rdcu_inst_eng.c), and the helper the installer's local
# copy keeps once (instPkgFiles, question 1181).
CM_HEADER = 'Experimental support for Thunderbolt / USB4'
PFW_SYS_LINE = 'Find controllers and devices above 4 GB (RDCUPFW.SYS)'
PFW_VXD_LINE = 'Find controllers and devices above 4 GB (RDCUPFW.VXD)'
FILTER_ROW = 'INF rdcucmf.inf'
FILTER_ACTION = 'Add tunnel-port filter'
BUS_ROW = 'INF rdcuxhci.inf'
HELPER = 'rdcuhlpr.sys'

# A row of RDCUDEV tree that the bus driver serves (record 0001, its E2:
# the controller, its root hub and the devices below them).
BUS_ID = re.compile(r'CC_0C0330|RDCUXHCI|^USB\\')


def flat(text):
    """Whitespace runs as one space, so that a line the console wrapped
    still matches."""
    return ' '.join((text or '').split())


def has(text, want):
    return flat(want) in flat(text)


def has_path(text, tail):
    """A path's tail anywhere in the text, case and whitespace aside (the
    console may wrap a long path)."""
    return re.sub(r'\s+', '', tail).lower() in re.sub(r'\s+', '', text or '').lower()


def _prefix(family):
    return 'E0 ' if family == '9x' else 'R '


def exit_code(lines, family, name):
    """The last EXIT line for a step: the code as the guest wrote it."""
    p = _prefix(family) + 'EXIT ' + name + ' '
    code = None
    for l in lines:
        if l.startswith(p):
            rest = l[len(p):].split()
            code = rest[0] if rest else ''
    return code


def section(text, name):
    """The lines under '--- name' up to the next '--- ' line."""
    out = []
    on = False
    for l in (text or '').splitlines():
        if l.startswith('--- '):
            on = l[4:].strip() == name
            continue
        if on:
            out.append(l)
    return '\n'.join(out)


def has_section(text, name):
    return any(l.startswith('--- ') and l[4:].strip() == name for l in (text or '').splitlines())


def system(ver_text):
    """The system from the guest's 'ver' log: (family, major, minor, build,
    arch); arch from the 'arch' line TLEG.CMD adds (x86 where none)."""
    t = ver_text or ''
    m = re.search(r'Version (\d+)\.(\d+)\.(\d+)', t)
    if not m:
        return None
    major, minor, build = int(m.group(1)), int(m.group(2)), int(m.group(3))
    fam = '9x' if major == 4 else 'nt'
    a = re.search(r'^arch\s+(\S+)', t, re.M | re.I)
    arch = 'amd64' if a and a.group(1).upper() in ('AMD64', 'X64') else 'x86'
    return fam, major, minor, build, arch


def pfw_expect(sysinfo):
    """What XHCIPFW is on this system (inst_pfw_sys, inst_pfw_box): 'vxd'
    on 98 SE and ME; the service 'rdcupfw' where the entry role runs, 2000,
    XP and the 32-bit Vista and 7; 'rdcupff' where the filter role runs, the
    32-bit 8, 8.1 and 10 from version 2004; None where the box is not
    shown (64-bit Windows, 10 before 2004, others)."""
    if not sysinfo:
        return None
    fam, major, minor, build, arch = sysinfo
    if fam == '9x':
        return 'vxd'
    if arch != 'x86':
        return None
    if major == 5:
        return 'rdcupfw' if minor in (0, 1) else None
    if major == 6:
        return 'rdcupfw' if minor <= 1 else 'rdcupff' if minor <= 3 else None
    if major == 10 and minor == 0:
        return 'rdcupff' if build >= BUILD_2004 else None
    return None


def mark_system(sysinfo):
    """inst_mk_system: 2000 to 7, 8, 8.1 and 10."""
    if not sysinfo or sysinfo[0] != 'nt':
        return False
    _, major, minor, _, _ = sysinfo
    return major == 5 or (major == 6 and minor <= 3) or (major == 10 and minor == 0)


def net_image(sysinfo):
    """The network image the system's section installs (design record 0032,
    section 7.1): rdcunet6.sys from 8 on, rdcunet.sys before and on 98 SE
    and ME."""
    if not sysinfo:
        return None
    fam, major, minor, _, _ = sysinfo
    if fam == '9x':
        return 'rdcunet.sys'
    return 'rdcunet6.sys' if (major, minor) >= (6, 2) else 'rdcunet.sys'


def svc(text):
    """RDCUDEV svc: 'absent' where the service could not be opened as not
    there (error 1060), else its state (1 stopped, 4 running) as an int;
    None where nothing was read."""
    t = text or ''
    m = re.search(r'service \S+: not opened, error (\d+)', t)
    if m:
        return 'absent' if m.group(1) == '1060' else 'error ' + m.group(1)
    m = re.search(r'service \S+: state (\d+)', t)
    if m:
        return int(m.group(1))
    return None


def present(state):
    return isinstance(state, int)


def problems(tree):
    """RDCUDEV tree or E0CM tree: {instance id: problem} for each device
    listed with a status."""
    out = {}
    for l in (tree or '').splitlines():
        m = re.match(r'\s*\d+ \| status=[0-9A-Fa-f]+ \| problem=(\d+) \| ([^|]+?) \|', l)
        if m:
            out[m.group(2).strip().upper()] = int(m.group(1))
    return out


def new_problems(before, after):
    """Devices with a problem code after that had none, or were not
    there, before. None where either tree is missing."""
    if not before or not after:
        return None
    b = problems(before)
    a = problems(after)
    if not b or not a:
        return None
    return sorted('%s=%d' % (k, v) for k, v in a.items() if v and not b.get(k))


def staged(out_text):
    """The installer's staging lines (NT): {INF name: oem name}, from
    'Staged X as Y.' and 'X is already staged, as Y.'."""
    r = {}
    for m in re.finditer(r'Staged (\S+\.inf) as (\S+?)\.(?:\s|$)', out_text or '', re.I):
        r[m.group(1).lower()] = m.group(2).lower()
    for m in re.finditer(r'(\S+\.inf) is already staged, as (\S+?)\.(?:\s|$)', out_text or '', re.I):
        r[m.group(1).lower()] = m.group(2).lower()
    return r


def already_staged(out_text):
    return dict((m.group(1).lower(), m.group(2).lower()) for m in
                re.finditer(r'(\S+\.inf) is already staged, as (\S+?)\.(?:\s|$)', out_text or '', re.I))


def oem_list(text):
    return set(l.strip().lower() for l in (text or '').splitlines() if re.match(r'\s*oem\d+\.inf\s*$', l, re.I))


def bridge(show_text):
    """RDCUDEV show of the tunnel-port bridges: [(id, problem, started,
    InfSection or '')] for each device listed."""
    out = []
    cur = None
    for l in (show_text or '').splitlines():
        if l.startswith('device '):
            cur = [l[7:].strip(), None, False, '']
            out.append(cur)
            continue
        if cur is None:
            continue
        m = re.match(r'\s*status = [0-9A-Fa-f]+, problem = (\d+) \((started|not started)\)', l)
        if m:
            cur[1] = int(m.group(1))
            cur[2] = m.group(2) == 'started'
        m = re.match(r'\s*InfSection = "([^"]*)"', l)
        if m:
            cur[3] = m.group(1)
    return [tuple(x) for x in out]


def files(text):
    return [l.strip().lower() for l in (text or '').splitlines() if l.strip()]


def _entry(line):
    """A line 'dir /b' or 'dir /s /b' prints: its answer for nothing
    there, a path from a drive, or a bare name with an extension and no
    space."""
    return (line == 'file not found' or re.match(r'[a-z]:\\', line) is not None or
            re.match(r'[^\s\\/:*?"<>|]+\.[a-z0-9]{1,4}$', line) is not None)


def listing(text, name):
    """The lines of a section the guest sent ('dir' always prints a line,
    a file or "File Not Found"), lower case; None where the section is not
    there, empty, or holds a line that is neither (an error such as
    "Access is denied."), so that a reading not made never passes as a
    file gone."""
    f = files(section(text, name))
    if not f or not all(_entry(x) for x in f):
        return None
    return f


def setupapi_sections(text, word):
    """The setup log's sections naming word: 2000 and XP's setupapi.log
    begins one at a '[' line, Vista and later's setupapi.dev.log at a
    '>>>  [' line (not its '>>>  Section start' line, which is inside the
    section)."""
    secs = []
    cur = []
    for l in (text or '').splitlines():
        if (l.startswith('[') or re.match(r'>>>\s+\[', l)) and cur:
            secs.append(cur)
            cur = []
        cur.append(l)
    if cur:
        secs.append(cur)
    return [s for s in secs if any(word.lower() in x.lower() for x in s)]


UNSIGNED_IGNORED = re.compile(
    r'#E361 An unsigned or incorrectly signed file "[^"\r\n]+\.inf" will be installed \(Policy=Ignore\)\. '
    r'Error 0xe000022f: The third-party INF does not contain digital signature information\.\s*$')

# The one line Vista and later write for an unsigned INF that names no
# catalog (question 44): an error on amd64, where 64-bit Vista and later
# refuse an unsigned package, but not on x86, where the 32-bit folders are
# unsigned by design.
UNSIGNED_CATALOG = re.compile(
    r'!!!\s+sto:\s+Inf file does not contain CatalogFile directive for the '
    r'specified processor architecture\.(\s+Inf = .*)?\s*$')


def setupapi_errors(sec, unsigned_catalog=False):
    """Error lines of one section: '#E' (2000, XP), '!!!' and a failed exit
    status (Vista and later). The one line XP writes for an unsigned INF
    under the policy Ignore (the install goes on) is not an error; the same
    line under any other policy, and every other error, is. The one line
    Vista and later write for an unsigned INF naming no catalog is not an
    error where unsigned_catalog is True (x86; question 44); on amd64, and
    under any other text, it is."""
    return [l for l in sec
            if (l.lstrip().startswith('#E') and not UNSIGNED_IGNORED.match(l.strip())) or
            (l.lstrip().startswith('!!!') and not (unsigned_catalog and UNSIGNED_CATALOG.match(l.strip()))) or
            'Exit status: FAILURE' in l]


def static_vxd(text):
    """E0VAL.VBS's reading of the static-VxD key, as T9ST.BAT sends it:
    (read, value). read is False where the reader left no file (the line
    'pfw-read' missing); value the StaticVxD value, or None where the
    reader found none."""
    t = text or ''
    m = re.search(r'"StaticVxD"="([^"]*)"', t)
    return bool(re.search(r'^pfw-read\s*$', t, re.M)), (m.group(1) if m else None)


def values(text):
    """The named values E0VAL.VBS sends as '"Name"="value"' lines: the
    lower-case name to an int where the text is a number, else the text."""
    out = {}
    for m in re.finditer(r'^"([^"]+)"="([^"]*)"\s*$', text or '', re.M):
        try:
            out[m.group(1).lower()] = int(m.group(2), 0)
        except ValueError:
            out[m.group(1).lower()] = m.group(2)
    return out


def vxd_step(text):
    """E4: RDCUPFW.VXD's step as its values tell it: a scan that finished
    with nothing refused, parked or across and no line written (the line
    pass with no NHI changing nothing), functions found, and the version
    RDCUPFW.VXD's. None where a value is not there."""
    v = values(text)
    want = [n.lower() for n in VXD_DWORDS] + [VXD_VERSION.lower()]
    if not v or any(n not in v for n in want):
        return None
    r = v['rdcusbpfwresult']
    return (isinstance(r, int) and r == PFW_RES_DONE and
            isinstance(v['rdcusbpfwfunctions'], int) and v['rdcusbpfwfunctions'] > 0 and
            str(v[VXD_VERSION.lower()]).upper().startswith('RDCUPFW.VXD'))


def image_of(svc_text):
    """The image path of RDCUDEV svc's first line for a service."""
    m = re.search(r'service \S+: type .*?, image (.+?), display name ', svc_text or '')
    return m.group(1).strip().strip('"') if m else None


def reader(text):
    """The mark service's registry reader, as TLEG.CMD sends it in a ---
    mk section: {'marks': (lines, exit), 'params': (lines, exit)}; {} where
    the reader was not there (2000's reg.exe) and None where the section is
    not there."""
    t = text or ''
    if re.search(r'^\s*reg-not-there\s*$', t, re.M | re.I):
        return {}
    if 'marks-exit' not in t and 'params-exit' not in t:
        return None
    parts = re.split(r'(?im)^(marks|params)-exit (\d+)\s*$', t)
    out, block = {}, parts[0]
    for i in range(1, len(parts), 3):
        out[parts[i].lower()] = (block, int(parts[i + 1]))
        block = parts[i + 2]
    return out


def _listed(blk):
    """A reg.exe query's answer on whether it printed a value: True where
    it did, False where the key or value is not there or the key is empty,
    None where it failed otherwise (access denied and the like), so that a
    failed read never passes as absence."""
    lines, code = blk
    if any(re.match(r'\s+\S+\s+REG_\w+', l) for l in lines.splitlines()):
        return True
    if NOT_FOUND in lines:
        return False
    return False if code == 0 else None


def marks_listed(mk):
    """E5: True where the mark service's Marks key holds a value, False
    where it is absent or empty, None where the read failed or was not
    made."""
    blk = (mk or {}).get('marks')
    return None if blk is None else _listed(blk)


def key_gone(mk, tag):
    """True where a key the uninstall removes is absent, False where it is
    there (holding a value or empty: a key left behind is not gone), None
    where the read failed or was not made. Both keys are read whole, so
    the not-found answer is the key's alone and never a value's."""
    blk = (mk or {}).get(tag)
    if blk is None:
        return None
    lines, code = blk
    if any(re.match(r'\s+\S+\s+REG_\w+', l) for l in lines.splitlines()):
        return False
    if NOT_FOUND in lines:
        return True
    if code != 0:
        return None
    return False    # the key is there, holding no value


def log_limit(mk):
    r"""E5: Parameters\RdcUsbMarkLogBytes, or the service's default where
    the installer wrote none (the key or the value not there, or the key
    empty); None where the read failed or was not made."""
    blk = (mk or {}).get('params')
    if blk is None:
        return None
    for l in blk[0].splitlines():
        m = re.match(r'\s+RdcUsbMarkLogBytes\s+REG_DWORD\s+0x([0-9a-f]+)', l, re.I)
        if m:
            return int(m.group(1), 16)
    if re.search(r'\s+RdcUsbMarkLogBytes\s+REG_', blk[0], re.I):
        return None     # named with another type: not read
    # The whole-key read answered (the key is there with other values, or
    # empty, or not there at all): the installer wrote no bound, so the
    # service's default.
    return MARK_LOG_DEFAULT if _listed(blk) is not None else None


def log_size(text):
    """E5: the size RINFO.VBS read for the service's log; -1 where it is
    not there, None where the line was not sent."""
    m = re.search(r'^\s*mark-log-size\s+(-?\d+)\s*$', text or '', re.M)
    return int(m.group(1)) if m else None


def selftest_ok(text):
    """E5: RDCUMARK.EXE -selftest's count line, with no failure marked."""
    t = text or ''
    return bool(re.search(r'^\s*\d+ checks, 0 failures\s*$', t, re.M)) and 'FAIL ' not in t


def rows(text):
    """RDCUDEV tree: {instance id upper: (depth, status, problem, name)}."""
    out = {}
    for m in re.finditer(r'^\s*(\d+) \| status=([0-9A-Fa-f]+) \| problem=(\d+) \| ([^|]+?) \| ([^|\r\n]*)',
                         text or '', re.M):
        out[m.group(4).strip().upper()] = (int(m.group(1)), m.group(2).upper(), int(m.group(3)),
                                           m.group(5).strip())
    return out


def bus_rows(text):
    """The rows RDCUDEV tree lists for the bus driver's devices: the
    controller (its name says xHCI), its root hub and the USB devices."""
    return dict((k, v[:3]) for k, v in rows(text).items() if BUS_ID.search(k) or 'XHCI' in v[3].upper())


def rows_changed(before, after):
    """E6: the bus driver's rows in two trees, as sorted (id, before,
    after) differences; None where either tree is not read or holds none,
    [] where they agree whole."""
    if not before or not after:
        return None
    b, a = bus_rows(before), bus_rows(after)
    if not b or not a:
        return None
    return [(k, b.get(k), a.get(k)) for k in sorted(set(b) | set(a)) if b.get(k) != a.get(k)]


def list_parts(text, sysinfo):
    """E7: what /list names for the system: {'cm', 'bus', 'filter', 'pfw'}
    each True where the part it would install is named (and, for the parts
    the system does not take, False where it must not be). None where the
    output is not read."""
    if text is None:
        return None
    fam = sysinfo[0] if sysinfo else 'nt'
    t = text
    pfw = pfw_expect(sysinfo) is not None
    return {
        'cm': has(t, CM_HEADER),
        # 8, 8.1 and 10 (NT 6.2 and later): Setup names the xHCI bus driver only with /usb; Windows' own
        # driver keeps the controllers (README, "Which Windows and which controllers"), so no bus row is due.
        'bus': has(t, BUS_ROW) or bool(sysinfo and fam == 'nt' and (sysinfo[1], sysinfo[2]) >= (6, 2)),
        'filter': (has(t, FILTER_ROW) and has(t, FILTER_ACTION)) if fam == 'nt' else not has(t, FILTER_ROW),
        'pfw': has(t, PFW_SYS_LINE) or has(t, PFW_VXD_LINE) if pfw else not (has(t, PFW_SYS_LINE) or has(t, PFW_VXD_LINE)),
    }


def helper_count(text):
    """E7: the entries of a --- local copy listing whose base name is the
    helper; None where the listing is not read."""
    f = listing(text, 'local copy')
    if f is None:
        return None
    return sum(1 for x in f if x.replace('/', '\\').rsplit('\\', 1)[-1] == HELPER)


def _exit_ok(code, allowed):
    return None if code is None else code in allowed


def checks(lines, logs, mode, family, tbnet=False):
    out = []

    def add(name, ok, detail=''):
        out.append([name, ok, detail])

    si = system(logs.get('ver'))
    add('system-read', si is not None, repr(si))
    arch = si[4] if si else 'x86'
    fam_dir = FAMILY_DIR.get((family, arch), 'nt-x86')
    if mode == 'pkg':
        return out + pkg_checks(lines, logs, family, fam_dir, arch, si)
    return out + install_checks(lines, logs, family, si, tbnet, fam_dir)


def pkg_checks(lines, logs, family, fam_dir, arch='x86', si=None):
    out = []

    def add(name, ok, detail=''):
        out.append([name, ok, detail])

    e = exit_code(lines, family, 'list-whole')
    t = logs.get('out-list-whole')
    add('whole-list-exit-0', _exit_ok(e, ('0',)), 'exit %s' % e)
    add('whole-no-missing-cm-note', None if t is None else not has(t, 'This package has no Thunderbolt / USB4 driver'))
    add('whole-not-refused', None if t is None else 'Cannot continue' not in t)
    add('whole-tb-in-run', None if t is None else has(t, TB_SWITCH))
    parts = list_parts(t, si)
    add('whole-list-parts', None if parts is None else all(parts.values()),
        '; '.join(k for k, v in (parts or {}).items() if not v))

    # XHCIPFW's file: none for nt-x64 (inst_part_tb_file), so the 64-bit
    # leg makes no copy without it.
    if arch == 'x86':
        vxd = family == '9x'
        pfw_file = fam_dir + ('\\cm\\RDCUPFW.VXD' if vxd else '\\cm\\RDCUPFW.SYS')
        e = exit_code(lines, family, 'pkg-nopfw')
        t = logs.get('out-pkg-nopfw')
        add('nopfw-exit-1', _exit_ok(e, ('1',)), 'exit %s' % e)
        add('nopfw-refused', None if t is None else has(t, REFUSE_PFW) and has_path(t, pfw_file), pfw_file)
    else:
        add('nopfw-not-run', exit_code(lines, family, 'pkg-nopfw') is None, 'no XHCIPFW file in nt-x64')

    if family == 'nt':
        # The mark service's program for the program's own architecture
        # (inst_part_tb_file, mk_exe).
        mark = 'tools\\rdcumark\\' + ('RDCUMK64.EXE' if arch == 'amd64' else 'RDCUMARK.EXE')
        e = exit_code(lines, family, 'pkg-nomark')
        t = logs.get('out-pkg-nomark')
        add('nomark-exit-1', _exit_ok(e, ('1',)), 'exit %s' % e)
        add('nomark-refused', None if t is None else has(t, REFUSE_MARK) and has_path(t, mark), mark)
        e = exit_code(lines, family, 'pkg-nocm')
        t = logs.get('out-pkg-nocm')
        add('nocm-exit-1', _exit_ok(e, ('1',)), 'exit %s' % e)
        add('nocm-refused', None if t is None else has(t, REFUSE_UNEXPECTED) and has_path(t, mark), mark)
    else:
        # 98 SE and ME read no mark service (question 1280): without cm\
        # the run goes on without the connection manager, read by /list.
        e = exit_code(lines, family, 'list-nocm')
        t = logs.get('out-list-nocm')
        add('nocm-list-exit-0', _exit_ok(e, ('0',)), 'exit %s' % e)
        add('nocm-goes-on', None if t is None else has(t, NO_CM_NOTE) and 'Cannot continue' not in t)

    after = logs.get('tb-after')
    if not after:
        add('nothing-changed', None, 'no reading after the runs')
    else:
        f = listing(after, 'install folder')
        if family == 'nt':
            cm = svc(section(after, 'svc rdcucm'))
            add('nothing-changed-no-cm-service', None if cm is None else cm == 'absent', 'rdcucm %s' % cm)
        add('nothing-changed-no-install-folder', None if f is None else
            not any(x.endswith('.inf') or x.endswith('.exe') for x in f), '; '.join(f or [])[:160])
    np = new_problems(logs.get('tree-before'), logs.get('tree-after'))
    add('nothing-changed-no-new-problem', None if np is None else not np, ', '.join(np or []))
    return out


def install_checks(lines, logs, family, si, tbnet, fam_dir='nt-x86'):
    out = []

    def add(name, ok, detail=''):
        out.append([name, ok, detail])

    nt = family == 'nt'
    pfw = pfw_expect(si)
    mk = mark_system(si)
    arch = si[4] if si else 'x86'

    # E7: the package check in this run takes the connection manager, the
    # /list names every part the system takes, and the installer's local
    # copy keeps the x86 helper once.
    t = logs.get('out-install')
    add('install-no-missing-cm-note', None if t is None else not has(t, NO_CM_NOTE) and 'Cannot continue' not in t)
    parts = list_parts(logs.get('out-list-whole'), si)
    add('install-list-parts', None if parts is None else all(parts.values()),
        '; '.join(k for k, v in (parts or {}).items() if not v))
    if nt:
        want = 1 if fam_dir == 'nt-x86' else 0
        n = helper_count(logs.get('tb-install'))
        add('install-local-helper-once', None if n is None else n == want,
            '%d in the local copy (expected %d)' % (n if n is not None else -1, want))

    if tbnet:
        for tag, want_inc in (('e2-plain', '0'), ('e2-tbnet', '1')):
            e = exit_code(lines, family, 'list-' + tag)
            add(tag + '-exit-0', _exit_ok(e, ('0',)), 'exit %s' % e)
            t = logs.get('out-list-' + tag)
            lg = logs.get('log-list-' + tag)
            add(tag + '-package-has-net', None if t is None else not has(t, NET_NONE) and not has(t, NET_PARTIAL))
            if want_inc == '1':
                add(tag + '-switch', None if t is None else has(t, NET_SWITCH))
            m = re.search(r'tbnet: asked \d+, chosen (\d+), include (\d+)', lg or '')
            add(tag + '-include-' + want_inc, None if not m else m.group(2) == want_inc,
                m.group(0) if m else 'no tbnet line in the log')

    e = exit_code(lines, family, 'install')
    t = logs.get('out-install')
    lg = logs.get('log-install')
    add('install-exit-0-or-3', _exit_ok(e, ('0', '3')), 'exit %s' % e)
    add('install-tb-switch', None if t is None else has(t, TB_SWITCH))
    add('install-no-controller-found', None if t is None else has(t, NO_NHI))
    m = re.search(r'thunderbolt: present (\d+), .*include (\d+)', lg or '')
    add('install-log-tb-included', None if not m else m.group(1) == '0' and m.group(2) == '1',
        m.group(0) if m else 'no thunderbolt line in the log')
    ch = re.search(r'rdcupfw: chosen (\d+)', lg or '')
    if pfw:
        add('install-pfw-chosen', None if lg is None else bool(ch) and ch.group(1) == '1',
            ch.group(0) if ch else 'no rdcupfw line')
    else:
        add('install-pfw-not-offered', None if lg is None else not ch, 'system %r' % (si,))

    ins = logs.get('tb-install')
    boot = logs.get('tb-boot')
    if nt:
        st = staged(t)
        oem = st.get('rdcucm.inf')
        add('install-cm-staged', None if t is None else bool(oem) and has(t, STAGED_NT), 'rdcucm.inf as %s' % oem)
        oems = listing(ins, 'oem')
        add('install-cm-oem-there', None if oems is None or not oem else oem in oem_list('\n'.join(oems)))
    else:
        m = re.search(re.escape(STAGED_9X) + r'(\S+?)\.\s', flat(t) + ' ')
        d = m.group(1).lower() if m else None
        folder = listing(ins, 'install folder')
        add('install-cm-placed', None if t is None or folder is None else bool(d) and
            any(x == d + '\\rdcucm.inf' for x in folder), 'in %s' % d)

    # XHCIPFW where the box is shown.
    if pfw == 'vxd':
        rd, v = static_vxd(section(boot, 'pfw'))
        add('boot-pfw-staticvxd', None if not rd else (v or '').upper() == 'RDCUPFW.VXD', 'StaticVxD %s' % v)
        step = vxd_step(section(boot, 'pfw')) if rd else None
        add('boot-pfw-vxd-step', step, '; '.join('%s=%s' % (k, x) for k, x in
                                                 sorted(values(section(boot, 'pfw')).items()))[:160])
    elif pfw:
        s = None if boot is None else svc(section(boot, 'svc ' + pfw))
        add('boot-pfw-service-' + pfw, None if s is None else present(s), '%s %s' % (pfw, s))

    # The tunnel-port filter on the emulator's bridge (NT).
    if nt:
        br = bridge(section(boot, 'bridge')) if boot is not None else None
        if br is None:
            add('boot-bridge-filter', None, 'no reading after the cold start')
        elif not br:
            add('boot-bridge-filter', None, 'no bridge of %s listed' % ' or '.join(BRIDGE))
        else:
            ok = all(x[3].startswith('CmF.Dev') and x[1] == 0 and x[2] for x in br)
            add('boot-bridge-filter', ok, '; '.join('%s %s problem %s %s' % (
                x[0].split('\\')[-1], x[3] or 'no InfSection', x[1], 'started' if x[2] else 'not started') for x in br))

    # The mark service (NT, 2000 to 10): what the run's end decided
    # (inst_mk_end_action), then the service where it was installed.
    if nt and mk:
        m = re.search(r'mark service: end-of-run action (\d+) \(RdcUsbCmSafeEject in force (\d+)\)', lg or '')
        cm_ins = None if ins is None else svc(section(ins, 'svc rdcucm'))
        if not m:
            add('install-mark-action', None, 'no mark service line in the log')
        else:
            a, safe = m.group(1), m.group(2)
            want = None
            if cm_ins == 'absent':
                want = '2'
            elif present(cm_ins):
                want = '1' if safe == '1' else '2'
            add('install-mark-action', None if want is None else a == want,
                'action %s, safe %s, rdcucm after the run %s' % (a, safe, cm_ins))
            if a == '1':
                add('install-mark-said', None if t is None else has(t, MARK_RUNNING) or has(t, MARK_UPDATED))
                s = None if boot is None else svc(section(boot, 'svc rdcumark'))
                add('boot-mark-running', None if s is None else s == 4, 'rdcumark %s' % s)
                # E5: the image is the program for this architecture, no
                # mark is written with no \\.\RDCUCM<n>, the log is within
                # RdcUsbMarkLogBytes, and -selftest passes.
                img = image_of(section(boot, 'svc rdcumark')) if boot is not None else None
                want = MARK_EXE.get((family, arch))
                add('boot-mark-image', None if img is None or want is None else
                    img.replace('/', '\\').upper().endswith('\\' + want), img or 'no image read')
                mkb = section(boot, 'mk') if boot is not None else ''
                mkr = reader(mkb) if boot is not None else None
                mp = marks_listed(mkr)
                add('boot-mark-no-marks', None if mp is None else not mp, 'marks listed %s' % mp)
                # RINFO.VBS's -1 is no log written (a plain guest has no
                # controller and so nothing to log); it is below any bound.
                lim, size = log_limit(mkr), log_size(section(boot, 'marklog') if boot is not None else '')
                add('boot-mark-log-within', None if lim is None or size is None else size <= lim,
                    'log %s, RdcUsbMarkLogBytes %s' % ('none written' if size is not None and size < 0
                                                       else '%s bytes' % size, lim))
                se, so = exit_code(lines, family, 'selftest'), logs.get('out-selftest')
                add('boot-mark-selftest', None if se is None or so is None else se == '0' and selftest_ok(so),
                    'exit %s' % se)
            else:
                s = None if boot is None else svc(section(boot, 'svc rdcumark'))
                add('boot-mark-absent', None if s is None else s == 'absent', 'rdcumark %s' % s)

    np = new_problems(logs.get('tree-before'), logs.get('tree-boot'))
    add('boot-no-new-problem', None if np is None else not np, ', '.join(np or []))

    # E6: the bus driver's device rows are the same after the update as at
    # the cold start, the tunnel-port filter being on the bridge.
    if nt:
        ch = rows_changed(logs.get('tree-boot'), logs.get('tree-update'))
        add('update-xhci-rows-unchanged', None if ch is None else not ch,
            '; '.join('%s %s -> %s' % (k.split('\\')[-1], b, a) for k, b, a in (ch or []))[:200])

    # Networking (E1).
    if tbnet:
        add('install-net-on', None if t is None else has(t, NET_ON))
        img = net_image(si)
        if nt:
            st = staged(t)
            noem = st.get('rdcunet.inf')
            add('install-net-staged', None if t is None else bool(noem), 'rdcunet.inf as %s' % noem)
            oems = listing(ins, 'oem')
            add('install-net-oem-there', None if oems is None or not noem else noem in oem_list('\n'.join(oems)))
            secs = setupapi_sections(logs.get('setupapi-install'), 'rdcunet')
            unsigned_catalog = bool(si) and si[4] == 'x86' and si[1] >= 6
            errs = [l for s in secs for l in setupapi_errors(s, unsigned_catalog)]
            add('install-net-setupapi-no-error', None if not secs else not errs,
                '%d section(s); %s' % (len(secs), '; '.join(errs)[:160]))
            if si and si[1] >= 6:
                store = listing(ins, 'store rdcunet')
                add('install-net-store-image', None if store is None else any(x.endswith('\\' + img) for x in store),
                    img)
        else:
            m = re.search(re.escape(STAGED_9X) + r'(\S+?)\.\s', flat(t) + ' ')
            d = m.group(1).lower() if m else None
            folder = listing(ins, 'install folder')
            add('install-net-inf-placed', None if folder is None else bool(d) and
                any(x == d + '\\rdcunet.inf' for x in folder), 'in %s' % d)
            sysf = listing(ins, 'system')
            add('install-net-image-in-system', None if sysf is None else 'rdcunet.sys' in sysf)

    # The update: the same package again.
    e = exit_code(lines, family, 'update')
    u = logs.get('out-update')
    upd = logs.get('tb-update')
    add('update-exit-0-or-3', _exit_ok(e, ('0', '3')), 'exit %s' % e)
    if nt:
        a = already_staged(u)
        oem = staged(t).get('rdcucm.inf')
        add('update-cm-already-staged', None if u is None else bool(oem) and a.get('rdcucm.inf') == oem,
            'install %s, update %s' % (oem, a.get('rdcucm.inf')))
        o1, o2 = listing(ins, 'oem'), listing(upd, 'oem')
        add('update-no-new-oem', None if o1 is None or o2 is None else
            oem_list('\n'.join(o1)) == oem_list('\n'.join(o2)))
    np = new_problems(logs.get('tree-before'), logs.get('tree-update'))
    add('update-no-new-problem', None if np is None else not np, ', '.join(np or []))

    # The uninstall, read after its restart.
    e = exit_code(lines, family, 'uninstall')
    add('uninstall-exit-0-or-3', _exit_ok(e, ('0', '3')), 'exit %s' % e)
    end = logs.get('tb-afterrestart')
    if not end:
        add('afterrestart-read', None, 'no reading after the uninstall restart')
        return out
    if nt:
        for name in ('rdcucm', 'rdcumark', 'rdcupfw', 'rdcupff') + (('rdcunet',) if tbnet else ()):
            s = svc(section(end, 'svc ' + name))
            add('afterrestart-%s-gone' % name, None if s is None else s == 'absent', '%s %s' % (name, s))
        if mk:
            # E5: stop and delete cleanly: the service's values and records
            # are gone with it.
            mkr = reader(section(end, 'mk'))
            km, kp = key_gone(mkr, 'marks'), key_gone(mkr, 'params')
            add('afterrestart-mark-keys-gone', None if km is None or kp is None else km and kp,
                'Marks %s, Parameters %s' % (km, kp))
        oems = listing(end, 'oem')
        left = oem_list('\n'.join(oems or []))
        st = staged(t)
        gone = [v for k, v in st.items() if k in ('rdcucm.inf', 'rdcucmf.inf', 'rdcunet.inf')]
        add('afterrestart-oem-gone', None if not gone or oems is None else not [g for g in gone if g in left],
            'staged %s; left %s' % (', '.join(gone), ', '.join(sorted(set(gone) & left))))
        # Each bridge read whole (its status and its driver key's
        # InfSection), and bound to an INF section that is not the filter's.
        br = bridge(section(end, 'bridge'))
        unread = not br or any(x[1] is None or not x[3] for x in br)
        add('afterrestart-bridge-unfiltered', None if unread else
            all(not x[3].startswith('CmF.Dev') for x in br), '; '.join('%s %s' % (x[0].split('\\')[-1], x[3] or
                                                                                  'InfSection not read') for x in br))
        drv = listing(end, 'drivers')
        add('afterrestart-files-gone', None if drv is None else
            not [x for x in drv if x.startswith(('rdcucm', 'rdcupf', 'rdcunet'))], ', '.join(drv or [])[:160])
    else:
        rd, v = static_vxd(section(end, 'pfw'))
        add('afterrestart-staticvxd-gone', None if not rd else v is None, 'StaticVxD %s' % v)
        folder, sysf = listing(end, 'install folder'), listing(end, 'system')
        both = None if folder is None or sysf is None else folder + sysf
        add('afterrestart-files-gone', None if both is None else
            not [x for x in both if re.search(r'(^|\\)rdcu(cm|pfw|net)', x)], ', '.join(both or [])[:160])
    np = new_problems(logs.get('tree-before'), logs.get('tree-afterrestart'))
    add('afterrestart-no-new-problem', None if np is None else not np, ', '.join(np or []))
    return out


def verdict(cs):
    bad = [c[0] for c in cs if c[1] is not True]
    return ('PASS' if not bad else 'FAIL'), bad
