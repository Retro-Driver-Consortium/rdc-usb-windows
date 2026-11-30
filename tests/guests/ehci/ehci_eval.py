"""What an rdcuehci reading on Windows 2000 and XP on QEMU's ICH9 set
shows: the pure functions that read the guest's device tree, the
controllers as the driver and Windows name them, the driver's own log on
port 0xE9, the guest's check lines and the stick read back on the host.
Pure functions of their arguments, so that test_ehci_eval.py can check
them on the host with no guest; run_ehci.py does the rest.

Which checks the reading rests on (design record 0052, section 9.3; design
record 0015, section 9.2): the EHCI started and its root hub was made; the
full-speed keyboard on a companion works and the companions keep the
drivers they had before the install; a high-speed stick on the EHCI is
written, read and equal on the host; and the image's log names no UHCI or
OHCI (one controller start a boot, none of ports where the image writes
the window's kind).
"""

import re

# The ICH9 set's functions: the EHCI at 00:1d.7 and its three UHCI
# companions at 00:1d.0 to 00:1d.2 (docs/testing/rdcuhcd-ehci-ohci.md).
EHCI_ID = 'PCI\\VEN_8086&DEV_293A'
UHCI_IDS = ('PCI\\VEN_8086&DEV_2934', 'PCI\\VEN_8086&DEV_2935', 'PCI\\VEN_8086&DEV_2936')
# The driver's root hub, and the root hub Windows' own UHCI driver makes.
ROOT_HUB = 'USB\\RDCUEHCI_ROOT_HUB'
MS_ROOT_HUB = 'USB\\ROOT_HUB'
# QEMU's usb-kbd and usb-storage, by their ids.
KBD_ID = 'USB\\VID_0627&PID_0001'
STICK_ID = 'USB\\VID_46F4&PID_0001'
# The file the guest writes to the stick.
STICK_FILE = 'EHSTICK.BIN'
UAS_ID = r'USB\Class_08&SubClass_06&Prot_62'
BOT_ID = r'USB\Class_08&SubClass_06&Prot_50'

# RDCUDEV tree: "<depth> | status=<hex> | problem=<n> | <id> | <name>".
TREE_LINE = re.compile(r'^\s*(\d+)\s*\|\s*status=(\S+)\s*\|\s*problem=(\S+)\s*\|\s*(.*?)\s*\|\s*(.*)$')
# RDCUDEV show: "  status = 0180000A, problem = 0 (started)".
STATUS_LINE = re.compile(r'^status = ([0-9A-Fa-f]+), problem = (\d+)(?: \((started|not started)\))?$')
SHOW_FIELD = re.compile(r'^(description|friendly name|manufacturer|service|location|driver) = (.*)$')
# The driver's own log: rdcu_ehci_pnp.c, CoreAdd and the FDO's start. An
# image before the kind was written ends the line at the length.
CONTROLLER_START = re.compile(r'controller start: registers at ([0-9A-Fa-f]{8}), (\d+) bytes(?: of (memory|ports))?')
FOUND = re.compile(r'found (UHCI|OHCI|EHCI) at ([0-9A-Fa-f]{2}):([0-9A-Fa-f]{2})\.(\d) \(([0-9A-Fa-f]{4}):([0-9A-Fa-f]{4})\)')
STARTED = re.compile(r'([0-9A-Fa-f]{2}):([0-9A-Fa-f]{2})\.(\d) \(([0-9A-Fa-f]{4}):([0-9A-Fa-f]{4})\): started, (\d+) ports')
NO_FUNCTION = 'no UHCI, OHCI or EHCI function has its registers at'
CHECK_LINE = re.compile(r'^EH CHECK (\S+) (PASS|FAIL)(?: (.*))?$')
EXIT_LINE = re.compile(r'^EH EXIT (\S+) (-?\d+)$')


def parse_tree(text):
    """RDCUDEV tree's nodes in the order it printed them: depth, status,
    problem, instance id and the name Windows shows."""
    out = []
    for line in (text or '').splitlines():
        m = TREE_LINE.match(line)
        if not m:
            continue
        problem = m.group(3)
        out.append({'depth': int(m.group(1)), 'status': m.group(2),
                    'problem': int(problem) if problem.isdigit() else None,
                    'id': m.group(4), 'name': m.group(5)})
    return out


def parse_show(text):
    """RDCUDEV show's devices: each id with its status, problem, whether it
    started and the fields it printed (service among them)."""
    out = []
    cur = None
    for line in (text or '').splitlines():
        s = line.strip()
        if s.startswith('device '):
            cur = {'id': s[len('device '):].strip(), 'fields': {}, 'compatible_ids': []}
            out.append(cur)
            continue
        if cur is None:
            continue
        m = STATUS_LINE.match(s)
        if m:
            cur['status'] = m.group(1)
            cur['problem'] = int(m.group(2))
            cur['started'] = m.group(3) == 'started'
            continue
        if s.startswith('compatible ids ='):
            cur['compatible_ids'] = re.findall(r'\[([^\]]+)\]', s)
            continue
        m = SHOW_FIELD.match(s)
        if m:
            cur['fields'][m.group(1)] = m.group(2)
    return out


def parse_compatible_ids(text):
    """RDCUDEV snap's Enum CompatibleIDs, keyed by full instance id.
    snap includes stale devnodes; evaluate joins only present show/tree ids.
    """
    out = {}
    prefix = 'SYSTEM\\CurrentControlSet\\Enum\\'
    for line in (text or '').splitlines():
        parts = line.split(' | ', 2)
        if len(parts) != 3 or parts[0] != 'enumkey':
            continue
        path, value = parts[1:]
        if not path.lower().startswith(prefix.lower()):
            continue
        if not value.lower().startswith('compatibleids = '):
            continue
        out[path[len(prefix):].upper()] = re.findall(r'\[([^\]]+)\]', value)
    return out


def device(devs, prefix):
    """The show devices whose id starts with prefix (case kept)."""
    p = prefix.upper()
    return [d for d in devs if d['id'].upper().startswith(p)]


def nodes(tree, prefix):
    """The tree indices whose id starts with prefix."""
    p = prefix.upper()
    return [i for i, n in enumerate(tree) if n['id'].upper().startswith(p)]


def ancestors(tree, i):
    """The nodes above tree[i], nearest first, by the printed depths."""
    out = []
    depth = tree[i]['depth']
    for j in range(i - 1, -1, -1):
        if tree[j]['depth'] < depth:
            out.append(tree[j])
            depth = tree[j]['depth']
    return out


def root_hub_above(tree, i):
    """The nearest root hub above tree[i]: the driver's own, Windows' UHCI
    one, or None."""
    for a in ancestors(tree, i):
        up = a['id'].upper()
        if up.startswith(ROOT_HUB.upper()):
            return ROOT_HUB
        if up.startswith(MS_ROOT_HUB.upper()):
            return MS_ROOT_HUB
    return None


def latest(logs, name):
    """The last block of that name: a start repeated under a new tag (a
    restart) writes the name again, which run_ehci.py keeps as name#2,
    name#3."""
    out = logs.get(name, '')
    i = 2
    while ('%s#%d' % (name, i)) in logs:
        out = logs['%s#%d' % (name, i)]
        i += 1
    return out


def blocks(logs, name):
    """The blocks of that name in the order the starts wrote them: the
    plain name, then name#2, name#3."""
    if name in logs:
        yield logs[name]
    i = 2
    while ('%s#%d' % (name, i)) in logs:
        yield logs['%s#%d' % (name, i)]
        i += 1


def first_complete(logs, name, complete):
    """The earliest block of that name that complete() accepts: the
    snapshot taken before any install attempt is the baseline, and a
    retry's snapshot, taken after an earlier attempt may have changed the
    system, does not replace it."""
    for text in blocks(logs, name):
        if complete(text):
            return text
    return ''


def complete_show(text):
    """Whether an RDCUDEV show of the controllers names all three
    companions and the service each runs: the snapshot to hold them to."""
    devs = parse_show(text)
    for uid in UHCI_IDS:
        d = device(devs, uid)
        if not d or not d[0]['fields'].get('service'):
            return False
    return True


def clean_exit(code):
    """Whether QEMU, ended by itself, ended as a guest's switch-off does:
    exit 0. None (still running) and any other code (a crash, an error)
    are not a switch-off."""
    return code == 0


def switched_off(poweroff, qemu_ended, restarted, waited):
    """Whether a start's guest switched off. Its END and POWEROFF lines
    only ask for it; QEMU ended by itself with exit 0 (the guest's own
    shutdown, or a
    restart, which -action reboot=shutdown also ends) or by the host once
    XP's safe-to-power-off message was read on the screen (its Standard
    PC HAL) says it happened. A restart and a wait that timed out are not off."""
    if not poweroff or restarted:
        return False
    return bool(qemu_ended or waited)


def host_poweroff_step(quiet, disk_idle, screen_still, safe_screen):
    """One look of run_ehci.py's wait_off at a guest the host must switch
    off (its Standard PC HAL stops at "It is now safe to turn off your
    computer"): the quiet counter, which must reach 4 before the host
    ends QEMU, advances only when the disk is idle, the screen has been
    still and the screen is the safe-to-power-off screen. A still screen
    that is not that one is a hang, and the counter restarts."""
    if disk_idle and screen_still and safe_screen:
        return quiet + 1
    return 0


def parse_checks(lines):
    """The guest's check lines, the last of a name winning: name -> (verdict,
    detail)."""
    out = {}
    for line in lines or []:
        m = CHECK_LINE.match(line)
        if m:
            out[m.group(1)] = (m.group(2), (m.group(3) or '').strip())
    return out


def parse_exits(lines):
    """The guest's exit lines, the last of a name winning."""
    out = {}
    for line in lines or []:
        m = EXIT_LINE.match(line)
        if m:
            out[m.group(1)] = int(m.group(2))
    return out


def start_records(text):
    """The driver's controller starts in one boot's log: the register
    window, its length, and 'memory' or 'ports' where the image writes the
    kind ('' where it does not)."""
    return [dict(registers=m.group(1), bytes=int(m.group(2)), kind=m.group(3) or '')
            for m in CONTROLLER_START.finditer(text or '')]


def found(text):
    """The controllers the core found, in one boot's log: (kind, bus, dev,
    fn, vendor, device)."""
    return [(m.group(1), int(m.group(2), 16), int(m.group(3), 16), int(m.group(4)),
             m.group(5).lower(), m.group(6).lower()) for m in FOUND.finditer(text or '')]


def started(text):
    """The controllers the driver started, in one boot's log: (bus, dev, fn,
    vendor, device, ports)."""
    return [(int(m.group(1), 16), int(m.group(2), 16), int(m.group(3)),
             m.group(4).lower(), m.group(5).lower(), int(m.group(6)))
            for m in STARTED.finditer(text or '')]


def _said(pairs):
    return '; '.join('%s %s' % (k, v) for k, v in pairs) or '-'


def _problem(d):
    p = d.get('problem')
    return 'problem %s' % ('?' if p is None else p)


def evaluate(rec):
    """Every check of one reading, from its record (run_ehci.py's
    result.json): name -> {'ok': True, False or None (not read), 'said':
    what the check rests on}."""
    lines = rec.get('lines') or []
    logs = rec.get('logs') or {}
    flavour = rec.get('flavour') or 'qemu'
    checks = parse_checks(lines)
    exits = parse_exits(lines)
    tree = parse_tree(latest(logs, 'tree-read'))
    res = {}

    def put(name, ok, said):
        res[name] = {'ok': ok, 'said': said}

    # 1. The install: RDCUDEV's Have Disk install of rdcuehci.inf on the
    # EHCI; a restart needed (3) is the second start's own.
    rc = exits.get('install-havedisk')
    put('install', rc in (0, 3), 'EH EXIT install-havedisk %s' % ('-' if rc is None else rc))

    # 2. The controller and its root hub: present, problem 0, started; the
    # service running.
    ctl = device(parse_show(latest(logs, 'show-ehci')), EHCI_ID)
    rh = device(parse_show(latest(logs, 'show-roothub')), ROOT_HUB)
    svc = latest(logs, 'svc-read')
    ok = (len(ctl) == 1 and ctl[0].get('problem') == 0 and ctl[0].get('started')
          and len(rh) == 1 and rh[0].get('problem') == 0 and rh[0].get('started')
          and 'state 4' in svc)
    put('driver', ok, _said([
        ('controller', ('%s, %s, %s' % (_problem(ctl[0]), 'started' if ctl[0].get('started') else 'not started',
                                        ctl[0]['fields'].get('service', 'no service'))) if ctl else 'absent'),
        ('root hub', ('%s' % _problem(rh[0])) if rh else 'absent'),
        ('service', 'running' if 'state 4' in svc else 'not running')]))

    # 3. The image's log: one controller start a boot, of memory; the core
    # found the EHCI alone and the driver started it alone. No UHCI or OHCI.
    debugs = rec.get('debugcon') or {}
    texts = [(t, v) for t, v in sorted(debugs.items()) if (v or '').strip()]
    if flavour == 'release' and not texts:
        put('ehci-log', None, 'not read: the release flavour writes no log')
    elif len(texts) < 2:
        put('ehci-log', False, 'log on port 0xE9 from %d boot(s): the install and the read both start the driver'
            % len(texts))
    else:
        bad = []
        seen = 0
        for tag, t in texts:
            starts = start_records(t)
            fr = found(t)
            st = started(t)
            seen += 1
            # A start of ports is a UHCI's or OHCI's; an image that writes
            # no kind ends the line at the length, and the found and
            # started lines below still hold it to the EHCI alone.
            if len(starts) != 1 or starts[0]['kind'] == 'ports':
                bad.append('%s: starts %s' % (tag, starts or 'none'))
            # An image on the core's host contract (rdc-usb-core record
            # 0056, step 9) runs no discovery and writes no found line;
            # its start and started lines hold it to the EHCI. A found
            # line, where an image writes one, names the EHCI alone.
            if [x[0] for x in fr] not in (['EHCI'], []):
                bad.append('%s: found %s' % (tag, [x[0] for x in fr]))
            if len(st) != 1 or st[0][3:5] != ('8086', '293a') or st[0][5] != 6:
                bad.append('%s: started %s' % (tag, st))
            if NO_FUNCTION in t:
                bad.append('%s: a function was not found' % tag)
            if re.search(r'found (UHCI|OHCI) at', t):
                bad.append('%s: names a UHCI or OHCI' % tag)
            if any(s['kind'] == 'ports' for s in starts):
                bad.append('%s: a controller start of ports' % tag)
        put('ehci-log', not bad,
            ('%d boot(s): one EHCI start, the EHCI alone, 6 ports%s' % (
                seen, '' if all(s['kind'] == 'memory' for _, tx in texts for s in start_records(tx))
                else ' (the start names no window kind)')) if not bad else '; '.join(bad))

    # 4. The companions: each UHCI present, problem 0 and started, with the
    # service it had before the install and not this driver's. The baseline
    # is the first complete snapshot: an install attempt's own changes must
    # not become the retry's picture of what was there before.
    before = parse_show(first_complete(logs, 'show-before', complete_show))
    now = parse_show(latest(logs, 'show-controllers'))
    parts = []
    ok = True
    for uid in UHCI_IDS:
        b = (device(before, uid) or [None])[0]
        n = (device(now, uid) or [None])[0]
        if n is None:
            parts.append('%s absent' % uid.split('&')[-1])
            ok = False
            continue
        s_now = n['fields'].get('service', '')
        s_before = b['fields'].get('service', '') if b else None
        good = (n.get('problem') == 0 and n.get('started') and s_now
                and s_now.lower() != 'rdcuehci' and s_before is not None and s_now == s_before)
        ok = ok and good
        parts.append('%s %s %s%s' % (uid.split('&')[-1], _problem(n), s_now or 'no service',
                                     '' if good else (' not read before the install' if s_before is None
                                                      else ' NOT AS BEFORE')))
    put('companions', ok, _said([('started', ', '.join(parts))]))

    # 5. The keyboard: the token typed through it arrived, and its devnode
    # is on a companion's root hub, Windows' own.
    k = checks.get('kbd', ('-', ''))
    kn = [i for i in nodes(tree, KBD_ID)]
    kon = [i for i in kn if tree[i]['problem'] == 0 and root_hub_above(tree, i) == MS_ROOT_HUB]
    put('kbd', k[0] == 'PASS' and bool(kon),
        'token: %s %s; devnode: %s' % (
            k[0], k[1],
            'on Windows\' root hub' if kon else ('present off it' if kn else 'absent')))

    # 6. The stick: written and read in the guest, equal on the host, on the
    # driver's root hub.
    w = checks.get('stick-write', ('-', ''))
    r = checks.get('stick-read', ('-', ''))
    back = (rec.get('readback') or {}).get(STICK_FILE)
    want = rec.get('rand_sha256')
    if rec.get('device', 'stick') == 'uas':
        ids = parse_compatible_ids(latest(logs, 'uas-snap'))
        devs = parse_show(latest(logs, 'show-usb'))
        candidates = []
        good = []
        for d in devs:
            compatible = [v.upper() for v in ids.get(d['id'].upper(), d['compatible_ids'])]
            if UAS_ID.upper() not in compatible:
                continue
            candidates.append(d['id'])
            ti = [i for i, n in enumerate(tree) if n['id'].upper() == d['id'].upper()]
            if (d.get('problem') == 0 and d['fields'].get('service', '').lower() == 'rdcuas'
                    and not any('PROT_50' in v for v in compatible)
                    and any(tree[i]['problem'] == 0 and root_hub_above(tree, i) == ROOT_HUB for i in ti)):
                good.append(d['id'])
        equal = back is not None and want is not None and back == want
        rc = exits.get('uas-havedisk')
        put('stick', w[0] == 'PASS' and r[0] == 'PASS' and equal and bool(good) and rc in (0, 3),
            'write %s; read %s; host %s; uas-havedisk %s; UAS devnode %s' % (
                w[0], r[0], 'equal' if equal else 'DIFFERS or not read', rc,
                ', '.join(good) if good else ('invalid: ' + ', '.join(candidates) if candidates else 'absent')))
    else:
        sn = [i for i in nodes(tree, STICK_ID)]
        son = [i for i in sn if tree[i]['problem'] == 0 and root_hub_above(tree, i) == ROOT_HUB]
        equal = back is not None and want is not None and back == want
        put('stick', w[0] == 'PASS' and r[0] == 'PASS' and equal and bool(son),
            'write %s; read %s; host %s; devnode %s' % (
                w[0], r[0], 'equal' if equal else ('DIFFERS' if back else 'not read'),
                'on the driver\'s root hub' if son else ('present off it' if sn else 'absent')))

    # 7. The reading reached its end: the read start said END and the
    # machine was seen to switch off. Its own lines only: the install start
    # ends too and does not stand for it, and a read start that never ran
    # (an empty list) is not a pass. Only the lines' field absent from an
    # older file is read from all the lines. A POWEROFF line alone is the
    # request, not the switch-off: the record must say the start was seen
    # to switch off, and one that does not is not a pass.
    end = rec.get('read_lines')
    if end is None:
        end = lines
    shut = rec.get('shutdowns')
    off = bool(shut.get(rec.get('read_boot'))) if shut is not None else False
    said_end = any(l == 'EH END' for l in end)
    said_off = any(l.startswith('EH POWEROFF') for l in end)
    ended = said_end and said_off and off
    if not (said_end and said_off):
        why = 'no EH END or EH POWEROFF'
    elif shut is None:
        why = 'END and POWEROFF seen, no switch-off was recorded'
    elif not off:
        why = 'END and POWEROFF seen, the start did not switch off'
    else:
        why = 'END and POWEROFF seen, switched off'
    put('ended', ended, why)

    # 8. The log door (design record 0064; rdc-usb-core task 2.11): RDCUDEV
    # logx on the controller's own name in the read start, its export walked
    # to its end with at least one entry and no error.
    lx = latest(logs, 'logx-read')
    m = re.search(r'^logx: end, entries (\d+), errors (\d+)', lx, re.M)
    if not lx.strip():
        put('logdoor', False, 'no logx-read log')
    else:
        put('logdoor', bool(m) and int(m.group(1)) > 0 and m.group(2) == '0',
            m.group(0) if m else (lx.strip().splitlines() or ['?'])[-1][:120])
    return res


def verdict(res):
    """0 every check passed, 2 the reading ended and a check failed or was
    not read, 1 it did not reach its end."""
    if not res.get('ended', {}).get('ok'):
        return 1
    return 0 if all(c['ok'] for c in res.values()) else 2


def summary(res):
    """One line a check, in a fixed order."""
    order = ['install', 'driver', 'ehci-log', 'companions', 'kbd', 'stick', 'ended', 'logdoor']
    out = []
    for n in order + sorted(set(res) - set(order)):
        c = res[n]
        state = 'PASS' if c['ok'] else ('NOT READ' if c['ok'] is None else 'FAIL')
        out.append('%-12s %-8s %s' % (n, state, c['said']))
    return '\n'.join(out)
