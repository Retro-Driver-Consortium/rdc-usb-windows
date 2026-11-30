"""Made-up E0 and REGEDIT4 records; no guest is started."""
import io
import json
import struct
import unittest
from contextlib import redirect_stderr
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import mock_open, patch
import nusbmx_eval as ev
import run_nusbmx as runner


CAPTURED_HID_MARKS = {
    'intro': ((55, 80, 155, 330),
              '4faebebbcfbe49a345a575c75ed96bd02fc884be33702975e3cc170b9f42639e'),
    'choice': ((28, 44, 148, 325),
               '594b0cfe75a37d9aeeb2a03678a6d0419713305f1aa07178de83f6ac07de52e5'),
    'options': ((28, 69, 148, 424),
                'e986149831184382477288b76cc16be4a3f77fd61f892c60df20285c95eb7591'),
}


def hid_screen(title, points, h=480):
    width = 640
    rgb = bytearray(b'\xff' * (width * h * 3))
    y, left, _ = title
    for dx, dy in points:
        i = ((y + dy) * width + left + dx) * 3
        rgb[i:i + 3] = b'\x00' * 3
    return runner.q.Screen(width, h, rgb)


BOT_REPORT = """\
      [Port 3] StoreJet
          | USB port 3 on USB xHCI Host Controller (RDC)
          |   Transport:     Bulk-Only (interface 0) (the device offers
          |                  UAS too; RdcUsbForceBulkOnly is set on
          |                  this controller)
          |   Serial number: E0STICK0001
"""


def exports(driver):
    enum, cls, dyn = ['REGEDIT4'], ['REGEDIT4'], ['REGEDIT4']
    for i, (role, field, file) in enumerate((('USB', 'NTMPDriver', 'USBSTOR.SYS' if driver == 'nusb' else 'RDCUMSC.SYS'),
                                           ('USBSTOR', 'PortDriver', 'USBMPHLP.PDR' if driver == 'nusb' else 'RDCUMSIO.PDR'))):
        key = ('RDCUMS' if role == 'USBSTOR' and driver == 'rdcu' else role) + '\\DISK\\E0STICK0001'
        # Record 0002 s7.1 item 3: USB parent, Storage unit (*IOS).
        driver_key = ('USB' if role == 'USB' else 'Storage') + '\\000%d' % i
        enum += ['[HKEY_LOCAL_MACHINE\\Enum\\' + key + ']',
                 '"Driver"="' + driver_key.replace('\\', '\\\\') + '"']
        cls += ['[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\' + driver_key + ']',
                '"%s"="%s"' % (field, file if driver != 'none' else '')]
        if role != 'USB':
            cls += ['"DevLoader"="*IOS"']
        if driver == 'none':
            continue
        dyn += ['[HKEY_DYN_DATA\\Config Manager\\Enum\\C%d]' % i,
                '"HardWareKey"="' + key.replace('\\', '\\\\') + '"',
                '"Problem"=dword:00000000', '"Status"=dword:00000008']
    return dict(zip(('enum', 'class', 'dyn'), map('\n'.join, (enum, cls, dyn))))


def live_snapshot(tag):
    composite = tag == 'composite'
    usb = ev.COMPOSITE_USB if composite else ev.FALLBACK_USB
    port = r'RDCUMS\GENDISK\0USB&VID_46F4&PID_FF01&MI_00&E0STICK0001&00' if composite else (
        r'USBSTOR\DISK&VEN_STOREJET&PROD_TRANSCEND&REV_0\E0STICK0001&0')
    disk = r'ESDI\QEMU_DISK\RDCUMS&GENDISK' if composite else r'SCSI\STOREJET\USBSTOR&DISK'
    rows = []
    if composite:
        rows.extend([('root', ev.COMPOSITE_ID, '-', r'USB\0002', '-'),
                     ('hid', ev.COMPOSITE_HID, ev.COMPOSITE_ID, r'HID\0000', '-')])
    rows.extend([
        ('usb', usb, ev.COMPOSITE_ID if composite else '-', r'USB\0004',
         'RDCUMSC.SYS' if composite else 'USBSTOR.SYS'),
        ('port', port, usb, r'Storage\0000', 'RDCUMSIO.PDR' if composite else 'USBMPHLP.PDR'),
        ('disk', disk, port, r'DiskDrive\0003', '-'),
    ])
    return '\n'.join('|'.join((role, instance, parent, '19886ACE', key, driver))
                     for role, instance, parent, key, driver in rows) + '\nvolume|F:'


def sample(leg, order='before'):
    want = ev.EXPECTED[leg]
    profile = '3.6' if leg == 's-nusb36' else 'none' if want == ev.CLEAN else '3.3'
    lines = ['E0 END', 'E0 EXIT prepare 0', 'E0 EXIT list 0', 'E0 EXIT install 3',
             'E0 EXIT update 0', 'E0 EXIT uninstall 0', 'E0 EXIT final 0',
             'E0 EXIT nusb-setup 0', 'E0 WANT unplug stick', 'E0 WANT plug hstick',
             'E0 NOTE big-copy at the unplug: running']
    if leg == 'p-inf':
        lines = [l.replace('install 3', 'install 4').replace('update 0', 'update 4') for l in lines]
    # Console reachability for every installer fixture line below:
    # rdcuinst.c:187 -> inst_eng_read -> rdcu_inst_eng.c:39843 stor_read -> :26115
    # nusb_read. Its logonly calls are :26603 (bindings), :26615 (outcome,
    # formatted by rdcu_inst_nusb.c:1447-1455), :26617 (items, whose text is
    # rdcu_inst_nusb.c:1236/1243), :26625 (UNCHANGED), and :26384 (hashes).
    # Paths use rdcu_inst_nusb.c:60-133 and rdcu_inst_eng.c:26344-26361. Hashes stand in
    # for bytes; these samples exercise evidence parsing, not classification.
    files = ('USBSTOR.SYS', 'USBNTMAP.SYS', 'USBAUTH.SYS', 'USBU2A.SYS',
             'USBMPHLP.PDR', 'NTMAP.SYS', 'USBPORT.SYS', 'USBEHCI.SYS',
             'USBHUB20.SYS', 'USBD.SYS', 'USBHUB.SYS', 'UHCD.SYS',
             'OPENHCI.SYS', 'USBCCGP.SYS', 'WDMSTUB.SYS', 'QV2KUX.SYS')
    hashes = '\n'.join('nusb: C:\\WINDOWS\\%s\\%s %s' %
                       ('SYSTEM\\IOSUBSYS' if n.endswith('.PDR') else
                        'SYSTEM32\\DRIVERS', n, 'a' * 64) for n in files)
    log = ('nusb: %s; profile %s; storage %s, usb2 %s, usb11 whole; uninstalled %d; items %d\n' %
           (want, profile, 'absent' if want == ev.CLEAN else 'whole',
            'absent' if want in (ev.CLEAN, ev.LEFT) else 'whole', want == ev.LEFT, want == ev.UNKNOWN)
           + 'nusb: bindings: storage on NUSB 0, on another 0, free 0, on the RDC driver 0; units on NUSB 0, on another 0; NUSB\'s files not as its INFs set them 0; split 0; EHCI on usbehci 0; filters naming a missing file 0, of no profile on NUSB\'s drivers 0; INF copies named 0 (more 0); unread 0; USB20U 0 (a clue)\n'
           + ev.UNCHANGED + ' (the driver is carried; the cleanly-absent install stages it)\n' + hashes)
    if leg == 'p-file':
        log += '\nnusb: item: USBSTOR.SYS: not there'
    if leg == 'p-inf':
        log += '\nnusb: item: USBNTMAP.INF: not there'
    if leg == 'c-mix':
        log += '\nnusb: item: USBSTOR.SYS: not a file of NUSB 3.3 or 3.6'
    if leg == 'c-filter':
        # rdcu_inst_nusb.c:1274-1275, emitted by rdcu_inst_eng.c:26617.
        log += '\nnusb: item: 1 device filter(s) naming a file that is not there'
        log = log.replace('filters naming a missing file 0,', 'filters naming a missing file 1,')
    if leg == 's-usb20u':
        log = log.replace('USB20U 0 (a clue)', 'USB20U 1 (a clue)')
    logs = {'log-' + stage: log for stage in ('list', 'boot', 'updated', 'final')}
    if order == 'after':
        lines += ['E0 NUSB SETUP 3.3', 'E0 EXIT after 0']
        logs['out-after'] = ev.ROWS[ev.COHERENT]
        logs['log-after'] = log.replace(want + ';', ev.COHERENT + ';').replace('profile none', 'profile 3.3')
        logs['log-after'] = logs['log-after'].replace('USBSTOR.SYS ' + 'a' * 64,
                                                        'USBSTOR.SYS ' + ev.USBSTOR_HASH)
    if leg == 'c-filter':
        logs['log-final'] = (log.replace(want + ';', ev.COHERENT + ';').replace('items 1', 'items 0')
                            .replace('filters naming a missing file 1,', 'filters naming a missing file 0,')
                            .split('\nnusb: item:')[0])
    # Console plan rows: rdcu_inst_eng.c:26148 -> rdcu_inst_nusb.c:1378-1434,
    # printed by rdcu_inst_eng.c:26193-26194; lone-INF suffix rdcu_inst_core.c:10323, rdcu_inst_eng.c:26151.
    row = ev.ROWS[want]
    if want == ev.UNKNOWN:
        item = next(l.removeprefix('nusb: item: ') for l in log.splitlines()
                    if l.startswith('nusb: item: '))
        row += ' ' + item + '. Confirm this list to be offered the RDC storage driver.'
    if leg == 'p-inf':
        row += ' USBSTOR.INF is in the INF folder without USBNTMAP.INF, so a new USB disk would stop Windows: remove that copy of USBSTOR.INF first.'
    logs['out-list'] = row
    for phase in ('install', 'update'):
        logs['out-' + phase] = '\n'.join(ev.STAGED) if want == ev.CLEAN else row
        if want == ev.CLEAN:
            logs['log-' + phase] = logs['out-' + phase]
        else:
            # Section 9.7 console plan, after the NUSB classification.
            evidence = [log.splitlines()[0], ev.UNCHANGED, row, 'Basic:']
            if want != ev.COHERENT:
                evidence.append('  rdcumsc: not selected')
            logs['log-' + phase] = '\n'.join('[05:14:59.860] ' + line for line in evidence)
    for tag in ('new', 'known', 'hub', 'restart', 'updated', 'removed'):
        driver = 'rdcu' if want == ev.CLEAN else 'nusb'
        if tag == 'removed':
            driver = 'none'
        for k, text in exports(driver).items():
            logs[k + '-' + tag] = text
        logs['other-' + tag] = 'C:\\WINDOWS\\INF\\OTHER\\vendor.inf'
        logs['ios-' + tag] = 'USBMPHLP.PDR'
        for rw in ('read', 'write'):
            if tag in ('new', 'known', 'hub', 'restart'):
                lines += ['E0 CHECK %s-%s PASS' % (tag, rw)]
    return lines, logs, {n: True for n in ('RAND1.BIN', 'RAND2.BIN', 'RAND3.BIN')}


class Evidence(unittest.TestCase):
    def test_all_legs_and_missing_blocks(self):
        mutations = 0
        for leg in ev.ORDINARY:
            lines, logs, back = sample(leg)
            cs = ev.checks(lines, logs, leg, back=back)
            self.assertEqual(ev.verdict(cs), ('PASS', []), (leg, cs))
            for key in logs:
                changed = dict(logs)
                del changed[key]
                self.assertNotEqual(ev.exit_code(lines, ev.checks(lines, changed, leg, back=back)), 0, key)
                mutations += 1
            for line in lines:
                if line.startswith('E0 EXIT nusb-setup'):
                    continue
                # Unknown states still exercise I/O when a binding serves it.
                changed = lines.copy()
                changed.remove(line)
                self.assertNotEqual(ev.exit_code(changed, ev.checks(changed, logs, leg, back=back)), 0, (leg, line))
                mutations += 1
                if (' PASS' in line or line.startswith('E0 EXIT ')) and not (
                        line.startswith('E0 EXIT prepare ') and leg in ('s-left', 's-nusb36')):
                    contrary = line.replace(' PASS', ' FAIL') if ' PASS' in line else line.rsplit(' ', 1)[0] + ' 5'
                    changed = [contrary if l == line else l for l in lines]
                    self.assertNotEqual(ev.exit_code(changed, ev.checks(changed, logs, leg, back=back)), 0, (leg, contrary))
                    mutations += 1
        print('all 10 legs: PASS; missing-block, missing-line and contrary-line cases: %d' % mutations)

    def test_focused_cases(self):
        for leg in ev.FOCUSED:
            with self.subTest(leg=leg):
                lines, logs, _ = sample('s-clean' if leg in ('nusb-after', 'composite-storage') else 's-nusb33')
                lines = [line for line in lines if line.startswith('E0 EXIT ')
                         and line.split()[2] in ('prepare', 'list', 'install')]
                logs = {name: logs[name] for name in ('log-list', 'log-install')}
                back, evidence = {}, {}

                def disk(tag, driver, file):
                    if tag in ('composite', 'fallback'):
                        logs['live-' + tag] = live_snapshot(tag)
                        lines.extend(['E0 EXIT ' + tag + '-ready 0',
                                      'E0 READY ' + tag + ' volume F:',
                                      'E0 CHECK ' + tag + r'-write PASS F:\RAND1.BIN'])
                    else:
                        for name, value in exports(driver).items():
                            logs[name + '-' + tag] = value
                        lines.append('E0 CHECK ' + tag + '-write PASS')
                    lines.append('E0 CHECK ' + tag + '-read PASS')
                    back[file] = True

                if leg == 'nusb-after':
                    lines.append('E0 PHASE 3 nusbmx')
                    disk('before', 'rdcu', 'RAND1.BIN')
                    lines += ['E0 NUSB SETUP 3.3', 'E0 PHASE 4 nusbmx']
                    disk('after', 'nusb', 'RAND2.BIN')
                    lines.append('E0 EXIT after 0')
                    logs['out-after'] = ("  rdcumsc: kept\n\n" + ev.ROWS[ev.COHERENT])
                    logs['log-after'] = sample('s-nusb33')[1]['log-list'].replace(
                        'USBSTOR.SYS ' + 'a' * 64, 'USBSTOR.SYS ' + ev.USBSTOR_HASH)
                elif leg == 'composite-storage':
                    lines.append('E0 WANT plug stick')
                    disk('composite', 'rdcu', 'RAND1.BIN')
                    evidence.update({'model': 'child<usb-storage-kbd>', 'usb-serial': 'E0STICK0001',
                                     'usb-interfaces': [[0, 0, '08/06/50'], [1, 0, '03/01/01']],
                                     'hid-key': True})
                    lines += ['E0 WANT composite key', 'E0 READY composite key',
                              'E0 EXIT composite-key 0', 'E0 CHECK composite-hid PASS']
                elif leg == 'uas-fallback':
                    lines += ['E0 EXIT force-bot 0', 'E0 WANT plug stick']
                    disk('fallback', 'nusb', 'RAND1.BIN')
                    lines += ['E0 EXIT transport 0', 'E0 EXIT fallback 0']
                    evidence.update({'model': 'child<usb-uas-storejet>', 'usb-version': 0x0300,
                                     'speed-mbps': 5000, 'usb-serial': 'E0STICK0001',
                                     'usb-interfaces': [[0, 0, '08/06/50'], [0, 1, '08/06/62']],
                                     'bot-alt-zero': True,
                                     'bot-completions': [0x28, 0x2a]})
                    logs['transport'] = BOT_REPORT
                    logs['log-fallback'] = logs['log-list']
                else:
                    disk('before', 'nusb', 'RAND1.BIN')
                    lines += ['E0 WANT tree eject box', 'E0 EXIT eject 0',
                              'E0 CHECK eject-gone PASS', 'E0 WANT unplug stick']
                    logs['eject'] = 'Windows has stopped the device.\nYou can now unplug the device.'
                    for name, value in exports('none').items():
                        logs[name + '-stopped'] = value
                    evidence.update({'attached-after-stop': True, 'detached-after-stop': True})
                    disk('replug', 'nusb', 'RAND2.BIN')
                lines.append('E0 END')

                covered = set()
                def fails(ls=lines, ls_logs=logs, readback=back, data=evidence):
                    verdict, failures = ev.verdict(ev.checks(ls, ls_logs, leg, back=readback, evidence=data))
                    self.assertNotEqual(verdict, 'PASS')
                    covered.update(failures)
                    return failures

                checks = ev.checks(lines, logs, leg, back=back, evidence=evidence)
                self.assertEqual(ev.verdict(checks), ('PASS', []))
                for i, line in enumerate(lines):
                    with self.subTest(missing=line):
                        fails(ls=lines[:i] + lines[i+1:])
                    if line.startswith(('E0 EXIT ', 'E0 CHECK ')):
                        words = line.split()
                        words[3] = '5' if words[1] == 'EXIT' else 'FAIL'
                        fails(ls=lines[:i] + [' '.join(words)] + lines[i+1:])
                for key in logs:
                    with self.subTest(missing=key):
                        fails(ls_logs={k: v for k, v in logs.items() if k != key})
                fails(ls_logs=dict(logs, **{'log-list#2': logs['log-list']}))
                for key in back:
                    fails(readback=dict(back, **{key: False}))
                for key in evidence:
                    fails(data={k: v for k, v in evidence.items() if k != key})
                if leg in ('composite-storage', 'uas-fallback'):
                    tag = 'composite' if leg == 'composite-storage' else 'fallback'
                    key = 'live-' + tag
                    snapshot = logs[key]
                    for changed in (snapshot.replace('19886ACE', '08000620'),
                                    snapshot.replace('volume|F:', 'volume|C:'),
                                    snapshot + '\n' + snapshot,
                                    snapshot.split('\n', 1)[1],
                                    'incomplete|test volume not readable'):
                        self.assertEqual(ev.live_binding(changed, tag), (None, None))
                        incomplete = {name: ok for name, ok, _ in ev.checks(
                            lines, dict(logs, **{key: changed}), leg, back=back, evidence=evidence)}
                        self.assertIsNone(incomplete['binding-' + tag])
                        self.assertFalse(incomplete['readiness-' + tag])
                    wrong = snapshot.replace('RDCUMSC.SYS' if tag == 'composite' else 'USBSTOR.SYS',
                                             'OTHER.SYS')
                    incorrect = {name: ok for name, ok, _ in ev.checks(
                        lines, dict(logs, **{key: wrong}), leg, back=back, evidence=evidence)}
                    self.assertFalse(incorrect['binding-' + tag])
                    self.assertTrue(incorrect['readiness-' + tag])
                    i = lines.index('E0 READY ' + tag + ' volume F:')
                    reordered = lines.copy()
                    reordered[i:i+2] = reversed(reordered[i:i+2])
                    self.assertIn('hid-input' if tag == 'composite' else 'fallback-order', fails(ls=reordered))
                    fails(ls=[line.replace(r'PASS F:\RAND1.BIN', r'PASS G:\RAND1.BIN') for line in lines])
                    for i, item in enumerate(evidence['usb-interfaces']):
                        for j in range(len(item)):
                            altered = [entry.copy() for entry in evidence['usb-interfaces']]
                            altered[i][j] = -1
                            fails(data=dict(evidence, **{'usb-interfaces': altered}))
                if leg == 'uas-fallback':
                    for op in evidence['bot-completions']:
                        fails(data=dict(evidence, **{'bot-completions': [op]}))
                    fails(data=dict(evidence, **{'bot-alt-zero': False}))
                    for old, new in (('port 3', 'port 7'), ('interface 0', 'interface 1'),
                                     ('Bulk-Only', 'UAS'), ('E0STICK0001', 'E0STICK0002'),
                                     ('is set on', 'does not apply to')):
                        report = BOT_REPORT.replace(old, new)
                        self.assertIn('forced-bot-transport', fails(ls_logs=dict(logs, transport=report)))
                    for report in (BOT_REPORT + '\n' + BOT_REPORT,
                                   BOT_REPORT.replace('          |   Serial', '\n          |   Serial')):
                        self.assertIn('forced-bot-transport', fails(ls_logs=dict(logs, transport=report)))
                    i = lines.index('E0 EXIT transport 0')
                    changed = lines.copy()
                    changed[i-1:i+1] = reversed(changed[i-1:i+1])
                    self.assertIn('fallback-order', fails(ls=changed))
                    wrong_parent = logs['live-fallback'].replace(
                        '|' + ev.FALLBACK_USB + '|19886ACE',
                        '|' + ev.FALLBACK_USB.replace('&BOT', '') + '|19886ACE')
                    self.assertEqual(ev.live_binding(wrong_parent, 'fallback'), (None, None))
                if leg == 'safe-eject':
                    for split in ('now unplug', 'unplug the'):
                        wrapped = logs['eject'].replace(split, split.replace(' ', '\r\n'))
                        wrapped_checks = ev.checks(lines, dict(logs, eject=wrapped), leg,
                                                   back=back, evidence=evidence)
                        self.assertEqual(ev.verdict(wrapped_checks), ('PASS', []))
                    for sentence in logs['eject'].splitlines():
                        self.assertIn('windows-safe-to-unplug', fails(ls_logs=dict(logs, eject=sentence)))
                    changed = lines.copy()
                    changed.remove('E0 WANT unplug stick')
                    changed.insert(0, 'E0 WANT unplug stick')
                    self.assertIn('stop-before-unplug', fails(ls=changed))
                if leg == 'nusb-after':
                    changed = [line.replace('SETUP 3.3', 'SETUP 3.6') for line in lines]
                    unknown = dict(logs)
                    for name, value in exports('rdcu').items():
                        unknown[name + '-after'] = value
                    unknown['log-after'] = (logs['log-after'].replace(ev.COHERENT, ev.UNKNOWN)
                                            .replace('profile 3.3', 'profile 3.6').replace('items 0', 'items 1'))
                    unknown['out-after'] = ev.ROWS[ev.UNKNOWN]
                    def read36():
                        return ev.verdict(ev.checks(changed, unknown, leg, back=back, profile='3.6'))
                    self.assertEqual(read36(), ('FAIL', ['rdc-binding-reported']))
                    unknown['log-after'] += '\nnusb: item: 1 USB storage device(s) on the RDC driver, with no record of the move'
                    self.assertEqual(read36(), ('PASS', []))
                self.assertTrue({name for name, *_ in checks} <= covered)

    def test_capture_hotplug_and_qom(self):
        for leg, model in runner.CAPTURE_MODELS.items():
            with self.subTest(leg=leg):
                m = object.__new__(runner.NusbMatrix)
                m.a = SimpleNamespace(leg=leg, qemu_bios='firmware')
                m.dir, m.stick, m.qmp, m.boots = 'run', 'stick.qcow2', 4444, ['s3']
                m.plugged, m.case_evidence, m.note = set(), {}, lambda _: None
                info = '  Device 0.0, Port 3, Speed 5000 Mb/s, Product fixture, ID: e0stick\r\n'
                with patch.object(runner.run_matrix.Matrix, 'qemu_args', return_value=[runner.QEMU_XHCI]):
                    expected = runner.SS_XHCI if leg == 'uas-fallback' else runner.QEMU_XHCI
                    self.assertEqual(m.qemu_args('s3'), [expected, '-L', 'firmware'])
                replies = [{}, {}] + ([{}] if leg == 'uas-fallback' else [])
                replies.append([{'name': 'e0stick', 'type': 'child<' + model + '>'}])
                with patch.object(runner.q, 'qmp', side_effect=replies) as qmp, \
                     patch.object(runner.q, 'hmp', return_value=info):
                    m.plug('stick')
                    m.plug('stick')
                self.assertEqual(qmp.call_count, len(replies))
                self.assertEqual(qmp.call_args_list[0].kwargs, {'allow_error': True})
                self.assertEqual(qmp.call_args_list[0].args[2]['node-name'], 'e0stk')
                self.assertEqual(qmp.call_args_list[-1].args[1:], ('qom-list', {'path': '/machine/peripheral'}))
                args = {'driver': model, 'id': 'e0stick', 'bus': 'xh.0', 'port': '3', 'drive': 'e0stk',
                        'serial': 'E0STICK0001', 'pcap': str(Path('run') / (leg + '.pcap'))}
                if leg == 'composite-storage':
                    args['removable'] = True
                    args['display'] = 'e0vga'
                else:
                    self.assertEqual(qmp.call_args_list[2].args, (4444, 'qom-set', {
                        'path': '/machine/peripheral/e0stick', 'property': 'attached', 'value': True}))
                self.assertEqual(qmp.call_args_list[1].args, (4444, 'device_add', args))
                self.assertEqual(m.case_evidence['model'], 'child<' + model + '>')
                self.assertEqual(m.case_evidence['speed-mbps'], 5000)
                self.assertIsNone(runner.stick_speed(info.replace('e0stick', 'another-device')))

    def test_safe_eject_qom_and_watcher(self):
        m = object.__new__(runner.NusbMatrix)
        m.a, m.case_evidence = SimpleNamespace(leg='safe-eject'), {}
        with patch.object(runner.run_matrix.Matrix, 'unplug') as unplug, \
             patch.object(m, 'stick_model', side_effect=['child<usb-storage>', None, None]):
            m.unplug('stick')
        unplug.assert_called_once_with('stick')
        self.assertEqual(m.case_evidence, {'attached-after-stop': True, 'detached-after-stop': True})
        w = runner.NusbWatch(0, 'qwerty', '9x', '.', lambda _: None)
        with patch.object(runner.run_matrix.Matrix, 'on_line'), \
             patch.object(runner.run_matrix.Watch, 'installed', True):
            m.on_line('E0 WANT tree eject box', w)
            self.assertEqual(w.question_key, 'ret')
            m.on_line('E0 EXIT eject 0', w)
            self.assertEqual(w.question_key, 'alt-n')

    def test_composite_key_waits_for_guest_focus(self):
        m = object.__new__(runner.NusbMatrix)
        m.a, m.case_evidence = SimpleNamespace(leg='composite-storage'), {}
        m.qmp, m.layout = 4444, 'qwerty'
        w = runner.NusbWatch(0, m.layout, '9x', '.', lambda _: None)
        with patch.object(runner.run_matrix.Matrix, 'on_line'), \
             patch.object(runner.run_matrix.Watch, 'look9x') as look, \
             patch.object(runner.screens, 'titlebar', return_value=None), \
             patch.object(runner.q, 'qmp') as qmp, \
             patch.object(runner.q, 'send_chord') as chord, \
             patch.object(runner.time, 'time', return_value=19), \
             patch.object(runner.time, 'sleep') as sleep, patch.object(m, 'shot') as shot:
            m.on_line('E0 READY composite key', w)
            m.on_line('E0 WANT composite key', w)
            m.on_line('E0 READY composite key', w)
            qmp.assert_not_called()
            m.on_line('E0 READY composite volume F:', w)
            m.on_line('E0 WANT composite key', w)
            w.look9x(None)
            look.assert_not_called()
            qmp.assert_not_called()
            sleep.assert_not_called()
            m.on_line('E0 READY composite key', w)
            m.on_line('E0 READY composite key', w)
            self.assertEqual([call.args for call in qmp.call_args_list], [
                (4444, 'input-send-event', {'device': 'e0vga', 'events': runner.q._events(['a'], down)})
                for down in (True, False)])
            shot.assert_called_once_with('composite-key')
            self.assertEqual(sleep.call_count, 2)
            chord.assert_called_once_with(4444, 'ret', 'qwerty')
            self.assertEqual(m.case_evidence['key-sent-at'], 19)
            m.on_line('E0 EXIT composite-key 0', w)
            w.look9x(None)
            look.assert_called_once_with(None)

    def test_composite_wizard_marks(self):
        # Fingerprints of the saved 98 SE wizard text rectangles.
        self.assertEqual(runner.HID_WIZARD_MARKS, CAPTURED_HID_MARKS)

    def test_composite_wizard_checkbox_window(self):
        title = (69, 69, 503)
        for probe, top in ((runner.HID_CD_BOX, 114), (runner.HID_LOCATION_BOX, 179)):
            for x, y, checked in ((150, top, False), (160, top, False),
                                  (151, top - 1, False), (159, top + 9, False),
                                  (151, top, True), (159, top + 8, True)):
                with self.subTest(top=top, x=x, y=y):
                    screen = hid_screen(title, [(x, y)])
                    self.assertEqual(runner.wizard_box_checked(screen, title, probe), checked)

    def test_composite_wizard_walk_uses_setup_keyboard(self):
        w = runner.NusbWatch(4444, 'qwerty', '9x', '.', lambda _: None)
        plan = runner.screens.rig98_plan
        bar = (69, 69, 503)
        # Put distinct synthetic text and ticks on the pages so the actual
        # region hashing and checkbox reading run on spatial pixel data.
        text_pixels = {'intro': [(170, 75)], 'choice': [(170, 35)],
                       'options': [(350, 52)], 'storage': [(171, 75)]}
        marks = {}
        for page, (region, _) in CAPTURED_HID_MARKS.items():
            screen = hid_screen(bar, text_pixels[page])
            marks[page] = region, plan.region_hash(screen.px, bar[0], bar[1], region)

        def look(page, cd=False, location=False, title=bar, count=2):
            points = list(text_pixels.get(page, ()))
            if cd:
                points.append((154, 117))
            if location:
                points.append((154, 182))
            screen = hid_screen(title, points)
            first = 'other' if page in ('intro', 'storage') else None
            with patch.object(runner.screens, 'titlebar', return_value=title), \
                 patch.object(plan, 'first_page', return_value=first):
                for _ in range(count):
                    w.look9x(screen)

        def keys():
            return [call.args[1] for call in ps2.call_args_list]

        with patch.object(runner, 'HID_WIZARD_MARKS', marks), \
             patch.object(runner.screens, 'dialog98', return_value='wizard'), \
             patch.object(runner.run_matrix.Watch, 'look9x') as default, \
             patch.object(w, 'keep'), patch.object(runner.q, 'send_chord') as ps2, \
             patch.object(runner.q, 'console_keys') as usb:
            # The last interior row must fit, even before any key is sent.
            for height, expected in ((256, None), (257, 'options')):
                screen = hid_screen(bar, text_pixels['options'], h=height)
                self.assertEqual(runner.hid_wizard_page(screen, bar), expected)

            look('intro')
            self.assertEqual(default.call_count, 2)
            w.composite_setup = True
            look('storage')
            look('choice')
            look('options')
            self.assertEqual(default.call_count, 8)
            ps2.assert_not_called()

            look('intro')
            look('intro', count=1)
            self.assertEqual(keys(), ['ret'])
            look('intro', count=5)
            self.assertEqual(keys(), ['ret', 'ret'])
            look('choice', count=6)
            self.assertEqual(keys(), ['ret'] * 4)
            look('options', location=True, count=6)
            self.assertEqual(keys(), ['ret'] * 4 + ['alt-c'] * 2)
            look('options', cd=True, location=True, count=6)
            self.assertEqual(keys(), ['ret'] * 4 + ['alt-c'] * 2 + ['alt-l'] * 2)
            self.assertEqual(default.call_count, 8)
            look('options', cd=True)
            self.assertEqual(default.call_count, 9)
            self.assertEqual([call.args for call in ps2.call_args_list],
                             [(4444, key, 'qwerty')
                              for key in ['ret'] * 4 + ['alt-c'] * 2 + ['alt-l'] * 2])
            usb.assert_not_called()

            for interruption in ('storage', 'unexpected', 'other-window'):
                with self.subTest(interruption=interruption):
                    ps2.reset_mock()
                    look('intro')
                    look('choice')
                    look('options', location=True)
                    if interruption == 'other-window':
                        look('options', title=(47, 47, 481))
                    else:
                        look(interruption)
                    look('options', location=True)
                    self.assertEqual(keys(), ['ret', 'ret', 'alt-c'])

            ps2.reset_mock()
            look('intro')
            look('choice')
            look('options', location=True)
            look('options', cd=True, location=True)
            look('options', cd=True)
            self.assertEqual(keys(), ['ret', 'ret', 'alt-c', 'alt-l'])

    def test_capture_gates_and_release_deferral(self):
        common = ['--base', 'base', '--package', 'pkg', '--work', 'work', '--e0cm', 'cm',
                  '--port', '49000', '--windows', r'C:\WINDOWS', '--scratch', r'C:\NX']
        for leg, message in (('migration-rollback', 'not read in release 1'),
                             ('composite-storage', 'installation CD'),
                             ('uas-fallback', 'missing'),
                             ('safe-eject', 'missing')):
            with patch.object(runner.sys, 'argv', ['rig', '--leg', leg] + common), \
                 patch.object(runner, 'check_package'), patch.object(runner.NusbMatrix, 'prepare') as prepare, \
                 patch.object(Path, 'is_file', return_value=False), redirect_stderr(io.StringIO()) as stderr:
                with self.assertRaises(SystemExit) as exc:
                    runner.main()
                self.assertEqual(exc.exception.code, 4)
                self.assertIn(message, stderr.getvalue())
                prepare.assert_not_called()
        a = runner.parser().parse_args(['--leg', 'composite-storage'] + common)
        for msg, present, qemu, exe, props in (
                ('missing packet decoder', False, None, False, ''),
                ('set --qemu', True, None, False, ''),
                ('missing QEMU executable', True, 'fixture.exe', False, ''),
                ('QEMU needs usb-storage-kbd', True, 'fixture.exe', True, 'drive= pcap= serial= removable=')):
            a.qemu = qemu
            with patch.object(Path, 'is_file', autospec=True,
                              side_effect=lambda path: present and (path.name != 'fixture.exe' or exe)), \
                 patch.dict(runner.os.environ, {}, clear=True), \
                 patch.object(runner.subprocess, 'run', return_value=SimpleNamespace(returncode=0, stdout=props)), \
                 redirect_stderr(io.StringIO()) as stderr:
                with self.assertRaises(SystemExit) as exc:
                    runner.capture_prerequisites(runner.parser(), a)
                self.assertEqual(exc.exception.code, 4)
                self.assertIn(msg, stderr.getvalue())
                if present:
                    self.assertIn('tests/qemu/README.md', stderr.getvalue())
        with patch.dict(runner.sys.modules, run_stick=SimpleNamespace(read_pcap=lambda path: [])), \
             patch.object(runner.subprocess, 'run') as probe, redirect_stderr(io.StringIO()) as stderr:
            with self.assertRaises(SystemExit) as exc:
                runner.capture_prerequisites(runner.parser(), a)
            self.assertEqual(exc.exception.code, 4)
            self.assertIn('incompatible packet decoder', stderr.getvalue())
            probe.assert_not_called()
        self.assertNotEqual(ev.verdict(ev.checks(['E0 END'], {}, 'migration-rollback'))[0], 'PASS')

    def test_uas_release_and_helper_gates(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            package = root / 'pkg'
            family = package / '98-me'
            family.mkdir(parents=True)
            for name in (runner.TREE_PATH, 'tools/rdcuinst/RDCUINST.EXE', 'PACKAGE.TXT',
                         'nt-x86/rdcuxhci.inf', 'nt-x86/rdcuxhci.sys', '98-me/rdcuxhci.inf',
                         '98-me/rdcumsc.sys', '98-me/rdcumsc.inf',
                         '98-me/rdcumsio.pdr', '98-me/rdcumsio.inf'):
                path = package / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.touch()
            host = family / 'rdcuxhci.sys'
            release = b'RDCUXHCI_FLAVOUR_RELEASE'
            qemu = b'RDCUXHCI_FLAVOUR_QEMU'
            host.write_bytes(release + b'\0')
            cm = root / 'E0CM.EXE'
            cm.write_bytes(b'nusbmx-tree-eject\0')
            common = ['--base', 'base', '--package', str(package), '--work', tmp, '--e0cm', str(cm),
                      '--port', '49000', '--windows', r'C:\WINDOWS', '--scratch', r'C:\NX']
            cd = root / '98se.iso'
            cd.touch()
            common += ['--cdrom', str(cd)]

            def run(leg, message=None, probes_decoder=False):
                with patch.object(runner.sys, 'argv', ['rig', '--leg', leg] + common), \
                     patch.object(runner, 'capture_prerequisites') as capture, \
                     patch.object(runner, 'NusbMatrix') as matrix, \
                     redirect_stderr(io.StringIO()) as stderr:
                    if message is None:
                        runner.main()
                        matrix.return_value.prepare.assert_called_once()
                    else:
                        with self.assertRaises(SystemExit) as exc:
                            runner.main()
                        self.assertEqual(exc.exception.code, 4)
                        self.assertIn(message, stderr.getvalue())
                        matrix.assert_not_called()
                    self.assertEqual(capture.call_count, int(probes_decoder))

            run('safe-eject', 'rebuild E0CM.EXE')
            cm.write_bytes(runner.EJECT_MODE.encode('ascii') + b'\0')
            run('safe-eject')
            run('composite-storage', 'rebuild E0CM.EXE', probes_decoder=True)
            cm.write_bytes(runner.KEY_MODE.encode('ascii') + b'\0')
            run('composite-storage', 'rebuild E0CM.EXE', probes_decoder=True)
            cm.write_bytes((runner.KEY_MODE + '\0' + runner.READY_MODE + '\0').encode('ascii'))
            run('composite-storage', probes_decoder=True)
            offer = package / 'USBDRV' / 'uas' / '98-me'
            offer.mkdir(parents=True)
            for folder in (family, offer):
                for name in ('RDCUAS.SYS', 'rdcuas.inf', 'rdcuasio.pdr', 'rdcuasio.inf'):
                    extra = folder / name
                    rel = str(extra.relative_to(package))
                    with self.subTest(uas_file=rel):
                        extra.touch()
                        try:
                            run('uas-fallback', 'unexpected UAS package files: ' + rel)
                        finally:
                            extra.unlink()
            for image in (b'no markers', qemu, qemu + b'\0' + release,
                          release + b'\0' + qemu, release + b'\0' + release):
                with self.subTest(image=image):
                    host.write_bytes(image)
                    run('uas-fallback', 'exactly one RELEASE build marker')
            host.write_bytes(b'RDCUXHCI_FLAVOUR_\0' + release + b'\0')
            run('uas-fallback', probes_decoder=True)

    def test_capture_decoders_and_finish(self):
        a = SimpleNamespace(leg='composite-storage', qemu='fixture.exe', qemu_bios='firmware')
        probe = SimpleNamespace(returncode=0, stdout='drive= pcap= serial= removable= display=')
        with patch.object(Path, 'is_file', return_value=True), patch.object(runner.subprocess, 'run', return_value=probe):
            decoder = runner.capture_prerequisites(runner.parser(), a)

        def pkt(kind, transfer, ep, data=b'', setup=b'', address=5):
            header = bytearray(64)
            struct.pack_into('<BBBB', header, 8, ord(kind), transfer, ep, address)
            struct.pack_into('<I', header, 32, len(data))
            header[40:40+len(setup)] = setup
            size = len(header) + len(data)
            return struct.pack('<IIII', 20, 0, size, size) + header + data

        def response(kind, index, data):
            return (pkt('S', 2, 0x80, setup=bytes((0x80, 6, index, kind, 0, 0, len(data), 0)))
                    + pkt('C', 2, 0x80, data))

        head = struct.pack('<IHHIIII', 0xa1b2c3d4, 2, 4, 0, 0, 4096, 220)
        dev = bytes.fromhex('12 01 00 02 00 00 00 40 f4 46 01 ff 00 01 01 02 03 01')
        cfg = bytes.fromhex('09 02 1b 00 02 01 00 80 32 09 04 00 00 02 08 06 50 00 09 04 01 00 01 03 01 01 00')
        serial = b'\x18\x03' + 'E0STICK0001'.encode('utf-16le')
        report = bytes.fromhex('00 00 04 00 00 00 00 00')
        def bot(op, tag, flags):
            cbw = b'USBC' + struct.pack('<IIBBB', tag, 512, flags, 0, 10) + bytes([op]) + bytes(15)
            csw = b'USBS' + struct.pack('<IIB', tag, 0, 0)
            return pkt('S', 3, 2, cbw) + pkt('C', 3, 0x81, csw)

        def control(setup):
            return pkt('S', 2, 0, setup=bytes.fromhex(setup)) + pkt('C', 2, 0)

        def capture(device, config, traffic, configure='00 09 01 00 00 00 00 00'):
            return (head + response(1, 0, device) + response(2, 0, config) + response(3, 3, serial)
                    + (control(configure) if configure else b'') + traffic)

        wire = capture(dev, cfg, pkt('C', 1, 0x83, report))
        ss_dev = dev[:2] + b'\x00\x03' + dev[4:]
        ss_cfg = bytes.fromhex('09 02 1b 00 01 01 00 80 32 09 04 00 00 02 08 06 50 00 09 04 00 01 04 08 06 62 00')
        bot_io = bot(0x28, 1, 0x80) + bot(0x2a, 2, 0)
        bot_wire = capture(ss_dev, ss_cfg, bot_io)
        with patch('builtins.open', mock_open(read_data=wire)):
            raw = decoder.read_pcap('wire', raw=True)
            self.assertEqual(runner.usb_capture(raw, 19),
                             {'usb-interfaces': [[0, 0, '08/06/50'], [1, 0, '03/01/01']],
                              'usb-serial': 'E0STICK0001', 'usb-version': 0x0200, 'hid-key': True,
                              'bot-alt-zero': True})
            self.assertFalse(runner.usb_capture(raw, 21)['hid-key'])
            report_packet = next(p for p in raw if p['ep'] == 0x83)
            report_packet['device'] = (b'\0\0', 8)
            self.assertFalse(runner.usb_capture(raw, 19)['hid-key'])
        self.assertIsNone(runner.interfaces(cfg[:-1]))

        for leg, data in (('composite-storage', wire), ('uas-fallback', bot_wire)):
            with self.subTest(leg=leg), TemporaryDirectory() as tmp:
                m = object.__new__(runner.NusbMatrix)
                m.a = SimpleNamespace(leg=leg, order='before')
                m.dir, m.boots, m.decoder, m.note = tmp, ['s3'], decoder, lambda _: None
                m.case_evidence = {'key-sent-at': 19, 'model': 'child<' + runner.CAPTURE_MODELS[leg] + '>'}
                capture_path = Path(tmp) / (leg + '.pcap')
                capture_path.write_bytes(data)
                Path(tmp, 'serial-s3.log').write_text(
                    'E0 LOG-BEGIN transport\n' + BOT_REPORT + 'E0 LOG-END transport\n', encoding='ascii')
                result = Path(tmp, 'result.json')

                def parent_finish():
                    result.write_text(json.dumps({'rand_sha256': 'hash', 'stick_readback_sha256': {}}))

                with patch.object(runner.run_matrix.Matrix, 'finish', side_effect=parent_finish):
                    m.finish()
                    rec = json.loads(result.read_text())
                    self.assertEqual(rec['nusbmx_case_evidence'], m.case_evidence)
                    self.assertEqual(m.case_evidence['usb-serial'], 'E0STICK0001')
                    self.assertEqual(m.case_evidence['hid-key'], leg == 'composite-storage')
                    checks = {name: ok for name, ok, _ in rec['nusbmx_checks']}
                    if leg == 'uas-fallback':
                        self.assertEqual(m.case_evidence['bot-completions'], [0x28, 0x2a])
                        self.assertTrue(checks['forced-bot-transport'])
                        self.assertTrue(checks['bulk-only-io'])
                        for name, changed, expected in (
                                ('no configuration', capture(ss_dev, ss_cfg, bot_io, None), False),
                                ('configuration 2', capture(ss_dev, ss_cfg, bot_io, '00 09 02 00 00 00 00 00'), False),
                                ('storage alternate 1', data + control('01 0b 01 00 00 00 00 00'), False),
                                ('other interface alternate 1', data + control('01 0b 01 00 01 00 00 00'), True)):
                            with self.subTest(capture=name):
                                capture_path.write_bytes(changed)
                                m.finish()
                                checks = {name: ok for name, ok, _ in json.loads(result.read_text())['nusbmx_checks']}
                                self.assertEqual(m.case_evidence['bot-alt-zero'], expected)
                                self.assertEqual(checks['bulk-only-io'], expected)
                    else:
                        self.assertNotIn('bot-completions', m.case_evidence)

    def test_contrary_logs(self):
        n = 0
        for leg in ev.ORDINARY:
            lines, logs, back = sample(leg)
            for stage in ('list', 'boot', 'updated', 'final'):
                for other in (ev.CLEAN, ev.COHERENT, ev.LEFT, ev.UNKNOWN):
                    expected = ev.COHERENT if leg == 'c-filter' and stage == 'final' else ev.EXPECTED[leg]
                    if other == expected:
                        continue
                    changed = dict(logs)
                    changed['log-' + stage] = logs['log-' + stage].replace(expected + ';', other + ';')
                    self.assertNotEqual(ev.exit_code(lines, ev.checks(lines, changed, leg, back=back)), 0)
                    n += 1
            for phase in ('install', 'update'):
                changed = dict(logs)
                if ev.EXPECTED[leg] == ev.CLEAN:
                    changed['log-' + phase] = ''
                elif ev.EXPECTED[leg] == ev.COHERENT:
                    changed['log-' + phase] += '\n  rdcumsc: selected'
                else:
                    changed['log-' + phase] = logs['log-' + phase].replace(
                        'rdcumsc: not selected', 'rdcumsc: selected')
                self.assertNotEqual(ev.exit_code(lines, ev.checks(lines, changed, leg, back=back)), 0)
            changed = dict(logs)
            changed['log-final'] = changed['log-final'].replace('a' * 64, 'b' * 64)
            if ev.EXPECTED[leg] != ev.CLEAN:
                self.assertNotEqual(ev.exit_code(lines, ev.checks(lines, changed, leg, back=back)), 0)
            for tag in ('new', 'known', 'hub', 'restart', 'updated', 'removed'):
                changed = dict(logs)
                changed['dyn-' + tag] = changed['dyn-' + tag].replace('00000000', '00000002')
                if ev.EXPECTED[leg] in (ev.CLEAN, ev.COHERENT, ev.LEFT) and tag != 'removed':
                    self.assertNotEqual(ev.exit_code(lines, ev.checks(lines, changed, leg, back=back)), 0)
        print('contrary classifier outcomes: %d; choices, hashes and problem codes: PASS' % n)

    def test_kept_storage_choice_formats(self):
        leg = 's-nusb33'
        lines, logs, back = sample(leg)
        legacy = ('storage: the front end is not staged (list 0, nt 0, usb 1, here 1, '
                  'carried 1, bridge 1, outcome 1, chosen 0, nostorage 0)')
        kept = "NUSB's USB storage found and kept"
        for phase in ('install', 'update'):
            key = 'log-' + phase
            current = logs[key]
            for evidence, expected in (
                    (current, True),
                    (legacy, False),
                    (current + '\n' + legacy, False),
                    (current.replace(ev.COHERENT, ev.UNKNOWN), False),
                    (current.replace(kept, ''), False),
                    (current + '\n  rdcumsc: not selected', False),
                    (current + '\n  rdcumsc: installed', False),
                    (current + '\n' + ev.STAGED[0], False),
                    (current + '\n' + ev.STAGED[1], False)):
                with self.subTest(phase=phase, evidence=evidence):
                    changed = dict(logs, **{key: evidence})
                    checks = ev.checks(lines, changed, leg, back=back)
                    self.assertEqual(ev.verdict(checks)[1], [] if expected else ['choice-' + phase])

    def test_reprinted_earlier_storage_plan(self):
        kept = ev.ROWS[ev.COHERENT]
        plan = '  rdcumsc: kept\n\n' + kept
        self.assertTrue(ev.storage_kept(plan + '\n' + plan, earlier=True))
        self.assertFalse(ev.storage_kept(plan.replace(kept, ''), earlier=True))
        self.assertFalse(ev.storage_kept(plan + '\n  rdcumsc: selected', earlier=True))

    def test_kept_storage_display(self):
        leg = 's-nusb33'
        lines, logs, back = sample(leg)
        kept = logs['out-list']
        for display, qualifies in ((kept + '\n' + kept, True), ('', False)):
            with self.subTest(display=display):
                changed = dict(logs, **{'out-list': display})
                failures = ev.verdict(ev.checks(lines, changed, leg, back=back))[1]
                self.assertEqual('storage-row' not in failures, qualifies)
        for stale in ('USB storage on Windows 98 SE:', '  rdcumsc: not selected'):
            changed = dict(logs, **{'out-list': kept + '\n' + stale})
            self.assertEqual(ev.verdict(ev.checks(lines, changed, leg, back=back))[1],
                             ['storage-row'])

    def test_staging_and_rows(self):
        for leg in ev.ORDINARY:
            lines, logs, back = sample(leg)
            for key in ('out-list', 'other-new', 'ios-new', 'enum-new', 'class-new', 'dyn-new'):
                changed = dict(logs)
                changed[key] = ''
                self.assertNotEqual(ev.exit_code(lines, ev.checks(lines, changed, leg, back=back)), 0)
            for phase in ('install', 'update'):
                for needle in ev.STAGED:
                    changed = dict(logs)
                    if ev.EXPECTED[leg] == ev.CLEAN:
                        changed['out-' + phase] = changed['out-' + phase].replace(needle, '')
                    else:
                        changed['out-' + phase] += '\n' + needle
                    self.assertNotEqual(ev.exit_code(lines, ev.checks(lines, changed, leg, back=back)), 0)
        print('empty state/row evidence and contrary staging on all legs: PASS')

    def test_starting_defects(self):
        for leg in ('p-file', 'p-inf', 'c-mix', 'c-filter', 's-usb20u'):
            lines, logs, back = sample(leg)
            if leg == 'c-filter':
                old, new = 'filters naming a missing file 1,', 'filters naming a missing file 0,'
            elif leg == 's-usb20u':
                old, new = 'USB20U 1 (a clue)', 'USB20U 0 (a clue)'
            else:
                old = next(l for l in logs['log-list'].splitlines() if l.startswith('nusb: item:'))
                # Another real item text, rdcu_inst_nusb.c:1236.
                new = 'nusb: item: USBAUTH.SYS: not there'
            for replacement in ('', new):
                changed = dict(logs)
                changed['log-list'] = changed['log-list'].replace(old, replacement)
                self.assertNotEqual(ev.exit_code(lines, ev.checks(lines, changed, leg, back=back)), 0)
        print('starting-defect witnesses removed and contradicted: 10 PASS')

    def test_after_and_exit_codes(self):
        lines, logs, back = sample('s-clean', 'after')
        self.assertEqual(ev.exit_code(lines, ev.checks(lines, logs, 's-clean', 'after')), 0)
        self.assertNotEqual(ev.exit_code(lines, ev.checks(lines, dict(logs, **{
            'log-after': logs['log-after'].replace(ev.USBSTOR_HASH, 'a' * 64)}), 's-clean', 'after')), 0)
        lines.remove('E0 NUSB SETUP 3.3')
        self.assertNotEqual(ev.exit_code(lines, ev.checks(lines, logs, 's-clean', 'after')), 0)
        self.assertEqual(ev.exit_code([], []), 1)
        self.assertEqual(ev.exit_code(['E0 END'], [('missing', None)]), 2)
        self.assertEqual(ev.exit_code(['E0 END'], [('bad', False)]), 2)
        print('after order and exits 0/1/2: PASS')

    def test_real_block_reader_and_required_log_lines(self):
        lines, logs, back = sample('s-nusb33')
        serial = '\r\n'.join(lines) + '\r\n'
        for key, value in logs.items():
            serial += 'E0 LOG-BEGIN ' + key + '\r\n' + value.replace('\n', '\r\n') + '\r\nE0 LOG-END ' + key + '\r\n'
        reader = object.__new__(runner.run_matrix.run_e0.Reading)
        reader.dir, reader.boots = 'sample', ['b1']
        with patch('builtins.open', mock_open(read_data=serial.encode('ascii'))):
            self.assertEqual(reader.logs(), logs)
        n = 0
        for key in ('log-list', 'log-boot', 'log-updated', 'log-final'):
            rows = logs[key].splitlines()
            for i in range(len(rows) if key in ('log-list', 'log-final') else 3):
                changed = dict(logs)
                changed[key] = '\n'.join(rows[:i] + rows[i+1:])
                self.assertNotEqual(ev.exit_code(lines, ev.checks(lines, changed, 's-nusb33', back=back)), 0, (key, i))
                n += 1
            for old, new in (('profile 3.3', 'profile 3.6'), ('uninstalled 0', 'uninstalled 1'), ('items 0', 'items 1')):
                changed = dict(logs)
                changed[key] = changed[key].replace(old, new)
                self.assertNotEqual(ev.exit_code(lines, ev.checks(lines, changed, 's-nusb33', back=back)), 0)
        for name in back:
            for wrong in (False, None):
                changed = dict(back)
                changed[name] = wrong
                self.assertNotEqual(ev.exit_code(lines, ev.checks(lines, logs, 's-nusb33', back=changed)), 0)
        print('real LOG-BEGIN/LOG-END reader: PASS; required log lines removed: %d; contrary metadata/readback: PASS' % n)

    def test_captured_log_prefix_and_removed_binding(self):
        lines, logs, back = sample('s-nusb33')
        for key, text in logs.items():
            if key.startswith('log-') and key not in ('log-install', 'log-update'):
                logs[key] = '\n'.join('[13:47:17.700] ' + row for row in text.splitlines())
        self.assertEqual(ev.exit_code(lines, ev.checks(lines, logs, 's-nusb33', back=back)), 0)
        for key, text in exports('nusb').items():
            logs[key + '-removed'] = text
        self.assertIn('binding-removed', ev.verdict(ev.checks(lines, logs, 's-nusb33', back=back))[1])
        logs['class-removed'] = logs['class-removed'].replace('USBSTOR.SYS', 'OTHER.SYS')
        self.assertIn('binding-removed', ev.verdict(ev.checks(lines, logs, 's-nusb33', back=back))[1])

    def test_lone_inf_exit_scope(self):
        for leg in ('p-inf', 'p-file'):
            lines, logs, back = sample(leg)
            lines = [l.rsplit(' ', 1)[0] + ' 4' if l.startswith(('E0 EXIT install ', 'E0 EXIT update '))
                     else l for l in lines]
            bad = ev.verdict(ev.checks(lines, logs, leg, back=back))[1]
            self.assertEqual(bad, [] if leg == 'p-inf' else ['exit-install', 'exit-update'])

    def test_foreign_uninstall_exit(self):
        for leg in ('s-left', 's-nusb36'):
            lines, logs, back = sample(leg)
            for code in ('1', '5', '255', '-1'):
                changed = [l.replace('prepare 0', 'prepare ' + code) for l in lines]
                self.assertEqual(ev.exit_code(changed, ev.checks(changed, logs, leg, back=back)), 0)

    def test_poller_crash_stops_dialog_handling(self):
        watch = runner.NusbWatch(46000, 'qwerty', '9x', '.', lambda message: None)
        screen = SimpleNamespace(px=lambda x, y: (0, 0, 0))
        with patch.object(runner.screens, 'titlebar', return_value=(280, 275, 634)), \
                patch.object(runner.screens, 'face_share', return_value=0.91), \
                patch.object(runner.screens.rig98_plan, 'region_hash') as title_hash, \
                patch.object(watch, 'keep', return_value='poller-crash.png') as keep, \
                patch.object(runner.run_matrix.Watch, 'look9x') as handle:
            title_hash.return_value = runner.POLLER_TITLE
            with self.assertRaisesRegex(RuntimeError, 'E0POLL illegal-operation dialog'):
                watch.look9x(screen)
            keep.assert_called_once_with(screen, 'poller-crash')
            handle.assert_not_called()
            title_hash.return_value = 'unrelated title'
            watch.look9x(screen)
            handle.assert_called_once_with(screen)

    def test_storage_package_gate(self):
        need = ('tools/rdcuinst/RDCUINST.EXE', 'nt-x86/rdcuxhci.inf',
                'nt-x86/rdcuxhci.sys', '98-me/rdcuxhci.inf', '98-me/rdcuxhci.sys',
                'PACKAGE.TXT', '98-me/rdcumsc.sys', '98-me/rdcumsc.inf',
                '98-me/rdcumsio.pdr', '98-me/rdcumsio.inf')
        folder = Path('sample-package')
        present = {(folder / name).as_posix() for name in need}
        with patch.object(Path, 'is_file', lambda path: path.as_posix() in present), \
                patch.object(runner.os.path, 'isfile', lambda path: Path(path).as_posix() in present):
            runner.check_package(folder)
            for name in need:
                path = folder / name
                present.remove(path.as_posix())
                with self.assertRaises(SystemExit) as exc:
                    runner.check_package(folder)
                self.assertIn(path.name, str(exc.exception))
                present.add(path.as_posix())

    def test_setup_watcher_scope(self):
        watcher = object.__new__(runner.NusbWatch)
        watcher.question_key = watcher.restart_key = 'ret'
        watcher.box_turn = 3
        matrix = object.__new__(runner.NusbMatrix)
        matrix.a = SimpleNamespace(leg='nusb-after')
        with patch.object(runner.run_matrix.Matrix, 'on_line'), patch.object(runner.run_matrix.Watch, 'installed', True):
            self.assertEqual(watcher.question_key, 'alt-n')
            matrix.on_line('E0 NUSB SETUP 3.6', watcher)
            self.assertEqual((watcher.question_key, watcher.restart_key, watcher.box_turn), ('alt-y', 'alt-n', 0))
            matrix.on_line('E0 EXIT nusb-setup 0', watcher)
            self.assertEqual(watcher.question_key, 'alt-n')
            matrix.on_line('E0 NUSB SETUP 3.3', watcher)
            self.assertEqual((watcher.question_key, watcher.restart_key), ('alt-y', 'alt-y'))

    def test_setup_media_dir(self):
        matrix = object.__new__(runner.NusbMatrix)
        matrix.a = SimpleNamespace(cdrom='win98.iso')
        watcher_args = (0, 'qwerty', '9x', '.', lambda line: None)
        self.assertEqual(matrix.watch_class(*watcher_args).setup_media_dir, r'E:\WIN98')
        matrix.a.cdrom = None
        self.assertIsNone(matrix.watch_class(*watcher_args).setup_media_dir)

    def test_stick_batch_uses_only_the_gated_volume(self):
        batch = (runner.HERE.parent / 'guest/E0STICK.BAT').read_text()
        setup, search = batch.split(':look\n', 1)
        search, paths = search.split(':none\n', 1)
        failure, paths = paths.split(':got\n', 1)
        ordinary, gated = paths.split(':gated\n', 1)
        guarded, copy = gated.split(':copy\n', 1)
        self.assertIn('set XS=%4\n', setup)
        self.assertTrue(setup.endswith('if not "%4"=="" goto gated\n'))
        self.assertIn(r'if exist %%d:\TESTDATA.BIN set XS=%%d', search)
        self.assertIn('choice /c:x /t:x,10 /n', search)
        self.assertIn('echo E0 CHECK %1-write FAIL', failure)
        self.assertIn('echo E0 CHECK %1-read FAIL', failure)
        self.assertTrue(failure.endswith('goto end\n'))
        self.assertIn('choice /c:x /t:x,30 /n', ordinary)
        self.assertEqual(guarded.splitlines(), [r'if not exist %XS%:\TESTDATA.BIN goto none'])
        self.assertIn(r'copy %XC%:\E0DATA\RAND.BIN %XS%:\%3>NUL', copy)
        self.assertIn(r'fc /b %XC%:\E0DATA\TESTDATA.BIN %XS%:\TESTDATA.BIN', copy)

    def test_generated_phases_and_hashes(self):
        a = runner.parser().parse_args(['--leg', 's-clean', '--base', 'base', '--package', 'pkg',
            '--work', 'work', '--e0cm', 'cm', '--port', '49000', '--windows', 'C:\\WINDOWS', '--scratch', 'C:\\NX'])
        for leg in ev.ORDINARY:
            a.leg = leg
            a.nusb_uninstall = 'own-uninstall'
            text = runner.leg_text(a)
            labels = [l for l in text.splitlines() if l.startswith(':')]
            self.assertEqual(len(labels), len(set(labels)))
            self.assertIn('RDCUINST.EXE', text)
            self.assertIn('/uninstall /yes', text)
            # Execute the marker dispatch for every restart, including END.
            dispatch = [l for l in text.splitlines() if l.startswith('if exist %NS%\\N')]
            phases = [l for l in labels if l[1:2] == 'p']
            self.assertEqual(len(dispatch), len(phases))
            for marker in range(1, len(phases)):
                active = set(range(1, marker + 1))
                target = next(l.split()[-1] for l in dispatch
                              if int(l.split('\\N')[1].split('.')[0]) in active)
                self.assertEqual(target, 'p%d' % marker)
            terminal = text.split(':p%d\n' % (len(phases) - 1), 1)[1]
            self.assertTrue(terminal.startswith('echo E0 END>COM1\n:off\n'))
        a.leg = 'p-file'
        self.assertIn(r'OPTIONS\CABS\USBSTOR.SYS', runner.leg_text(a))
        a.leg = 's-usb20u'
        script = runner.leg_text(a)
        plant = r'start /w regedit.exe /s %XC%:\PLANT.REG'
        self.assertIn(plant, script.splitlines())
        self.assertLess(script.index(plant), script.index('list /list'))
        a.leg = 'c-filter'
        script = runner.leg_text(a)
        self.assertLess(script.index('filter-host /yes /notray /nostorage'), script.index('NXPLANT.BAT'))
        self.assertLess(script.index('NXPLANT.BAT'), script.index('list /list'))
        a.leg, a.order = 's-clean', 'after'
        script = runner.leg_text(a)
        self.assertIn('start %XC%:\\nusb33e.exe\ngoto done', script)
        self.assertNotIn('start /w %XC%:\\nusb33e.exe', script)
        a.leg, a.order = 'nusb-after', 'before'
        script = runner.leg_text(a)
        self.assertLess(script.index('before xxxxxxxxxxxx RAND1.BIN'), script.index('start %XC%:\\nusb33e.exe'))
        self.assertLess(script.index('after xxxxxxxxxxxx RAND2.BIN'), script.index('after /list'))
        a.nusb36 = 'nusb36e.exe'
        self.assertIn('start /w %XC%:\\nusb36e.exe', runner.leg_text(a))
        a.leg = 'safe-eject'
        script = runner.leg_text(a)
        self.assertLess(script.index('NXEJECT.BAT'), script.index('unplug stick'))
        self.assertLess(script.index('unplug stick'), script.index('replug xxxxxxxxxxxx RAND2.BIN'))
        with patch.object(runner.run_matrix, 'dev_args', return_value={'serial': 'STICK2'}):
            self.assertIn(r'call %XC%:\NXEJECT.BAT %XC%: %NS% STICK2', runner.leg_text(a))
        self.assertIn(r'nusbmx-tree-eject-serial %1\PKG\TOOLS\RDCUTREE\RDCUTR32.EXE %2\EJECT.TXT %3',
                      (runner.HERE / 'guest' / 'NXEJECT.BAT').read_text())
        a.leg = 'uas-fallback'
        script = runner.leg_text(a)
        steps = ['list /list', 'install /yes /notray', 'FORCEBOT.REG', 'echo E0 WANT plug stick',
                 'nusbmx-storage-ready fallback', 'E0SEND.BAT live-fallback',
                 'goto incomplete', 'E0 READY fallback volume', 'fallback x RAND1.BIN %XS%', r' /report %NS%\XPORT.TXT',
                 'E0EXIT.BAT transport', r'E0SEND.BAT transport %NS%\XPORT.TXT', 'fallback /list',
                 ':incomplete\n', 'echo E0 NOTE storage readiness incomplete', ':p3\n']
        offsets = [script.index(step) for step in steps]
        self.assertEqual(offsets, sorted(offsets))
        a.leg = 'composite-storage'
        script = runner.leg_text(a)
        steps = ['nusbmx-storage-ready composite', 'goto incomplete', 'E0 READY composite volume',
                 'composite x RAND1.BIN %XS%', 'E0 WANT composite key', 'nusbmx-key-ready',
                 ':incomplete\n', 'echo E0 NOTE storage readiness incomplete', ':p3\n']
        offsets = [script.index(step) for step in steps]
        self.assertEqual(offsets, sorted(offsets))
        self.assertEqual(len(runner.HASHES['nusb36e.exe']), 64)
        print('all generated phase labels and package hash constants: PASS')


if __name__ == '__main__':
    unittest.main(verbosity=2)
