"""Host verdicts for the Task 11.30 installer readings."""
import re

CASES = {
    '98se-uas': ('98se', 'uas'),
    '98se-nusb-kept': ('98se', 'nusb-kept'),
    'xp-uas': ('xp', 'uas'),
    '7-uas': ('7', 'uas'),
    'xp-basic-own': ('xp', 'own'),
    'xp-basic-none': ('xp', 'none'),
    'xp-nouas': ('xp', 'nouas'),
    '7-nouas': ('7', 'nouas'),
    '10-no-uas': ('10', 'excluded'),
}

UAS = 'usb\\vid_46f4&pid_0003\\'
NOXPORT = 'usb\\rdcuxhci_noxport&vid_46f4&pid_0003\\'
UFI = 'usb\\vid_46f4&pid_0002\\'
BOT = 'usb\\vid_46f4&pid_0001\\'
DECISIONS = {
    'uas': 'rdcuas: copied, staged and bound',
    'nusb-kept': 'rdcuas: copied, staged and bound',
    'nouas': 'rdcuas: not selected',
    'excluded': 'rdcuas: left out: not for this system',
    'own': 'rdcuflpn.inf: copied, not installed (fdown.inf has a driver)',
    'none': 'rdcuflpn.inf: copied only: no passing reading for this system',
}
UAS_OFF = ('nouas', 'excluded', 'own', 'none')
UAS_SERIAL = 'fduas01'
UAS_INSTANCES = (UAS + UAS_SERIAL, NOXPORT + UAS_SERIAL)
UFI_SERIAL = 'fdufi01'
BASIC_STAGE = 'rdcuflpn.inf: copied, staged and installed (no driver here serves it)'
BASIC_SERVED_DEFAULT = 'rdcuflpn: left out: a driver already serves this'
STORAGE_CLEAN = 'no usb storage driver was found; the rdc storage driver will be installed.'
NUSB_KEPT = "nusb's usb storage found and kept"
NUSB_PROFILE = 'nusb: supported and coherent; profile 3.3; storage whole,'
NUSB_UNCHANGED = 'nusb: storage: nothing of it is changed by this run'
BOT_INSTANCE = BOT + 'fdbot01'
BOT_DISK = re.compile(r'usbstor\\disk[^\\]*\\fdbot01&0')
STORAGE_CHOICE = re.compile(
    r'^(?:- )?(?:rdcumsc(?:\.inf)?:|usb storage on windows 98 se:|'
    r'usb storage \(rdcumsc\)|install the usb storage drivers)')
STAMP = re.compile(r'^\[\d\d:\d\d:\d\d\.\d{3}\] ')


def plain(text):
    return [STAMP.sub('', line).strip().lower() for line in text.splitlines()]


def oneline(lines):
    return ' '.join(' '.join(lines).split())


def state(text):
    """Read named facts and live nodes. Refuse truncated or ambiguous facts."""
    lines = plain(text)
    facts = {}
    nodes = []
    if not lines or lines[-1] != 'complete' or lines.count('complete') != 1:
        return facts, nodes
    for line in lines[:-1]:
        if line.startswith('node | '):
            parts = line[7:].split(' | ')
            if len(parts) != 6:
                return {}, []
            nodes.append(parts)
        else:
            name, sep, value = line.partition('=')
            if not sep or name in facts or value not in ('0', '1'):
                return {}, []
            facts[name] = value
    return facts, nodes


def node(nodes, instance, service=None, inf=None, port=None, problem='0', exact=False):
    matches = [row for row in nodes if (row[0] == instance if exact
                                        else row[0].startswith(instance))]
    if len(matches) != 1:
        return False
    _, status, code, svc, path, pdr = matches[0]
    m = re.fullmatch(r'status=([0-9a-f]{8})', status)
    return bool(m and code == 'problem=' + problem and
                bool(int(m[1], 16) & 8) == (problem == '0') and
                (service is None or svc == service) and
                (inf is None or path == inf) and (port is None or pdr == port))


def unbound_fixture(nodes, guest):
    if len(nodes) != 1:
        return False
    instance = nodes[0][0]
    return (node(nodes, instance, '-', '-', problem='28') or
            (guest == 'xp' and node(nodes, instance, '-', '-', problem='1')))


def uas_fixture(nodes):
    matches = [row for row in nodes if row[0] in UAS_INSTANCES]
    return matches if len(matches) == 1 else []


def native_uas_started(blocks):
    _, nodes = state(blocks.get('after-state', ''))
    return node(uas_fixture(nodes), UAS_INSTANCES[0], 'uaspstor', 'uaspstor.inf', exact=True)


def before_change(log, decision, wrapped=False):
    """The automatic confirmation closes the plan before engine writes."""
    confirmations = [i for i, line in enumerate(log) if 'continuing (/yes)' in line]
    writes = [i for i, line in enumerate(log) if re.match(
        r'^(staged .+ as .+\.|copying the package to |progress: \d+/1000 start install)', line)]
    if not confirmations:
        return False
    boundary = min(confirmations + writes)
    return decision in (oneline(log[:boundary]) if wrapped else log[:boundary])


def basic_gate_observed(leg, blocks):
    decision = DECISIONS['none']
    return (leg == 'xp-basic-none' and decision in plain(blocks.get('install-summary', '')) and
            before_change(plain(blocks.get('install-log', '')), decision))


def future_basic_checks(blocks):
    before, _ = state(blocks.get('before-state', ''))
    after, nodes = state(blocks.get('after-state', ''))
    return {
        'stage-and-bind decision before changes': (
            BASIC_STAGE in plain(blocks.get('install-summary', '')) and
            before_change(plain(blocks.get('install-log', '')), BASIC_STAGE)),
        'RDC Basic INF newly published': (
            before.get('target-inf-staged') == '0' and after.get('target-inf-staged') == '1'),
        'UFI bound through RDC Basic INF': node(nodes, UFI + UFI_SERIAL, 'usbstor', 'rdcuflpn.inf', exact=True),
    }


def wizard_summary(wiz):
    if wiz.count('wizard-summary') == wiz.count('wizard-summary-end') == 1:
        return wiz[wiz.index('wizard-summary') + 1:wiz.index('wizard-summary-end')]
    return []


def only_exit(serial, step, code):
    prefix = 'E0 EXIT ' + step + ' '
    return [line for line in serial if line.startswith(prefix)] == [prefix + str(code)]


def nusb_bot(nodes):
    disks = [row for row in nodes if BOT_DISK.fullmatch(row[0])]
    return (node(nodes, BOT_INSTANCE, 'usbstor.sys', 'usbstor.inf', exact=True) and
            len(disks) == 1 and node(disks, disks[0][0], inf='usbntmap.inf',
                                     port='usbmphlp.pdr', exact=True))


def nusb_checks(blocks, serial, log, plan, wiz, before, after, old_nodes, nodes):
    summary = wizard_summary(wiz)
    no_choice = not any(STORAGE_CHOICE.match(line) for line in (*plan, *summary, *log))
    return {
        'coherent NUSB 3.3 and storage unchanged in the log': (
            any(line.startswith(NUSB_PROFILE) for line in log) and
            any(line == NUSB_UNCHANGED or line.startswith(NUSB_UNCHANGED + ' (')
                for line in log)),
        'NUSB kept line in the console plan and wizard Summary': (
            plan.count(NUSB_KEPT) == summary.count(NUSB_KEPT) == 1 and
            before_change(log, NUSB_KEPT)),
        'no USB storage checkbox or choice': (
            wiz.count('wizard-storage-visible=0') == 1 and
            wiz.count('wizard-function-storage-visible=0') == 1 and
            wiz.count('wizard-storage-text=' + NUSB_KEPT) == 1 and
            not any(line.startswith(('wizard-storage=', 'wizard-storage-visible=1',
                                     'wizard-function-storage-visible=1')) for line in wiz) and
            serial.count('E0 WIZARD COMPONENTS') == serial.count('E0 WIZARD SUMMARY') == 1 and
            no_choice),
        'NUSB Bulk-Only disk started before install and after restart': (
            only_exit(serial, 'native', 0) and bool(blocks.get('native-poll')) and
            nusb_bot(old_nodes) and nusb_bot(nodes) and
            all(snap.get(key) == '1' for snap in (before, after)
                for key in ('nusb-bot-image', 'nusb-bot-inf'))),
        'no RDC Bulk-Only staging or binding': (
            all(snap.get(key) == '0' for snap in (before, after)
                for key in ('bot-image', 'bot-inf', 'bot-bridge-image', 'bot-bridge-inf')) and
            not any(row[0].startswith(r'rdcums\gendisk') or row[3] == 'rdcumsc.sys' or
                    row[4] == 'rdcumsc.inf' or row[5] == 'rdcumsio.pdr'
                    for row in (*old_nodes, *nodes)) and
            not any(re.match(r'^(copied|staged) rdcums(?:c|io)\.', line) for line in log)),
    }


def evaluate(leg, blocks, serial):
    guest, kind = CASES[leg]
    log = plain(blocks.get('install-log', ''))
    plan = plain(blocks.get('install-summary', ''))
    before, old_nodes = state(blocks.get('before-state', ''))
    after, nodes = state(blocks.get('after-state', ''))
    decision = DECISIONS[kind]
    if kind == 'own' and decision not in plan:
        for key in before:
            alias = re.fullmatch(r'native-inf-(oem\d+\.inf)', key)
            if alias and before[key] == '1':
                candidate = decision.replace('fdown.inf', alias[1])
                if candidate in plan:
                    decision = candidate
                    break
    exits = [line for line in serial if line.startswith('E0 EXIT install ')]
    checks = {
        'both phases completed': serial.count('E0 INSTALL END') == serial.count('E0 END') == 1,
        'one copy of each evidence block': all('#' not in name for name in blocks
                                              if name.startswith(('install-', 'before-', 'after-', 'wizard',
                                                                  'bind-', 'native-', 'post-'))),
        'installer exit agrees with log': (len(exits) == 1 and
            exits[0].split()[-1] in ('0', '3', '4') and bool(log) and
            log[-1] == 'exit ' + exits[0].split()[-1] and
            sum(line.startswith('==== rdcuinst ') for line in log) == 1),
        'decision in console summary': decision in plan,
        'decision in log before confirmation and staging': before_change(log, decision),
        'pre and post device evidence': bool(before and after and blocks.get('before-tree') and
                                             blocks.get('after-tree')),
        'post-restart fixture poll completed': (only_exit(serial, 'post', 0) and
                                                bool(blocks.get('post-poll'))),
    }
    uas_choice = int(kind not in UAS_OFF)
    expected = r'usb drivers: kind \d+, offered \d+, include 1, uas %d' % uas_choice
    checks['xHCI selected with expected UAS choice'] = any(
        re.fullmatch(expected, line) for line in log)
    checks['RDC xHCI started'] = node(
        nodes, r'pci\ven_1b36&dev_000d', 'rdcuxhci.sys' if guest == '98se' else 'rdcuxhci')
    if kind in UAS_OFF:
        checks['no RDC UAS install copy or image'] = all(
            snap.get(key) == '0' for snap in (before, after)
            for key in ('uas-image', 'uas-local'))
    if kind in ('uas', 'nusb-kept'):
        checks['UAS image installed and live device bound'] = (
            before.get('uas-image') == '0' and after.get('uas-image') == '1' and
            node(uas_fixture(nodes), UAS_INSTANCES[0], 'rdcuas.sys' if guest == '98se' else 'rdcuas',
                 None if guest == '98se' else 'rdcuas.inf', exact=True))
        if guest == '98se':
            checks['98 SE controller root hub after binding'] = (
                serial.count('E0 BIND END') == 1 and only_exit(serial, 'bind', 0) and
                any(line.startswith('usb\\rdcuxhci_root_hub')
                    for line in plain(blocks.get('bind-poll', ''))))
            wiz = plain(blocks.get('wizard', ''))
            checks['98 SE wizard defaults and pre-install Summary'] = (
                bool(wiz) and wiz[-1] == 'wizard-complete' and
                wiz.count('wizard-page=components') == 1 and
                all(wiz.count('wizard-' + name + '=1') == 1 for name in ('xhci', 'uas')) and
                '- ' + decision in wizard_summary(wiz))
            checks['98 SE UAS disk child and IOS bridge'] = (
                after.get('uas-bridge-image') == '1' and
                node(nodes, r'rdcuuas\iosdisk', port='rdcuasio.pdr'))
            if kind == 'nusb-kept':
                checks.update(nusb_checks(blocks, serial, log, plan, wiz, before, after,
                                          old_nodes, nodes))
            else:
                checks['98 SE wizard defaults and pre-install Summary'] &= (
                    wiz.count('wizard-storage=1') == 1)
                checks['stock 98 SE storage decision before change'] = (
                    STORAGE_CLEAN in oneline(plan) and before_change(log, STORAGE_CLEAN, wrapped=True))
                checks['98 SE Bulk-Only front end and IOS bridge'] = (
                    after.get('bot-image') == after.get('bot-bridge-image') == '1' and
                    node(nodes, BOT, 'rdcumsc.sys') and
                    node(nodes, r'rdcums\gendisk', port='rdcumsio.pdr'))
        else:
            checks['UAS INF published'] = (
                before.get('target-inf-staged') == '0' and after.get('target-inf-staged') == '1')
    elif kind in ('nouas', 'excluded'):
        checks['no RDC UAS INF published'] = all(
            snap.get('target-inf-staged') == '0' for snap in (before, after))
        fixture = uas_fixture(nodes)
        unbound = unbound_fixture(fixture, guest)
        # The OS exclusion is still observable when the inbox driver fails to start.
        native = any(node(fixture, UAS_INSTANCES[0], 'uaspstor', 'uaspstor.inf', problem=code, exact=True)
                     for code in ('0', '10'))
        checks['UAS-only device unbound or assigned to the inbox driver'] = (
            unbound or (kind == 'excluded' and native))
    else:
        checks['RDC Basic INF copied to install folder'] = (
            before.get('target-inf-copy') == '0' and after.get('target-inf-copy') == '1')
        checks['staging matches Basic decision'] = (before.get('target-inf-staged') == '0' and
            after.get('target-inf-staged') == '0')
        if kind == 'own':
            preview = plain(blocks.get('native-default', ''))
            checks['served Basic defaults to skip in the read-only plan'] = (
                BASIC_SERVED_DEFAULT in preview and '/list: nothing was changed.' in preview)
            checks['UFI retains its native binding'] = node(nodes, UFI + UFI_SERIAL, 'usbstor', 'fdown.inf', exact=True)
            checks['native binding already present before install'] = (
                serial.count('E0 EXIT native 0') == 1 and bool(blocks.get('native-poll')) and
                node(old_nodes, UFI + UFI_SERIAL, 'usbstor', 'fdown.inf', exact=True))
        else:
            checks['UFI present and unbound after the reading gate'] = (
                unbound_fixture([row for row in nodes if row[0] == UFI + UFI_SERIAL], guest))
    return checks
