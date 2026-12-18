"""The upgrade reading's checks (README.md, "The upgrade"; design record
0002, section 6.9, items 1 and 2; design record 0056), read on the host
from what the guest sent: its COM1 lines and its logs by name. Used by
inst_run.py --upgrade (Windows 2000 to 10, guest/UPLEG.CMD, lines "R ...")
and upg_9x.py (Windows 98 SE and ME, guest/UPLEG9.BAT, lines "E0 ...").
Pure: no guest, no file. Python 3, standard library only.

  checks(lines, logs, how, family, expect, readback)

how is 'switch' (the upgrade), 'noswitch' (the script installer without
/upgrade) or 'ref' (xHCI98's own uninstall and this package's install, the
end state's reference); family 'nt' or '9x'; expect '1131' (a build of
task 11.31 alone: the finish checks and keeps the journal, removes
nothing, and after three charged attempts the take-up writes the spent
result and removes the trigger) or '1132' (with task 11.32: the finish
ends the journal and removes the trigger). readback maps a file the guest
wrote to the stick to True where the host read it back equal.

Returns a list of [name, ok, detail]; ok is True, False, or None where
the reading has nothing to judge (a phase not reached), which a verdict
counts as not passed.
"""

import ntpath
import re
from pathlib import PureWindowsPath

CTRL = 'VEN_1B36&DEV_000D'


# Release gate evidence from upgrade/x98. Keep its requirements independent
# of which old script installer readings a package has already passed.
_GATE_CTRL = 'pci\\' + CTRL.lower()
_GATE_UAS = 'usb\\vid_46f4&pid_0003'
_GATE_STOREJET = 'usb\\vid_174c&pid_5106'
_GATE_BOT = 'usb\\vid_46f4&pid_0001'
_GATE_KBD = 'usb\\vid_0627&pid_0001'
_GATE_OLD = re.compile(r'\b(?:xhci(?!pio)|stor98)[\w.-]*', re.I)
_GATE_TREE = re.compile(r'(\d+) \| status(?:=([0-9a-f]+|-)|-cr=\d+) \| problem=(\d+|-) \| (.+?) \| (.*)',
                        re.I)
_GATE_REBOUND_NATIVE = {
    '98se': {'usbhub', 'usbhub20', 'usbhub2', 'usbstor', 'hidusb', 'kbdhid'},
    'me': {'usbhub', 'usbhub20', 'usbhub2', 'usbstor', 'hidusb', 'kbdhid'},
    '2000': {'usbhub', 'usbhub20', 'usbstor', 'hidusb', 'kbdhid', 'disk', 'partmgr', 'volume'},
    'xp': {'usbhub', 'usbhub20', 'usbstor', 'hidusb', 'kbdhid', 'disk', 'partmgr', 'volume'},
    '764': {'usbhub', 'usbstor', 'hidusb', 'kbdhid', 'disk', 'partmgr', 'volume', 'volmgr'},
    '1064': {'usbhub', 'usbhub3', 'usbstor', 'uaspstor', 'hidusb', 'kbdhid',
             'disk', 'partmgr', 'volume', 'volmgr'},
}


def gate_summary(rec):
    """Summarize the package identity independently of check verdicts."""
    hashes = rec.get('hashes', {}).get('package')
    digest = rec.get('package_manifest_sha256')
    return [f'package: {digest} ({len(hashes)} files)'] if hashes and digest else []


def _gate_rows(text, kind, fields):
    return [tuple(s.lower() for s in row[1:]) for line in text.splitlines()
            if (row := line.split('\t'))[0] == kind and len(row) == fields + 1]


def _gate_read(text, *names):
    rows = _gate_rows(text, 'read', 2)
    return all([v for k, v in rows if k == n] == ['1'] for n in names)


def _gate_bin(path):
    return PureWindowsPath(path).name.lower()


def _gate_process(text):
    return any(re.search(r'\bxhcitr(?:32|64)?\.exe\b', exe)
               for exe, in _gate_rows(text, 'process', 1))


def _gate_tree_run(text):
    return any(re.search(r'\bxhcitr(?:32|64)?\.exe\b', value)
               for _, _, _, value in _gate_rows(text, 'run', 4))


def gate_trigger(text):
    if not _gate_read(text, 'run', 'services'):
        return None
    return (any(name == 'rdcufin' for name, _, _ in _gate_rows(text, 'svc', 3))
            or any(name == 'rdc usb upgrade' or 'rdcufin.exe' in value
                   for _, _, name, value in _gate_rows(text, 'run', 4)))


def _gate_devs(text, nine):
    rows = _gate_rows(text, 'dev', 7)
    return {did: dict(binding=(miniport or loader) if nine else service,
                      loader=loader if nine else '',
                      ids='|'.join((compatible, hardware)), inf=inf)
            for did, service, compatible, hardware, miniport, loader, inf in rows}


def _gate_tree(text):
    result, parent = {}, []
    for line in text.splitlines():
        m = _GATE_TREE.fullmatch(line)
        if m is None:
            continue
        depth, status, problem, did, desc = m.groups()
        depth, did = int(depth), did.lower()
        del parent[depth:]
        result[did] = (tuple(parent), None if status in (None, '-') or problem == '-' else
                       problem == '0' and bool(int(status, 16) & 8), desc.lower())
        parent.append(did)
    return result


def _gate_stack(tree, devs, uas_prefix=_GATE_UAS):
    controllers = [d for d in tree if d.startswith(_GATE_CTRL)]
    roles = dict(controller=controllers)
    branch = {d: node for d, node in tree.items()
              if d in controllers or any(c in node[0] for c in controllers)}
    roles['root hub'] = [d for d in branch if 'root_hub' in d]
    roles['hub'] = [d for d in branch if d not in roles['root hub'] and
                    ('class_09' in devs.get(d, {}).get('ids', '') or
                     ' hub' in branch[d][2] or d.startswith('usb\\rdcuxhci_hub'))]
    for role, prefix in (('keyboard', _GATE_KBD), ('UAS', uas_prefix), ('BOT', _GATE_BOT)):
        roles[role] = [d for d in branch if d.startswith(prefix)]
    return branch, roles


def _gate_bound(binding, name):
    return bool(re.search(r'(?:^|[|,* \\])' + re.escape(name) + r'(?:[.,| ]|$)', binding))


def _gate_driver(dev):
    return re.sub(r'\.(?:sys|pdr|vxd|mpd)$', '', _gate_bin(dev.get('binding', '')))


def _gate_native_ios_disk(did):
    return did.startswith('esdi\\') and '\\rdcuuas&iosdisk&' in did


def _gate_uas_disks(branch, uas, nine, usbstor=False):
    prefix = ('rdcuuas\\iosdisk\\', 'xhciuas\\disk&') if nine else ('rdcuuas\\disk&', 'scsi\\disk&')
    if usbstor and not nine:
        # Issue 0089, streams off: the drive's Bulk-Only identity under Windows' USBSTOR.
        prefix = ('usbstor\\disk&',)
    return [d for d, (parents, _, _) in branch.items()
            if d.startswith(prefix) and any(parent in uas for parent in parents)]


def _gate_rebound_allowed(guest, did, devs, parents, roles, uas_after):
    dev = devs.get(did)
    if dev is None:
        return False
    binding = dev['binding']
    driver = _gate_driver(dev)
    if did in roles['controller'] or did in roles['root hub']:
        return driver == 'rdcuxhci'
    if did in roles['BOT']:
        return driver == 'usbstor'
    if did in roles['UAS']:
        return bool(uas_after) and driver == uas_after
    if did in roles['keyboard']:
        return driver == 'hidusb'
    if did in roles['hub']:
        return driver == 'rdcuxhci' or (
            driver in ('usbhub', 'usbhub2', 'usbhub20', 'usbhub3')
            and driver in _GATE_REBOUND_NATIVE.get(guest, ()))
    if did.startswith('rdcuuas\\iosdisk\\'):
        return (guest in ('98se', 'me') and driver == 'rdcuasio' and dev['loader'] == '*ios'
                and any(parent in roles['UAS'] for parent in parents))
    if guest in ('98se', 'me') and _gate_native_ios_disk(did):
        parent = parents[-1] if parents else ''
        bridge = devs.get(parent, {})
        return (not binding and _gate_bin(dev['inf']) == 'diskdrv.inf'
                and parent.startswith('rdcuuas\\iosdisk\\')
                and _gate_driver(bridge) == 'rdcuasio' and bridge['loader'] == '*ios'
                and any(parent in roles['UAS'] and _gate_driver(devs.get(parent, {})) == 'rdcuas'
                        for parent in parents[:-1]))
    if guest in ('98se', 'me') and any(parent in roles['BOT'] for parent in parents):
        if did.startswith('usbstor\\disk'):
            return driver == 'usbmphlp' and dev['loader'] == '*ios' and _gate_bin(dev['inf']) == 'usbntmap.inf'
        if did.startswith('scsi\\') and not binding:
            return (_gate_bin(dev['inf']) == 'diskdrv.inf'
                    and any(parent.startswith('usbstor\\disk') for parent in parents))
    if guest not in ('98se', 'me') and did.startswith('storage\\volume\\') and not binding:
        return _gate_bin(dev['inf']) == 'volume.inf'
    if guest in ('xp', '2000') and did.startswith('storage\\removablemedia\\') and not binding:
        return (_gate_bin(dev['inf']) == 'volume.inf' and parents
                and parents[-1].startswith('usbstor\\disk&')
                and any(parent in roles['BOT'] for parent in parents))
    return driver in _GATE_REBOUND_NATIVE.get(guest, ())


def _gate_usb_id(did):
    return did.startswith(('usb\\', 'usbstor\\', 'uaspstor\\', 'hid\\', 'scsi\\',
                           'rdcuuas\\', 'xhciuas\\', 'esdi\\', 'xhci98\\', 'storage\\',
                           'root\\legacy_xhci', 'root\\legacy_rdcu', _GATE_CTRL))


def gate_registry_only(registry, tree):
    """The raw Enum rows for absent USB-related instances."""
    live = _gate_tree(tree)
    return [line for line in registry.splitlines()
            if len(row := line.split('\t')) == 8 and row[0] == 'dev' and
            _gate_usb_id(row[1].lower()) and row[1].lower() not in live]


def _gate_old_device(devs, tree, nine, rdc=False):
    for did, dev in devs.items():
        binding = '|'.join(filter(None, (dev['binding'], dev['loader']))) if nine else dev['binding']
        if _GATE_OLD.search(binding) or (rdc and re.search(r'\brdcu\w+', binding)):
            return f'{did} ({"live" if did in tree else "registry only"}) = {binding}'
    return None


def _gate_rw(rec, text, tag):
    rows = _gate_rows(text, 'rw', 3)
    want = rec.get('random_sha256')
    letters = []
    for role in ('uas', 'bot'):
        proof = [(letter, ok) for item, letter, ok in rows if item == role]
        if len(proof) != 1:
            return None, f'{tag} {role} write/read line missing or repeated'
        letter, ok = proof[0]
        if not re.fullmatch(r'[d-z]', letter) or ok != '1':
            return False, f'{tag} {role} drive {letter}, write/read {ok}'
        name = tag + role[0].upper() + '.BIN'
        copies = [(rec.get(key) or {}).get(name) for key in ('readback_sha256', 'disk_sha256')]
        if not want or not all(copies):
            return None, f'{tag} {letter}: missing SHA-256 evidence for {name}'
        if any(got != want for got in copies):
            return False, f'{tag} {letter}: SHA-256 differs for {name}'
        letters.append(letter.upper())
    return letters[0] != letters[1], f'{tag} UAS {letters[0]}: BOT {letters[1]}: SHA-256 {want}'


def gate_logged_exit(log):
    endings = re.findall(r'(?im)^[ \t]*(?:\[[^\]\r\n]+\][ \t]*)?exit (\d+)[ \t]*\r?$', log)
    return int(endings[-1]) if endings else None


def gate_xp_signing_wait(code, companion, setup):
    if code not in (124, 125, 999) or gate_logged_exit(setup) is not None:
        return False
    # A prior prompt that was answered does not explain the current exit.
    _, marker, frame = companion.rpartition('XP signing foreground: ')
    if not marker:
        return False
    lines = frame.splitlines()
    return (bool(re.fullmatch(r'#32770 (?:Software|Hardware) Installation, PID ([1-9]\d*), installer PID \1',
                              lines[0] if lines else ''))
            and any(line.startswith(('XP signing control SysLink: ', 'XP signing control Static: '))
                    and 'has not passed Windows Logo testing' in line for line in lines)
            and 'XP signing control Button: &Continue Anyway' in lines
            and any(line in ('XP signing control Button: &STOP Installation',
                             'XP signing control Button: &STOP Installation ') for line in lines)
            and 'XP signing click sent' not in lines)


def _gate_log_exit(log, code):
    if code is None or not log:
        return None
    if code not in (0, 3):
        return False
    ending = gate_logged_exit(log)
    return None if ending is None else ending == code


def _gate_leftover_paths(text, *earlier):
    """xHCI98 search directories still named by 9x DevicePath."""
    dirs = {'c:\\xhci98'}
    for evidence in (text, *earlier):
        dirs.update(ntpath.normpath(path) for state, path in _gate_rows(evidence, 'x98-install', 2)
                    if state == 'present' and path)
    windows = next((path for path, in _gate_rows(text, 'windows-dir', 1)), '')
    return sorted({path for value, in _gate_rows(text, 'devicepath', 1) for item in value.split(';')
                   if (path := ntpath.normpath(item.strip(' "').replace('%windir%', windows)
                                               .replace('%systemroot%', windows))) in dirs})


def gate_x98_install_dir(text):
    rows = _gate_rows(text, 'x98-install', 2)
    if len(rows) == 1 and rows[0][0] == 'present' and rows[0][1]:
        return rows[0][1]
    return ''


def _gate_x98_console(log, registry, uninstall=False):
    ending = gate_logged_exit(log)
    if ending not in (None, 0, 3):
        return False, f'xHCI98 console exit {ending}'
    rows = _gate_rows(registry, 'x98-install', 2)
    if ending is None or len(rows) != 1 or rows[0][0] not in ('present', 'absent'):
        return None, 'xHCI98 console exit or HKLM\\Software\\xhci98\\InstallDir unread'
    state, path = rows[0]
    expected = state == 'absent' if uninstall else state == 'present' and bool(path)
    return expected, f'xHCI98 console exit {ending}, InstallDir {state} {path}'.rstrip()


def _gate_leftovers(log, prior, final, nine=False, source='', *, finish_log=''):
    """Compare explicit claims with the INF and service inventories."""
    relevant = [re.sub(r'^(?:\[[^\]]+\]\s*)?(?:finish:\s*)?', '', line.strip(), flags=re.I)
                for line in (log + '\n' + finish_log).splitlines()
                if re.search(r'leftovers:|left by an earlier xhci98|\bupgrade: removals:|'
                             r'\bxhci98:\s+(?:leftovers?|removed|kept|not removed|not read)\b|'
                             r'\bdevice entries not read whole\b|\bupgrade: put back:', line, re.I)]
    for line in relevant:
        if re.fullmatch(r'upgrade: removals: some are left', line, re.I):
            return False, line
    if not log or not _gate_read(prior, 'inf', 'services') or not _gate_read(final, 'inf', 'services'):
        return None, 'missing Setup or inventory evidence'
    if nine and any(len(_gate_rows(text, 'devicepath', 1)) != 1 for text in (prior, final)):
        return None, 'missing 9x DevicePath evidence'
    before = _gate_rows(prior, 'inf-owner', 3)
    after = _gate_rows(final, 'inf-owner', 3)
    old_infs = sorted(ntpath.normpath(name) for name, old, own in after if old == '1' and own == '0')
    services = {name for name, _, _ in _gate_rows(final, 'svc', 3)}
    remaining = sorted(n for n in services if _GATE_OLD.search(n)) + old_infs
    remaining += _gate_leftover_paths(final, source, prior)
    rollback = 'upgrade: put back: the check after the restart failed'
    if remaining and any(line.lower() == rollback for line in relevant):
        return False, rollback + ' (xHCI98 entries still present: ' + ', '.join(remaining) + ')'
    stopped = re.search(
        r'(?im)^(?:finish: )?(upgrade: stopped after \d+ attempts; state '
        r'(?:rollback failed;|checked; left: [1-9]\d* device entr(?:y|ies)\b).*)$',
        finish_log)
    if remaining and stopped:
        return False, stopped[1].rstrip() + ' (xHCI98 entries still present: ' + ', '.join(remaining) + ')'
    for line in relevant:
        if re.search(r'\bnot (?:read|listed)\b', line, re.I):
            return None, line
    summaries = [line for line in relevant if re.fullmatch(
        r'leftovers: \d+ found(?:, offer \d+)?|upgrade: removals: (?:ended|'
        r'\d+ removed, \d+ at the restart, \d+ kept, \d+ failed)', line, re.I)]
    if not summaries:
        return None, 'no leftover inventory or upgrade removal summary in the log'
    for line in relevant:
        lower = line.lower()
        target = re.search(r'(?:staged INF |removed INF )(.+?\.inf)\b', lower, re.I)
        if target:
            path = ntpath.normpath(target[1].strip(' "'))
            name = _gate_bin(path)
            own = any(own == '1' and ntpath.normpath(item) in (path, name)
                      for item, _, own in before + after)
            if any(phrase in lower for phrase in ('left by an earlier', 'leftover ',
                                                  'removed inf ', 'removed staged inf ')):
                if own or 'retro driver consortium' in name or name.startswith('rdcu'):
                    return False, line
            if re.search(r'\b(?:xhci98: removed inf|removed staged inf)\b', lower) and any(
                    item == path or item == name for item in old_infs):
                return False, line + ' (matching INF still exists)'
        if 'removed' in lower and 'not removed' not in lower:
            svc = re.search(r'(?:services[\\ ]|service\s+)((?:xhci|stor98)\w*)', lower)
            if svc and svc[1] in services:
                return False, line + ' (service still exists)'
    if any(re.match(r'leftovers: 0 found\b', line, re.I) for line in summaries):
        if (any(old == '1' and own == '0' for _, old, own in before)
                or any(_GATE_OLD.search(name) for name, _, _ in _gate_rows(prior, 'svc', 3))
                or _gate_leftover_paths(prior, source)):
            return False, 'Setup reports zero leftovers while the before-Setup inventory lists xHCI98'
    if remaining:
        return False, 'xHCI98 entries still present after Setup: ' + ', '.join(remaining)
    if not finish_log:
        return None, 'finish log missing'
    return True, summaries[-1]


def _gate_tree_menu(log, screenshots, targets):
    states, evidence = {}, []
    for role in ('disk', 'device'):
        name = 'TE' + role.upper() + '.TXT'
        text = log(name)
        rows = re.findall(r'(?m)^X98 TREE ' + role + r' menu ([0-9A-F]{4}) ([^\r\n]+)', text)
        if len(rows) == 1 and len(targets[role]) == 1 and rows[0][1].lower() != targets[role][0]:
            return False, f'{role} observed {rows[0][1]}, expected {targets[role][0]}'
        state = (int(rows[0][0], 16) if len(rows) == 1 and role in screenshots
                 and targets[role] == [rows[0][1].lower()] else None)
        states[role] = state
        if state is None:
            evidence.append(f'{role} unread ({text.strip() or name})')
        else:
            evidence.append(f'{role} {"disabled" if state & 3 else "enabled"} '
                            f'(0x{state:04x}, {rows[0][1]}, final-tree-{role}.png)')
    return (False if any(state is not None and state & 3 for state in states.values())
            else None if None in states.values() else True), '; '.join(evidence)


def _gate_uas_owner(tag, text, tree, branch, uas, devs, expected, nine):
    if not tree or not expected or not _gate_read(text, 'enum'):
        return None, f'{tag} tree, expected service or Enum was not read'
    disks = _gate_uas_disks(branch, uas, nine, expected == 'usbstor')
    ids = uas + disks
    actual = [(d, devs.get(d, {}).get('binding', 'no Enum row')) for d in ids]
    detail = f'{tag} expected {expected}, device and disk bindings {actual}'
    if len(uas) != 1 or len(disks) != 1:
        return False, detail
    if any(branch[d][1] is None for d in ids):
        return None, detail
    device, disk = uas[0], disks[0]
    owned = (_gate_driver(devs.get(device, {})) == expected
             and _gate_driver(devs.get(disk, {})) == ('rdcuasio' if nine else 'disk')
             and (not nine or devs[disk]['loader'] == '*ios'))
    return owned and all(branch[d][1] for d in ids), detail


def _gate_uninstall_detail(registry, tree, tree_read):
    # Preserve the spelling and order of the guest's paths and service names.
    residue = [line.partition('\t')[2] for line in registry.splitlines()
               if line.startswith(('rdc-key\t', 'rdc-binding\t'))]
    if not residue:
        # Older captures contain the same service and binding names in svc/dev rows.
        for line in registry.splitlines():
            fields = line.split('\t')
            if len(fields) == 4 and fields[0] == 'svc' and fields[1].lower().startswith('rdcu'):
                residue.append(fields[1])
            elif len(fields) == 8 and fields[0] == 'dev' and (
                    fields[2].lower().startswith('rdcu') or '\\legacy_rdcu' in fields[1].lower()):
                residue.append('\t'.join(fields[1:3]))
    ps2 = []
    for line in registry.splitlines():
        fields = line.split('\t')
        if len(fields) == 8 and fields[0] == 'dev' and re.search(
                r'pnp030[0-9a-f]|ps2_keyboard', '|'.join(fields[1:5]), re.I):
            ps2.append(fields[1])
    ps2_ids = {did.lower() for did in ps2}
    live_rows = []
    tree_lines = tree.splitlines()
    for line in tree_lines:
        match = _GATE_TREE.fullmatch(line)
        if match and (match[4].lower() in ps2_ids or
                      re.search(r'pnp030[0-9a-f]|ps/2.*keyboard', line, re.I)):
            live_rows.append(line)
    registry_lines = registry.splitlines()
    registry_complete = (registry.startswith('version\t') and registry.endswith('\n')
                         and registry_lines[-1] in ('read\tinf\t0', 'read\tinf\t1')
                         and _gate_read(registry, 'enum', 'services', 'run', 'process'))
    tree_complete = (tree_read and tree.endswith('\n') and len(tree_lines) >= 2
                     and tree_lines[-1] == 'X98 tree complete' and tree_lines[0].startswith('0 | ')
                     and all(_GATE_TREE.fullmatch(line) for line in tree_lines[:-1]))
    residue_text = '\n'.join(residue) if residue else 'none' if registry_complete else 'unread'
    ps2_text = '\n'.join(live_rows) if live_rows else 'none' if tree_complete else 'unread'
    ps2_registry = ', '.join(ps2) if ps2 else 'none' if registry_complete else 'unread'
    return (f'registry residue:\n{residue_text}\n'
            f'PS/2 registry IDs: {ps2_registry}\nPS/2 live tree:\n{ps2_text}')


def _gate_arp_state(text):
    """'absent' when the regdump of xHCI98's uninstall key says the key is not there
    (error 2), 'present' when it lists values, None when not read or another error."""
    lines = [line for line in text.splitlines() if line.strip()]
    if not lines:
        return None
    errors = [line.split('	') for line in lines if len(line.split('	')) == 4
              and line.split('	')[1:3] == ['', 'absent']]
    if len(errors) == len(lines) == 1:
        return 'absent' if errors[0][3].strip() == '2' else None
    return None if errors else 'present'


def _gate_finish_boots(log, rec=None):
    """The starts after Setup that left any reading (registry, Setup log or uninstall key),
    and those the run's receipt lists as booted: each is judged, and one whose registry
    snapshot is missing reads as unread."""
    ran = set((rec or {}).get('boots') or ())
    return [b for b in ('F1', 'F2', 'F3', 'F4', 'F5')
            if b in ran or any(log(b + name) for name in ('REG.TXT', 'SETUP.LOG', 'ARP.TXT'))]


def _gate_rollback_out(rec, log):
    """Issue 0089: the finish's check failed and a device restore failed; xHCI98's Tree
    value and its uninstall entry must still be out at every start after it."""
    boots = _gate_finish_boots(log, rec)
    finish = '\n'.join(log(b + 'SETUP.LOG') for b in boots)
    if not boots:
        return None, 'no start after Setup read'
    failed_check = "upgrade: check: a filter list names one of xHCI98's" in finish
    failed_restore = re.search(r'upgrade rollback: apply failed: PCI\\', finish) is not None
    arp = [(b, _gate_arp_state(log(b + 'ARP.TXT'))) for b in (*boots, 'A0')]
    unread = [b for b, state in arp if state is None]
    present = [b for b, state in arp if state == 'present']
    regs = [(b, log(b + 'REG.TXT')) for b in (*boots, 'A0')]
    unread += [b for b, text in regs if not _gate_read(text, 'run', 'process')]
    # Its Tree registered, or running, at any start: a Tree back for one start counts.
    run = [b for b, text in regs if _gate_tree_run(text) or _gate_process(text)]
    detail = (f'starts {boots}, check failed {failed_check}, controller restore failed '
              f'{failed_restore}, uninstall entry present at {present}, not read at {unread}, '
              f'Tree value at {run}')
    if not (failed_check and failed_restore):
        return None, 'premise not reached: ' + detail
    # The attempts spent: the rollback's last word, after which nothing retries it.
    if not re.search(r'upgrade: stopped after \d+ attempts; state rollback failed', finish):
        return None, 'the attempts not spent: ' + detail
    if present or run:
        return False, detail
    if unread:
        return None, detail
    return True, detail


_GATE_UAS_FIXTURE = 'USB\\VID_46F4&PID_0003\\X98UAS01'


def _gate_uas_redo(rec, log):
    """Issue 0089, the maintainers' decision refining Q2258: a UAS drive that did not start
    on rdcuas at the finish is reinstalled by Windows, the controllers kept, never rolled
    back; xHCI98's uninstall entry gone at every start after it."""
    boots = _gate_finish_boots(log, rec)
    if not boots:
        return None, 'no start after Setup read'
    # Each start's copy is a snapshot of the same append-only log: the order is judged in the
    # latest one alone, so that a line of an earlier copy cannot stand in for it.
    finish = log(boots[-1] + 'SETUP.LOG')
    if not finish.strip():
        return None, f'{boots[-1]} SETUP.LOG unread'
    # The fixture's drive, by its own id, through each step in order.
    drive = re.escape(_GATE_UAS_FIXTURE)
    steps = [rf'upgrade: check: UAS parent {drive} not working on rdcuas: binding rdcuas, '
             r'state 0, status 0x[0-9A-F]{8}, problem [1-9]',
             rf'upgrade: UAS drive {drive}: device node removed',
             r"upgrade: UAS drives ready: the xhciuas service gone, no INF of xHCI98's left",
             rf'upgrade: UAS drive {drive}: \S+ re-enumerated: 0x00000000',
             rf'upgrade: UAS drive {drive} reinstalled by Windows',
             rf'upgrade: done; .*UAS drive {drive} reinstalled by Windows']
    found, at = [], 0
    for step in steps:
        match = re.compile(step, re.I).search(finish, at)
        found.append(match is not None)
        if match:
            at = match.end()
    noted, removed, ready, reenumerated, reinstalled, said = found
    rolled = 'upgrade journal: rolling back' in finish or 'upgrade rollback:' in finish
    arp = [(b, _gate_arp_state(log(b + 'ARP.TXT'))) for b in (*boots, 'A0')]
    unread = [b for b, state in arp if state is None]
    present = [b for b, state in arp if state == 'present']
    unread += [b for b in (*boots, 'A0') if not _gate_read(log(b + 'REG.TXT'), 'run', 'process')]
    tree = [b for b in (*boots, 'A0') if _gate_tree_run(log(b + 'REG.TXT')) or
            _gate_process(log(b + 'REG.TXT'))]
    detail = (f'starts {boots}, in order: drive noted not started {noted}, node removed {removed}, '
              f'ready {ready}, parent re-enumerated {reenumerated}, reinstalled {reinstalled}, said in the result {said}, rolled back {rolled}, '
              f'uninstall entry present at {present}, Tree at {tree}, not read at {unread}')
    if not noted:
        return None, 'premise not reached: ' + detail
    if rolled or present or tree or not (removed and ready and reenumerated and reinstalled
                                         and said):
        return False, detail
    if unread:
        return None, detail
    return True, detail


_GATE_UNJ = r'Software\RdcUsb\Uninstall'
_GATE_FIN_NODE = r'SYSTEM\CurrentControlSet\Enum\Root\LEGACY_RDCUFIN'
_GATE_GAVE_UP = 'uninstall journal: removal incomplete, will retry at the next start'
_GATE_REMOVED_NODE = r'legacy node ROOT\LEGACY_RDCUFIN\0000: removed'
_GATE_REMOVAL_DONE = 'No part of this package was found. Removal complete.'


def _gate_finish_line_count(text, message):
    return sum(re.sub(r'^(?:\[\d\d:\d\d:\d\d\.\d+\] )?(?:finish: )?', '', line) == message
               for line in text.splitlines())


def _gate_dump_absent(text, key):
    # The probe uses the same label for failed opens. Require Windows' missing-key code.
    return text.lower().splitlines() in ([key.lower() + '\t\tabsent\t2'],
                                        [key.lower() + '\t\tabsent\t3'])


def _gate_giveup_checks(rec, log, add, uninstall, pre_boot_log):
    first, second = log('U1RUN.LOG'), log('U0RUN.LOG')
    pending, final = log('U1JRN.TXT'), log('U0JRN.TXT')
    registry = log('U1REG.TXT')
    trigger = any(name == 'rdcufin' for name, _, _ in _gate_rows(registry, 'svc', 3))
    retry_pending = any(re.fullmatch(r'resuming(?::[12])?', value)
                        for name, kind, value in _gate_rows(pending.lower(), _GATE_UNJ.lower(), 3)
                        if name == 'state' and kind == 'sz')
    gave_up = _gate_finish_line_count(first, _GATE_GAVE_UP) > _gate_finish_line_count(
        pre_boot_log, _GATE_GAVE_UP)
    wizard = rec.get('giveup_wizard') is True
    identity_changed = 'identity changed' in first.lower()
    giveup_read = None
    if identity_changed:
        giveup_read = False
    elif first and pending and _gate_read(registry, 'services'):
        giveup_read = gave_up and retry_pending and trigger and wizard
    add('giveup-read', giveup_read,
        f'U1 give-up line {gave_up}, pending journal {retry_pending}, trigger {trigger}, '
        f'unanswered wizard screenshot {wizard}, identity changed {identity_changed}')

    dump = log('U1NODE.TXT')
    removed = _gate_finish_line_count(first, _GATE_REMOVED_NODE) > _gate_finish_line_count(
        pre_boot_log, _GATE_REMOVED_NODE)
    absent = _gate_dump_absent(dump, _GATE_FIN_NODE)
    add('node-removed-at-giveup', removed and absent if first and dump else None,
        f'U1 legacy node removal line {removed}, Enum key absent {absent}')

    closed = _gate_dump_absent(final, _GATE_UNJ)
    completed = _gate_finish_line_count(second, _GATE_REMOVAL_DONE) > _gate_finish_line_count(
        first, _GATE_REMOVAL_DONE)
    add('retry-finishes', uninstall == 'PASS' and closed and completed
        if first and second and final and uninstall != 'NOT-READ' else None,
        f'U0 uninstall {uninstall}, journal absent {closed}, new completion line {completed}')


def gate_checks(rec, log):
    """Read the release gate logs. A missing prerequisite cannot pass a check."""
    checks = {}

    def add(name, status, evidence):
        checks[name] = {'status': {True: 'PASS', False: 'FAIL', None: 'NOT-READ'}[status],
                        'evidence': evidence}

    def view(tag):
        text = log(tag + 'REG.TXT')
        tree = _gate_tree(log(tag + 'TREE.TXT'))
        if tag + 'TREE.TXT' not in rec.get('tree_reads', ()):
            tree = {}
        return text, tree, _gate_devs(text, nine)

    guest = rec.get('guest')
    nine = guest in ('98se', 'me')
    mode = rec.get('mode')
    uas_prefix = _GATE_STOREJET if rec.get('uas_fixture') == 'storejet' else _GATE_UAS
    uas_before = (rec.get('uas_before') or '').lower()
    uas_after = (rec.get('uas_after') or '').lower()
    # Issue 0089: every controller streamless. The drive's Bulk-Only identity
    # (its serial with "&BOT") is Windows' USBSTOR's; UAS transport there is
    # the failure.
    streams_off = bool(rec.get('streams_off'))
    if streams_off:
        uas_after = 'usbstor'
    trace = rec.get('uas_trace')
    if trace and 'usb_uas_command ' not in trace:
        trace = None
    pre, pre_tree, pre_devs = view('P0')
    during, during_tree, _ = view('P1') if mode != 'present' else (pre, pre_tree, pre_devs)
    first, first_tree, first_devs = view('A0')
    final, final_tree, final_devs = view('A1')
    removed, removed_tree, removed_devs = view('U0')
    setup_log = log('SETUP.LOG')
    code = rec.get('setup_exit')
    add('setup-exit', False if code not in (None, 0, 3) else _gate_log_exit(setup_log, code),
        f'Setup window exit {code}, SETUP.LOG {len(setup_log)} characters')

    if nine:
        add('x98-install', *_gate_x98_console(log('X98INST.LOG'), pre))
        if mode == 'gone':
            add('x98-uninstall', *_gate_x98_console(log('X98UNIN.LOG'), during, uninstall=True))

    branch, roles = _gate_stack(pre_tree, pre_devs, uas_prefix)
    if (not branch or not uas_before or not _gate_read(pre, 'enum', 'run', 'process')
            or any(branch[d][1] is None for role in ('controller', 'UAS', 'BOT') for d in roles[role])):
        add('x98-before', None, 'live tree status, expected service, Enum, Run or process inventory missing before Setup')
    else:
        required = (('controller', 'xhci98'), ('UAS', uas_before), ('BOT', 'usbstor'))
        bad = [role for role, name in required
               if not roles[role] or not all(branch[did][1] and _gate_bound(
                   pre_devs.get(did, {}).get('binding', ''), name) for did in roles[role])]
        if not _gate_tree_run(pre) or not _gate_process(pre):
            bad.append('XHCITR Run/process')
        if rec.get('guest') == '2000' and ('5.0.2195', 'service pack 4') not in _gate_rows(pre, 'version', 2):
            bad.append('2000 SP4 identity')
        if mode != 'present':
            if not during_tree or not _gate_read(during, 'enum', 'services', 'run', 'process'):
                add('x98-before', None, 'no live/registry reading before Setup with disks detached')
            else:
                if any(d.startswith((uas_prefix, _GATE_BOT)) for d in during_tree):
                    bad.append('drives still attached at Setup')
                if mode == 'gone' and (any(_GATE_OLD.search(n) for n, _, _ in _gate_rows(during, 'svc', 3))
                                       or _gate_tree_run(during) or _gate_process(during)):
                    bad.append('xHCI98 uninstall still active at Setup')
        if 'x98-before' not in checks:
            add('x98-before', not bad, ', '.join(bad) if bad else 'xHCI98 controller, UAS, BOT and logged-on Tree')

    finish = rec.get('finish') or {}
    finish_boot = finish.get('boot')
    finish_log = log(finish_boot + 'SETUP.LOG') if finish_boot else ''
    add('x98-leftovers', *_gate_leftovers(setup_log, during, final, nine, pre,
                                         finish_log=finish_log))
    branch, roles = _gate_stack(final_tree, final_devs, uas_prefix)
    first_branch, first_roles = _gate_stack(first_tree, first_devs, uas_prefix)
    old = [(tag, _gate_old_device(devs, tree, nine))
           for tag, devs, tree in (('A0', first_devs, first_tree), ('A1', final_devs, final_tree))]
    trigger = gate_trigger(final)
    if not final_tree or not _gate_read(final, 'enum') or trigger is None or finish.get('trigger') is None:
        add('rebound', None, 'missing final tree, Enum, or finish trigger reading')
    else:
        bad, unread = [], []
        for tag, tree, text, stack, nodes, devs in (
                ('A0', first_tree, first, first_branch, first_roles, first_devs),
                ('A1', final_tree, final, branch, roles, final_devs)):
            if not tree or not _gate_read(text, 'enum'):
                unread.append(tag + ' tree or Enum')
                continue
            bad.extend(f'{tag} {role}' for role, ids in nodes.items() if not ids)
            bad.extend(f'{tag} {d}: {devs.get(d, {}).get("binding", "no Enum row")}'
                       for d, (parents, live, _) in stack.items()
                       if live is False or not _gate_rebound_allowed(guest, d, devs, parents, nodes, uas_after))
            unread.extend(f'{tag} {d}' for d, (_, live, _) in stack.items() if live is None)
        bad.extend(f'{tag} {device}' for tag, device in old if device)
        if trigger or finish['trigger']:
            bad.append('upgrade trigger still present')
        if bad:
            add('rebound', False, ', '.join(bad))
        elif unread or (not trace and not streams_off):
            add('rebound', None, f'unread devnode status {unread}, UAS trace {trace}')
        else:
            add('rebound', True, f'A0/A1 live devnodes {len(first_branch)}/{len(branch)}, '
                f'no old Enum binding, UAS trace {trace}')

    uas = roles['UAS']
    owners = [_gate_uas_owner(tag, text, tree, stack, nodes, devs, uas_after, nine)
              for tag, text, tree, stack, nodes, devs in (
                  ('A0', first, first_tree, first_branch, first_roles['UAS'], first_devs),
                  ('A1', final, final_tree, branch, uas, final_devs))]
    transport = []
    for nodes, devs in ((first_roles['UAS'], first_devs), (uas, final_devs)):
        ids = devs.get(nodes[0], {}).get('ids', '') if len(nodes) == 1 else ''
        protocols = set(re.findall(r'&prot_(50|62)\b', ids))
        transport.append('UAS' if protocols == {'62'} else 'BOT' if protocols == {'50'} else 'unread')
    statuses = [status for status, _ in owners]
    wrong = 'UAS' if streams_off else 'BOT'
    passed = (False if False in statuses or wrong in transport else
              None if None in statuses or (not trace and not streams_off) or 'unread' in transport
              else True)
    add('uas-bound', passed, '; '.join(detail for _, detail in owners)
        + f'; A0/A1 transport {transport}, trace {trace}')

    pre_rw = _gate_rw(rec, log('P0RW.TXT'), 'P0')
    final_rw = _gate_rw(rec, log('A1RW.TXT'), 'A1')
    rw = (False if False in (pre_rw[0], final_rw[0]) else None if None in (pre_rw[0], final_rw[0]) else True)
    add('letters-rw', rw, pre_rw[1] + '; ' + final_rw[1])

    old_infs = {name for name, old, own in _gate_rows(final, 'inf-owner', 3) if old == '1' and own == '0'}
    storage_id = r'\bvid_46f4&pid_000[13]\b|\bclass_08(?:&subclass_06(?:&prot_(?:50|62))?)?(?![&\w])'
    if uas_prefix == _GATE_STOREJET:
        storage_id += r'|\bvid_174c&pid_5106\b'
    stale = sorted({name for name, line in _gate_rows(final, 'inf-line', 2) if name in old_infs and
                    re.search(storage_id, line)})
    boots = rec.get('boots') or {}
    final_boot = boots.get('final') or {}
    actions = final_boot.get('actions') or ()
    stale_paths = _gate_leftover_paths(final, pre, during)
    if (not _gate_read(final, 'inf', 'enum') or not first_tree or not final_tree or 'replug' not in actions
            or (nine and len(_gate_rows(final, 'devicepath', 1)) != 1)):
        add('no-stale-inf', None, 'missing INF scan or before/after QMP replug')
    else:
        bindings = [d for role in ('UAS', 'BOT') for d in roles[role]]
        old_names = {_gate_bin(n) for n in old_infs}
        bad = [d for d in bindings if _GATE_OLD.search(final_devs.get(d, {}).get('binding', '')) or
               _gate_bin(final_devs.get(d, {}).get('inf', '')) in old_names]
        arrivals = (mode == 'present' or 'attach' in actions
                    or 'attach' in ((boots.get('late-pnp') or {}).get('actions') or ()))
        missing = [role for role in ('BOT', 'UAS')
                   if len(first_roles[role]) != 1 or len(roles[role]) != 1 or
                   any(first_branch[d][1] is not True for d in first_roles[role]) or
                   any(d not in final_devs or not final_devs[d]['binding'] or branch[d][1] is not True
                       for d in roles[role])]
        ok = False if bad or stale or stale_paths or not arrivals else None if missing else True
        add('no-stale-inf', ok, f'replug BOT {roles["BOT"]}, UAS {roles["UAS"]}, '
            f'unverified storage {missing}, old bindings {bad}, matching xHCI98 INFs {stale}, DevicePath {stale_paths}')

    if not _gate_read(final, 'run', 'process'):
        add('x98-tree-gone', None, 'final Run/RunServices or process list missing')
    else:
        run, process = _gate_tree_run(final), _gate_process(final)
        add('x98-tree-gone', not (run or process), f'XHCITR Run/RunServices {run}, process {process}')

    if rec.get('force_rollback_fail'):
        add('rollback-registrations-out', *_gate_rollback_out(rec, log))
    if rec.get('force_uas_fail'):
        add('uas-reinstalled', *_gate_uas_redo(rec, log))

    u_code = rec.get('uninstall_exit')
    if u_code is None:
        lines = final_boot.get('lines') or ()
        exits = [match[1] for line in lines if (match := re.fullmatch(r'X98 exit REMOVE\.TXT (\d+)', line))]
        if len(exits) == 1:
            u_code = int(exits[0])
    remove_log = log('REMOVE.LOG')
    u_log = _gate_log_exit(remove_log, u_code)
    retry = rec.get('uninstall_retry_exit')
    retry_log_name = 'REMOVE2.LOG'
    if retry == 4 and rec.get('uninstall_retry2_exit') is not None:
        # A second restart and run: Windows 2000 first only asks for a restart, the
        # next run removes and can ask for one more.
        retry, retry_log_name = rec['uninstall_retry2_exit'], 'REMOVE3.LOG'
    retry_required = not nine and u_code == 4 and gate_logged_exit(remove_log) == 4
    if retry_required:
        retry_log_exit = gate_logged_exit(log(retry_log_name))
        u_log = retry == retry_log_exit and retry in (0, 3) and (
            retry_log_name == 'REMOVE2.LOG' or gate_logged_exit(log('REMOVE2.LOG')) == 4)
        u_exit = f'exit 4; restart and retry exit {retry} (log exit {retry_log_exit})'
    else:
        u_exit = f'exit {u_code}'
    desktop = _gate_rows(removed, 'desktop', 1)
    if rec.get('tree_eject_reading'):
        # Older results may have the capture receipts only in the boot record.
        screenshots = rec.get('tree_screenshots', [r for r in ('disk', 'device') if 'tree-' + r in actions])
        targets = {'device': uas, 'disk': _gate_uas_disks(branch, uas, nine, streams_off)}
        status, menus = _gate_tree_menu(log, screenshots or (), targets)
        add('tree-eject', status, menus)

    uninstall_detail = []
    for tag in ('UB', 'UR', 'UR2', 'U0'):
        reg = log(tag + 'REG.TXT')
        name = tag + 'TREE.TXT'
        tree = log(name)
        if reg or tree or name in rec.get('tree_reads', ()):
            uninstall_detail.append(tag + ' ' + _gate_uninstall_detail(
                reg, tree, name in rec.get('tree_reads', ())))
    suffix = '\n' + '\n'.join(uninstall_detail) if uninstall_detail else ''

    if retry_required and not u_log:
        add('uninstall', False, u_exit + suffix)
    elif not removed_tree or not _gate_read(removed, 'enum', 'services', 'run', 'process', 'inf') or (
            u_log is None or not desktop):
        if not retry_required and u_code not in (None, 0, 3) and gate_logged_exit(remove_log) == u_code:
            add('uninstall', False, f'uninstall exit {u_code} in serial and REMOVE.LOG, post-uninstall boot unread' + suffix)
        else:
            add('uninstall', None, 'uninstall exit/log, desktop, tree or registry evidence missing' + suffix)
    else:
        branch, roles = _gate_stack(removed_tree, removed_devs, uas_prefix)
        binding = [removed_devs.get(d, {}).get('binding') for d in roles['controller']]
        if nine:
            binding = ['' if b == '*ntkern' else b for b in binding]
        bad_node = _gate_old_device(removed_devs, branch, nine, rdc=True)
        svcs = _gate_rows(removed, 'svc', 3)
        run = [n for _, _, n, v in _gate_rows(removed, 'run', 4)
               if re.search(r'rdcu\w+|rdc usb|xhci98|xhcitr|stor98', n + ' ' + v)]
        residue_infs = [n for n, old, own in _gate_rows(removed, 'inf-owner', 3)
                        if old == '1' or own == '1']
        keyboard = [(d, branch[d][1], removed_devs.get(d, {}).get('binding', ''))
                    for d in roles['keyboard']]
        # The xHCI keyboard may disappear where Windows has no xHCI driver.
        ps2 = [live for d, (_, live, _) in removed_tree.items() if 'pnp0303' in d or 'pnp030b' in d]
        keyboard_read = (any(live is True and driver in ('hidusb', 'hidusb.sys')
                             for _, live, driver in keyboard)
                         or not keyboard and binding == [''] and True in ps2)
        keyboard_unread = any(live is None for _, live, _ in keyboard) or (
            not keyboard and True not in ps2 and None in ps2)
        ok = (u_log and desktop == [('1',)] and len(binding) == 1 and
              (binding == [''] or guest == '1064' and binding == ['usbxhci']) and keyboard_read and
              not (bad_node or svcs or run or residue_infs or _gate_process(removed)))
        add('uninstall', None if keyboard_unread else bool(ok),
            f'{u_exit}; desktop {desktop}; controller {binding}; '
            f'USB keyboard {keyboard}; PS/2 {ps2}; residue {bad_node or svcs or run or residue_infs}' + suffix)
    if rec.get('giveup'):
        _gate_giveup_checks(rec, log, add, checks['uninstall']['status'],
                            log(retry_log_name) if retry_required else remove_log)
    return checks


def _prefix(family):
    return 'E0 ' if family == '9x' else 'R '


def exit_code(lines, family, name):
    p = _prefix(family) + 'EXIT ' + name + ' '
    for l in lines:
        if l.startswith(p):
            return l[len(p):].split()[0] if l[len(p):].split() else ''
    return None


def check_line(lines, family, name):
    p = _prefix(family) + 'CHECK ' + name + ' '
    seen = None
    for l in lines:
        if l.startswith(p):
            seen = l[len(p):].startswith('PASS')
    return seen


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


def head_state(text):
    """The journal's state from its Head value ('<state>;<attempts>;...'),
    as reg.exe prints it or as E0VAL.VBS writes it; None where absent."""
    for l in (text or '').splitlines():
        m = re.search(r'"Head"="([^;"]*);', l)
        if m:
            return m.group(1)
        m = re.match(r'\s*Head\s+REG_SZ\s+([^;]*);', l)
        if m:
            return m.group(1).strip()
    return None


def binding_nt(enum_text):
    """Each controller's Service value under Enum\\PCI (reg query /s /v
    Service): {instance key: service in lower case}."""
    out = {}
    key = None
    for l in (enum_text or '').splitlines():
        s = l.strip()
        if s.upper().startswith('HKEY_'):
            key = s
            continue
        m = re.match(r'Service\s+REG_\w+\s+(\S+)', s)
        if m and key and CTRL in key.upper():
            out[key] = m.group(1).lower()
    return out


def binding_ctrl(show_text):
    """The same from the controller's own reading (rdcudev show: a 'device
    <path>' line and its 'service = <name>' line), where XP's reg.exe
    gave no listing: {device path: service in lower case}."""
    out = {}
    key = None
    for l in (show_text or '').splitlines():
        s = l.strip()
        if s.startswith('device ') and CTRL in s.upper():
            key = s[7:]
            continue
        m = re.match(r'service\s*=\s*(\S+)', s)
        if m and key:
            out[key] = m.group(1).lower()
            key = None
    return out


def _reg_values(text):
    """A REGEDIT export as {key: {name: value}} (strings only)."""
    out = {}
    key = None
    for l in (text or '').splitlines():
        s = l.strip()
        if s.startswith('[') and s.endswith(']'):
            key = s[1:-1]
            out[key] = {}
            continue
        m = re.match(r'"([^"]*)"="(.*)"$', s)
        if m and key is not None:
            out[key][m.group(1).lower()] = m.group(2).replace('\\\\', '\\')
    return out


def binding_9x(enum_text, class_text):
    """Each controller's driver on 98 SE and ME: its Enum key's Driver
    value names a key of the USB class, whose NTMPDriver names the image;
    {instance key: image name without its extension, in lower case}."""
    enum = _reg_values(enum_text)
    cls = _reg_values(class_text)
    by_drv = {}
    for k, v in cls.items():
        m = re.search(r'\\Class\\(USB\\\d+)$', k, re.I)
        if m and 'ntmpdriver' in v:
            by_drv[m.group(1).upper()] = v['ntmpdriver'].split('.')[0].lower()
    out = {}
    for k, v in enum.items():
        if CTRL in k.upper() and 'driver' in v:
            out[k] = by_drv.get(v['driver'].upper(), '?' + v['driver'])
    return out


def binding(logs, tag, family):
    if family == '9x':
        return binding_9x(logs.get('enum-' + tag), logs.get('class-' + tag))
    b = binding_nt(logs.get('enum-' + tag))
    return b or binding_ctrl(logs.get('ctrl-' + tag))


def _all_on(b, name):
    if not b:
        return None, 'no controller read'
    return all(v == name for v in b.values()), ', '.join('%s=%s' % (k.split('\\')[-1], v) for k, v in sorted(b.items()))


# reg.exe's answer for a key or value that is not there (XP to 10, English).
NOT_FOUND = 'unable to find the specified registry key or value'


def has_section(text, name):
    return any(l.startswith('--- ') and l[4:].strip() == name for l in (text or '').splitlines())


def _absent_nt(text):
    """reg.exe's query: True where it said the key or value is not there,
    False where it printed one, None where it said something else."""
    if NOT_FOUND in (text or ''):
        return True
    if re.search(r'REG_\w+', text or ''):
        return False
    return None


def _trigger(family, up):
    """True: the trigger is there; False: read as gone; None: not read."""
    if not has_section(up, 'trigger'):
        return None
    t = section(up, 'trigger')
    if family == '9x':
        # E0VAL.VBS writes a value it read and leaves out one not there.
        return 'RDC USB Upgrade' in t
    a = _absent_nt(t.split('SERVICE_NAME')[0])
    return None if a is None else not a


def _start4(text):
    """A service's Start value read as 4 (True or False); 'absent' where
    reg.exe said the key is not there; None where it was not read."""
    if NOT_FOUND in text:
        return 'absent'
    m = re.search(r'Start\s+REG_DWORD\s+(0x[0-9a-fA-F]+)', text)
    if not m:
        return None
    return int(m.group(1), 16) == 4


def journal_gone(family, up):
    """True where the journal's key reads as not there, False where its
    head reads, None otherwise."""
    if not has_section(up, 'journal'):
        return None
    t = section(up, 'journal')
    if head_state(t) is not None:
        return False
    if family == '9x':
        return True
    return True if NOT_FOUND in t else None


def started(text):
    """RDCUDEV show's 'status = X, problem = N': every device it listed
    started with problem 0 (None where none was listed)."""
    m = re.findall(r'status = ([0-9A-Fa-f]+), problem = (\d+)', text or '')
    if not m:
        return None
    return all((int(s, 16) & 8) and p == '0' for s, p in m)


def started_9x(tree, pat):
    """E0CM tree's lines naming pat: each started (DN_STARTED, 0x8) with
    problem 0 (None where none was listed)."""
    rows = [l for l in (tree or '').splitlines() if pat in l.upper()]
    if not rows:
        return None, ''
    ok = True
    for l in rows:
        m = re.search(r'status=([0-9A-Fa-f]+) \| problem=(\d+)', l)
        ok = ok and bool(m) and bool(int(m.group(1), 16) & 8) and m.group(2) == '0'
    return ok, '; '.join(rows)[:200]


def fin_tags(lines, family, logs=None):
    """The starts after stage 1 read: by their phase lines and by the
    readings they sent (up-fin1 to up-fin5)."""
    p = _prefix(family) + 'PHASE '
    out = []
    for l in lines:
        m = re.match(re.escape(p) + r'(?:3|F) finish (\d)', l)
        if m and ('fin' + m.group(1)) not in out:
            out.append('fin' + m.group(1))
    for n in '12345':
        if ('up-fin' + n) in (logs or {}) and ('fin' + n) not in out:
            out.append('fin' + n)
    return sorted(out)


def checks(lines, logs, how, family, expect='1131', readback=None, tb=False, mark=False):
    out = base_checks(lines, logs, how, family, expect, readback)
    if tb:
        out += tb_checks(lines, logs, how, family, expect, mark)
    return out


# ---- xHCI98 with its Thunderbolt part (design record 0056, section 8) ----

# The names stage 1 takes out of every filter list (inst_upg_filter_name).
X98_FILTERS = ('xhcicm', 'xhcipfw', 'xhcipff')
# The services whose Start stage 1 sets to 4 where they are there and not 4
# already (inst_upg_mark_steps, inst_upg_tail_steps; UPG_R_SET leaves an
# absent value absent).
TB_STARTS = ('xhcimark', 'xhcipfw', 'xhcipff')
# The services stage 2 removes (design record 0051's plan, unchanged by
# record 0056, section 8).
TB_REMOVED = ('xhcicm', 'xhcimark', 'xhcipfw', 'xhcipff')
CDDB = 'SYSTEM\\CurrentControlSet\\Control\\CriticalDeviceDatabase'
XHCIPFW_9X = 'System\\CurrentControlSet\\Services\\VxD\\XHCIPFW|StaticVxD'
# The console's line where the run replaces xHCI98's Thunderbolt part
# (rdcu_inst_eng.c, tb_question; Q1300), whitespace closed up.
TB_FORCED = "The upgrade from xHCI98 puts it in place of xHCI98's: installed without asking."
# The marks the xp-tb-mark leg plants before the upgrade (guest/UPLEG.CMD).
PLANT_DEV = ('dev', 'PCI\\VEN_1B36&DEV_0001', 'L')
PLANT_CDDB = ('cddb', 'RDCUTEST#PLANT', 'L')


def filt_lists(text):
    """RDCUDEV filters' lines as ({(kind, id upper, 'U' or 'L'): [names]},
    read whole); (None, None) where there is no reading. A list of another
    type or one not read is kept as None."""
    if text is None:
        return None, None
    lists = {}
    whole = None
    for l in text.splitlines():
        p = [x.strip() for x in l.strip().split(' | ')]
        if len(p) < 2 or p[0] != 'filt':
            continue
        if p[1] == 'end':
            m = re.search(r'errors (\d+)', l)
            whole = bool(m) and m.group(1) == '0'
            continue
        if len(p) != 5 or p[1] not in ('dev', 'cddb') or p[3] not in ('U', 'L'):
            continue
        v = p[4]
        if v.startswith(('error ', 'type ')) or v == 'too long':
            lists[(p[1], p[2].upper(), p[3])] = None
        else:
            lists[(p[1], p[2].upper(), p[3])] = [n for n in v.split(',') if n]
    # A list not read, or not a REG_MULTI_SZ (stage 1 stops on one), is no
    # listing read whole, whatever the end line says.
    if any(v is None for v in lists.values()):
        whole = False
    return lists, (False if whole is None else whole)


def names_x98(names):
    return [n for n in (names or []) if n.lower() in X98_FILTERS]


def theirs_out(names):
    """A list as stage 1 leaves it: xHCI98's filters out, the other names
    in their order (inst_upg_filters_out)."""
    return [n for n in (names or []) if n.lower() not in X98_FILTERS]


def kept_in_order(got, want):
    """The list after the run holds want's names in their order, each one,
    with nothing between them but this project's names, which the install's
    own steps add later in the same run (Q1298, Q1343; this project's names
    carry the rdcu prefix, AGENTS.md). A name of this project's in want is
    one that was there before and must be kept too."""
    i = 0
    for n in got or []:
        if i < len(want) and n.lower() == want[i].lower():
            i += 1
        elif not n.lower().startswith('rdcu'):
            return False
    return i == len(want)


def list_target(key):
    """The journal's target of a list (rdcu_inst_eng.c, upg_filter_sweep)."""
    kind, ident, ul = key
    if kind == 'dev':
        return 'prop|%s|%s' % (ident, ul)
    return '%s\\%s|%s' % (CDDB, ident, 'UpperFilters' if ul == 'U' else 'LowerFilters')


def changed(log, target):
    """The run's log names the entry's change (rdcu_inst_jrn.c: 'upgrade:
    changed: <target>', or ', a restart owed: <target>')."""
    t = target.upper()
    for l in (log or '').splitlines():
        u = l.upper()
        for p in ('UPGRADE: CHANGED: ', 'UPGRADE: CHANGED, A RESTART OWED: '):
            i = u.find(p)
            if i >= 0 and u[i + len(p):].strip() == t:
                return True
    return False


def _flat(text):
    """Text with the log's time stamps taken off and the whitespace closed
    up, so that a console line wrapped anywhere reads whole."""
    return ' '.join(re.sub(r'^\[\d\d:\d\d:\d\d\.\d+\] ', '', l) for l in (text or '').splitlines()).split()


def said(text, line):
    return ' '.join(line.split()) in ' '.join(_flat(text))


def _start(up, svc):
    """A service's Start from a reading's 'start <svc>' section: an int,
    'absent', or None where it was not read."""
    if up is None or not has_section(up, 'start ' + svc):
        return None
    t = section(up, 'start ' + svc)
    if NOT_FOUND in t:
        return 'absent'
    m = re.search(r'Start\s+REG_DWORD\s+(0x[0-9a-fA-F]+)', t)
    return int(m.group(1), 16) if m else None


def _not_running(up, svc):
    if up is None or not has_section(up, 'running ' + svc):
        return None
    t = section(up, 'running ' + svc)
    # Stopped is state 1 (SERVICE_STOPPED), which the installer's stop and
    # the finish's check both ask for; a pending or paused state is not.
    m = re.search(r'STATE\s*:\s*(\d+)', t)
    if m:
        return m.group(1) == '1'
    # sc.exe: the service does not exist (1060).
    return True if '1060' in t else None


def _key(up, svc):
    """A service's key read as 'present' or 'absent' (UPLEG.CMD's 'key
    <svc>' section: absent only where reg.exe said the key is not there),
    None where it was not read or read as 'unreadable'."""
    if up is None or not has_section(up, 'key ' + svc):
        return None
    t = section(up, 'key ' + svc).strip()
    return t if t in ('present', 'absent') else None


def _vxd_static(up):
    """98 SE and ME: XHCIPFW's StaticVxD value read (True), left out by
    E0VAL.VBS as not there (False), or None where it was not read: the
    section's last line 'pfw-read' (U9UP.BAT, which removes the earlier
    reading's file first) says this run's reader made its file; without it
    a failed reader's stale or missing output reads as no value."""
    if up is None or not has_section(up, 'pfw'):
        return None
    t = section(up, 'pfw')
    if not re.search(r'^pfw-read\s*$', t, re.M):
        return None
    return '"StaticVxD"=' in t


def tb_checks(lines, logs, how, family, expect='1131', mark=False):
    out = []

    def add(name, ok, detail=''):
        out.append([name, ok, detail])

    run = (logs.get('out-run') or '') + '\n' + (logs.get('log-run') or '')
    log = logs.get('log-run')
    x98 = logs.get('up-x98')
    if how != 'switch':
        return out
    # Q1300: an xHCI98 with its Thunderbolt part found, the support
    # answered in and said; it also shows the rig installed that part.
    add('tb-forced-said', None if not logs.get('out-run') and log is None else said(run, TB_FORCED))

    if family == '9x':
        s = _vxd_static(x98)
        add('x98-xhcipfw-static', s, 'StaticVxD before the upgrade')
        add('stage1-xhcipfw-static-logged', None if log is None else changed(log, XHCIPFW_9X))
        a = _vxd_static(logs.get('up-after-run'))
        add('stage1-xhcipfw-static-gone', None if a is None else not a)
        tags = fin_tags(lines, family, logs)
        for t in tags:
            a = _vxd_static(logs.get('up-' + t))
            add('%s-xhcipfw-static-gone' % t, None if a is None else not a)
        return out

    after = logs.get('up-after-run')
    # Steps 4 and 8: each service there before set to 4, its entry logged;
    # one not there left so.
    for svc in TB_STARTS:
        b = _start(x98, svc)
        a = _start(after, svc)
        if b is None or a is None:
            add('stage1-%s-start' % svc, None, 'before %s, after %s' % (b, a))
        elif b == 'absent':
            add('stage1-%s-start' % svc, a == 'absent', 'not there before; after %s' % a)
        elif b == 4:
            add('stage1-%s-start' % svc, a == 4, 'already 4; after %s' % a)
        else:
            tgt = 'SYSTEM\\CurrentControlSet\\Services\\%s|Start' % svc
            add('stage1-%s-start' % svc, a == 4 and changed(log, tgt), 'before %s, after %s' % (b, a))
    add('stage1-mark-stop-logged', None if log is None else
        'upgrade: the mark service stopped, or not there' in log)
    add('stage1-xhcimark-not-running', _not_running(after, 'xhcimark'))

    # Steps 5 and 6: every list naming one of xHCI98's filters before is
    # logged, and after it holds the other names in their order (this
    # project's own, added later in the run, left aside); none names one.
    bl, bw = filt_lists(logs.get('filt-x98'))
    al, aw = filt_lists(logs.get('filt-after-run'))
    add('x98-filters-read-whole', bw)
    add('stage1-filters-read-whole', aw)
    named = dict((k, v) for k, v in (bl or {}).items() if v and names_x98(v))
    if mark:
        for p in (PLANT_DEV, PLANT_CDDB):
            hit = [k for k in named if k[0] == p[0] and k[2] == p[2] and k[1].startswith(p[1])]
            add('mark-planted-%s' % p[0], None if bl is None else bool(hit),
                ', '.join('%s %s' % (k[1], k[2]) for k in hit))
    if bl is not None and al is not None:
        for k in sorted(named):
            want = theirs_out(named[k])
            got = al.get(k, [])
            ok = got is not None and kept_in_order(got, want) and changed(log, list_target(k))
            add('stage1-list %s %s %s' % k, ok, 'before %s; after %s' % (','.join(named[k]),
                                                                       '-' if got is None else ','.join(got)))
        left = sorted(k for k, v in al.items() if v and names_x98(v))
        add('stage1-no-list-names-x98', not left, '; '.join('%s %s %s' % k for k in left))
        if mark:
            k = [x for x in named if x[0] == 'cddb' and x[1].startswith(PLANT_CDDB[1])]
            add('mark-other-name-kept', bool(k) and 'e0keep' in (al.get(k[0]) or []))
    else:
        add('stage1-no-list-names-x98', None, 'a filter reading missing')

    tags = fin_tags(lines, family, logs)
    if not tags:
        return out
    f1 = logs.get('up-fin1')
    fl, fw = filt_lists(logs.get('filt-fin1'))
    add('fin1-filters-read-whole', fw)
    add('fin1-no-list-names-x98', None if fl is None else
        not [k for k, v in fl.items() if v and names_x98(v)])
    add('fin1-check-passed', None if logs.get('finlog-1') is None else
        'upgrade: check passed' in logs.get('finlog-1'))
    add('fin1-xhcimark-not-running', _not_running(f1, 'xhcimark'))
    if expect == '1132':
        last = logs.get('up-' + tags[-1])
        # Stage 2 removes the services' keys: the key itself read, not its
        # Start value, which a key left behind may lack.
        for svc in TB_REMOVED:
            b = _key(x98, svc)
            a = _key(last, svc)
            if b == 'absent':
                continue
            add('stage2-%s-removed' % svc, None if a is None or b is None else a == 'absent',
                '%s: key before %s, now %s' % (tags[-1], b, a))
    return out


def base_checks(lines, logs, how, family, expect='1131', readback=None):
    readback = readback or {}
    out = []

    def add(name, ok, detail=''):
        out.append([name, ok, detail])

    def kbd_stick(tag, rand):
        add('kbd-' + tag, check_line(lines, family, 'kbd-' + tag))
        add('stick-%s-write' % tag, check_line(lines, family, 'stick-%s-write' % tag))
        add('stick-%s-read' % tag, check_line(lines, family, 'stick-%s-read' % tag))
        if rand:
            add('stick-%s-host-readback' % tag, readback.get(rand), rand)

    e = exit_code(lines, family, 'install-xhci98')
    add('x98-install-exit-0-or-3', None if e is None else e in ('0', '3'), 'exit %s' % e)
    ok, d = _all_on(binding(logs, 'x98', family), 'xhci98')
    add('x98-bound', ok, d)
    kbd_stick('x98', 'RAND1.BIN')

    if how == 'noswitch':
        e = exit_code(lines, family, 'noswitch')
        add('noswitch-exit-5', None if e is None else e == '5', 'exit %s' % e)
        up = logs.get('up-after-run')
        add('noswitch-no-journal', None if up is None else journal_gone(family, up))
        ok, d = _all_on(binding(logs, 'after-run', family), 'xhci98')
        add('noswitch-bound-xhci98', ok, d)
        if family == '9x':
            keys = ('up-%s', 'enum-%s', 'class-%s')
        else:
            keys = ('snap-%s', 'enum-%s', 'up-%s')
        for k in keys:
            a, b = logs.get(k % 'x98'), logs.get(k % 'after-run')
            same = None if a is None or b is None else (
                sorted(x.strip() for x in a.splitlines() if x.strip() and not x.startswith('see enum-')) ==
                sorted(x.strip() for x in b.splitlines() if x.strip() and not x.startswith('see enum-')))
            add('noswitch-unchanged-' + k.split('-')[0], same)
        return out

    if how == 'ref':
        e = exit_code(lines, family, 'uninstall-xhci98')
        add('ref-x98-uninstall-exit-0', None if e is None else e == '0', 'exit %s' % e)
        e = exit_code(lines, family, 'ref-install')
        add('ref-install-exit-0-or-3', None if e is None else e in ('0', '3'), 'exit %s' % e)
        ok, d = _all_on(binding(logs, 'end', family), 'rdcuxhci')
        add('ref-bound-rdcuxhci', ok, d)
        kbd_stick('end', 'RAND2.BIN')
        return out

    e = exit_code(lines, family, 'upgrade')
    add('upgrade-exit-3', None if e is None else e == '3', 'exit %s' % e)
    up = logs.get('up-after-run')
    if up is None:
        add('stage1-read', None, 'no reading after the run')
    else:
        st = head_state(section(up, 'journal'))
        add('stage1-journal-committed', st == 'committed', 'state %s' % st)
        add('stage1-marker-present', section(up, 'marker').strip() == 'present')
        add('stage1-trigger-present', _trigger(family, up))
        ok, d = _all_on(binding(logs, 'after-run', family), 'rdcuxhci')
        add('stage1-bound-rdcuxhci', ok, d)
        if family == 'nt':
            for svc in ('xhcihlpr', 'xhcimsi'):
                s = _start4(section(up, 'start ' + svc))
                add('stage1-%s-start-4' % svc, True if s == 'absent' else s, 'key absent' if s == 'absent' else '')
        add('stage1-tree-value-gone', None if not has_section(up, 'run') else
            'xHCI98 USB Tree' not in section(up, 'run'))
        u = section(up, 'uninstall')
        if family == '9x':
            add('stage1-uninstall-entry-gone', None if not has_section(up, 'uninstall') else 'DisplayName' not in u)
        else:
            add('stage1-uninstall-entry-gone', _absent_nt(u))

    tags = fin_tags(lines, family, logs)
    if not tags:
        add('finish-read', None, 'no start after stage 1 read')
        return out
    up = logs.get('up-fin1')
    if up is None:
        add('fin1-read', None)
    else:
        add('fin1-marker-gone', section(up, 'marker').strip() == 'absent')
        st = head_state(section(up, 'journal'))
        if expect == '1132':
            add('fin1-journal-ended', journal_gone(family, up), 'state %s' % st)
        else:
            add('fin1-journal-checked', st == 'checked', 'state %s' % st)
        ok, d = _all_on(binding(logs, 'fin1', family), 'rdcuxhci')
        add('fin1-bound-rdcuxhci', ok, d)
        if family == 'nt':
            add('fin1-controller-started', started(logs.get('ctrl-fin1')))
            add('fin1-roothub-started', started(logs.get('roothub-fin1')))
            r = section(up, 'running xhci98')
            # A STATE line says it; with the finish having deleted the
            # service's key, sc.exe answers OpenService 1060 or
            # QueryServiceStatus FAILED 2, and neither is running.
            if 'STATE' in r:
                nr = 'RUNNING' not in r
            elif '1060' in r or re.search(r'QueryServiceStatus\s+FAILED\s+2\b', r):
                nr = True
            else:
                nr = None
            add('fin1-xhci98-not-running', nr)
        else:
            ok, d = started_9x(logs.get('tree-fin1'), 'VEN_1B36&DEV_000D')
            add('fin1-controller-started', ok, d)
            ok, d = started_9x(logs.get('tree-fin1'), 'ROOT_HUB')
            add('fin1-roothub-started', ok, d)
        add('fin1-finish-logged', 'finish:' in (logs.get('finlog-1') or ''))
    kbd_stick('fin1', 'RAND2.BIN')
    last = 'up-' + tags[-1]
    up = logs.get(last)
    if expect == '1131':
        t = None if up is None else _trigger(family, up)
        add('spent-after-attempts', None if t is None else (not t) and 'stopped after' in section(up, 'result') and
            'rollback failed' not in section(up, 'result').lower(),
            '%s: %s' % (last, section(up or '', 'result').strip()[:160]))
    else:
        t = None if up is None else _trigger(family, up)
        add('trigger-removed', None if t is None else not t, last)
    kbd_stick('last', 'RAND3.BIN')
    return out


def verdict(cs):
    bad = [c[0] for c in cs if c[1] is not True]
    return ('PASS' if not bad else 'FAIL'), bad
