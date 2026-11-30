"""The controller and INF options of the Tree and names rigs, and what a
reading of them is checked against (README.md of tests/guests/tree and of
tests/guests/names). Python 3, standard library only; no QEMU, no guest.

The two rigs take run_matrix.py's run, whose machine offers one
qemu-xhci and whose guest scripts install the package with the installer's
default plan. This module holds, as pure functions with host tests
(test_ctlopt.py):

  - the controllers a rig can offer: qemu-xhci (the default), QEMU's
    usb-ehci alone, and the ICH9 set (ich9-usb-ehci1 with its three
    companions), each with the id Windows lists it under and the service
    and the file the INF installs;
  - the rig's changes to the machine's command line and to the guest's
    scripts (the controller's id, the installer's switches, the driver file
    the script looks for);
  - the checks of a reading: the controller found and working, running on
    the INF's service, its root hub and the stick found, the driver file in
    place (check_controller);
  - the Tree's settings-key reading, planted RDCUTREE key moved, uninstall
    (check_trkey).

Each check answers (name, verdict, detail), the verdict "PASS", "FAIL" or
"NOT READ" (the evidence is not in the reading).
"""

import json
import os
import re

XHCI_DEVICE = 'qemu-xhci,id=xh,p2=4,p3=0'

# The ICH9 set as tests/guests/bases/baseimg.py offers it: the EHCI at
# 00:1D.7 and its three companions, the bus named xh as the xHCI's is, so
# that the rig's devices (bus xh.0) need no change.
ICH9_DEVICES = ['ich9-usb-ehci1,id=xh,addr=1d.7,multifunction=on',
                'ich9-usb-uhci1,masterbus=xh.0,firstport=0,addr=1d.0,multifunction=on',
                'ich9-usb-uhci2,masterbus=xh.0,firstport=2,addr=1d.1,multifunction=on',
                'ich9-usb-uhci3,masterbus=xh.0,firstport=4,addr=1d.2,multifunction=on']

CONTROLLERS = {
    'xhci': dict(pci='PCI\\VEN_1B36&DEV_000D', inf='rdcuxhci.inf', service='rdcuxhci', sys='rdcuxhci.sys',
                 devices=[XHCI_DEVICE]),
    # QEMU's usb-ehci is the ICH4's EHCI (hw/usb/hcd-ehci-pci.c), 8086:24CD.
    'ehci': dict(pci='PCI\\VEN_8086&DEV_24CD', inf='rdcuehci.inf', service='rdcuehci', sys='rdcuehci.sys',
                 devices=['usb-ehci,id=xh']),
    'ich9': dict(pci='PCI\\VEN_8086&DEV_293A', inf='rdcuehci.inf', service='rdcuehci', sys='rdcuehci.sys',
                 devices=ICH9_DEVICES),
}
INFS = {'rdcuxhci.inf': dict(service='rdcuxhci', sys='rdcuxhci.sys', class_='xhci'),
        'rdcuehci.inf': dict(service='rdcuehci', sys='rdcuehci.sys', class_='ehci')}


def add_args(p):
    """The two options, on a rig's "one" parser."""
    p.add_argument('--controller', choices=sorted(CONTROLLERS), default='xhci',
                   help="the machine's USB controller: qemu-xhci (default), usb-ehci alone, or the ICH9 set "
                        "(ich9-usb-ehci1 with its companions)")
    p.add_argument('--inf', choices=sorted(INFS), default=None,
                   help="the INF the installer is told to install (default: the controller's own)")


def resolve(controller='xhci', inf=None):
    """The reading's settings: the controller's entry, the INF's, and the
    installer's switches. Raises ValueError for a name not known."""
    if controller not in CONTROLLERS:
        raise ValueError('no controller %r' % controller)
    c = CONTROLLERS[controller]
    inf = inf or c['inf']
    if inf not in INFS:
        raise ValueError('no INF %r' % inf)
    i = INFS[inf]
    # The plan's own default is the xHCI's; every other pairing names the
    # driver wanted and the other one refused.
    if i['class_'] == 'ehci':
        sw = ' /ehci /noxhci'
    elif controller != 'xhci':
        sw = ' /xhci /noehci'
    else:
        sw = ''
    return dict(controller=controller, pci=c['pci'], devices=list(c['devices']), inf=inf,
                service=i['service'], sys=i['sys'], switches=sw,
                # the INF suits the controller: the driver is to run it
                matches=(i['class_'] == ('xhci' if controller == 'xhci' else 'ehci')),
                default=(controller == 'xhci' and inf == 'rdcuxhci.inf'))


def qemu_args(args, ctl):
    """The command line with the xHCI's -device replaced by the
    controller's. ValueError when the xHCI's is not exactly once in it."""
    if ctl['default']:
        return list(args)
    out = []
    n = 0
    i = 0
    while i < len(args):
        if args[i] == '-device' and i + 1 < len(args) and args[i + 1] == XHCI_DEVICE:
            for d in ctl['devices']:
                out += ['-device', d]
            n += 1
            i += 2
            continue
        out.append(args[i])
        i += 1
    if n != 1:
        raise ValueError('the command line holds the xHCI controller %d times, not once' % n)
    return out


def guest_text(text, ctl):
    """A guest script with the controller's id, the installer's switches
    and the driver file this reading wants. The default reading's scripts
    come back as they are."""
    if ctl['default']:
        return text
    text = text.replace('PCI\\VEN_1B36&DEV_000D', ctl['pci'])
    if ctl['switches']:
        # not the uninstall's: it takes /yes only
        text = re.sub(r'(?<!/uninstall )(/yes)( /nopause)', lambda m: m.group(1) + ctl['switches'] + m.group(2), text)
    text = re.sub(r'rdcuxhci\.sys', ctl['sys'], text, flags=re.I)
    return text


def door_text(text, ehci=False):
    """The Tree's phase 3 script (TLEG.CMD or TLEG.BAT) cut short for the
    reading of the controller's door: the devices plugged, the controller,
    root hub and stick listed and exported, the Tree's /report and first
    /snapshot, then the tree written to the out disk and the end. Lines
    keep their endings. ValueError when the script has no such place."""
    lines = text.split('\n')
    a = next((i for i, l in enumerate(lines) if 'snapshot1 box /snapshot TS1' in l), None)
    b = None if a is None else next((i for i in range(a + 1, len(lines)) if '%XO%:\\TREE.TXT' in lines[i]), None)
    if a is None or b is None:
        raise ValueError('the script has no first snapshot followed by the tree written to the out disk')
    # The line before TREE.TXT copies the report and snapshot from the working directory.
    if b > a + 1 and re.search(r'(?:E0|%XL%)\\W\\\*\.\*', lines[b - 1], re.I):
        b -= 1
    cr = '\r' if lines[a].endswith('\r') else ''
    text = '\n'.join(lines[:a + 1] + ['goto tdone' + cr] + lines[a + 1:b] + [':tdone' + cr] + lines[b:])

    if ehci:
        # A full-speed hub cannot attach to standalone EHCI. The controller
        # reading needs only the high-speed stick's devnode, including on
        # stock 98 SE where there may be no mass-storage driver.
        text = re.sub(r'^echo E0 WANT plug (?:kbd|hub|hmouse)>COM1\r?\n[^\n]*\n', '', text, flags=re.M)
        text = re.sub(r'^call (?:%XC%:\\TV9\.BAT|:ver) first [^\n]*\n', '', text, flags=re.M)
        text = text.replace(r'call %XC%:\TV9.BAT before RAND2.BIN', r'call %XC%:\M9SNAP.BAT before')
        text = re.sub(r'^call :ver before RAND2\.BIN(\r?)$', lambda m: (
            '"%XCM%" tree >%XL%\\TREE.TXT 2>&1' + m[1] + '\n'
            'call :send tree-before %XL%\\TREE.TXT' + m[1]), text, flags=re.M)
    return text


def exit_check(lines, name, *codes):
    prefix = 'E0 EXIT %s ' % name
    exits = [line[len(prefix):] for line in lines if line.startswith(prefix)]
    ok = len(exits) == 1 and exits[0] in codes
    return ('exit:' + name, 'PASS' if ok else 'FAIL',
            'exit %s; expected %s' % (', '.join(exits) or 'missing', ' or '.join(codes)))


# ---------------------------------------------------------------- readings

def rows(text):
    """E0CM.EXE's tree and find lines, "depth | status | problem= | id |
    name", as lists of the fields."""
    out = []
    for line in text.splitlines():
        p = [x.strip() for x in line.split('|')]
        if len(p) >= 5:
            out.append(p)
    return out


def problem(row):
    m = re.search(r'problem=(\S+)', row[2])
    return m.group(1) if m else '?'


def bare_ids(logs, name, prefix):
    """The instance ids E0CM.EXE find printed, one a line (the log ctl or
    stk): no status and no problem code with them. Only the lines that start
    with prefix (E0CM.EXE also prints its diagnostics on stdout)."""
    return [l.strip() for l in logs.get(name, '').splitlines()
            if '|' not in l and l.strip().upper().startswith(prefix.upper())]


def _last_tree(logs):
    """The rows of the latest tree log (trees are named by step: the
    last by sort order is not the latest in time, so the one that holds
    the most rows is taken, the full tree)."""
    best = []
    for k in logs:
        if k.startswith('tree-') or k == 'tree':
            r = rows(logs[k])
            if len(r) > len(best):
                best = r
    return best


def services(logs, pci):
    r"""The services the controller was seen under: from the WMI listing
    ("code=0 | service=rdcuehci | name | id", 2000 to 7: the logs pnp-*)
    and from an export of Enum\PCI (the log ctlreg), the "Service" values
    of the sections of this controller's instances (Enum\PCI\VEN_x&DEV_y&
    SUBSYS_..\instance). {'wmi': [..], 'reg': [..]}."""
    out = {'wmi': [], 'reg': []}
    bare = pci.replace('PCI\\', '')
    for k, t in logs.items():
        if k.startswith('pnp-'):
            for line in t.splitlines():
                f = [x.strip() for x in line.split('|')]
                if len(f) >= 4 and f[3].upper().startswith(pci.upper()):
                    m = re.match(r'service=(.*)$', f[1])
                    out['wmi'].append((m.group(1).strip() if m else '').lower())
        if k == 'ctlreg':
            for key, vals in parse_reg(t).items():
                if re.search(r'enum\\pci\\' + re.escape(bare.lower()) + r'(&|\\|$)', key) and 'service' in vals:
                    out['reg'].append(vals['service'].strip('"').lower())
    return out


def text_of(t):
    """A regedit export as text: a UTF-16 file read as Latin-1 loses its
    NULs and byte-order mark, a long value's continuation lines joined."""
    t = t.replace('\x00', '').replace('\xff\xfe', '').replace('\ufeff', '').replace('\r', '')
    return re.sub(r'\\\n\s*', '', t)


def check_controller(logs, checks, ctl, want_stick=True, strict_profile=None):
    """The checks of a reading on the controller ctl (resolve's answer).
    logs: the guest's logs by name (the tree-* of E0CM.EXE tree, ctl and
    stk of E0CM.EXE find, pnp-* of E0LIST.VBS, ctlreg); checks: the guest's
    own E0 CHECK lines by name, name -> (PASS|FAIL, text)."""
    res = []
    strict = strict_profile is not None
    tree = rows(logs.get('tree-before', '')) if strict else _last_tree(logs)
    want = ctl['pci'].upper()
    node = [r for r in tree if r[3].upper().startswith(want)]
    if not strict and not node and any(i.upper().startswith(want) for i in bare_ids(logs, 'ctl', ctl['pci'])):
        res.append(('controller', 'PASS', 'found by E0CM find, its problem code not read'))
    elif not node:
        res.append(('controller', 'FAIL', 'no node %s in the tree' % ctl['pci']))
    else:
        bad = sorted(set(problem(r) for r in node if problem(r) != '0'))
        res.append(('controller', 'FAIL' if bad else 'PASS',
                    'node %s%s' % (node[0][3], (' problem ' + ','.join(bad)) if bad else ' problem 0')))
    sv = services(logs, ctl['pci'])
    seen = sorted(set(sv['wmi'] + sv['reg']))
    names = [r[4] for r in node if '(RDC)' in r[4]]
    if strict:
        names = [name for name in names if name == 'USB 2.0 Enhanced Host Controller (RDC)'
                 and strict_profile in ('98se', 'me')]
    if not seen and not names:
        res.append(('service', 'FAIL' if strict else 'NOT READ', 'no listing of the service of the controller'))
    elif not seen:
        # 98 SE and ME list no service: the description the INF gives
        # the node (every RDC INF ends it "(RDC)") is the evidence there.
        res.append(('service', 'PASS' if ctl['matches'] else 'FAIL',
                    'by the name of the node only: "%s"' % names[0]))
    elif ctl['matches']:
        res.append(('service', 'PASS' if seen == [ctl['service']] else 'FAIL',
                    'service %s, wanted %s' % (','.join(seen), ctl['service'])))
    else:
        # an INF that does not suit the controller: it is not to run it
        res.append(('service', 'FAIL' if ctl['service'] in seen else 'PASS',
                    'service %s; %s is not to run this controller' % (','.join(seen) or '-', ctl['service'])))
    if strict:
        # The companion root hubs and their children cannot prove the EHCI path.
        hub_prefix = r'USB\RDCUEHCI_ROOT_HUB'
        hubs, sticks = [], []
        parents = []
        for row in tree:
            if not row[0].isdigit():
                continue
            depth = int(row[0])
            del parents[depth:]
            instance = row[3].upper()
            if instance.startswith(hub_prefix) and any(parent.startswith(want) for parent in parents):
                hubs.append(row)
            if (instance.startswith('USB\\VID_46F4&PID_0001') and
                    any(parent.startswith(hub_prefix) for parent in parents) and
                    any(parent.startswith(want) for parent in parents)):
                sticks.append(row)
            parents[depth:] = [instance]
    else:
        hubs = [r for r in tree if re.match(r'USB\\(ROOT_HUB|RDCU[A-Z0-9]*_ROOT_HUB)', r[3], re.I)]
        sticks = [r for r in tree if r[3].upper().startswith('USB\\VID_46F4&PID_0001')]
    if not ctl['matches']:
        res.append(('root-hub', 'NOT READ', 'no driver is expected to run the controller'))
    elif not hubs:
        res.append(('root-hub', 'FAIL', 'no matching root hub in the tree'))
    else:
        bad = [r for r in hubs if problem(r) != '0']
        res.append(('root-hub', 'FAIL' if bad else 'PASS', '%d root hub node(s)%s' % (
            len(hubs), (', problem ' + ','.join(sorted(set(problem(r) for r in bad)))) if bad else ', problem 0')))
    if want_stick:
        if not ctl['matches']:
            res.append(('stick', 'NOT READ', 'no driver is expected to run the controller'))
        elif not strict and not sticks and bare_ids(logs, 'stk', 'USB\\VID_46F4&PID_0001'):
            res.append(('stick', 'PASS', 'found by E0CM find, its problem code not read'))
        elif not sticks:
            res.append(('stick', 'FAIL', 'the stick USB\\VID_46F4&PID_0001 is not in the tree'))
        else:
            expected = ('0', '28') if strict_profile == '98se' else ('0',)
            bad = [r for r in sticks if problem(r) not in expected]
            res.append(('stick', 'FAIL' if bad else 'PASS',
                        'stick found%s' % ((', problem ' + ','.join(sorted(set(problem(r) for r in bad)))) if bad else ', problem 0')))
    # the guest's own checks (driver-file, and in the Tree's reading the keyboard
    # token and the stick's write and read) count: one that failed fails the reading
    for name in sorted(checks):
        v, t = checks[name]
        res.append(('guest:' + name, v, t or ('the guest looked for %s' % ctl['sys'] if name == 'driver-file' else '')))
    return res


# ------------------------------------------------------- the settings key

TREE_KEY = 'software\\rdc\\rdcutr32'
OLD_KEY = 'software\\rdc\\rdcutree'
VALUES = ('view', 'splitter', 'window', 'quicksavekey')


def parse_reg(text):
    """A regedit export as {key (lower, without the hive): {value name
    (lower): data as written, lower case}}."""
    out = {}
    cur = None
    for line in text_of(text).split('\n'):
        line = line.strip()
        m = re.match(r'^\[(?:HKEY_[A-Z_]+)\\(.*)\]$', line, re.I)
        if m:
            cur = m.group(1).lower()
            out.setdefault(cur, {})
            continue
        m = re.match(r'^"((?:[^"\\]|\\.)*)"=(.*)$', line)
        if m and cur is not None:
            out[cur][m.group(1).lower()] = m.group(2).strip().lower().replace(' ', '')
        elif line.startswith('@=') and cur is not None:
            out[cur]['@'] = line[2:].strip().lower()
    return out


MARK = 'rigmark'
PARENT = 'software\\rdc'
MARK_KEY = PARENT + '\\zzrig'
LOG_STAMP = re.compile(r'^\[\d\d:\d\d:\d\d\.\d{3}\] ')


def rdc_keys(logs, name):
    r"""The sections of an export of HKCU\Software\RDC taken at one stage
    as {key: {value: data}}. Both marks identify the planted hive.
    The runner verifies completeness before supplying the export."""
    if name not in logs:
        return None
    text = text_of(logs[name])
    root = r'hkey_current_user\software\rdc'
    for line in text.lower().splitlines():
        line = line.strip()
        if line.startswith('['):
            key = line[1:-1]
            if not line.endswith(']') or (key != root and not key.startswith(root + '\\')):
                return None
    r = parse_reg(text)
    if any(r.get(key, {}).get(MARK) != '"1"' for key in (PARENT, MARK_KEY)):
        return None
    return r


def trkey_restart(lines, final_state):
    """The last file observation belongs to a new boot after uninstall."""
    evidence = (
        ('E0 EXIT uninstall 3',),
        ('E0 FILE 2 present', 'E0 FILE 2 absent'),
        ('E0 RESTART trkey',),
        ('E0 POWEROFF',),
        ('E0 BOOT 9x', 'E0 BOOT nt'),
        ('E0 PHASE 3 trkey-restart',),
        ('E0 FILE 3 ' + final_state,),
        ('E0 END',),
    )
    start = lines.index(evidence[0][0])
    observed = [line for line in lines[start:] if any(line in group for group in evidence)]
    if observed[-2:] == ['E0 END', 'E0 POWEROFF']:
        observed.pop()
    return len(observed) == len(evidence) and all(line in group for line, group in zip(observed, evidence))


def trkey_log(text):
    return '\n'.join(LOG_STAMP.sub('', line).strip().lower() for line in text.splitlines())


def trkey_log_line(text, message):
    # Installer output can wrap between words before each line is stamped.
    pattern = re.escape(message).replace(r'\ ', r'[ \n]')
    return re.search('^' + pattern + '$', text, re.MULTILINE) is not None


def check_trkey(logs, lines, expected_fixture='genuine'):
    r"""The reading of the Tree's settings key move (design record 0002,
    section 2, as the trname2 GUESTJOBS gives it). Logs by name: rdc0, rdc1
    and rdc2 (exports of HKCU\Software\RDC before the Tree's first start,
    after it and after the uninstall), rdcbeforelist and rdcafterlist
    (the two exports around /list), and list (the uninstall's /list text).
    The guest's E0 FILE <stage> <present|absent> lines name the copy of
    RDCUTREE.EXE in the tool directory before the Tree, after /list and after
    uninstall and, for exit 3, after a new boot. Missing or conflicting
    evidence fails the check that needs it."""
    res = []
    files = {}
    for l in lines:
        m = re.fullmatch(r'E0 FILE (\S+) (present|absent)', l)
        if m:
            stage, state = m.groups()
            files[stage] = state if stage not in files else 'conflicting observations'
    r0, r1, r2 = (rdc_keys(logs, n) for n in ('rdc0', 'rdc1', 'rdc2'))
    old0 = r0.get(OLD_KEY) if r0 else None
    planted = old0 is not None and all(v in old0 for v in VALUES)
    res.append(('planted', 'PASS' if planted and TREE_KEY not in r0 and files.get('0') == 'present' else 'FAIL',
                'old key %s, new key %s, RDCUTREE.EXE %s before the first start' % (
                    'holds %d values' % len(old0) if old0 is not None else 'absent or the export is unreadable',
                    'present' if r0 and TREE_KEY in r0 else 'absent', files.get('0', '-'))))
    markers = [line for line in lines if line.startswith('E0 TREE-FIXTURE ')]
    match = (expected_fixture in ('genuine', 'foreign') and
             markers == ['E0 TREE-FIXTURE ' + expected_fixture])
    res.append(('tree-fixture', 'PASS' if match else 'FAIL',
                'expected %s; guest said %s' % (expected_fixture, markers)))
    foreign = expected_fixture == 'foreign'
    listed = ' '.join(trkey_log(logs.get('list', '')).split())
    wanted = [r'(hkcu\%s) would be removed.' % key for key in (OLD_KEY, TREE_KEY)]
    legacy = r'\rdcutree.exe would be closed and deleted.'
    if not foreign:
        wanted.append(legacy)
    missing = [entry for entry in wanted if entry not in listed]
    unexpected = foreign and legacy in listed
    res.append(('list-names', 'FAIL' if missing or unexpected else 'PASS',
                'preview promised to delete the foreign helper' if unexpected
                else 'missing /list evidence: ' + ', '.join(missing) if missing
                else 'both keys and the expected executable disposition'))
    before = rdc_keys(logs, 'rdcbeforelist')
    after = rdc_keys(logs, 'rdcafterlist')
    unchanged = (before is not None and before == after and
                 all(all(value in before.get(key, {}) for value in VALUES)
                     for key in (OLD_KEY, TREE_KEY)) and files.get('list') == 'present')
    res.append(('list-kept', 'PASS' if unchanged else 'FAIL',
                'both keys and old executable still present after /list' if unchanged
                else 'missing or changed keys or executable at /list'))
    if r1 is None:
        res.append(('moved', 'FAIL', 'no usable export after the first start'))
        res.append(('old-gone', 'FAIL', 'no usable export after the first start'))
    else:
        new1 = r1.get(TREE_KEY)
        if new1 is None or not planted:
            res.append(('moved', 'FAIL', 'the new key is absent after the first start' if new1 is None
                        else 'nothing was planted'))
        else:
            diff = [v for v in VALUES if new1.get(v) != old0.get(v)]
            res.append(('moved', 'FAIL' if diff else 'PASS',
                        'the four values are as planted' if not diff else 'values differ or are missing: %s' % ', '.join(diff)))
        res.append(('old-gone', 'PASS' if OLD_KEY not in r1 else 'FAIL',
                    'the old key is %s after the first start' % ('gone' if OLD_KEY not in r1 else 'still there')))
    if r2 is None:
        res.append(('uninstall-keys', 'FAIL', 'no usable export after the uninstall'))
    else:
        left = [n for n, k in (('RDCUTR32', TREE_KEY), ('RDCUTREE', OLD_KEY)) if k in r2]
        res.append(('uninstall-keys', 'FAIL' if left else 'PASS',
                    'both keys gone after the uninstall' if not left else 'still there: %s' % ', '.join(left)))
    exe = r'c:\rdcusb\rdcutree.exe'
    uninstall = trkey_log(logs.get('uninstall', ''))
    after = files.get('2', 'unobserved')
    final_state = 'present' if foreign else 'absent'
    restart = 'E0 EXIT uninstall 3' in lines
    if foreign:
        ok = after == 'present' and trkey_log_line(uninstall, exe + ': no rdc usb tree identity; kept')
    elif restart and after == 'present':
        ok = trkey_log_line(uninstall, exe + ' is in use: it will be deleted at the restart.')
    else:
        ok = after == 'absent' and trkey_log_line(uninstall, exe + ' removed.')
    if restart:
        ok = ok and files.get('3') == final_state and trkey_restart(lines, final_state)
    else:
        ending = ['E0 EXIT uninstall 0', 'E0 FILE 2 ' + final_state, 'E0 END']
        ok = (ok and '3' not in files and 'E0 RESTART trkey' not in lines and
              [line for line in lines if line in ending] == ending)
    detail = 'RDCUTREE.EXE %s after uninstall' % after
    if restart:
        detail += ', %s after restart; expected %s on a new boot' % (files.get('3', 'unobserved'), final_state)
    res.append(('uninstall-exe', 'PASS' if ok else 'FAIL', detail))
    res.extend((exit_check(lines, 'install', '0', '3'), exit_check(lines, 'start1', '0'),
                exit_check(lines, 'uninstall-list', '0'), exit_check(lines, 'uninstall', '0', '3')))
    return res


def format_checks(res):
    return ['%-15s %-8s %s' % r for r in res]


def load(d):
    """A reading's folder d (the rig's result.json and logs folder): the
    guest's serial lines, its logs by name, and its E0 CHECK lines by name
    as (PASS|FAIL, text)."""
    with open(os.path.join(d, 'result.json')) as f:
        lines = json.load(f).get('lines', [])
    logs = {}
    ld = os.path.join(d, 'logs')
    if os.path.isdir(ld):
        for n in os.listdir(ld):
            if n.lower().endswith('.txt'):
                with open(os.path.join(ld, n), encoding='latin-1') as h:
                    logs[n[:-4]] = h.read()
    checks = {}
    for l in lines:
        m = re.match(r'E0 CHECK (\S+) (PASS|FAIL)(.*)', l)
        if m:
            checks[m.group(1)] = (m.group(2), m.group(3).strip())
    return lines, logs, checks


def verdict_code(res):
    """0 when no check failed, else 1 (a check not read is no failure)."""
    return 1 if any(v == 'FAIL' for _, v, _ in res) else 0
