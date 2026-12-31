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

from rigcore import sfr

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
INTERRUPT_LIVE = re.compile(r'^(?:usbnt: )?00:1d\.7: interrupt live\r?$', re.M)
INTERRUPT_COUNTS = re.compile(
    r'^(?:usbnt: )?interrupts: (\d+) claims, \d+ declines, \d+ DPC queues; '
    r'DPC polls: (\d+) by interrupt, \d+ by timer, \d+ by release, \d+ gate misses\r?$', re.M)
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


def fail_start_report_missing(text, failed):
    """Check the unified report for the ICH9 EHCI and its log item."""
    m = re.match(r"(?ms)\A(.*?)^USB host controllers \(\d+\)\r?\n(.*?)"
                 r"^Setup's log\r?\n.*?^The device tree\r?\n(.*)", text)
    if not m:
        return ['ordered report sections']
    head, controllers, tree = m.groups()
    missing = []
    if not re.match(r'^RDC USB Tree [^\r\n]+ - report\r?\n', head) or 'Made by: /report' not in head.splitlines():
        missing.append('report title or origin')
    if text.rstrip('\r\n').splitlines()[-1:] != ['End of the report.']:
        missing.append('End of the report.')
    label = TREE_CTL_DESC + '  (rdcuehci)'
    part = next((block for block in re.split(r'(?m)^Controller \d+ of \d+: ', controllers)
                 if block.splitlines()[:1] == [TREE_CTL_DESC] and EHCI_ID in block), '')
    words = ('rdcuehci driver log', 'Resources:')
    tree_words = ('Driver log (rdcuehci)', 'The driver log is in the USB host controllers part above.')
    if failed:
        words += ('Problem code:  10', 'Start failure: another step of the start failed.',
                  "the test build's RdcUsbQemuStartFailLate",
                  'The log cannot be read while the controller is not started')
        tree_words += (label + '  not started (Code 10)',)
    else:
        words += ('Controller:  EHCI, PCI 8086:293A',)
        tree_words += (label, 'Root hub')
        if label + '  not started' in tree:
            missing.append('controller still listed as not started')
    return missing + [w for w in words if w not in part] + [w for w in tree_words if w not in tree]


def fail_start_checks(rec, res):
    logs = rec.get('logs') or {}
    read_lines = rec.get('read_lines') or []
    exits = parse_exits(read_lines)

    def put(name, ok, said):
        res[name] = {'ok': ok, 'said': said}

    for tag, value in (('armed', 1), ('disarmed', 0)):
        name = 'failstart-' + tag
        fault = (reg_machine_wide(latest(logs, name)) or {}).get('rdcusbqemustartfaillate')
        put(name, fault == ('REG_DWORD', value), 'RdcUsbQemuStartFailLate read back as %s' % (fault,))

    for failed, suffix in ((True, ''), (False, '-cleared')):
        text = latest(logs, 'ctrl-failstart' + suffix)
        ctl = device(parse_show(text), EHCI_ID)
        problem = 10 if failed else 0
        ok = (len(ctl) == 1 and ctl[0].get('problem') == problem and ctl[0].get('started') is not failed and
              ctl[0]['fields'].get('description') == TREE_CTL_DESC and
              ctl[0]['fields'].get('service', '').lower() == 'rdcuehci')
        put('failstart-code10' if failed else 'failstart-restarted', ok,
            'expected %s at problem %d, read %s' % (EHCI_ID, problem, _problem(ctl[0]) if ctl else 'no controller'))

        check = sfr.check_failed_test if failed else sfr.check_cleared
        bad = check(sfr.parse(sfr.from_rdcudev(text)) if ok else None, rec.get('sfr_version'), sfr.DRV_EHCI)
        put('failstart-record' + suffix, not bad, '; '.join(bad) or ('step 14, code 3' if failed else 'cleared'))

        if rec.get('tree'):
            tag = 'report-failstart' + suffix
            missing = fail_start_report_missing(latest(logs, tag), failed)
            if exits.get(tag) != 0:
                missing.append('the Tree did not end 0')
            put(tag, not missing, '; '.join(missing) or 'complete report')

    ended = ('EH END failstart' in read_lines and 'EH POWEROFF' in read_lines and
             bool((rec.get('shutdowns') or {}).get(rec.get('read_boot'))))
    put('ended', ended, 'EH END failstart and switch-off %s' % ('seen' if ended else 'not both seen'))
    return res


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
    if rec.get('fail_start'):
        return fail_start_checks(rec, res)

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

    if rec.get('poll_only'):
        setting = checks.get('poll-setting')
        written = bool(setting and setting[0] == 'PASS')
        polled = 'polled: RdcUsbInterruptMode' in lx
        put('polled-fallback', written and polled,
            'guest wrote the driver-key DWORD and the controller log confirmed polling' if written and polled
            else 'missing successful registry write or controller poll reason')
    elif flavour == 'release':
        put('interrupt-live', None, 'not read: the release flavour writes no log')
    else:
        boot = rec.get('read_boot')
        text = (debugs.get(boot) or '') if boot else ''
        live = bool(INTERRUPT_LIVE.search(text))
        # The ICH9 rig starts only the EHCI under rdcuehci, as ehci-log
        # checks above. The watch prints driver-wide counts.
        delivered = any(int(m.group(1)) > 0 and int(m.group(2)) > 0
                        for m in INTERRUPT_COUNTS.finditer(text))
        put('interrupt-live', live and delivered, '%s: %s; %s' % (
            boot or 'no read boot',
            '00:1d.7 interrupt live' if live else 'missing 00:1d.7 interrupt live',
            'positive claims and interrupt DPC polls' if delivered
            else 'no count sample with positive claims and interrupt DPC polls'))

    # 9. Design record 0255: the USB Tree's rdcuehci tab, read where the
    # rig put the Tree on the medium (--tree).
    if rec.get('tree'):
        ok, said = tree_settings(logs, exits)
        put('tree-settings', ok, said)
        ok, said = tree_registry(logs, exits)
        put('tree-registry', ok, said)
    return res


TREE_TAB = 'USB 2.0 and 1.1 (rdcuehci)'
TREE_ROWS = ('RdcUsbForceBulkOnly', 'RdcUsbBulkOnlyOwnId', 'RdcUsbVendorConfig', 'RdcUsbUsb3Hubs',
             'RdcUsbHubMultiTt', 'RdcUsbIsoBeforeInterrupt', 'RdcUsbDisableControllers', 'RdcUsbOhciOutPackets',
             'RdcUsbInterruptMode')
# RdcUsbLogVerbosity is the tab's row too, but out of the list (TRS_VIEW_OUT): the Logging level window sets it.


TREE_ROW_START = re.compile(r'^    RdcUsb\w+(?: \(advanced\))?: ')


def tree_entries(text):
    """RDCUTR32 /set /show (set_block, fitted to 79 columns by
    tr_fit_text): a list of (lead, text), lead 2 a tab heading, 4 a row, 6
    a controller's line. A wrapped line goes on at its value's column, or
    at its own indent where that column is past half the width
    (tr_fit_hang): any other line continues the one before it, joined with
    its white space made one space."""
    out = []
    prev = ''
    cont = False
    for line in (text or '').replace('\r\n', '\n').split('\n'):
        if not line.strip():
            cont = False
            continue
        lead = len(line) - len(line.lstrip(' '))
        new = lead in (0, 2, 6) or (lead == 4 and TREE_ROW_START.match(line))
        # a wrap only of a row or a controller's line, and only where the
        # line would not have fitted on the one before
        if not new and cont and len(prev) + 1 + len(line.strip()) > 79:
            out[-1] = (out[-1][0], out[-1][1] + ' ' + line.strip())
        else:
            out.append((lead, ' '.join(line.split())))
            cont = new and lead in (4, 6)
        prev = line
    return out


TREE_HEADINGS = ('USB (rdcuxhci)', 'Thunderbolt / USB4 (rdcucm)', TREE_TAB)


def tree_list_faults(text):
    """Faults of one RDCUTR32 /set /show list, its wraps undone: the
    heading "Settings", then only tab headings, whole rows ("Name[
    (advanced)]: <now>; default <d>") and a controller's lines under a row,
    the "no setting matches" and pending lines; the last line complete."""
    if not (text or '').endswith('\n'):
        return 'truncated (no final line end)'
    entries = tree_entries(text)
    if not entries or entries[0] != (0, 'Settings'):
        return 'heading is not "Settings"'
    last = None
    for lead, t in entries[1:]:
        if lead == 2 and t in TREE_HEADINGS:
            last = 'tab'
        elif lead == 4 and last in ('tab', 'row', 'ctl') and \
                re.match(r'^RdcUsb\w+(?: \(advanced\))?: [^;]*; default \S.*$', t):
            last = 'row'
        elif lead == 6 and last in ('row', 'ctl') and re.match(r'^\S.*: \S', t):
            last = 'ctl'
        elif lead == 2 and (re.match(r'^No setting matches "[^"]*"\.$', t) or
                            re.match(r'^Changed by this RDC USB Tree and waiting for a restart: '
                                     r'(ehci:)?\w+(, (ehci:)?\w+)*$', t)):
            last = None
        else:
            return 'unrecognised line: ' + t[:40]
    return ''


def tree_tab_rows(text, tab=TREE_TAB, dups=None, details=None):
    """The rows under one tab's heading, name -> the value it shows
    ("Name[ (advanced)]: <now>; default <d>"); a name met twice under the
    tab is added to dups, and a row followed by a controller's line (6
    spaces; the Tree adds them only where the controllers differ) to
    details."""
    rows = {}
    inside = False
    last = None
    for lead, t in tree_entries(text):
        if lead == 2:
            inside = t == tab
            last = None
            continue
        m = re.match(r'^(RdcUsb\w+)(?: \(advanced\))?: (.*?); default ', t)
        if inside and lead == 4 and m:
            if m.group(1) in rows and dups is not None:
                dups.append(m.group(1))
            rows[m.group(1)] = m.group(2)
            last = m.group(1)
        elif inside and last and lead == 6 and t and details is not None:
            details.append(last)
    return rows


# The two watched rows' choices as the Tree names them: a row's value must
# be its number with exactly its choice's text, "N - text" or "N (text)", so
# that a line whose text says another value is in force is not taken for
# the number.
WATCHED_CHOICES = {('RdcUsbVendorConfig', 0): 'keep the first configuration',
                   ('RdcUsbVendorConfig', 1): 'choose the vendor-specific one',
                   ('RdcUsbForceBulkOnly', 0): 'UAS where supported',
                   ('RdcUsbForceBulkOnly', 1): 'Bulk-Only'}


def watched_number(name, now):
    """The number a watched row shows, only where its text is exactly that
    number's choice; None otherwise."""
    m = re.match(r'^(\d+)(?: - (.*)| \((.*)\))$', (now or '').strip())
    if not m:
        return None
    n = int(m.group(1))
    return n if WATCHED_CHOICES.get((name, n)) == (m.group(2) or m.group(3)) else None


def tree_number(now):
    """The number a row shows as its value now ("1 - on", "1 (on)", "8"), or
    None for any other text (absent, not a number, not the same on every
    controller, a machine-wide note)."""
    m = re.match(r'^(\d+)(?: |$)', now or '')
    return int(m.group(1)) if m and 'machine-wide' not in now else None


TREE_STEPS = (('tree-set1', 'tree-show1', {'RdcUsbVendorConfig': 1, 'RdcUsbForceBulkOnly': 0}),
              ('tree-set2', 'tree-show2', {'RdcUsbVendorConfig': 0, 'RdcUsbForceBulkOnly': 1}),
              ('tree-set3', 'tree-show3', {'RdcUsbVendorConfig': 1, 'RdcUsbForceBulkOnly': 0}),
              # the fallback phase: VendorConfig gone from the driver key, 0
              # machine-wide; the list shows the machine-wide 0
              ('tree-set4', 'tree-show4', {'RdcUsbVendorConfig': 0, 'RdcUsbForceBulkOnly': 0}))
# Each registry reading after a list: the values in the EHCI's driver key
# (None: absent), the types allowed (the INF's baseline either, a written
# value a REG_DWORD), and the machine-wide values.
DW = ('REG_DWORD',)
TREE_REGS = (({'RdcUsbVendorConfig': 1, 'RdcUsbForceBulkOnly': 0}, ('REG_DWORD', 'REG_BINARY'), (1, 0)),
             ({'RdcUsbVendorConfig': 0, 'RdcUsbForceBulkOnly': 1}, DW, (1, 0)),
             ({'RdcUsbVendorConfig': 1, 'RdcUsbForceBulkOnly': 0}, DW, (1, 0)),
             ({'RdcUsbVendorConfig': None, 'RdcUsbForceBulkOnly': 0}, DW, (0, 0)),
             ({'RdcUsbVendorConfig': 0, 'RdcUsbForceBulkOnly': 0}, DW, (0, 0)))


TREE_CTL_DESC = 'USB 2.0 Enhanced Host Controller (RDC)'


CLASS_KEY = 'HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Control\\Class\\'
MW_KEY = 'HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\RdcUsb'


def reg_sections(text):
    """REG.EXE QUERY output as [(full key path, {name: (type, value)})] in
    the order printed: each value under the key heading above it alone; a
    REG_DWORD as a number, a four-byte REG_BINARY as a number lowest byte
    first, any other value as its text. Value names are the registry's,
    without case: each is kept lower-case, and a name a key shows twice in
    any case reads ('DUPLICATE', None), which no check takes."""
    out = []
    for line in (text or '').replace('\r\n', '\n').split('\n'):
        if line.upper().startswith('HKEY_'):
            out.append((line.strip(), {}))
            continue
        m = re.match(r'^\s+(\S+)\s+(REG_\w+)\s*(.*?)\s*$', line)
        if not out or not m:
            continue
        name, kind, data = m.groups()
        name = name.lower()
        if name in out[-1][1]:
            out[-1][1][name] = ('DUPLICATE', None)
            continue
        if kind == 'REG_BINARY':
            data = re.sub(r'\s+', '', data)
        if kind == 'REG_DWORD' and re.match(r'^0x[0-9A-Fa-f]+$', data):
            out[-1][1][name] = (kind, int(data, 16))
        elif kind == 'REG_BINARY' and re.match(r'^[0-9A-Fa-f]{8}$', data):
            b = bytes.fromhex(data)
            out[-1][1][name] = (kind, b[0] | b[1] << 8 | b[2] << 16 | b[3] << 24)
        else:
            out[-1][1][name] = (kind, data)
    return out


def reg_machine_wide(text):
    """The values of Services\\RdcUsb from a REG.EXE QUERY of that key:
    the dump's first heading must be that exact key, held once, and only
    the values under it count (a subkey's heading after them ends them);
    None where it is not so."""
    secs = reg_sections(text)
    exact = [s for s in secs if s[0].upper() == MW_KEY.upper()]
    if len(exact) != 1 or not secs or secs[0][0].upper() != MW_KEY.upper():
        return None
    return exact[0][1]


def reg_class_keys(text):
    """REG.EXE QUERY ... /s of the USB class: {full key path: {name: (type,
    value)}} of the keys whose DriverDesc is rdcuehci's controller's."""
    return dict((k, v) for k, v in reg_sections(text)
                if v.get('driverdesc', (None, ''))[1] == TREE_CTL_DESC)


def tree_driver_key(text):
    """RDCUDEV show's first "driver = {class}\\NNNN" line: the EHCI's driver
    key under Control\\Class, or None."""
    for line in (text or '').replace('\r\n', '\n').split('\n'):
        m = re.match(r'^\s*driver\s*=\s*(\{[0-9A-Fa-f-]+\}\\[0-9]{4})\s*$', line, re.I)
        if m:
            return m.group(1)
    return None


def tree_registry(logs, exits=None):
    """Design record 0255: (ok, said) for the two values in rdcuehci's
    controller driver key, read with REG.EXE apart from the Tree after each
    list and after the fallback's set (TREE_REGS), and the machine-wide key
    as seeded, then as the fallback phase set it. The class key read is the
    one RDCUDEV names as the EHCI's driver key (tree-drv); the machine-wide
    values are those under the exact Services\\RdcUsb heading alone."""
    first = None
    others = None
    said = []
    exits = exits or {}
    drv = tree_driver_key(latest(logs, 'tree-drv'))
    if drv is None:
        return False, 'tree-drv: the EHCI\'s driver key not read'
    want_key = (CLASS_KEY + drv).upper()
    for k, (want, types, mw_want) in enumerate(TREE_REGS, 1):
        for q in ('tree-regq%d' % k, 'tree-mwq%d' % k):
            if exits.get(q) != 0:
                return False, 'EH EXIT %s %s (REG.EXE QUERY)' % (q, exits.get(q))
        dump = latest(logs, 'tree-reg%d' % k)
        if re.search(r'^ERROR', dump, re.M) or not re.search(r'^HKEY_', dump, re.M):
            return False, 'tree-reg%d: the class key not read whole' % k
        paths = [s[0].upper() for s in reg_sections(dump)]
        if len(paths) != len(set(paths)):
            return False, 'tree-reg%d: a class key shown twice' % k
        # every other USB class key's two watched values, as in the first
        # reading: no step may write them anywhere but the EHCI's key
        oth = dict((p.upper(), (v.get('rdcusbvendorconfig'), v.get('rdcusbforcebulkonly')))
                   for p, v in reg_sections(dump) if p.upper() != (CLASS_KEY + drv).upper())
        if others is None:
            others = oth
        elif oth != others:
            changed = sorted(set(oth) ^ set(others) | set(p for p in oth if p in others and oth[p] != others[p]))
            return False, 'tree-reg%d: another USB class key changed: %s' % (k, changed[0] if changed else '?')
        keys = reg_class_keys(dump)
        if len(keys) != 1:
            # the ICH9 set has one EHCI, the one controller rdcuehci runs here
            return False, 'tree-reg%d: %d rdcuehci controller keys, not 1' % (k, len(keys))
        for key, vals in sorted(keys.items()):
            if key.upper() != want_key:
                return False, 'tree-reg%d: rdcuehci key %s, not the EHCI\'s %s' % (k, key, drv)
            for n, v in want.items():
                got = vals.get(n.lower())
                if v is None:
                    if got is not None:
                        return False, 'tree-reg%d: key %s %s %s, not absent' % (k, key, n, got)
                elif got is None or got[0] not in types or got[1] != v:
                    return False, 'tree-reg%d: key %s %s %s, not %d (%s)' % (k, key, n, got, v, '/'.join(types))
        mwtext = latest(logs, 'tree-mw%d' % k)
        mw = reg_machine_wide(mwtext)
        if re.search(r'^ERROR', mwtext, re.M) or mw is None:
            return False, 'tree-mw%d: the machine-wide key not read whole' % k
        if mw.get('rdcusbvendorconfig') != ('REG_DWORD', mw_want[0]) or \
                mw.get('rdcusbforcebulkonly') != ('REG_DWORD', mw_want[1]):
            return False, 'tree-mw%d: the machine-wide key read as %s, not %s' % (k, mw, mw_want)
        if first is None:
            first = set(keys)
        elif set(keys) != first:
            return False, 'tree-reg%d: another controller key' % k
        said.append('reg%d %s' % (k, ','.join(sorted(x.rsplit('\\', 1)[-1] for x in keys))))
    return True, 'driver key %s; ' % drv + '; '.join(said) + '; machine-wide key as seeded, then the fallback 0'


def tree_settings(logs, exits):
    """Design record 0255: (ok, said) for the Tree's rdcuehci tab. Each of
    the three listings (before, after the set, after the put-back) ended 0
    and holds the tab with every listed row and not the logging row, and
    the two values as numbers: the INF's (1 and 0), the set ones (0 and
    1), the INF's again; the set and the put-back ended 0, 3 or 4."""
    said = []
    for log, step, want in TREE_STEPS:
        text = latest(logs, log)
        dups = []
        details = []
        rows = tree_tab_rows(text, TREE_TAB, dups, details)
        split = [n for n in want if n in details]
        if split:
            return False, '%s: %s listed with a line for each controller (one EHCI here)' % (log, split[0])
        if dups:
            return False, '%s: %s listed twice' % (log, dups[0])
        if exits.get(step) != 0:
            return False, 'EH EXIT %s %s' % (step, exits.get(step))
        fault = tree_list_faults(text)
        if fault:
            return False, '%s: %s' % (log, fault)
        if not rows:
            return False, '%s: no "%s" tab' % (log, TREE_TAB)
        lacking = [n for n in TREE_ROWS if n not in rows]
        if lacking:
            return False, '%s: rows missing: %s' % (log, ', '.join(lacking))
        if 'RdcUsbLogVerbosity' in rows:
            return False, '%s: RdcUsbLogVerbosity listed (the Logging level window sets it)' % log
        extra = [n for n in rows if n not in TREE_ROWS]
        if extra:
            return False, '%s: rows not rdcuehci\'s listed under its tab: %s' % (log, ', '.join(extra))
        got = dict((n, watched_number(n, rows[n])) for n in want)
        if got != want:
            return False, '%s: %s, not %s' % (log, '; '.join('%s %s' % (n, rows[n]) for n in sorted(want)),
                                             sorted(want.items()))
        said.append('%s %d/%d' % (log, got['RdcUsbVendorConfig'], got['RdcUsbForceBulkOnly']))
    for step in ('tree-set', 'tree-setback', 'tree-setfb'):
        if exits.get(step) not in (0, 3, 4):
            return False, 'EH EXIT %s %s' % (step, exits.get(step))
    return True, '%d rows; %s; set exit %s, put back exit %s, fallback set exit %s' % (
        len(TREE_ROWS), ', '.join(said), exits.get('tree-set'), exits.get('tree-setback'), exits.get('tree-setfb'))


def verdict(res):
    """0 every required check passed, 2 the reading ended and a required
    check failed or was not read, 1 it did not reach its end."""
    if not res.get('ended', {}).get('ok'):
        return 1
    return 0 if all(c['ok'] for n, c in res.items()
                    if not (n == 'interrupt-live' and c['ok'] is None)) else 2


def summary(res):
    """One line a check, in a fixed order."""
    order = ['install', 'driver', 'ehci-log', 'companions', 'kbd', 'stick', 'ended', 'logdoor']
    out = []
    for n in order + sorted(set(res) - set(order)):
        if n not in res:
            continue
        c = res[n]
        state = 'PASS' if c['ok'] else ('NOT READ' if c['ok'] is None else 'FAIL')
        out.append('%-12s %-8s %s' % (n, state, c['said']))
    return '\n'.join(out)
