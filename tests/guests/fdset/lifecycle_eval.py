"""Evaluate completed lifecycle readings from framed guest evidence."""
import re

from fdset_eval import before_change, node, plain, state, uas_fixture, BOT, UAS_INSTANCES

WIN9X = ('98se', 'me')
LEGS = {
    'xp-update': ('xp', 'update'),
    '98se-update': ('98se', 'update'),
    '98se-untick': ('98se', 'untick'),
    'xp-untick': ('xp', 'untick'),
    'xp-uninstall': ('xp', 'uninstall'),
    '98se-uninstall': ('98se', 'uninstall'),
    'xp-recover': ('xp', 'recover'),
    **{guest + '-' + action: (guest, action) for guest in ('me', '2000')
       for action in ('update', 'untick', 'uninstall', 'recover')},
    **{guest + '-' + gate: (guest, gate) for guest in ('764', 'xp64')
       for gate in ('cat-present', 'cat-missing', 'cat-empty')},
}
UAS = 'rdcuas: copied, staged and bound'
RESIDENT = 'rdcuas.sys: replaced, loaded at next start.'
UAS_REUSE = 'rdcuas: reuse current selection'
UAS_UNTICK = 'rdcuas: remove if no device still needs it'
UAS_PRESENT = 'rdcuas: a present device still uses the driver.'
UPDATE_IF_REPLACEABLE = 'rdcuas: copy, stage and bind if its image can be replaced or queued'
UAS_COMPLETED = 'rdcuas: completed.'
UAS_KEPT = 'rdcuas: kept; recovery remains.'
UAS_REMOVED = 'rdcuas: removed.'
ME_NATIVE_BOT = BOT + 'fdme01'
ME_NATIVE_STORAGE = {('file', 'inbox\\' + name) for name in ('usbd.sys', 'usbstor.sys', 'usbntmap.sys')}
UAS_WITHDRAWN_9X = 'rdcuas: owned selection withdrawn.'
BASIC_REMOVED = 'rdcuflpn: removed.'
REALTEK_STAGED = 'rdcurtsm: staged for windows to bind'
OEM_USE_REASONS = ('is used by a device', 'may be used by a device (a driver key cannot be read)')
OEM_KEPT = "%s %s: it is kept in the driver store, with %s's folder."
CAT = 'cannot continue: a package file is missing or cannot be read: rdcuas.cat'
UNINSTALL = '*** setup will remove rdc usb drivers from windows. ***'
REMOVE_YES = '/yes given: continuing without typing remove.'
RECOVERY = 'rdcuas: recovering an earlier run before planning'
OWN = 'software\\rdcusb\\class\\drivers\\'
INTENT = ('reg', OWN + 'rdcuas\\intent')
SELECTION = ('selection', 'rdcuas')
BASIC_SELECTION = ('reg', OWN + 'rdcuflpn\\selection')
UNINSTALL_CONTAINERS = {('key', r'software\rdcusb'), ('key', r'software\rdcusb\class')}
IMAGE = ('file', r'drivers\rdcuas.sys')
USBD = ('file', r'inbox\usbd.sys')
# Windows Setup may supply this file on the first xHCI bind.
# See docs/gap-analysis/README.md for the Windows file hashes.
NATIVE_USBD = {
    '2000': '45ee7c3d552e31bd21512e7c1d0190512492a8adc9ee67b4a84d4a5d8eeb8927',
    'xp': 'efca2cfffb8467bac63f5174f125feeffa1f29491285c5bf99b3a2b2a6a25934',
    '98se': '0118db141d3fd7a51c72ab71d575939794fe5985caf76d7570a352c00af6f56a',
}
HASH = r'[0-9a-f]{64}'


def protocol_blocks(transcripts):
    blocks = {}
    for transcript in transcripts:
        current = None
        for line in transcript.splitlines():
            if line.startswith('E0 LOG-BEGIN '):
                if current is not None:
                    return {}
                current = line[13:]
                if not re.fullmatch('[a-z][a-z0-9-]*', current) or current in blocks:
                    return {}
                body = []
            elif line.startswith('E0 LOG-END '):
                if current is None or line[11:] != current:
                    return {}
                blocks[current] = '\n'.join(body)
                current = None
            elif current is not None:
                body.append(line)
        if current is not None:
            return {}
    return blocks


def snapshot(text):
    lines = [line.lower() for line in text.splitlines() if line]
    if not lines or lines.pop() != 'complete':
        return None
    result = {}
    for line in lines:
        fields = line.split('|')
        if len(fields) != 3:
            return None
        kind, name, value = fields
        pattern = {'dir': 'present', 'key': 'present', 'file': HASH,
                   'reg': r'\d+:' + HASH,
                   'selection': r'3 s [a-z0-9-]+ ' + HASH + ' ' + HASH + r' [a-z]:\\.+'}.get(kind)
        if not name or not pattern or not re.fullmatch(pattern, value) or (kind, name) in result:
            return None
        result[kind, name] = value
    return result


def owned(snap, digest):
    record = snap.get(SELECTION, '').split(' ', 5)
    if len(record) != 6 or snap.get(IMAGE) != digest or record[4] != digest:
        return False
    path = record[5]
    if not path.startswith('c:\\rdcusb\\') or not path.endswith('\\rdcuas.inf'):
        return False
    inf = 'tool' + path[len('c:\\rdcusb'):]
    return (snap.get(('file', inf)) == record[3] and
            snap.get(('file', inf[:-3] + 'sys')) == digest and INTENT not in snap)


def bound(blocks, label, guest):
    facts, nodes = state(blocks.get(label + '-state', ''))
    if not facts or not blocks.get(label + '-tree'):
        return False
    old = guest in WIN9X
    return (node(nodes, r'pci\ven_1b36&dev_000d', 'rdcuxhci.sys' if old else 'rdcuxhci') and
            node(uas_fixture(nodes), UAS_INSTANCES[0], 'rdcuas.sys' if old else 'rdcuas',
                 None if old else 'rdcuas.inf', exact=True) and
            (not old or node(nodes, r'rdcuuas\iosdisk', port='rdcuasio.pdr')) and
            (guest != '98se' or (node(nodes, BOT, 'rdcumsc.sys') and
                                node(nodes, r'rdcums\gendisk', port='rdcumsio.pdr'))))

def post_state(blocks):
    facts, nodes = state(blocks.get('result-state', ''))
    return facts, nodes if blocks.get('result-tree') else []


def plan(log, summary, decision):
    return (summary.count(decision) == 1 and log.count(decision) == 1 and
            before_change(log, decision))


def status(serial, step, log, codes):
    tag = 'E0 EXIT ' + step
    exits = [line for line in serial if line == tag or line.startswith(tag + ' ')]
    return (len(exits) == 1 and exits[0].partition(tag + ' ')[2].rstrip() in codes and
            serial.count('E0 FD %s END' % step) == 1 and bool(log) and
            log[-1] == 'exit ' + exits[0].split()[-1] and
            sum(line.startswith('==== rdcuinst ') for line in log) == 1)


def has_file(snap, pattern):
    return any(kind == 'file' and re.search(pattern, path) for kind, path in snap)


def inbox(snap):
    return {key: value for key, value in snap.items() if key[1].startswith(
        ('inbox\\', 'inbox-inf\\', 'inbox-ios\\', r'system\currentcontrolset\services\usb'))}


def native_baseline(guest, snaps):
    stock = snaps['seed-before']
    baseline = dict(stock)
    installed = snaps['installed']
    if guest in NATIVE_USBD and USBD not in stock and installed.get(USBD) == NATIVE_USBD[guest]:
        baseline[USBD] = installed[USBD]
    before, after = inbox(stock), inbox(baseline)
    return baseline, (bool(after) and inbox(snaps['seed-after']) in (before, after) and
                      all(inbox(snaps[phase]) == after for phase in
                          ('installed', 'change-before', 'change-after', 'result')))

def uas_oems(snap, inventory=None):
    record = snap.get(SELECTION, '').split(' ', 5)
    if inventory is None:
        inventory = snap
    if len(record) != 6:
        return set()
    return {path.split('\\')[-1] for (kind, path), digest in inventory.items()
            if kind == 'file' and re.fullmatch(r'oem\\oem\d+\.inf', path) and digest == record[3]}


def published_9x(snap):
    """Published INF keys whose bytes match the verified CLASS INF."""
    record = snap.get(SELECTION, '').split(' ', 5)
    if len(record) != 6:
        return set()
    path = record[5]
    if not path.startswith('c:\\rdcusb\\'):
        return set()
    digest = snap.get(('file', 'tool' + path[len('c:\\rdcusb'):]))
    if digest != record[3]:
        return set()
    return {key for key, sha in snap.items()
            if key[0] == 'file' and key[1].startswith(('published-root\\', 'published-other\\'))
            and key[1].endswith('.inf') and sha == digest}


def published_9x_pnf(inf):
    return 'file', 'pnf-' + inf[1][len('published-'):-3] + 'pnf'


def published_9x_absent(keys, snap):
    return all(key not in snap and published_9x_pnf(key) not in snap for key in keys)


def retained_oem(log, installed, result):
    names = uas_oems(installed) & uas_oems(result)
    return bool(names) and (UAS_PRESENT in log or logged_oem_retention(log, names))


def logged_oem_retention(log, names):
    # fn_stage_uas records the INF leaf under the transaction's Staged key.
    text = '\n'.join(log)
    for name in names:
        # plain() removes timestamps and continuation indentation.
        # Allow console wraps between words and require full line boundaries.
        messages = [re.escape(OEM_KEPT % (name, reason, 'rdcuas.inf'))
                    for reason in OEM_USE_REASONS]
        messages.append(re.escape(name + ' could not be removed from the driver store (error ') +
                        r'[0-9]+\)' + re.escape(": rdcuas.inf's folder is kept."))
        if any(re.search('^' + message.replace(r'\ ', r'[ \n]') + '$', text, re.MULTILINE)
               for message in messages):
            return True
    return False


def uninstall_inventory_matches(stock, result, matched_infs):
    # The matched PNFs have their own absence check. Newly left container
    # markers are allowed, but their values and other subkeys must match stock.
    ignored = (UNINSTALL_CONTAINERS - stock.keys()) | {
        published_9x_pnf(key) for key in matched_infs}
    def inventory(snap):
        return {key: value for key, value in snap.items() if key not in ignored}

    return inventory(stock) == inventory(result)


def no_uas_action(log, before):
    attempts = [i for i, line in enumerate(log)
                if line.startswith('stage attempt: ') and r'\rdcuas.inf"' in line]
    reused = [i for i, line in enumerate(log) if line.startswith('rdcuas.inf is already staged')]
    if attempts or reused:
        if (len(attempts) != 1 or reused != [attempts[0] + 1] or
                not any(log[reused[0]] == 'rdcuas.inf is already staged, as %s.' % name
                        for name in uas_oems(before))):
            return False
    # WININIT.INI reports an empty lookup with the word "replacement".
    no_pending = re.compile(r'wininit\.ini: [a-z]:\\(?:[^\\/:*?"<>|]+\\)*'
                            r'rdcuas\.sys has no pending replacement')
    return not any(re.search(
        r'(setupcopyoeminf.*rdcuas|staged rdcuas|rdcuas: completed\.|'
        r'rdcuas\.sys.*(?:replac|copied|queued)|'
        r'(?:copied|updat|reinstall|installing|installed).*rdcuas\.(?:inf|sys))', line)
        for line in log if not no_pending.fullmatch(line))


def evaluate(leg, blocks, serial, hashes):
    guest, operation = LEGS[leg]
    old = guest in WIN9X
    initial = 'resume' if operation == 'recover' else 'seed'
    negative = operation in ('cat-empty', 'cat-missing')

    def read(name):
        return plain(blocks.get(name, ''))

    def snap(name):
        return snapshot(blocks.get(name + '-snap', ''))

    if operation == 'recover':
        names = ('cut-before', 'resume-before', 'resume-after', 'result')
    elif operation in ('untick', 'uninstall', 'update'):
        names = ('seed-before', 'seed-after', 'installed', 'change-before', 'change-after', 'result')
        if operation == 'update':
            names += ('repeat-before', 'repeat-after', 'final')
    else:
        names = ('seed-before', 'seed-after', 'result')
    if guest == 'me':
        names += ('prime',)
    snaps = {name: snap(name) for name in names}
    checks = {
        'all snapshots complete and unique': all(snaps.values()),
        'guest completed without read failures': (
            serial.count('E0 FD result END') == 1 and
            not any(line.startswith(('E0 LOG-MISSING ', 'E0 FD FAILED')) for line in serial)),
    }
    if guest == '764':
        checks['booted with test signing on'] = (
            serial.count('E0 FD trust END') == 1 and any(
                re.search(r'\bsystemstartoptions\s+reg_sz\s+.*\btestsigning\b', line)
                for line in read('testsigning')))
    if old:
        checks['9x xHCI root hub started before attaching UAS'] = (
            serial.count('E0 BIND END') == serial.count('E0 EXIT bind 0') == 1 and
            any(line.startswith('usb\\rdcuxhci_root_hub') for line in read('bind-poll')))
    if not checks['all snapshots complete and unique']:
        return checks
    result = snaps['result']
    seed_log, seed_plan = read(initial + '-log'), read(initial + '-summary')
    accepted = ('0', '3', '4')
    checks['initial exit and final log agree'] = status(
        serial, initial, seed_log, ('1',) if negative else accepted)
    if negative:
        before = snaps['seed-before']
        facts, nodes = post_state(blocks)
        checks['specific catalog refusal before confirmation or write'] = (
            seed_log.count(CAT) == seed_plan.count(CAT) == 1 and
            not any(re.search(r'continuing \(/yes\)|^staged |^copying the package|start install',
                              line) for line in seed_log))
        checks['no change through reboot'] = (
            IMAGE not in before and SELECTION not in before and
            bool(inbox(before)) and before == snaps['seed-after'] == result and
            facts.get('target-inf-staged') == '0' and bool(nodes) and
            not any(row[3] in ('rdcuas', 'rdcuxhci') for row in nodes))
        return checks

    checks['initial UAS decision before confirmation'] = plan(seed_log, seed_plan, UAS)
    expected = snaps.get('installed', result)
    clean = snaps.get('cut-before', snaps.get('seed-before'))
    checks['UAS absent initially and installed, owned and bound after restart'] = (
        IMAGE not in clean and SELECTION not in clean and
        owned(expected, hashes[0]) and
        bound(blocks, 'installed' if 'installed' in snaps else 'result', guest))
    if guest == 'me':
        _, nodes = state(blocks.get('prime-state', ''))
        checks['ME IOS bridge installed'] = ('file', r'ios\rdcuasio.pdr') in expected
        checks['ME native storage started before UAS and its files were preserved'] = (
            serial.count('E0 FD prime END') == 1 and bool(blocks.get('prime-tree')) and
            node(nodes, ME_NATIVE_BOT, 'usbstor.sys', exact=True) and
            ME_NATIVE_STORAGE <= snaps['prime'].keys() and
            all(inbox(snap) == inbox(snaps['prime']) for snap in snaps.values()))
    if guest == '98se' and 'change-before' in snaps:
        checks['Windows 9x published UAS INF hash matches the CLASS INF'] = (
            bool(published_9x(expected)) and
            published_9x(expected) == published_9x(snaps['change-before']))
    elif not old:
        checks['published UAS INF visible'] = (
            bool(uas_oems(expected) - uas_oems(expected, clean)) and
            state(blocks.get(('installed' if 'installed' in snaps else 'result') +
                             '-state', ''))[0].get('target-inf-staged') == '1')
    if operation == 'recover':
        prefix, cut_summary = read('cut-log'), read('cut-summary')
        if guest == 'me':
            checks['Me cut log and Summary read while Setup was suspended'] = bool(
                any(line.strip() for line in prefix) and
                any(line.strip() for line in cut_summary) and
                serial.count('E0 CUT UAS INTENT') == 1)
        recovered = [i for i, line in enumerate(seed_log) if line == RECOVERY]
        decisions = [i for i, line in enumerate(seed_log) if line.startswith('rdcuas: ') and line != RECOVERY]
        checks['cut at an unfinished, durable UAS intent'] = (
            serial.count('E0 CUT UAS INTENT') == 1 and INTENT not in clean and
            INTENT in snaps['resume-before'] and SELECTION not in snaps['resume-before'] and
            plan(prefix, cut_summary, UAS) and
            not any(line.startswith(('exit ', 'rdcuas: completed')) for line in prefix))
        checks['recovered before planning and completed UAS'] = (
            len(recovered) == 1 and bool(decisions) and recovered[0] < decisions[0] and
            UAS_COMPLETED in seed_log and INTENT not in result)
        return checks
    if operation == 'cat-present':
        return checks

    change_log, change_summary = read('change-log'), read('change-summary')
    checks['second invocation exit and final log agree'] = status(
        serial, 'change', change_log, accepted)
    checks['pre-change image and ownership are the original'] = owned(snaps['change-before'], hashes[0])
    if operation == 'update':
        repeat_log, repeat_summary = read('repeat-log'), read('repeat-summary')
        checks['update decision in Summary and log before writes'] = (
            plan(change_log, change_summary, UAS) or plan(
                change_log, change_summary, UPDATE_IF_REPLACEABLE))
        if guest == '98se':
            checks['98 SE Summary and log plan to replace the resident image'] = plan(
                change_log, change_summary, RESIDENT)
        checks['new image hash, matching ownership and live binding after restart'] = (
            owned(result, hashes[1]) and bound(blocks, 'result', guest) and
            UAS_COMPLETED in change_log)
        checks['identical repeat exits cleanly without reinstalling UAS'] = (
            status(serial, 'repeat', repeat_log, ('0', '4')) and
            plan(repeat_log, repeat_summary, UAS if guest == '98se' else UAS_REUSE) and
            no_uas_action(repeat_log, snaps['repeat-before']) and RESIDENT not in repeat_summary and
            serial.count('E0 FD final END') == 1 and
            owned(snaps['repeat-before'], hashes[1]) and
            snaps['repeat-before'] == snaps['repeat-after'] and
            snaps['final'] == result and bound(blocks, 'final', guest))
        return checks

    basic = 'rdcuflpn'
    basic_path = re.escape('tool\\class\\' + basic + '.inf') + '$'
    if not old:
        checks['selected Basic copy and journal before withdrawal'] = (
            BASIC_SELECTION not in clean and
            expected.get(BASIC_SELECTION, '').startswith('1:') and
            expected[BASIC_SELECTION] == snaps['change-before'].get(BASIC_SELECTION) and
            has_file(expected, basic_path) and not has_file(clean, basic_path) and
            any(line.startswith(basic + '.inf: copied') and plan(seed_log, seed_plan, line)
                for line in seed_plan))
        checks['Basic copy and its journal removed'] = (
            not has_file(result, basic_path) and not any(key[1].startswith(OWN + basic) for key in result))
    baseline, checks['Windows USB files and services retained'] = native_baseline(guest, snaps)
    if guest == 'me' and operation == 'untick':
        facts, nodes = post_state(blocks)
        confirmation = next((i for i, line in enumerate(change_log) if 'continuing (/yes)' in line),
                            len(change_log))
        withdrawal = [i for i, line in enumerate(change_log)
                      if line in (UAS_REMOVED, UAS_WITHDRAWN_9X)]
        checks['ME UAS untick planned and completed'] = (
            plan(change_log, change_summary, UAS_UNTICK) and
            len(withdrawal) == 1 and withdrawal[0] > confirmation)
        checks['ME UAS image, IOS bridge, INF and ownership removed'] = (
            facts.get('uas-image') == facts.get('uas-bridge-image') == facts.get('uas-local') == '0' and
            not has_file(result, r'\\rdcuas(?:io)?\.') and
            not any(key[1].startswith(OWN + 'rdcuas') for key in result) and
            not any(row[3] == 'rdcuas.sys' or row[5] == 'rdcuasio.pdr' for row in nodes))
        checks['ME xHCI and native BOT still started'] = (
            node(nodes, r'pci\ven_1b36&dev_000d', 'rdcuxhci.sys') and
            node(nodes, ME_NATIVE_BOT, 'usbstor.sys', exact=True))
        return checks
    if operation == 'untick' and old:
        facts, nodes = post_state(blocks)
        checks['UAS untick in Summary and log before confirmation'] = (
            plan(change_log, change_summary, UAS_UNTICK))
        keys = published_9x(snaps['change-before'])
        checks['matching published INF and paired PNF absent after untick and restart'] = (
            bool(keys) and all(published_9x_absent(keys, snaps[phase])
                               for phase in ('change-after', 'result')))
        checks['owned UAS image, bridge, nodes and selection withdrawn'] = (
            UAS_WITHDRAWN_9X in change_log and
            ('key', r'system\currentcontrolset\services\rdcuas') not in result and
            bool(facts) and bool(nodes) and
            not any(row[3].startswith('rdcuas') or row[0].startswith('rdcuuas\\')
                    for row in nodes) and
            not has_file(result, r'^(?:drivers\\rdcuas\.sys|tool\\class\\rdcuas\.(?:inf|sys)|'
                                 r'ios\\rdcuasio\.pdr|inf\\rdcuasio\.inf)$') and
            not any(key[1].startswith(OWN + 'rdcuas') or key == SELECTION for key in result))
        checks['xHCI and Bulk-Only disk retained'] = (
            node(nodes, r'pci\ven_1b36&dev_000d', 'rdcuxhci.sys') and
            node(nodes, BOT, 'rdcumsc.sys') and
            node(nodes, r'rdcums\gendisk', port='rdcumsio.pdr'))
        return checks

    if operation == 'untick':
        choices = (basic + ': not selected', basic + ': left out: a driver already serves this')
        facts, nodes = post_state(blocks)
        checks['both unticks in Summary and log before confirmation'] = (
            plan(change_log, change_summary, UAS_UNTICK) and
            any(plan(change_log, change_summary, choice) for choice in choices))
        uas_left = any(key[1].startswith(OWN + 'rdcuas') for key in result)
        removed = (UAS_REMOVED in change_log and IMAGE not in result and
                   facts.get('target-inf-staged') == '0' and bool(nodes) and
                   not any(row[3] == 'rdcuas' for row in nodes) and
                   not has_file(result, r'\\rdcuas\.(?:sys|inf)$|\\rdcuasio\.pdr$') and
                   not uas_left and ('key', r'system\currentcontrolset\services\rdcuas') not in result)
        if guest == '2000':
            fixture = uas_fixture(nodes)
            removed = removed and any(
                node(fixture, instance, '-', '-', problem=code, exact=True)
                for instance in UAS_INSTANCES for code in ('1', '28'))
            checks['2000 xHCI still started'] = node(nodes, r'pci\ven_1b36&dev_000d', 'rdcuxhci')
        retained = (UAS_KEPT in change_log and retained_oem(change_log, expected, result) and
                    owned(result, hashes[0]) and
                    (guest != '2000' or bound(blocks, 'result', guest)))
        checks['UAS removal or documented in-use or unread retention'] = removed or retained
        checks['Basic withdrawal reported'] = BASIC_REMOVED in change_log
        checks['xHCI is retained'] = ('file', r'drivers\rdcuxhci.sys') in result
        return checks

    checks['uninstall decision before unattended confirmation'] = (
        change_summary.count(UNINSTALL) == 1 and change_log.count(UNINSTALL) == 1 and
        change_summary.count(REMOVE_YES) == change_log.count(REMOVE_YES) == 1 and
        change_log.index(UNINSTALL) < change_log.index(REMOVE_YES) and
        not any(line.startswith(('removing ', 'deleted ', 'setupuninstalloeminf('))
                for line in change_log[:change_log.index(REMOVE_YES)]))
    keys = published_9x(snaps['change-before']) if old else set()
    if old:
        checks['matching published INF and paired PNF absent after uninstall'] = (
            bool(keys) and published_9x_absent(keys, result))
        checks['owned Realtek CLASS subtree exercised'] = (
            has_file(expected, r'^tool\\class\\rdcurtsm\\.*rdcurtsm\.inf$') and
            has_file(expected, r'^tool\\class\\rdcurtsm\\.*rdcumsc\.sys$') and
            any(line.startswith(REALTEK_STAGED) and
                plan(seed_log, seed_plan, line) for line in seed_plan))
    facts, nodes = post_state(blocks)
    if guest == '2000':
        # The final-uninstall exception is limited to a reported, identical
        # UAS OEM copy. The rest of the scoped inventory must return to stock.
        for name in uas_oems(expected) & uas_oems(expected, result):
            if logged_oem_retention(change_log, {name}):
                key = ('file', 'oem\\' + name)
                baseline[key] = expected[key]
                checks[name + ' retained as reported in the Windows 2000 uninstall log'] = True
    if guest in ('me', '2000'):
        controller = [row for row in nodes if row[0].startswith(r'pci\ven_1b36&dev_000d')]
        checks['controller still enumerates unbound after uninstall'] = (
            len(controller) == 1 and controller[0][3:5] == ['-', '-'])
    if guest == 'me':
        checks['ME native BOT still started'] = node(nodes, ME_NATIVE_BOT, 'usbstor.sys', exact=True)
    checks['installed package gone except documented OEM retention: files, services, registry and CLASS'] = (
        bool(facts) and bool(nodes) and
        not any(row[3].startswith('rdcu') or row[5].startswith('rdcu') for row in nodes) and
        uninstall_inventory_matches(baseline, result, keys))
    return checks
