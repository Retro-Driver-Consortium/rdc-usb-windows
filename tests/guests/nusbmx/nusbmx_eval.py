"""Task 11.27, record 0002 section 7. Pure evidence checks."""
import os
import re
import sys
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'rig98'))
from rig98_eval import reg_blocks, class_key, devnode_of

ORDINARY = ('s-clean', 's-nusb33', 's-nusb36', 's-left', 'p-file', 'p-inf',
            'p-rename', 'c-mix', 'c-filter', 's-usb20u')
FOCUSED = ('nusb-after', 'composite-storage', 'uas-fallback', 'safe-eject')
BLOCKED = {
    'migration-rollback': 'not read in release 1: needs the release 2 migration transaction',
}
LEGS = ORDINARY + FOCUSED + tuple(BLOCKED)
# rdcu_inst_nusb.c:1438: "supported and coherent", "cleanly absent",
# "unknown or inconsistent", "storage left by NUSB's uninstall".
# Record 0002 s7.5 rule 1: the clue alone changes nothing; rule 2:
# identical renamed copies are allowed; rule 3 and Q68: partial and LEFT.
CLEAN = 'cleanly absent'
COHERENT = 'supported and coherent'
UNKNOWN = 'unknown or inconsistent'
LEFT = "storage left by NUSB's uninstall"
EXPECTED = dict(zip(ORDINARY, (CLEAN, COHERENT, COHERENT, LEFT, UNKNOWN,
                              UNKNOWN, COHERENT, UNKNOWN, UNKNOWN, CLEAN)))
# rdcu_inst_nusb.c:1383-1424, console note texts, verbatim.
# eng.c:26146,26161,26192: stor_note is printed with word wrapping.
ROWS = {CLEAN: 'No USB storage driver was found; the RDC storage driver will be installed.',
        COHERENT: "NUSB's USB storage found and kept",
        LEFT: "NUSB 3.3's storage drivers are installed and complete; NUSB's own uninstall removed its USB 2.0 drivers. They will be used. Tick to move your USB drives to the RDC storage driver instead.",
        UNKNOWN: 'Setup cannot tell whose USB storage driver this is. It is left as it is, and the RDC storage driver is not installed. Found:'}
# Older console runs logged the choice in stor_front_install.
NOT_STAGED = (r'^storage: the front end is not staged \(list 0, nt 0, usb 1, '
              r'here 1, carried 1, bridge [01], outcome (\d+), chosen 0, nostorage 0\)$')
# rdcu_inst_nusb.h:324-327.
OUTCOME_ID = {UNKNOWN: 3, LEFT: 4}
# rdcu_inst_eng.c:26603 and :26625, input counts and non-migration line.
UNCHANGED = 'nusb: storage: nothing of it is changed by this run'
STORAGE_PLAN_ROW = re.compile(r'^[ \t]+rdcumsc: ([^\n]+)$', re.M)
STAGED = ('Copied rdcumsc.sys to SYSTEM32\\DRIVERS.',
          'Copied rdcumsc.inf to the INF folder.')  # eng.c:35917,35935


LOG_CLOCK = re.compile(r'^\[\d{2}:\d{2}:\d{2}\.\d{3}\] ', re.M)
USBSTOR_HASH = 'b92a6a1582287867d4950495c0a746f0f5d8831bc311061423f8645073e42d8c'


def outcome(text):
    return re.findall(r'^nusb: ([^;]+); profile ([^;]+); storage ([^,]+), usb2 ([^,]+), usb11 ([^;]+); uninstalled ([01]); items (\d+)$', text, re.M)


def storage_kept(text, *, earlier=False):
    rows = STORAGE_PLAN_ROW.findall(text)
    return (any(line.strip() == ROWS[COHERENT] for line in text.splitlines())
            and 'USB storage on Windows 98 SE:' not in text
            and (not rows or (earlier and all(row == 'kept' for row in rows))))


def storage_unselected(text, want):
    if any(marker in text for marker in STAGED):
        return False
    classifications = [found[0] for found in outcome(text)]
    rows = STORAGE_PLAN_ROW.findall(text)
    if want == COHERENT:
        return (classifications == [want] and storage_kept(text)
                and 'storage: the front end is not staged' not in text
                and any(line.startswith(UNCHANGED) for line in text.splitlines()))
    if rows:
        return (rows == ['not selected'] and classifications == [want]
                and any(line.startswith(UNCHANGED) for line in text.splitlines()))
    return (classifications in ([], [want])
            and re.findall(NOT_STAGED, text, re.M)
            == [str(OUTCOME_ID[want])])


def inventory(text):
    # eng.c:26384 binary SHA-256, :26451 effective INF SHA-256.
    out = {}
    for line in text.splitlines():
        m = re.fullmatch(r'nusb: (.+) ([0-9a-fA-F]{64}|absent|unreadable)', line)
        n = re.fullmatch(r'nusb: (.+) is [^ ]+ \(([0-9a-fA-F]{64})\)', line)
        if m or n:
            p, h = (m or n).groups()
            out[p.lower()] = h.lower()
    return out


def storage_nodes(logs, tag):
    enum = reg_blocks(logs.get('enum-' + tag, ''))
    cls = reg_blocks(logs.get('class-' + tag, ''))
    dyn = logs.get('dyn-' + tag, '')
    nodes = []
    for path, vals in enum.items():
        tail = path.split('\\ENUM\\', 1)[-1]
        if 'E0STICK0001' not in tail and not tail.startswith('RDCUMS\\'):
            continue
        key = class_key(cls, vals.get('Driver')) or {}
        status = devnode_of(dyn, tail)
        if not status or status[0] != 0 or status[1] is None or not status[1] & 8:
            continue
        nodes.append((tail.startswith('USB\\'), vals, key))
    return nodes if enum and cls and dyn else None


def binding(logs, tag):
    nodes = storage_nodes(logs, tag)
    if nodes is None:
        return None
    parents, disks = [], []
    for parent, _, key in nodes:
        driver = key.get('NTMPDriver', key.get('PortDriver', '')).upper()
        (parents if parent else disks).append(driver)
    if 'USBSTOR.SYS' in parents and 'USBMPHLP.PDR' in disks:
        return 'nusb'
    if 'RDCUMSC.SYS' in parents and 'RDCUMSIO.PDR' in disks:
        return 'rdcu'
    if tag in ('removed', 'stopped') and (parents or disks):
        return 'other'
    return 'none'


COMPOSITE_ID = r'USB\RDCUXHCI_COMPOSITE&VID_46F4&PID_FF01\E0STICK0001'
COMPOSITE_USB = r'USB\VID_46F4&PID_FF01&MI_00\E0STICK0001&00'
COMPOSITE_HID = r'USB\VID_46F4&PID_FF01&MI_01\E0STICK0001&01'
FALLBACK_USB = r'USB\VID_174C&PID_5106\E0STICK0001&BOT'


def live_binding(text, tag):
    """Read the converged, linked live snapshot. None means incomplete."""
    nodes = {}
    volume = None
    for line in text.upper().splitlines():
        fields = line.split('|')
        role = fields[0].lower()
        if role == 'volume' and len(fields) == 2 and volume is None:
            volume = fields[1]
            continue
        if len(fields) != 6 or role in nodes:
            return None, None
        _, instance, parent, status, key, driver = fields
        if (not re.fullmatch(r'[0-9A-F]{8}', status) or int(status, 16) & 0x0a != 0x0a
                or not re.fullmatch(r'[^\\|]+\\[^\\|]+', key) or not driver):
            return None, None
        nodes[role] = (instance, parent, driver)
    composite = tag == 'composite'
    roles = {'usb', 'port', 'disk'} | ({'root', 'hid'} if composite else set())
    if nodes.keys() != roles or not re.fullmatch(r'[D-N]:', volume or ''):
        return None, None
    usb, usb_parent, usb_driver = nodes['usb']
    port, port_parent, port_driver = nodes['port']
    disk, disk_parent, _ = nodes['disk']
    if composite:
        if (nodes['root'][:2] != (COMPOSITE_ID, '-') or nodes['hid'][:2] !=
                (COMPOSITE_HID, COMPOSITE_ID) or (usb, usb_parent) != (COMPOSITE_USB, COMPOSITE_ID)):
            return None, None
    elif (usb, usb_parent) != (FALLBACK_USB, '-'):
        return None, None
    if (port_parent != usb or disk_parent != port
            or not port.startswith(('USBSTOR\\', 'RDCUMS\\'))
            or not disk.startswith(('SCSI\\', 'ESDI\\')) or '-' in (usb_driver, port_driver)):
        return None, None
    owner = {('USBSTOR.SYS', 'USBMPHLP.PDR'): 'nusb',
             ('RDCUMSC.SYS', 'RDCUMSIO.PDR'): 'rdcu'}.get((usb_driver, port_driver), 'other')
    return owner, volume


def forced_bot_report(report, serial):
    # USB Tree wraps the Transport field and prefixes each detail line with "| ".
    ports = []
    for block in re.split(r'\n\s*\n', report):
        details = [line.split('| ', 1)[1].strip() for line in block.splitlines() if '| ' in line]
        if 'Serial number: ' + serial in details and any(
                line.startswith('USB port 3 on ') for line in details):
            ports.append(' '.join(details))
    return len(ports) == 1 and ports[0].count('Transport:') == 1 and re.search(
        r'Transport:\s+Bulk-Only(?: \(interface 0\))? '
        r'\(the device offers UAS too; RdcUsbForceBulkOnly is set on this controller\)',
        ports[0]) is not None


def focused_checks(lines, logs, leg, back, evidence, profile):
    cs = []

    def add(name, value, detail=''):
        cs.append((name, value, detail))

    def matches(prefix, expected):
        seen = [line[len(prefix):].strip() for line in lines if line.startswith(prefix)]
        if not seen:
            return None
        return len(seen) == 1 and bool(seen[0]) and seen[0].split()[0] in expected

    def stages(*markers):
        return [line for line in lines if line in markers] == list(markers)

    def disk(tag, owners, file):
        if tag in ('fallback', 'composite'):
            text = logs.get('live-' + tag, '')
            owner, volume = live_binding(text, tag)
            ready = 'E0 READY %s volume %s' % (tag, volume)
            pattern = re.compile(r'E0 (?:EXIT ' + tag + r'-ready .*|READY ' + tag + r' volume .*)')
            add('readiness-' + tag, owner is not None and
                [line for line in lines if pattern.fullmatch(line)] ==
                ['E0 EXIT ' + tag + '-ready 0', ready],
                text.strip() if owner is None else volume)
        else:
            owner = binding(logs, tag)
        add('binding-' + tag, None if owner is None else owner in owners, owner or 'incomplete evidence')
        for op in ('write', 'read'):
            add(tag + '-' + op, matches('E0 CHECK %s-%s ' % (tag, op), ('PASS',)))
        add('host-' + file, back.get(file))

    def gated_order(tag, *markers):
        _, volume = live_binding(logs.get('live-' + tag, ''), tag)
        write_prefix = 'E0 CHECK ' + tag + '-write PASS '
        writes = [line for line in lines if line.startswith(write_prefix)]
        return (volume is not None and writes == [write_prefix + volume + '\\RAND1.BIN']
                and stages('E0 WANT plug stick', 'E0 EXIT ' + tag + '-ready 0',
                           'E0 READY %s volume %s' % (tag, volume), writes[0],
                           'E0 CHECK ' + tag + '-read PASS', *markers))

    def hash_inventory(tag):
        return {p: h for p, h in inventory(logs.get('log-' + tag, '')).items()
                if re.fullmatch('[0-9a-f]{64}', h)}

    add('ended', 'E0 END' in lines)
    for name, codes in (('prepare', ('0',)), ('list', ('0',)), ('install', ('0', '3'))):
        add('exit-' + name, matches('E0 EXIT ' + name + ' ', codes))
    want = COHERENT if leg in ('uas-fallback', 'safe-eject') else CLEAN
    initial = outcome(logs.get('log-list', ''))
    add('initial-outcome', len(initial) == 1 and initial[0][0:2] ==
        (want, '3.3' if want == COHERENT else 'none'))
    install = logs.get('log-install', '')
    add('initial-choice', all(marker in install for marker in STAGED) if want == CLEAN
        else storage_unselected(install, want))

    if leg == 'nusb-after':
        disk('before', ('rdcu',), 'RAND1.BIN')
        disk('after', ('rdcu', 'nusb'), 'RAND2.BIN')
        setup = 'E0 NUSB SETUP ' + profile
        add('setup-order', stages('E0 PHASE 3 nusbmx', 'E0 CHECK before-read PASS', setup,
                                  'E0 PHASE 4 nusbmx', 'E0 CHECK after-read PASS',
                                  'E0 EXIT after 0', 'E0 END'))
        found = outcome(logs.get('log-after', ''))
        observed = found[0][0] if len(found) == 1 else None
        expected = COHERENT if binding(logs, 'after') == 'nusb' else UNKNOWN
        add('after-classification', observed == expected and found[0][1:4] ==
            (profile, 'whole', 'whole') and found[0][5] == '0'
            and (int(found[0][6]) > 0 if expected == UNKNOWN else found[0][6] == '0'))
        if expected == UNKNOWN:
            add('rdc-binding-reported', 'on the RDC driver, with no record of the move'
                in logs.get('log-after', ''))
        display = logs.get('out-after', '')
        add('after-row', storage_kept(display, earlier=True) if expected == COHERENT
            else ROWS[UNKNOWN] in ' '.join(display.split()))
        add('after-read-only', UNCHANGED in logs.get('log-after', ''))
        add('nusb-files-installed', USBSTOR_HASH not in hash_inventory('list').values()
            and any(p.endswith('\\usbstor.sys') and h == USBSTOR_HASH
                    for p, h in hash_inventory('after').items()))
    elif leg == 'composite-storage':
        disk('composite', ('rdcu',), 'RAND1.BIN')
        add('same-device-functions', evidence.get('model') == 'child<usb-storage-kbd>'
            and evidence.get('usb-serial') == 'E0STICK0001'
            and evidence.get('usb-interfaces') == [[0, 0, '08/06/50'], [1, 0, '03/01/01']])
        add('hid-input', matches('E0 CHECK composite-hid ', ('PASS',)) is True
            and evidence.get('hid-key') is True
            and gated_order('composite', 'E0 WANT composite key', 'E0 READY composite key',
                            'E0 EXIT composite-key 0', 'E0 CHECK composite-hid PASS', 'E0 END'))
    elif leg == 'uas-fallback':
        add('force-bot-before-plug', stages('E0 EXIT force-bot 0', 'E0 WANT plug stick'))
        add('dual-protocol-model', evidence.get('model') == 'child<usb-uas-storejet>'
            and evidence.get('usb-serial') == 'E0STICK0001'
            and evidence.get('speed-mbps') == 5000
            and evidence.get('usb-version') == 0x0300
            and evidence.get('usb-interfaces') == [[0, 0, '08/06/50'], [0, 1, '08/06/62']])
        add('exit-transport', matches('E0 EXIT transport ', ('0',)))
        add('forced-bot-transport', forced_bot_report(logs.get('transport', ''), 'E0STICK0001'))
        completions = evidence.get('bot-completions')
        add('bulk-only-io', evidence.get('bot-alt-zero') is True and isinstance(completions, list)
            and all(op in completions for op in (0x28, 0x2a)))
        disk('fallback', ('nusb',), 'RAND1.BIN')
        add('exit-fallback', matches('E0 EXIT fallback ', ('0',)))
        add('fallback-order', gated_order('fallback', 'E0 EXIT transport 0', 'E0 EXIT fallback 0', 'E0 END'))
        found = outcome(logs.get('log-fallback', ''))
        add('fallback-classification', len(found) == 1 and found[0][0:2] == (COHERENT, '3.3'))
    elif leg == 'safe-eject':
        disk('before', ('nusb',), 'RAND1.BIN')
        add('windows-stop', matches('E0 EXIT eject ', ('0',)))
        answer = ' '.join(logs.get('eject', '').split())
        add('windows-safe-to-unplug', 'Windows has stopped ' in answer
            and 'You can now unplug the device.' in answer)
        add('volume-gone', matches('E0 CHECK eject-gone ', ('PASS',)))
        add('binding-stopped', binding(logs, 'stopped') == 'none')
        add('stop-before-unplug', stages('E0 CHECK before-read PASS', 'E0 WANT tree eject box',
                                       'E0 EXIT eject 0', 'E0 CHECK eject-gone PASS',
                                       'E0 WANT unplug stick', 'E0 CHECK replug-read PASS', 'E0 END')
            and evidence.get('attached-after-stop') is True
            and evidence.get('detached-after-stop') is True)
        disk('replug', ('nusb',), 'RAND2.BIN')
    return cs


def checks(lines, logs, leg, order='before', back=None, *, evidence=None, profile='3.3'):
    logs = {key: LOG_CLOCK.sub('', text) if key.startswith('log-') else text
            for key, text in logs.items()}
    if leg in BLOCKED:
        return [('release-1-reading', None, BLOCKED[leg])]
    if leg in FOCUSED:
        cs = focused_checks(lines, logs, leg, back or {}, evidence or {}, profile)
        cs.append(('unique-log-blocks', not any(re.search(r'#\d+$', key) for key in logs), ''))
        return cs
    cs = []
    def add(name, value, detail=''):
        cs.append((name, value, detail))
    def contains(name, key, needle):
        text = logs.get(key)
        add(name, None if text is None else needle in (' '.join(text.split()) if key.startswith('out-') else text), needle)
    want = EXPECTED[leg]
    add('ended', 'E0 END' in lines)
    for name in ('prepare', 'list', 'install') + (('update',) if order == 'before' else ()):
        codes = [l.split()[-1] for l in lines if l.startswith('E0 EXIT ' + name + ' ')]
        # NUSB's own uninstall ends prepare on these legs; its code is unknown.
        allowed = ('0', '3', '4') if leg == 'p-inf' and name in ('install', 'update') else ('0', '3')
        accepted = (all(re.fullmatch(r'-?\d+', c) for c in codes)
                    if name == 'prepare' and leg in ('s-left', 's-nusb36')
                    else all(c in allowed for c in codes))
        add('exit-' + name, None if not codes else accepted)
    stages = ('list', 'after') if order == 'after' else ('list', 'boot', 'updated', 'final')
    for stage in stages:
        text = logs.get('log-' + stage)
        found = outcome(text or '')
        expected = want
        if stage == 'after' and found:
            expected = found[0][0]
        elif stage == 'final' and leg == 'c-filter':
            # The planted device is no longer present after host removal.
            expected = COHERENT
        add('outcome-' + stage, None if text is None else len(found) == 1 and found[0][0] == expected and expected in (CLEAN, COHERENT, LEFT, UNKNOWN))
        if found:
            profile = '3.6' if leg == 's-nusb36' else 'none' if expected == CLEAN else '3.3'
            add('profile-' + stage, found[0][1] == profile if expected != UNKNOWN else found[0][1] in ('3.3', '3.6'))
            add('left-' + stage, found[0][5] == ('1' if expected == LEFT else '0'))
            add('items-' + stage, int(found[0][6]) > 0 if expected == UNKNOWN else found[0][6] == '0')
        contains('inputs-' + stage, 'log-' + stage, 'nusb: bindings: storage on NUSB ')
        contains('unchanged-' + stage, 'log-' + stage, UNCHANGED)
    markers = {'p-file': 'nusb: item: USBSTOR.SYS: not there',
               'p-inf': 'nusb: item: USBNTMAP.INF: not there',
               'c-mix': 'nusb: item: USBSTOR.SYS: not a file of NUSB 3.3 or 3.6'}
    if leg in markers:
        contains('starting-defect', 'log-list', markers[leg])
    if leg == 'c-filter':
        for stage in ('list', 'boot', 'updated'):
            text = logs.get('log-' + stage)
            add('missing-filter-' + stage, None if text is None else bool(re.search(
                r'filters naming a missing file [1-9][0-9]*,', text)))
    if leg == 's-usb20u':
        contains('clue-alone', 'log-list', 'USB20U 1 (a clue)')
    if order == 'after':
        contains('initial-row', 'out-list', ROWS[CLEAN])
        for i, needle in enumerate(STAGED):
            contains('initial-stage-%d' % i, 'out-install', needle)
        add('after-setup-launched', 'E0 NUSB SETUP 3.3' in lines)
        # START returns immediately. The post-restart file read is the
        # witness that NUSB did install, even if the outcome is mixed.
        add('after-setup-files', any(path.endswith('\\usbstor.sys') and sha == USBSTOR_HASH
                                    for path, sha in inventory(logs.get('log-after', '')).items()))
        add('after-list-exit', 'E0 EXIT after 0' in lines)
        add('after-row-read', bool(logs.get('out-after', '').strip()))
        return cs
    if want == COHERENT:
        display = logs.get('out-list')
        add('storage-row', None if display is None else storage_kept(display))
    else:
        contains('storage-row', 'out-list', ROWS[want])
    if leg == 'p-inf':
        # rdcu_inst_core.c:10320, appended by eng.c:26150.
        contains('lone-inf-hazard', 'out-list', 'USBSTOR.INF is in the INF folder without USBNTMAP.INF')
    for phase in ('install', 'update'):
        text = logs.get('log-' + phase)
        if want == CLEAN:
            contains('choice-' + phase, 'log-' + phase, STAGED[0])
        else:
            add('choice-' + phase, None if text is None else storage_unselected(text, want))
        for i, needle in enumerate(STAGED):
            text = logs.get('out-' + phase)
            add('stage-%s-%d' % (phase, i), None if text is None else (needle in text) == (want == CLEAN))
    before, after = inventory(logs.get('log-list', '')), inventory(logs.get('log-final', ''))
    own = ('usbd.sys', 'usbhub.sys', 'uhcd.sys', 'openhci.sys', 'usb.inf')
    kept = {p: h for p, h in before.items() if re.fullmatch('[0-9a-f]{64}', h)
            and want != CLEAN and (leg == 's-nusb36' or p.rsplit('\\', 1)[-1] not in own)}
    add('hashes-read', len(before) >= 16 and len(after) >= 16 and not any(h == 'unreadable' for h in before.values()))
    add('hashes-kept', all(after.get(p) == h for p, h in kept.items()) if before and after else None)
    serve = want in (CLEAN, COHERENT, LEFT)
    expected_driver = 'rdcu' if want == CLEAN else 'nusb'
    for tag in ('new', 'known', 'hub', 'restart', 'updated', 'removed'):
        for section in ('other', 'ios', 'enum', 'class', 'dyn'):
            text = logs.get(section + '-' + tag)
            add('%s-%s-read' % (tag, section), None if text is None else bool(text.strip()))
        b = binding(logs, tag)
        expected_bindings = (('none',) if tag == 'removed' else
                             (expected_driver,) if serve else ('nusb', 'rdcu', 'none'))
        add('binding-' + tag, None if b is None else b in expected_bindings)
    add('binding-update-equal', binding(logs, 'restart') == binding(logs, 'updated') if binding(logs, 'restart') is not None else None)
    for tag in ('new', 'known', 'hub', 'restart'):
        if serve or binding(logs, tag) in ('rdcu', 'nusb'):
            for rw in ('write', 'read'):
                prefix = 'E0 CHECK %s-%s ' % (tag, rw)
                values = [l[len(prefix):].split()[0] for l in lines if l.startswith(prefix)]
                add(tag + '-' + rw, None if not values else values == ['PASS'])
    add('copy-in-flight', 'E0 NOTE big-copy at the unplug: running' in lines if serve or binding(logs, 'new') in ('nusb', 'rdcu') else True)
    add('unplug', 'E0 WANT unplug stick' in lines)
    add('replug', 'E0 WANT plug hstick' in lines)
    for name in ('uninstall', 'final'):
        add('exit-' + name, ('E0 EXIT ' + name + ' 0') in lines or ('E0 EXIT ' + name + ' 3') in lines)
    if serve:
        for name in ('RAND1.BIN', 'RAND2.BIN', 'RAND3.BIN'):
            add('host-' + name, (back or {}).get(name))
    return cs


def verdict(cs):
    bad = [n for n, ok, *_ in cs if ok is not True]
    return ('FAIL' if bad else 'PASS'), bad


def exit_code(lines, cs):
    return 1 if 'E0 END' not in lines else 2 if verdict(cs)[1] else 0
