"""Guest evidence judge; absent replies are NOT READ, never success."""
# Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.

import re
import plan as p

STORAGE = r'^USB\\VID_46F4&PID_0001(?!&)'
AUDIO = r'^USB\\(?:RDCUXHCI_COMPOSITE&)?VID_46F4&PID_0002(?=\\|$)'
HUB = r'^USB\\(?:RDCUXHCI_HUB&)?VID_0409&PID_55AA(?!&)'
HS_HUB = r'^USB\\(?:RDCUXHCI_HUB&)?VID_0409&PID_55AB(?=\\|$)'


def tree(text):
    out = []
    for line in text.splitlines():
        fields = [v.strip() for v in line.split('|')]
        if len(fields) != 5 or not fields[0].isdigit():
            continue
        st = re.fullmatch(r'status=([0-9A-Fa-f]{8})', fields[1])
        pr = re.fullmatch(r'problem=(\d+)', fields[2])
        out.append(dict(depth=int(fields[0]), status=int(st[1], 16) if st else None,
                        problem=int(pr[1]) if pr else None,
                        id=fields[3].upper(), name=fields[4]))
    return out


def registry(text):
    sections = {}
    key = None
    for line in text.replace('\x00', '').splitlines():
        if line.startswith('[') and line.endswith(']'):
            key = line[1:-1].upper()
            sections[key] = {}
        m = re.fullmatch(r'"([^"]+)"="(.*)"', line)
        if m and key:
            sections[key][m[1].upper()] = m[2].replace('\\\\', '\\')
    return sections


def bound(instance, enums, classes):
    node = next((v for k, v in enums.items() if k.endswith('\\' + instance)), {})
    if node.get('SERVICE'):
        return node['SERVICE'].lower()
    key = node.get('DRIVER', '').upper()
    software = next((v for k, v in classes.items() if key and k.endswith('\\' + key)), {})
    return software.get('NTMPDRIVER', software.get('SERVICE', '')).lower().removesuffix('.sys')


def pirq_install_exits(lines, tag):
    return [line.split()[3:] for line in lines if line.split()[:3] == ['E0', 'EXIT', tag]]


def pirq_install_restart(lines):
    marker = 'E0 RESTART install'
    return (pirq_install_exits(lines, 'install') == [['4']]
            and not pirq_install_exits(lines, 'install-retry')
            and lines.count(marker) == 1
            and any(line.split() == ['E0', 'EXIT', 'install', '4']
                    for line in lines[:lines.index(marker)]))


def pirq_install_block(lines):
    first = pirq_install_exits(lines, 'install')
    retry = pirq_install_exits(lines, 'install-retry')
    marker = 'E0 RESTART install'
    logs = 'logs/install.txt and logs/install-out.txt'
    retry_logs = ' plus logs/install-retry.txt and logs/install-retry-out.txt'
    if len(first) != 1 or len(first[0]) != 1 or not first[0][0].isdigit():
        return 'NOT READ', 'install did not report a unique exit code'
    code = first[0][0]
    if retry:
        if len(retry) != 1 or len(retry[0]) != 1 or not retry[0][0].isdigit():
            return 'NOT READ', 'install retry did not report a unique exit code'
        if lines.count(marker) != 1:
            return 'NOT READ', 'install retry did not report a unique restart'
        split = lines.index(marker) + 1
        if not pirq_install_restart(lines[:split]) or pirq_install_exits(lines[split:], 'install-retry') != retry:
            return 'NOT READ', 'install retry did not follow an exit 4 and restart'
        code = retry[0][0]
    elif code in ('0', '3') and marker in lines:
        return 'NOT READ', 'unexpected install restart after a successful exit'
    elif code == '4' and marker in lines:
        if not pirq_install_restart(lines):
            return 'NOT READ', 'install did not report a unique restart after exit 4'
        return 'NOT READ', 'install requested a restart but no retry exit was recorded; see ' + logs + retry_logs
    if code in ('0', '3'):
        return None
    reason = ' (manual steps remain)' if code == '4' else ''
    if retry:
        return 'FAIL', 'install exited 4, then retry exited %s%s; see %s' % (code, reason, logs + retry_logs)
    return 'FAIL', 'install exited %s%s; see %s' % (code, reason, logs)


def judge(name, rec, logs):
    if name == 'x50uasp':
        import uasp
        return uasp.judge(rec, logs)
    bad, missing = [], []
    lines = rec.get('lines', [])
    system, kind = rec['guest'], rec['controller']
    xp_pirq = p.xp_pirq(system, kind)
    if xp_pirq:
        blocked = pirq_install_block(lines)
        if blocked:
            verdict, reason = blocked
            return dict(name=name, verdict=verdict, detail=[reason] + rec.get('host_errors', []))
    if name in p.skips(system, kind):
        return dict(name=name, verdict='NOT READ', detail=[p.skips(system, kind)[name]])
    selected = p.controllers(kind, system)
    begin, end = 'E0 LEG %s begin' % name, 'E0 LEG %s end' % name
    if lines.count(begin) != 1 or lines.count(end) != 1:
        missing.append('unique guest begin/end markers')
    elif lines.index(begin) >= lines.index(end):
        bad.append('end before begin')
    segment = lines[lines.index(begin):lines.index(end) + 1] if begin in lines and end in lines else []

    def log_block(tag):
        first, last = 'E0 LOG-BEGIN ' + tag, 'E0 LOG-END ' + tag
        if segment.count(first) != 1 or segment.count(last) != 1:
            missing.append('unique completed guest log block ' + tag)
        elif segment.index(first) >= segment.index(last):
            bad.append('invalid guest log block order ' + tag)
        if any(k.startswith(tag + '_') and k[len(tag) + 1:].isdigit() for k in logs):
            missing.append('ambiguous repeated guest log block ' + tag)

    def check(key):
        readings = [s.split()[3] for s in segment if s.startswith('E0 CHECK ' + key + ' ')]
        if 'FAIL' in readings:
            bad.append('guest check ' + key)
        elif readings != ['PASS']:
            missing.append('guest check ' + key)

    def exit0(key):
        readings = [s.split()[3] for s in segment if s.startswith('E0 EXIT ' + key + ' ')]
        if readings and any(v != '0' for v in readings):
            bad.append('operation refused/restart needed: ' + key)
        elif readings != ['0']:
            missing.append('operation result: ' + key)

    enum = registry(logs.get(name + '-enum', ''))
    classes = registry(logs.get(name + '-class', ''))
    log_block(name + '-enum')
    if system in ('98se', 'me'):
        log_block(name + '-class')
    snapshots = {}
    for stage in p.stages(name):
        tag = name + '-' + stage
        rows = tree(logs.get('tree-' + tag, ''))
        log_block('tree-' + tag)
        if not rows:
            missing.append('guest snapshot ' + tag)
        snapshots[stage] = rows
        # E0CM walks the complete present tree, including stopped nodes.
        # Bound the checks to the selected PCI branches, not unrelated
        # legacy devices the base may deliberately leave unconfigured.
        branch, scope = None, []
        for row in rows:
            if branch is not None and row['depth'] <= branch:
                branch = None
            ctrl = next((c for c in selected if row['id'].startswith(p.pci(c, kind, system))), None)
            if ctrl:
                branch = row['depth']
                expected = p.binding(system, ctrl, rec.get('ehci_driver'))
                actual = bound(row['id'], enum, classes)
                if not actual:
                    missing.append('driver binding ' + ctrl)
                elif actual != expected:
                    bad.append('driver binding %s: %s, expected %s' % (ctrl, actual, expected))
            if branch is not None:
                scope.append(row)
        if len({r['id'] for r in scope}) != len(scope):
            bad.append('duplicate instance ID in ' + tag)
        healthy = stage not in ('disabled', 'restarted')
        for row in scope:
            if healthy:
                if row['problem'] is None or row['status'] is None:
                    missing.append('devnode status ' + row['id'])
                elif row['problem'] != 0 or not row['status'] & 8:
                    bad.append('%s: problem=%s, started=%s' % (row['id'], row['problem'], bool(row['status'] & 8)))
        for ctrl in selected:
            found = [r for r in rows if r['id'].startswith(p.pci(ctrl, kind, system))]
            if len(found) != 1:
                (bad if rows else missing).append('one controller ' + ctrl + ' in ' + tag)
            disabled = (not healthy and (name != 'x20hcd' or ctrl == 'ehci' or
                                        (stage == 'restarted' and ctrl == 'xhci')))
            if disabled and len(found) == 1 and (found[0]['problem'] != 22 or
                                                found[0]['status'] is None or found[0]['status'] & 8):
                bad.append('Code 22 and stopped required for ' + ctrl + ' in ' + tag)
        # Keep only the tested branch for device identity and counts.
        snapshots[stage] = scope

    def nodes(stage, pattern):
        return [r for r in snapshots.get(stage, []) if re.search(pattern, r['id'], re.I)]

    def one(stage, pattern):
        found = nodes(stage, pattern)
        if len(found) != 1:
            (bad if snapshots.get(stage) else missing).append('one device %s in %s' % (pattern, stage))
        return found

    def usb_ids(stage):
        prefixes = ('USB\\VID_', 'USB\\RDCUXHCI_COMPOSITE&', 'USB\\RDCUXHCI_HUB&', 'HID\\', 'USBSTOR\\')
        return sorted(r['id'] for r in snapshots.get(stage, []) if r['id'].startswith(prefixes))

    def identity(before, after):
        left, right = usb_ids(before), usb_ids(after)
        if not left or not right:
            missing.append('device identities before and after')
        elif left != right:
            bad.append('devices lost/re-created or duplicate devnodes')

    def storage(stage):
        tag = name + '-' + stage
        one(stage, STORAGE)
        check(tag + '-write')
        check(tag + '-read')
        got, want = rec.get('os_readback', {}).get(tag), rec.get('rand_sha256')
        if not got or not want:
            missing.append('host storage readback ' + tag)
        elif got != want:
            bad.append('host storage readback differs ' + tag)

    def keyboard(stage):
        tag = name + '-' + stage
        check(tag)
        token = rec.get('kbd_tokens', {}).get(tag)
        if not token or 'E0 KBD ' + token not in segment:
            missing.append('USB keyboard token ' + tag)

    def mouse(stage):
        tag = name + '-' + stage
        got = rec.get('mouse', {}).get(tag)
        if not got:
            missing.append('mouse reading ' + tag)
        elif not got.get('usb_mouse_active') or got.get('pixels_changed', 0) <= 0:
            bad.append('USB mouse did not move ' + tag)

    def audio(stage):
        tag = name + '-' + stage
        one(stage, AUDIO)
        # Audio interfaces may be grouped into one function collection;
        # requiring two MI devnodes would reject that legitimate binding.
        if not nodes(stage, r'^USB\\VID_46F4&PID_0002&MI_'):
            (bad if snapshots.get(stage) else missing).append('composite interface devnode ' + tag)
        exit0(tag + '-play')
        got = rec.get('os_audio', {}).get(tag)
        if got is None:
            missing.append('phase audio capture ' + tag)
        elif not got.get('heard'):
            bad.append('phase tone not heard ' + tag)

    if name in p.MODELS:
        import models
        if name in ('x11psi', 'x12pirq', 'x12pirqoff'):
            storage('plugged')
            if name.startswith('x12'):
                mouse('plugged')
        elif name == 'x13vl805':
            keyboard('hub')
            mouse('hub')
            hubs = nodes('hub', HS_HUB)
            if len(hubs) != 1:
                missing.append('one High-Speed single-TT hub')
            else:
                children = []
                for row in snapshots['hub'][snapshots['hub'].index(hubs[0]) + 1:]:
                    if row['depth'] <= hubs[0]['depth']:
                        break
                    if row['id'].startswith('USB\\VID_'):
                        children.append(row)
                if len(children) < 2:
                    missing.append('both children below High-Speed hub')
        else:
            exit0('x14uac-playing-play')
            log_block('x14uac-usbaudio')
            if not nodes('playing', r'^USB\\VID_'):
                missing.append('audio device below selected controller')
        tag = name + '-' + p.stages(name)[-1]
        exit0('report-' + tag)
        log_block('report-' + tag)
        report = logs.get('report-' + tag, '')
        blocks = re.split(r'USB host controller \(', report, flags=re.I)[1:]
        opened = []
        for block in blocks:
            instance = re.search(r'Instance ID:\s*(PCI\\[^\r\n]+)', block, re.I)
            if instance and instance[1].upper().startswith(p.pci('xhci', kind)) and re.search(r'Opened as:\s*\S+', block, re.I):
                opened.append(block)
        if len(opened) != 1:
            missing.append('USB Tree opened selected controller')
        failed, absent = models.evidence(name, rec, logs)
        bad.extend(failed)
        missing.extend(absent)
    elif name == 'x05idle':
        if usb_ids('idle'):
            bad.append('idle bus was not empty')
        seconds = rec.get('idle_seconds')
        if seconds is None:
            missing.append('host-timed guest idle marker pair')
        elif seconds < 299:
            bad.append('empty-bus idle shorter than five minutes')
        storage('plugged')
    elif name == 'x06fs':
        keyboard('root')
        keyboard('hub')
        mouse('hub')
        keyboard('nested')
        mouse('nested')
        for stage, count in (('hub', 1), ('nested', 2)):
            hubs = nodes(stage, HUB)
            if len(hubs) != count:
                (bad if snapshots.get(stage) else missing).append('Full-Speed hub count in ' + stage)
                continue
            # Parent/child depth is guest evidence, not QMP's info usb.
            if count == 2 and hubs[1]['depth'] <= hubs[0]['depth']:
                bad.append('second hub is not below the first')
            if count == 2:
                between = snapshots[stage][snapshots[stage].index(hubs[0]) + 1:
                                           snapshots[stage].index(hubs[1])]
                if any(row['depth'] <= hubs[0]['depth'] for row in between):
                    bad.append('second hub is outside the first hub subtree')
            children = []
            for row in snapshots[stage][snapshots[stage].index(hubs[-1]) + 1:]:
                if row['depth'] <= hubs[-1]['depth']:
                    break
                if row['id'].startswith('USB\\VID_') and '&MI_' not in row['id']:
                    children.append(row['id'])
            if len(set(children)) < 2:
                missing.append('Full-Speed keyboard and mouse below this hub: ' + stage)
    elif name == 'x04xp':
        for stage in ('first', 'replug'):
            storage(stage)
            audio(stage)
        identity('first', 'replug')
    elif name in ('x07ena', 'x09reen'):
        for ctrl in selected:
            exit0(name + '-disable-' + ctrl)
            exit0(name + '-enable-' + ctrl)
        identity('before', 'after')
        for stage in ('before', 'after'):
            if name == 'x07ena':
                storage(stage)
                keyboard(stage)
                audio(stage)
            else:
                mouse(stage)
    elif name == 'x20hcd':
        for op in ('disable-ehci', 'restart-disable', 'restart-enable', 'enable-ehci'):
            exit0(name + '-' + op)
        for stage in ('before', 'after'):
            tag = name + '-' + stage
            exit0('report-' + tag)
            report = logs.get('report-' + tag, '')
            log_block('report-' + tag)
            # Only controller sections count: a PCI inventory entry elsewhere
            # in the whole-machine report must not rescue a missing USB door.
            blocks = re.split(r'USB host controller \(', report, flags=re.I)[1:]
            for ctrl in selected:
                found = []
                for block in blocks:
                    instance = re.search(r'Instance ID:\s*(PCI\\[^\r\n]+)', block, re.I)
                    if instance and instance[1].upper().startswith(p.pci(ctrl, kind, system)) and re.search(
                            r'Opened as:\s*\S+', block, re.I):
                        found.append(block)
                if len(found) != 1:
                    missing.append('USB Tree opened controller ' + ctrl + ' ' + stage)
    if kind in ('ehci', 'mixed') and system in ('2000', 'xp'):
        results = [v for v in lines if v.startswith('E0 EXIT ehci-havedisk ')]
        if not results or any(v.split()[-1] not in ('0', '3') for v in results):
            missing.append('explicit RDC EHCI havedisk install')
    if rec.get('host_errors'):
        missing.append('host stimulus/collection error: ' + '; '.join(rec['host_errors']))
    # The installer's 3 is a finished install that asks for the restart the rig then makes (rdcu_inst_core.c inst_exit_code).
    allowed = ('0', '3', '4') if system in ('98se', 'me') and selected == ('xhci',) else ('0', '3')
    # Exit 4 only defers to the binding and started-node checks above.
    if not xp_pirq and not any(
            s.split()[:3] == ['E0', 'EXIT', 'install'] and s.split()[3:4] in ([code] for code in allowed)
            for s in lines):
        missing.append('successful guest install')
    return dict(name=name, verdict='FAIL' if bad else ('NOT READ' if missing else 'PASS'),
                detail=list(dict.fromkeys(bad + missing)))
