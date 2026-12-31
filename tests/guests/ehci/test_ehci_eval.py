"""The host self-test of ehci_eval.py, and of the guest scripts it reads:
no guest, no QEMU. Each check of the reading is made to pass on a made-up
record and to fail on an altered copy of it, and the parsers are held to
the formats RDCUDEV prints and the driver's log uses.

  python -I -B test_ehci_eval.py
"""

import copy
import os
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..'))
import ehci_eval as E      # noqa: E402
import qemuguest as q      # noqa: E402
import screens             # noqa: E402


def tree_text(tree):
    return ''.join('%d | status=0180000A | problem=%d | %s | %s\n' % (d, p, i, n) for d, p, i, n in tree)


# The device tree RDCUDEV tree prints on the ICH9 set with the driver
# installed: the three companions with Windows' root hubs, the keyboard on
# the first, the driver's controller with its root hub, and the stick on it.
GOOD_TREE = [
    (0, 0, 'PCI\\VEN_8086&DEV_2934&SUBSYS_00000000', 'Standard Universal PCI to USB Host Controller'),
    (1, 0, 'USB\\ROOT_HUB\\4&2A3B4C5D&0', 'USB Root Hub'),
    (2, 0, 'USB\\VID_0627&PID_0001\\68284-0000:00:1D.0-1', 'USB Human Interface Device'),
    (3, 0, 'HID\\VID_0627&PID_0001\\7&1A2B3C4D&0&0000', 'HID Keyboard Device'),
    (0, 0, 'PCI\\VEN_8086&DEV_2935&SUBSYS_00000000', 'Standard Universal PCI to USB Host Controller'),
    (1, 0, 'USB\\ROOT_HUB\\4&2A3B4C5E&0', 'USB Root Hub'),
    (0, 0, 'PCI\\VEN_8086&DEV_2936&SUBSYS_00000000', 'Standard Universal PCI to USB Host Controller'),
    (1, 0, 'USB\\ROOT_HUB\\4&2A3B4C5F&0', 'USB Root Hub'),
    (0, 0, 'PCI\\VEN_8086&DEV_293A&SUBSYS_00000000', 'USB 2.0 Enhanced Host Controller (RDC)'),
    (1, 0, 'USB\\RDCUEHCI_ROOT_HUB\\1&2B3C4D5E&0', 'USB 2.0 Root Hub (RDC)'),
    (2, 0, 'USB\\VID_46F4&PID_0001\\EHSTICK0001', 'USB Mass Storage Device'),
    (3, 0, 'USBSTOR\\DISK&VEN_QEMU&PROD_QEMU_HARDDISK&REV_2.5+\\EHSTICK0001&0', 'QEMU QEMU HARDDISK USB Device'),
]


def show_text(devs):
    out = []
    for dev in devs:
        out.append('device %s' % dev['id'])
        out.append('  status = %s, problem = %d (%s)' % (
            dev.get('status', '0180000A'), dev['problem'], 'started' if dev.get('started', True) else 'not started'))
        for k in ('description', 'service'):
            if dev.get(k):
                out.append('  %s = %s' % (k, dev[k]))
    return '\n'.join(out) + '\n'


def hcd(dev, fn, service, problem=0):
    return {'id': 'PCI\\VEN_8086&DEV_%s&SUBSYS_00000000\\3&11583659&0&%s' % (dev, fn),
            'problem': problem, 'service': service}


def good_show_before():
    return show_text([hcd('2934', 'E8', 'uhcd'), hcd('2935', 'E9', 'uhcd'), hcd('2936', 'EA', 'uhcd')])


def good_show_controllers():
    return show_text([hcd('2934', 'E8', 'uhcd'), hcd('2935', 'E9', 'uhcd'),
                      hcd('2936', 'EA', 'uhcd'), hcd('293A', 'EF', 'rdcuehci',
                                                     problem=0)])


def good_show_ehci():
    return show_text([{'id': 'PCI\\VEN_8086&DEV_293A&SUBSYS_00000000\\3&11583659&0&EF',
                       'problem': 0, 'service': 'rdcuehci',
                       'description': 'USB 2.0 Enhanced Host Controller (RDC)'}])


def good_show_roothub():
    return show_text([{'id': 'USB\\RDCUEHCI_ROOT_HUB\\1&2B3C4D5E&0', 'problem': 0, 'service': 'rdcuehci',
                       'description': 'USB 2.0 Root Hub (RDC)'}])


GOOD_SVC = 'service rdcuehci: state 4 (1 stopped, 4 running), win32 exit 0, service exit 0\n'
GOOD_LOGX = ('logx: RDCUEHC0 header ask 64 bytes, flags 00000000, needed 2048\n'
             'logx: end, entries 5, errors 0\n')

LIVE_LINE = 'usbnt: 00:1d.7: interrupt live\n'
IRQ_COUNTS = ('usbnt: interrupts: 4 claims, 2 declines, 4 DPC queues; '
              'DPC polls: 3 by interrupt, 10 by timer, 0 by release, 1 gate misses\n')
GOOD_LOG = '\n'.join([
    'usbnt: rdcuehci.sys loaded: EHCI host controllers and their devices',
    'usbnt: controller start: registers at febff000, 4096 bytes of memory',
    'usbnt: found EHCI at 00:1d.7 (8086:293a) irq 11 mem febff000',
    'usbnt: ehci: 6 ports, 3 companion controller(s)',
    'usbnt: 00:1d.7 (8086:293a): started, 6 ports',
    'usbnt: power: BAR0 febff000, command 0107, power management capability at 00, power state 255',
]) + '\n' + LIVE_LINE + IRQ_COUNTS

SHA = 'a' * 64


def good_rec():
    lines = [
        'EH PHASE install',
        'EH EXIT install-havedisk 0',
        'EH PHASE read',
        'EH NOTE stick drive E: after 15 s',
        'EH CHECK kbd PASS token K123456 after 40 s',
        'EH CHECK stick-write PASS E:\\EHSTICK.BIN',
        'EH CHECK stick-read PASS',
        'EH END',
        'EH POWEROFF',
    ]
    return {
        'profile': 'xp', 'flavour': 'qemu',
        'rand_sha256': SHA, 'readback': {'EHSTICK.BIN': SHA},
        'lines': lines, 'read_lines': lines,
        'read_boot': 'b2', 'shutdowns': {'b1': True, 'b2': True},
        'logs': {
            'show-before': good_show_before(),
            'show-ehci': good_show_ehci(),
            'show-roothub': good_show_roothub(),
            'show-controllers': good_show_controllers(),
            'svc-read': GOOD_SVC,
            'logx-read': GOOD_LOGX,
            'tree-read': tree_text(GOOD_TREE),
            'tree-install': tree_text(GOOD_TREE),
        },
        'debugcon': {'b1': GOOD_LOG, 'b2': GOOD_LOG},
    }


def with_logs(rec, **kw):
    rec['logs'].update(kw)
    return rec


def with_lines(rec, lines):
    rec['lines'] = lines
    rec['read_lines'] = lines
    return rec


class Parsers(unittest.TestCase):
    def test_tree(self):
        t = E.parse_tree(tree_text(GOOD_TREE))
        self.assertEqual(len(t), len(GOOD_TREE))
        self.assertEqual(t[0]['depth'], 0)
        self.assertEqual(t[0]['problem'], 0)
        self.assertEqual(t[0]['status'], '0180000A')
        self.assertTrue(t[0]['id'].startswith('PCI\\VEN_8086&DEV_2934'))
        self.assertEqual(t[2]['name'], 'USB Human Interface Device')

    def test_tree_ignores_other_lines(self):
        self.assertEqual(E.parse_tree('RDCUDEV: no present device starts with X\n'), [])
        self.assertEqual(E.parse_tree('0 | status=- | problem=- | PCI\\X | No status\n')[0]['problem'], None)

    def test_show(self):
        d = E.parse_show(good_show_controllers())
        self.assertEqual(len(d), 4)
        self.assertEqual(d[0]['problem'], 0)
        self.assertTrue(d[0]['started'])
        self.assertEqual(d[0]['fields']['service'], 'uhcd')
        self.assertEqual(d[3]['fields']['service'], 'rdcuehci')

    def test_show_not_started(self):
        d = E.parse_show(show_text([{'id': 'PCI\\X', 'problem': 22, 'started': False}]))
        self.assertFalse(d[0]['started'])
        self.assertEqual(d[0]['problem'], 22)

    def test_root_hub_above(self):
        t = E.parse_tree(tree_text(GOOD_TREE))
        kbd = E.nodes(t, E.KBD_ID)[0]
        self.assertEqual(E.root_hub_above(t, kbd), E.MS_ROOT_HUB)
        stick = E.nodes(t, E.STICK_ID)[0]
        self.assertEqual(E.root_hub_above(t, stick), E.ROOT_HUB)

    def test_start_records(self):
        s = E.start_records(GOOD_LOG)
        self.assertEqual(s, [dict(registers='febff000', bytes=4096, kind='memory')])
        p = E.start_records('usbnt: controller start: registers at 0000c000, 32 bytes of ports\n')
        self.assertEqual(p[0]['kind'], 'ports')

    def test_found_and_started(self):
        self.assertEqual(E.found(GOOD_LOG), [('EHCI', 0, 0x1d, 7, '8086', '293a')])
        self.assertEqual(E.started(GOOD_LOG), [(0, 0x1d, 7, '8086', '293a', 6)])

    def test_latest_block_wins(self):
        logs = {'tree-read': 'gone', 'tree-read#2': 'later', 'tree-read#3': 'last'}
        self.assertEqual(E.latest(logs, 'tree-read'), 'last')
        self.assertEqual(E.latest({'x': 'one'}, 'x'), 'one')
        self.assertEqual(E.latest({}, 'x'), '')

    def test_first_complete_block_is_kept(self):
        logs = {'show-before': '', 'show-before#2': 'later', 'show-before#3': 'last'}
        self.assertEqual(list(E.blocks(logs, 'show-before')), ['', 'later', 'last'])
        self.assertEqual(E.first_complete(logs, 'show-before', bool), 'later')
        self.assertEqual(E.first_complete({'show-before': 'one'}, 'show-before', bool), 'one')
        self.assertEqual(E.first_complete({}, 'show-before', bool), '')

    def test_a_snapshot_is_complete_with_the_three_services(self):
        self.assertTrue(E.complete_show(good_show_before()))
        one = show_text([hcd('2934', 'E8', 'uhcd')])
        self.assertFalse(E.complete_show(one))
        no_service = show_text([{'id': 'PCI\\VEN_8086&DEV_2934&SUBSYS_0', 'problem': 0}])
        self.assertFalse(E.complete_show(no_service))

    def test_checks_and_exits(self):
        c = E.parse_checks(['EH CHECK kbd PASS token K1', 'EH CHECK stick-read FAIL no drive'])
        self.assertEqual(c['kbd'], ('PASS', 'token K1'))
        self.assertEqual(c['stick-read'][0], 'FAIL')
        self.assertEqual(E.parse_exits(['EH EXIT install-havedisk 3'])['install-havedisk'], 3)


UAS_INSTANCE = r'USB\VID_46F4&PID_0002\EHUAS0001'


def uas_rec():
    rec = good_rec()
    rec['device'] = 'uas'
    rec['lines'].insert(3, 'EH EXIT uas-havedisk 0')
    tree = GOOD_TREE[:10] + [(2, 0, UAS_INSTANCE, 'UAS drive')]
    rec['logs']['tree-read'] = tree_text(tree)
    rec['logs']['show-usb'] = show_text([
        {'id': UAS_INSTANCE, 'problem': 0, 'service': 'rdcuas'}])
    rec['logs']['uas-snap'] = ('enumkey | SYSTEM\\CurrentControlSet\\Enum\\%s | CompatibleIDs = [%s][USB\\Class_08&SubClass_06][USB\\Class_08]\n'
                               % (UAS_INSTANCE, E.UAS_ID))
    return rec


class Uas(unittest.TestCase):
    def test_parsers(self):
        rec = uas_rec()
        text = rec['logs']['uas-snap']
        self.assertIn(E.UAS_ID, E.parse_compatible_ids(text)[UAS_INSTANCE.upper()])
        self.assertEqual(E.parse_compatible_ids(text.replace('CompatibleIDs', 'HardwareID')), {})
        self.assertEqual(E.parse_compatible_ids(text.replace('Enum', 'Services')), {})
        show = rec['logs']['show-usb'] + '  compatible ids = [%s] [%s]\n' % (E.UAS_ID, E.BOT_ID)
        self.assertEqual(E.parse_show(show)[0]['compatible_ids'], [E.UAS_ID, E.BOT_ID])
        self.assertEqual(E.parse_show(show.replace('compatible ids', 'hardware ids'))[0]['compatible_ids'], [])
        self.assertEqual(E.parse_exits(['EH EXIT uas-havedisk 3'])['uas-havedisk'], 3)
        self.assertEqual(E.parse_exits(['EH EXIT uas-havedisk nope']), {})

    def test_passes(self):
        for rc in (0, 3):
            rec = uas_rec()
            rec['lines'] = [l.replace('uas-havedisk 0', 'uas-havedisk %d' % rc) for l in rec['lines']]
            res = E.evaluate(rec)
            self.assertEqual(E.verdict(res), 0, E.summary(res))
        rec = uas_rec()
        del rec['logs']['uas-snap']
        rec['logs']['show-usb'] += '  compatible ids = [%s]\n' % E.UAS_ID.lower()
        self.assertTrue(E.evaluate(rec)['stick']['ok'])

    def test_altered_copies_fail(self):
        base = uas_rec()
        variants = []
        for old, new in (('rdcuas', 'USBSTOR'), ('problem = 0', 'problem = 28')):
            rec = copy.deepcopy(base)
            rec['logs']['show-usb'] = rec['logs']['show-usb'].replace(old, new)
            variants.append(rec)
        for old, new in ((E.UAS_ID, E.BOT_ID), (E.UAS_ID, E.UAS_ID + '][' + E.BOT_ID),
                         (UAS_INSTANCE, UAS_INSTANCE + '-stale')):
            rec = copy.deepcopy(base)
            rec['logs']['uas-snap'] = rec['logs']['uas-snap'].replace(old, new)
            variants.append(rec)
        for old, new in ((E.ROOT_HUB, E.MS_ROOT_HUB), ('problem=0 | ' + UAS_INSTANCE, 'problem=22 | ' + UAS_INSTANCE),
                         (UAS_INSTANCE, UAS_INSTANCE + '-other')):
            rec = copy.deepcopy(base)
            rec['logs']['tree-read'] = rec['logs']['tree-read'].replace(old, new)
            variants.append(rec)
        for old, new in (('uas-havedisk 0', 'uas-havedisk 2'), ('uas-havedisk 0', 'other 0'),
                         ('stick-write PASS', 'stick-write FAIL'), ('stick-read PASS', 'stick-read FAIL')):
            rec = copy.deepcopy(base)
            rec['lines'] = [l.replace(old, new) for l in rec['lines']]
            variants.append(rec)
        rec = copy.deepcopy(base)
        rec['readback'][E.STICK_FILE] = 'b' * 64
        variants.append(rec)
        rec = copy.deepcopy(base)
        del rec['logs']['uas-snap']
        variants.append(rec)
        for rec in variants:
            res = E.evaluate(rec)
            self.assertFalse(res['stick']['ok'], res['stick']['said'])
            self.assertEqual(E.verdict(res), 2)


class UasHost(unittest.TestCase):
    def test_package_names_and_missing_file(self):
        import run_ehci
        from unittest.mock import patch
        with patch.object(run_ehci.os.path, 'isdir', return_value=True), \
                patch.object(run_ehci.os, 'listdir', return_value=['RdCuAs.Inf', 'rdcuas.sys']), \
                patch.object(run_ehci.os.path, 'isfile', return_value=True):
            self.assertEqual([os.path.basename(p) for p in run_ehci.uas_files('pkg')],
                             ['RdCuAs.Inf', 'rdcuas.sys'])
        with self.assertRaises(SystemExit):
            run_ehci.uas_files(None)
        with patch.object(run_ehci.os.path, 'isdir', return_value=True), \
                patch.object(run_ehci.os, 'listdir', return_value=['RDCUAS.INF']):
            with self.assertRaises(SystemExit):
                run_ehci.uas_files('pkg')

    def test_device_arguments(self):
        import run_ehci
        from types import SimpleNamespace
        rig = run_ehci.Rig.__new__(run_ehci.Rig)
        rig.a = SimpleNamespace(guest='xp', device='uas')
        rig.p = run_ehci.PROFILES['xp']
        rig.vnc, rig.qmp = 1, 48930
        rig.dir, rig.disk, rig.medium, rig.stick = HERE, 'disk', 'medium', 'stick'
        args = rig.qemu_args('b2')
        self.assertIn('scsi-hd,bus=ehuas.0,scsi-id=0,lun=0,drive=st0', args)
        self.assertIn('usb-uas,id=ehuas,bus=ehci.0,port=3,serial=EHUAS0001', args)
        self.assertFalse(any('usb-storage' in a for a in args))
        rig.a.device = 'stick'
        args = rig.qemu_args('b2')
        self.assertTrue(any('usb-storage' in a for a in args))
        self.assertFalse(any('usb-uas' in a for a in args))

    def test_restart_is_one_extra_cold_read(self):
        import run_ehci
        from types import SimpleNamespace
        from unittest.mock import patch
        for codes, expected in (([3, 0], True), ([3, 3], False), ([0], True)):
            rig = run_ehci.Rig.__new__(run_ehci.Rig)
            rig.a = SimpleNamespace(device='uas', starts=1)
            rig.serial = 'unused'
            rig.note = lambda text: None
            tried = []
            rig.attempt = lambda tag, phase: tried.append((tag, phase)) or True
            with patch.object(q, 'serial_lines', side_effect=[['EH EXIT uas-havedisk %d' % c] for c in codes]):
                self.assertEqual(rig.attempts('b2', 'read'), expected)
            self.assertEqual(len(tried), len(codes))
            self.assertTrue(all(phase == 'read' for tag, phase in tried))


class Shutdown(unittest.TestCase):
    """The host's observation of the switch-off: the guest's POWEROFF line
    is its request, and a shutdown that hangs is not an end."""

    def test_poweroff_alone_is_not_off(self):
        # POWEROFF arrived, QEMU still up, wait_off timed out.
        self.assertFalse(E.switched_off(True, False, False, False))

    def test_qemu_ended_or_a_wait_that_saw_it_is_off(self):
        self.assertTrue(E.switched_off(True, True, False, False))
        self.assertTrue(E.switched_off(True, False, False, True))

    def test_only_exit_0_is_a_clean_end(self):
        # attempt() and wait_off take QEMU's own end as the switch-off
        # only on exit 0.
        self.assertTrue(E.clean_exit(0))
        for code in (None, 1, -1, 3221225477):
            self.assertFalse(E.clean_exit(code))

    def test_a_restart_or_no_poweroff_is_not_off(self):
        self.assertFalse(E.switched_off(True, True, True, False))
        self.assertFalse(E.switched_off(False, True, False, False))

    def test_a_hung_screen_and_idle_disk_never_reaches_the_off_count(self):
        # wait_off ends QEMU only after four quiet looks at the
        # safe-to-power-off screen. A guest hung with a still screen and
        # an idle disk (disk_idle and screen_still True, safe_screen
        # False) keeps the counter at 0, so the wait times out and the
        # switch-off is not seen.
        quiet = 0
        for _ in range(6):
            quiet = E.host_poweroff_step(quiet, True, True, False)
            self.assertEqual(quiet, 0)
        for _ in range(4):
            quiet = E.host_poweroff_step(quiet, True, True, True)
        self.assertEqual(quiet, 4)


class PollFallback(unittest.TestCase):
    def test_requires_the_write_and_the_poll_reason(self):
        for setting, log, expected in (
            ('PASS', '00:1d.7: polled: RdcUsbInterruptMode', True),
            ('FAIL', '00:1d.7: polled: RdcUsbInterruptMode', False),
            ('PASS', '00:1d.7: polled: no line grant', False),
        ):
            rec = dict(poll_only=True, lines=['EH CHECK poll-setting ' + setting],
                       logs={'logx-read': log})
            res = E.evaluate(rec)
            self.assertEqual(res['polled-fallback']['ok'], expected)
            self.assertNotIn('interrupt-live', res)

    def test_release_poll_only_is_refused_before_setup(self):
        from io import StringIO
        from unittest.mock import patch
        import run_ehci

        args = ['run_ehci.py', 'one', '--guest', 'xp', '--base', 'b', '--package', 'p',
                '--tool', 't', '--work', 'w', '--port', '1', '--poll-only', '--flavour', 'release']
        with patch.object(sys, 'argv', args), patch.object(sys, 'stderr', new_callable=StringIO) as err, \
                patch.object(run_ehci, 'Rig') as rig:
            with self.assertRaises(SystemExit) as exit:
                run_ehci.main()
            self.assertEqual(exit.exception.code, 2)
            self.assertIn('--poll-only requires --flavour qemu', err.getvalue())
            rig.assert_not_called()

    def test_timestamped_trace_is_opt_in_per_boot(self):
        from types import SimpleNamespace
        import run_ehci

        args = SimpleNamespace(guest='xp', work='run', port=46000, layout=None,
                               qemu='qemu', device='stick', msd_trace=False)
        rig = run_ehci.Rig(args)
        rig.disk, rig.medium, rig.stick = 'disk', 'medium', 'stick'
        default = rig.qemu_args('b2')
        args.msd_trace = True
        traced = rig.qemu_args('b2b')
        self.assertNotIn('-trace', default)
        for event in ('cmd_submit', 'data_in', 'data_out', 'send_status', 'cmd_complete'):
            self.assertIn('usb_msd_' + event, traced)
        self.assertEqual(traced[-3:-1], ['timestamp=on', '-D'])
        self.assertEqual(os.path.basename(traced[-1]), 'msd-trace-b2b.log')


class LogDoor(unittest.TestCase):
    def test_errors_or_no_entry_or_no_log_fail(self):
        for text in ('logx: end, entries 5, errors 1\n', 'logx: end, entries 0, errors 0\n',
                     'logx: open \\\\.\\RDCUEHC0 error 2\n', ''):
            res = E.evaluate(with_logs(good_rec(), **{'logx-read': text}))
            self.assertFalse(res['logdoor']['ok'], text)


class Good(unittest.TestCase):
    def test_all_checks_pass(self):
        res = E.evaluate(good_rec())
        for n in ('install', 'driver', 'ehci-log', 'companions', 'kbd', 'stick', 'ended', 'logdoor', 'interrupt-live'):
            self.assertIs(res[n]['ok'], True, '%s: %s' % (n, res[n]['said']))
        self.assertEqual(E.verdict(res), 0)

    def test_not_ended_is_1(self):
        rec = good_rec()
        rec['read_lines'] = ['EH PHASE read', 'EH CHECK kbd PASS token K1']
        res = E.evaluate(rec)
        self.assertIs(res['ended']['ok'], False)
        self.assertEqual(E.verdict(res), 1)

    def test_an_older_record_without_read_lines_is_read_from_all(self):
        # A record written before the field existed has only the lines.
        rec = good_rec()
        del rec['read_lines']
        self.assertIs(E.evaluate(rec)['ended']['ok'], True)

    def test_the_first_complete_snapshot_is_the_baseline(self):
        # The first attempt's snapshot was not read; the retry's is the
        # first complete one and the companions meet it.
        rec = with_logs(good_rec(), **{'show-before': 'RDCUDEV: no present device starts with PCI\\VEN_8086&DEV_293\n',
                                       'show-before#2': good_show_before()})
        res = E.evaluate(rec)
        self.assertIs(res['companions']['ok'], True, res['companions']['said'])

    def test_log_without_the_window_kind_passes(self):
        # An image before the kind was written ends the start line at the
        # length; the found and started lines still hold it to the EHCI.
        rec = good_rec()
        t = GOOD_LOG.replace(', 4096 bytes of memory', ', 4096 bytes')
        rec['debugcon'] = {'b1': t, 'b2': t}
        res = E.evaluate(rec)
        self.assertIs(res['ehci-log']['ok'], True, res['ehci-log']['said'])
        self.assertIn('no window kind', res['ehci-log']['said'])

    def test_log_on_the_contract_passes(self):
        # The image on the core's host contract writes no found line.
        rec = good_rec()
        t = GOOD_LOG.replace('usbnt: found EHCI at 00:1d.7 (8086:293a) irq 11 mem febff000\n', '')
        self.assertNotIn('found EHCI', t)
        rec['debugcon'] = {'b1': t, 'b2': t}
        res = E.evaluate(rec)
        self.assertIs(res['ehci-log']['ok'], True, res['ehci-log']['said'])

    def test_release_log_not_read(self):
        rec = good_rec()
        rec['flavour'] = 'release'
        rec['debugcon'] = {}
        res = E.evaluate(rec)
        self.assertIsNone(res['ehci-log']['ok'])
        self.assertIs(res['stick']['ok'], True)
        self.assertIsNone(res['interrupt-live']['ok'])
        self.assertIn('interrupt-live NOT READ', E.summary(res))
        self.assertEqual(E.verdict({n: c for n, c in res.items() if n != 'ehci-log'}), 0)
        self.assertEqual(E.verdict(res), 2)

    def test_summary_names_every_check(self):
        text = E.summary(E.evaluate(good_rec()))
        for n in ('install', 'driver', 'ehci-log', 'companions', 'kbd', 'stick', 'ended', 'logdoor'):
            self.assertIn(n, text)


class Altered(unittest.TestCase):
    """One altered copy a check: each check is shown able to fail."""

    def failed(self, rec, name, verdict=2):
        res = E.evaluate(rec)
        self.assertIs(res[name]['ok'], False, res[name]['said'])
        self.assertEqual(E.verdict(res), verdict)
        return res[name]['said']

    def test_passing_copy_requires_interrupt_evidence_on_its_own_boot(self):
        no_irq = GOOD_LOG.replace(LIVE_LINE, '').replace(IRQ_COUNTS, '')
        no_claims = IRQ_COUNTS.replace('4 claims', '0 claims')
        no_irq_polls = IRQ_COUNTS.replace('3 by interrupt', '0 by interrupt')
        for evidence in ('', LIVE_LINE, IRQ_COUNTS, LIVE_LINE.replace('1d.7', '1d.0') + IRQ_COUNTS,
                         LIVE_LINE + no_claims, LIVE_LINE + no_irq_polls,
                         LIVE_LINE + no_claims + no_irq_polls):
            with self.subTest(evidence=evidence):
                rec = good_rec()
                rec['read_boot'] = 'b2b'
                rec['shutdowns']['b2b'] = True
                rec['debugcon']['b2b'] = no_irq + evidence
                res = E.evaluate(rec)
                self.assertIs(res['stick']['ok'], True)
                self.assertIs(res['ehci-log']['ok'], True)
                self.assertIs(res['interrupt-live']['ok'], False, res['interrupt-live']['said'])
                self.assertEqual(E.verdict(res), 2)

    def test_install_fails(self):
        rec = with_lines(good_rec(), [l.replace('install-havedisk 0', 'install-havedisk 2')
                                      for l in good_rec()['lines']])
        self.failed(rec, 'install')

    def test_driver_fails_on_root_hub_problem(self):
        rec = with_logs(good_rec(), **{'show-roothub': show_text(
            [{'id': 'USB\\RDCUEHCI_ROOT_HUB\\1&2B3C4D5E&0', 'problem': 28, 'service': 'rdcuehci'}])})
        self.failed(rec, 'driver')

    def test_driver_fails_when_service_not_running(self):
        rec = with_logs(good_rec(), **{'svc-read': GOOD_SVC.replace('state 4', 'state 1')})
        self.failed(rec, 'driver')

    def test_log_fails_on_uhci_found(self):
        rec = good_rec()
        rec['debugcon']['b2'] = GOOD_LOG + 'usbnt: found UHCI at 00:1d.0 (8086:2934) irq 10 io 0000c000\n'
        self.failed(rec, 'ehci-log')

    def test_log_fails_on_contract_without_started(self):
        rec = good_rec()
        t = GOOD_LOG.replace('usbnt: found EHCI at 00:1d.7 (8086:293a) irq 11 mem febff000\n', '')
        rec['debugcon']['b2'] = t.replace('started, 6 ports', 'stopped')
        self.failed(rec, 'ehci-log')

    def test_log_fails_on_ohci_found_alone(self):
        rec = good_rec()
        rec['debugcon']['b2'] = GOOD_LOG.replace('found EHCI at', 'found OHCI at')
        self.failed(rec, 'ehci-log')

    def test_log_fails_on_a_start_of_ports(self):
        rec = good_rec()
        rec['debugcon']['b2'] = GOOD_LOG.replace('of memory', 'of ports')
        self.failed(rec, 'ehci-log')

    def test_log_fails_on_two_starts(self):
        rec = good_rec()
        rec['debugcon']['b2'] = GOOD_LOG + 'usbnt: controller start: registers at 0000c000, 32 bytes of ports\n'
        self.failed(rec, 'ehci-log')

    def test_log_fails_on_a_second_controller_started(self):
        rec = good_rec()
        rec['debugcon']['b2'] = GOOD_LOG + 'usbnt: 00:1d.0 (8086:2934): started, 2 ports\n'
        self.failed(rec, 'ehci-log')

    def test_log_fails_when_empty(self):
        rec = good_rec()
        rec['debugcon'] = {}
        self.failed(rec, 'ehci-log')

    def test_log_fails_with_one_boot_only(self):
        rec = good_rec()
        rec['debugcon'] = {'b1': GOOD_LOG}
        self.failed(rec, 'ehci-log')

    def test_companions_fail_when_not_read_before_the_install(self):
        rec = good_rec()
        del rec['logs']['show-before']
        self.failed(rec, 'companions')

    def test_companions_fail_on_problem(self):
        devs = [hcd('2934', 'E8', 'uhcd', problem=22), hcd('2935', 'E9', 'uhcd'), hcd('2936', 'EA', 'uhcd')]
        rec = with_logs(good_rec(), **{'show-controllers': show_text(devs)})
        self.failed(rec, 'companions')

    def test_companions_fail_when_this_driver_holds_one(self):
        devs = [hcd('2934', 'E8', 'rdcuehci'), hcd('2935', 'E9', 'uhcd'), hcd('2936', 'EA', 'uhcd')]
        rec = with_logs(good_rec(), **{'show-controllers': show_text(devs)})
        self.failed(rec, 'companions')

    def test_companions_fail_when_the_service_changed(self):
        devs = [hcd('2934', 'E8', 'usbuhci'), hcd('2935', 'E9', 'uhcd'), hcd('2936', 'EA', 'uhcd')]
        rec = with_logs(good_rec(), **{'show-controllers': show_text(devs)})
        self.failed(rec, 'companions')

    def test_companions_keep_the_first_snapshot_across_a_retry(self):
        # An earlier install attempt changed the companions before it
        # restarted; the retry took its snapshot of the changed system, and
        # that must not become the baseline.
        retry = show_text([hcd('2934', 'E8', 'usbuhci'), hcd('2935', 'E9', 'usbuhci'),
                           hcd('2936', 'EA', 'usbuhci')])
        rec = with_logs(good_rec(), **{'show-before#2': retry, 'show-controllers': retry})
        res = E.evaluate(rec)
        self.assertIs(res['companions']['ok'], False, res['companions']['said'])
        self.assertIn('NOT AS BEFORE', res['companions']['said'])
        self.assertEqual(E.verdict(res), 2)

    def test_kbd_fails_without_the_token(self):
        rec = with_lines(good_rec(), [l.replace('EH CHECK kbd PASS', 'EH CHECK kbd FAIL')
                                      for l in good_rec()['lines']])
        self.failed(rec, 'kbd')

    def test_kbd_fails_off_the_companion(self):
        tree = [n for n in GOOD_TREE if 'VID_0627' not in n[2] and not n[2].startswith('HID\\')]
        # The keyboard put under the driver's own root hub.
        tree.insert(10, (2, 0, 'USB\\VID_0627&PID_0001\\68284-0000:00:1D.7-1', 'USB Human Interface Device'))
        rec = with_logs(good_rec(), **{'tree-read': tree_text(tree)})
        self.failed(rec, 'kbd')

    def test_stick_fails_on_a_different_readback(self):
        rec = good_rec()
        rec['readback'] = {'EHSTICK.BIN': 'b' * 64}
        self.failed(rec, 'stick')

    def test_stick_fails_without_the_host_read(self):
        rec = good_rec()
        rec['readback'] = {'EHSTICK.BIN': None}
        self.failed(rec, 'stick')

    def test_stick_fails_on_the_read(self):
        rec = with_lines(good_rec(), [l.replace('EH CHECK stick-read PASS', 'EH CHECK stick-read FAIL')
                                      for l in good_rec()['lines']])
        self.failed(rec, 'stick')

    def test_stick_fails_off_the_driver(self):
        tree = [n for n in GOOD_TREE if 'VID_46F4' not in n[2] and not n[2].startswith('USBSTOR\\')]
        tree.insert(3, (2, 0, 'USB\\VID_46F4&PID_0001\\EHSTICK0001', 'USB Mass Storage Device'))
        rec = with_logs(good_rec(), **{'tree-read': tree_text(tree)})
        self.failed(rec, 'stick')

    def test_a_restart_reads_the_later_blocks(self):
        rec = with_logs(good_rec(), **{'tree-read#2': tree_text(GOOD_TREE)})
        rec['logs']['tree-read'] = 'RDCUDEV: no present device starts with USB\\VID_'
        res = E.evaluate(rec)
        self.assertIs(res['kbd']['ok'], True, res['kbd']['said'])
        self.assertIs(res['stick']['ok'], True, res['stick']['said'])

    def test_ended_fails_without_end(self):
        lines = [l for l in good_rec()['lines'] if l != 'EH END']
        self.failed(with_lines(good_rec(), lines), 'ended', verdict=1)

    def test_ended_fails_when_the_read_start_never_ran(self):
        # The install start's own END and POWEROFF do not stand for the
        # read start's: an empty read record is a fail, not the install's.
        rec = good_rec()
        rec['read_lines'] = []
        self.failed(rec, 'ended', verdict=1)

    def test_ended_fails_when_the_shutdown_hung(self):
        # END and POWEROFF arrived, but the wait for the switch-off timed
        # out: the evaluator must not pass the start on the lines alone.
        rec = good_rec()
        rec['shutdowns'] = {'b1': True, 'b2': False}
        said = self.failed(rec, 'ended', verdict=1)
        self.assertIn('did not switch off', said)

    def test_ended_fails_without_a_switch_off_observation(self):
        # A record with END and POWEROFF but no observation of the
        # machine's switch-off is not a pass.
        rec = good_rec()
        del rec['shutdowns']
        del rec['read_boot']
        said = self.failed(rec, 'ended', verdict=1)
        self.assertIn('no switch-off was recorded', said)


def safe_screen(base=None, x0=215, y0=282, rows=None):
    """A 640x480 black screen (or base) with XP's "It is now safe to turn
    off your computer." drawn in white from screens.XP_SAFE_ROWS (or rows)
    at (x0, y0), where XP's kept captures have it."""
    s = base or q.Screen(640, 480, bytearray(640 * 480 * 3))
    w = screens.XP_SAFE_W
    for j, r in enumerate(rows or screens.XP_SAFE_ROWS):
        bits = int(r, 16)
        for k in range(w):
            if (bits >> (w - 1 - k)) & 1:
                i = ((y0 + j) * 640 + x0 + k) * 3
                s.rgb[i:i + 3] = b'\xff\xff\xff'
    return s


def text_screen():
    """A still screen of unrelated text: white characters in three lines
    on black, as a halt or stop message would show, each line as high as
    the message, so its pixels, not its height, are compared."""
    s = q.Screen(640, 480, bytearray(640 * 480 * 3))
    for line in range(3):
        y0 = 200 + line * 20
        for ch in range(40):
            x0 = 120 + ch * 10
            for y in range(y0, y0 + 11):
                for x in range(x0, x0 + 6):
                    if (x + y + ch) % 3 == 0:
                        i = (y * 640 + x) * 3
                        s.rgb[i:i + 3] = b'\xff\xff\xff'
    return s


class FakeClock(object):
    """time.time and time.sleep for run_ehci's wait_off: sleep moves the
    clock on at once."""

    def __init__(self):
        self.now = 1000.0

    def time(self):
        return self.now

    def sleep(self, n):
        self.now += n


class FakeProc(object):
    """A QEMU that never ends by itself (code None), or one already ended
    with that exit code."""

    def __init__(self, code=None):
        self.code = code

    def poll(self):
        return self.code


class WaitOff(unittest.TestCase):
    """run_ehci.py's wait_off itself, its QEMU and the guest's screen made
    up: the disk idle and the screen still at every look. Only XP's
    safe-to-power-off screen lets the host end QEMU and count the start as
    switched off; any other still screen times out, QEMU not ended."""

    def run_wait(self, screen, proc=None):
        import run_ehci
        rig = run_ehci.Rig.__new__(run_ehci.Rig)
        rig.p = {'host_poweroff': True}
        rig.qmp = 0
        rig.dir = HERE
        rig.boots = ['b2']
        notes, stopped = [], []
        rig.note = notes.append
        rig.shot = lambda name: None
        saved = (run_ehci.time, q.qmp, q.settled, q.grab, q.stop_qemu)
        run_ehci.time = FakeClock()
        q.qmp = lambda port, cmd, *a, **k: [{'device': 'hd0', 'stats': {'wr_operations': 7}}]
        q.settled = lambda port, scratch, gap=5.0: True
        q.grab = lambda port, path: screen
        q.stop_qemu = lambda p, port: stopped.append(p)
        try:
            off = rig.wait_off(proc or FakeProc())
        finally:
            run_ehci.time, q.qmp, q.settled, q.grab, q.stop_qemu = saved
        return off, stopped, notes

    def test_an_unrelated_still_text_screen_with_an_idle_disk_fails(self):
        off, stopped, notes = self.run_wait(text_screen())
        self.assertFalse(off)
        self.assertEqual(stopped, [])
        self.assertEqual(notes, [])

    def test_a_still_line_of_other_text_fails(self):
        s = q.Screen(640, 480, bytearray(640 * 480 * 3))
        for x in range(100, 541):
            i = (240 * 640 + x) * 3
            s.rgb[i:i + 3] = b'\xc0\xc0\xc0'
        off, stopped, _ = self.run_wait(s)
        self.assertFalse(off)
        self.assertEqual(stopped, [])

    def test_a_qemu_that_crashed_is_not_switched_off(self):
        # QEMU gone with a code other than 0 during the wait: a crash,
        # not the guest's switch-off, though the screen was the message.
        off, stopped, _ = self.run_wait(safe_screen(), FakeProc(1))
        self.assertFalse(off)
        self.assertEqual(stopped, [])

    def test_a_qemu_that_ended_with_0_is_switched_off(self):
        off, stopped, _ = self.run_wait(text_screen(), FakeProc(0))
        self.assertTrue(off)
        self.assertEqual(stopped, [])

    def test_the_safe_screen_with_an_idle_disk_is_switched_off(self):
        off, stopped, notes = self.run_wait(safe_screen())
        self.assertTrue(off)
        self.assertEqual(len(stopped), 1)
        self.assertTrue(any('QEMU ended by the host' in n for n in notes))


class TimedProc(object):
    """A QEMU that runs until the fake clock reaches end_at, then has ended
    with code."""

    def __init__(self, clock, end_at, code):
        self.clock, self.end_at, self.code = clock, end_at, code
        self.returncode = None

    def poll(self):
        if self.returncode is None and self.clock.now >= self.end_at:
            self.returncode = self.code
        return self.returncode


class FakeWatcher(object):
    """screens.Watcher with nothing on the screen to answer."""

    made = None

    def __init__(self, port=None, layout=None, *a, **k):
        self.boot = False
        self.fnh = True
        self.prefix = ''
        self.layout = layout
        FakeWatcher.made = self

    def cancel_fnh(self, tries=8):
        return 'no wizard open (0 cancelled)'

    def look(self):
        pass


class FakeArgs(object):
    guest = 'xp'


class Attempt(unittest.TestCase):
    """run_ehci.py's attempt itself, QEMU and the guest made up: the guest
    says END and POWEROFF at once. The record's qemu_exits keeps each
    start's end: QEMU's own code where it ended by itself, at whatever
    point of the start, and 'host' where the host ended it."""

    def run_attempt(self, end_at, code, screen, desktop=True, crash_at_shot=None, phase_layout=None,
                    wizard_lines=None):
        import run_ehci
        clock = FakeClock()
        proc = TimedProc(clock, clock.now + end_at, code)
        rig = run_ehci.Rig.__new__(run_ehci.Rig)
        rig.p = {'host_poweroff': True}
        rig.a = FakeArgs()
        rig.qmp = 0
        rig.layout = 'dvorak'
        rig.dir = HERE
        rig.shots = HERE
        rig.boots = ['b2']
        rig.read_boots = []
        rig.offs = {}
        rig.exits = {}
        rig.notes = []
        rig.note = rig.notes.append

        def shot(name):
            # QEMU ends with the given code while this capture is taken.
            if crash_at_shot and name.startswith(crash_at_shot[0]) and proc.returncode is None:
                proc.returncode = crash_at_shot[1]
        rig.shot = shot
        rig.start = lambda tag: proc
        rig.desktop = lambda p, tag: desktop
        def start_phase(phase):
            # the layout the phase was found to run in, as start_phase sets it
            if phase_layout:
                rig.layout = phase_layout
            return True
        rig.start_phase = start_phase
        rig.on_line = lambda l: None

        def stop(p, port):
            if p.returncode is None:
                p.returncode = 0
        saved = (run_ehci.time, q.qmp, q.settled, q.grab, q.stop_qemu, q.serial_lines, screens.Watcher)
        run_ehci.time = clock
        q.qmp = lambda port, cmd, *a, **k: [{'device': 'hd0', 'stats': {'wr_operations': 7}}]
        q.settled = lambda port, scratch, gap=5.0: True
        q.grab = lambda port, path: screen
        q.stop_qemu = stop
        q.serial_lines = lambda path, prefix='E0 ': ['EH END', 'EH POWEROFF']
        screens.Watcher = FakeWatcher

        if wizard_lines is not None:
            lines = ['EH PHASE read']

            def refuse_screendump(port, cmd, arguments):
                self.assertEqual(cmd, 'screendump')
                lines.extend(wizard_lines)
                proc.returncode = code
                raise ConnectionRefusedError('QMP refused screendump')

            class WizardWatcher(FakeWatcher):
                def look(self):
                    q.grab(rig.qmp, 'unused.ppm')

            q.qmp = refuse_screendump
            q.grab = saved[3]
            q.serial_lines = lambda path, prefix='E0 ': list(lines)
            screens.Watcher = WizardWatcher
        try:
            ok = rig.attempt('b2', 'read')
        finally:
            (run_ehci.time, q.qmp, q.settled, q.grab, q.stop_qemu, q.serial_lines,
             screens.Watcher) = saved
        return ok, rig

    def test_a_crash_during_the_shutdown_wait_fails_and_keeps_its_code(self):
        ok, rig = self.run_attempt(50, 1, safe_screen())
        self.assertFalse(ok)
        self.assertIs(rig.offs['b2'], False)
        self.assertEqual(rig.exits['b2'], 1)

    def test_a_crash_right_after_poweroff_fails_and_keeps_its_code(self):
        ok, rig = self.run_attempt(0, 3, safe_screen())
        self.assertFalse(ok)
        self.assertEqual(rig.exits['b2'], 3)

    def test_an_early_return_keeps_its_code(self):
        ok, rig = self.run_attempt(0, 1, safe_screen(), desktop=False)
        self.assertFalse(ok)
        self.assertEqual(rig.exits['b2'], 1)

    def test_the_guest_switching_off_by_itself_passes_with_0(self):
        ok, rig = self.run_attempt(30, 0, text_screen())
        self.assertTrue(ok)
        self.assertEqual(rig.exits['b2'], 0)

    def test_the_host_ending_it_at_the_message_passes_as_host(self):
        ok, rig = self.run_attempt(10 ** 6, 1, safe_screen())
        self.assertTrue(ok)
        self.assertEqual(rig.exits['b2'], 'host')

    def test_a_crash_during_the_capture_at_the_message_fails_and_keeps_its_code(self):
        ok, rig = self.run_attempt(10 ** 6, 1, safe_screen(), crash_at_shot=('poweroff-', 3))
        self.assertFalse(ok)
        self.assertIs(rig.offs['b2'], False)
        self.assertEqual(rig.exits['b2'], 3)

    def test_a_crash_during_the_last_capture_keeps_its_code(self):
        ok, rig = self.run_attempt(10 ** 6, 1, text_screen(), crash_at_shot=('b2-end', 3))
        self.assertFalse(ok)
        self.assertEqual(rig.exits['b2'], 3)

    def test_a_hang_at_other_text_fails_as_host(self):
        ok, rig = self.run_attempt(10 ** 6, 1, text_screen())
        self.assertFalse(ok)
        self.assertEqual(rig.exits['b2'], 'host')

    def test_the_watcher_answers_in_the_layout_the_phase_ran_in(self):
        # Issue 0033: made with the start's first guess (dvorak), the
        # watcher is given the layout the phase was found to run in.
        ok, rig = self.run_attempt(30, 0, text_screen(), phase_layout='qwerty')
        self.assertTrue(ok)
        self.assertEqual(FakeWatcher.made.layout, 'qwerty')

    def test_clean_exit_during_wizard_takes_late_serial_lines(self):
        ok, rig = self.run_attempt(30, 0, None, wizard_lines=['EH END', 'EH POWEROFF'])
        self.assertTrue(ok)
        self.assertTrue(rig.offs['b2'])
        self.assertEqual(rig.exits['b2'], 0)
        self.assertEqual(rig.notes[-3:], [
            'guest: EH END', 'guest: EH POWEROFF', 'boot b2 ended (exit 0)'])

    def test_wizard_exit_without_poweroff_or_with_nonzero_code_fails(self):
        for code, lines in ((0, ['EH END']), (1, ['EH END', 'EH POWEROFF'])):
            with self.subTest(code=code):
                ok, rig = self.run_attempt(30, code, None, wizard_lines=lines)
                self.assertFalse(ok)
                self.assertFalse(rig.offs['b2'])
                self.assertEqual(rig.exits['b2'], code)

    def test_wizard_connection_refusal_while_qemu_runs_propagates(self):
        with self.assertRaisesRegex(ConnectionRefusedError, 'QMP refused screendump'):
            self.run_attempt(30, None, None, wizard_lines=[])


class StartNames(unittest.TestCase):
    """run_ehci.py's names for a phase's starts, and how many it allows."""

    def test_three_starts_are_the_old_names(self):
        import run_ehci
        self.assertEqual(run_ehci.start_names('b1', 3), ['b1', 'b1b', 'b1c'])
        self.assertEqual(run_ehci.STARTS, 3)

    def test_sixteen_starts_run_on_to_b1p(self):
        import run_ehci
        names = run_ehci.start_names('b2', 16)
        self.assertEqual(len(names), 16)
        self.assertEqual(len(set(names)), 16)
        self.assertEqual(names[1], 'b2b')
        self.assertEqual(names[-1], 'b2p')

    def test_a_count_out_of_range_is_refused(self):
        import run_ehci
        for n in (0, -1, 27):
            with self.assertRaises(SystemExit):
                run_ehci.start_names('b1', n)

    def test_the_bounds_one_and_twenty_six_are_taken(self):
        import run_ehci
        self.assertEqual(run_ehci.start_names('b1', 1), ['b1'])
        self.assertEqual(run_ehci.start_names('b1', 26)[-1], 'b1z')

    def test_a_bad_count_is_refused_before_any_setup(self):
        import run_ehci
        made = []
        saved = (run_ehci.Rig, sys.argv)
        run_ehci.Rig = lambda a: made.append(a)
        sys.argv = ['run_ehci.py', 'one', '--guest', '2000', '--base', 'b', '--package', 'p',
                    '--tool', 't', '--work', 'w', '--port', '1', '--starts', '0']
        try:
            with self.assertRaisesRegex(SystemExit, r'^--starts takes 1 to 26, not 0$'):
                run_ehci.main()
        finally:
            run_ehci.Rig, sys.argv = saved
        self.assertEqual(made, [])

    def test_attempts_stops_at_the_allowance(self):
        import run_ehci
        rig = run_ehci.Rig.__new__(run_ehci.Rig)

        class A(object):
            starts = 5
        rig.a = A()
        tried = []
        rig.note = lambda m: None
        rig.attempt = lambda name, phase: tried.append(name) or False
        self.assertFalse(rig.attempts('b1', 'install'))
        self.assertEqual(tried, ['b1', 'b1b', 'b1c', 'b1d', 'b1e'])
        tried[:] = []
        rig.a = object()
        self.assertFalse(rig.attempts('b1', 'install'))
        self.assertEqual(tried, ['b1', 'b1b', 'b1c'])

    def test_a_later_start_that_ends_ok_stops_the_tries(self):
        import run_ehci
        rig = run_ehci.Rig.__new__(run_ehci.Rig)

        class A(object):
            starts = 16
        rig.a = A()
        tried = []
        rig.note = lambda m: None
        rig.attempt = lambda name, phase: tried.append(name) or len(tried) == 9
        self.assertTrue(rig.attempts('b2', 'read'))
        self.assertEqual(len(tried), 9)


class Screens(unittest.TestCase):
    """screens.xp_logo's any_size finder: XP's Hardware Installation box
    on a screen that is not 1024x768 is its solid yellow warning triangle;
    a desktop's few yellow points are not one, and the finder is opt-in."""

    def screen(self, boxes, points=()):
        s = q.Screen(640, 480, bytearray(640 * 480 * 3))
        for x0, y0, w, h in boxes:
            for y in range(y0, y0 + h):
                for x in range(x0, x0 + w):
                    i = (y * 640 + x) * 3
                    s.rgb[i:i + 3] = b'\xff\xe2\x00'
        for x, y in points:
            i = (y * 640 + x) * 3
            s.rgb[i:i + 3] = b'\xff\xe2\x00'
        return s

    def test_the_box_at_640_is_found_when_asked(self):
        s = self.screen([], [(137 + x, 114 + y) for y in range(29) for x in range(-(y // 2), y // 2 + 1)])
        self.assertEqual(screens.xp_logo(s, True), 'logo')
        self.assertEqual(screens.xp_logo(s), '')

    def test_a_solid_yellow_rectangle_is_not_the_box(self):
        self.assertEqual(screens.xp_logo(self.screen([(136, 114, 24, 26)]), True), '')

    def test_a_small_yellow_icon_is_not_the_box(self):
        self.assertEqual(screens.xp_logo(self.screen([(16, 16, 12, 12)]), True), '')

    def test_a_few_yellow_points_are_not_the_box(self):
        s = self.screen([], points=[(422, 86), (426, 110), (422, 118), (302, 202)])
        self.assertEqual(screens.xp_logo(s, True), '')

    def test_the_1024_pixels_still_say_logo(self):
        s = q.Screen(1024, 768, bytearray(1024 * 768 * 3))
        for x, y in ((343, 275), (338, 280), (348, 280)):
            i = (y * 1024 + x) * 3
            s.rgb[i:i + 3] = b'\xff\xe2\x00'
        self.assertEqual(screens.xp_logo(s), 'logo')

    def test_the_boot_screen_is_recognised(self):
        self.assertTrue(screens.xp_boot(self.screen([(136, 114, 24, 26)])))

    def test_a_black_screen_alone_is_not_the_boot_screen(self):
        self.assertFalse(screens.xp_boot(self.screen([])))

    def test_the_box_on_its_grey_dialog_is_not_a_boot_screen(self):
        s = q.Screen(640, 480, bytearray(b'\xec\xe9\xd8' * (640 * 480)))
        for y in range(114, 140):
            for x in range(136, 160):
                i = (y * 640 + x) * 3
                s.rgb[i:i + 3] = b'\xff\xe2\x00'
        self.assertFalse(screens.xp_boot(s))

    def test_the_safe_screen_is_recognised(self):
        # XP's last screen as kept: the flag above, the message at x 215,
        # y 282. It is not taken for the boot screen.
        s = safe_screen(self.screen([(384, 176, 24, 26)]))
        self.assertTrue(screens.poweroff_screen(s))
        self.assertFalse(screens.xp_boot(s))

    def test_the_message_is_found_wherever_it_sits(self):
        self.assertTrue(screens.poweroff_screen(safe_screen(None, 40, 400)))

    def test_one_line_of_other_text_is_not_the_safe_screen(self):
        # What the round before accepted: one line of pale text across a
        # black screen, a sentence wide and one band high.
        s = q.Screen(640, 480, bytearray(640 * 480 * 3))
        for x in range(100, 541):
            i = (240 * 640 + x) * 3
            s.rgb[i:i + 3] = b'\xc0\xc0\xc0'
        self.assertFalse(screens.poweroff_screen(s))

    def test_a_halt_message_of_the_same_size_is_not_the_safe_screen(self):
        # Another line of the same height and width (the message's own
        # pixels mirrored, a stand-in for "The system has halted" or any
        # other text): not the message.
        rows = [format(int(r, 16), '0%db' % screens.XP_SAFE_W)[::-1] for r in screens.XP_SAFE_ROWS]
        rows = ['%0*x' % (len(screens.XP_SAFE_ROWS[0]), int(b, 2)) for b in rows]
        self.assertFalse(screens.poweroff_screen(safe_screen(None, 215, 282, rows)))

    def test_the_message_with_one_pixel_off_or_added_is_not_it(self):
        s = safe_screen()
        i = (285 * 640 + 215 + 3) * 3     # a lit pixel of the 'I'
        self.assertEqual(bytes(s.rgb[i:i + 3]), b'\xff\xff\xff')
        s.rgb[i:i + 3] = b'\x00\x00\x00'
        self.assertFalse(screens.poweroff_screen(s))
        s = safe_screen()
        i = (287 * 640 + 215 + 8) * 3     # a dark pixel inside the band
        self.assertEqual(bytes(s.rgb[i:i + 3]), b'\x00\x00\x00')
        s.rgb[i:i + 3] = b'\xff\xff\xff'
        self.assertFalse(screens.poweroff_screen(s))

    def test_the_message_in_grey_is_not_it(self):
        # The pixels lit but not white: another screen's colours.
        s = safe_screen()
        s.rgb = bytearray(b if b != 0xff else 0x80 for b in s.rgb)
        self.assertFalse(screens.poweroff_screen(s))

    def test_the_message_joined_to_another_line_is_not_it(self):
        s = safe_screen()
        for x in range(215, 300):
            i = (293 * 640 + x) * 3
            s.rgb[i:i + 3] = b'\xff\xff\xff'
        self.assertFalse(screens.poweroff_screen(s))

    def test_a_blank_black_screen_is_not_the_safe_screen(self):
        self.assertFalse(screens.poweroff_screen(q.Screen(640, 480, bytearray(640 * 480 * 3))))

    def test_a_cursor_alone_is_not_the_safe_screen(self):
        s = q.Screen(640, 480, bytearray(640 * 480 * 3))
        for y in range(0, 16):
            for x in range(0, 16):
                i = (y * 640 + x) * 3
                s.rgb[i:i + 3] = b'\xc0\xc0\xc0'
        self.assertFalse(screens.poweroff_screen(s))

    def test_a_still_desktop_is_not_the_safe_screen(self):
        self.assertFalse(screens.poweroff_screen(q.Screen(640, 480, bytearray(b'\xec\xe9\xd8' * (640 * 480)))))

    def test_the_boot_screen_is_not_the_safe_screen(self):
        self.assertFalse(screens.poweroff_screen(self.screen([(136, 114, 24, 26)])))

    def watch(self, grabs):
        """Watcher.look in XP's mode over the screens given, one per grab;
        the keys sent and the lines logged are returned."""
        keys, logged = [], []
        saved = (q.grab, q.send_chord, screens.time)

        class NoSleep(object):
            @staticmethod
            def sleep(s):
                pass
        seq = list(grabs)
        q.grab = lambda port, path: seq.pop(0) if len(seq) > 1 else seq[0]
        q.send_chord = lambda port, chord, layout='qwerty', hold_ms=80: keys.append(chord)
        screens.time = NoSleep
        try:
            w = screens.Watcher(0, 'qwerty', 'xp', HERE, logged.append)
            w.lookxp = lambda s: logged.append('lookxp')
            w.look()
        finally:
            q.grab, q.send_chord, screens.time = saved
        return w, keys, logged

    def test_the_screen_saver_is_ended_and_not_taken_for_a_restart(self):
        # Issue 0033: XP's screen saver is the boot screen's flag on black;
        # a Shift ends it, and the screen after it is looked at as usual.
        desktop = q.Screen(640, 480, bytearray(bytes([0, 78, 152]) * (640 * 480)))
        w, keys, logged = self.watch([self.screen([(190, 220, 24, 26)]), desktop])
        self.assertFalse(w.boot)
        self.assertEqual(keys, ['shift'])
        self.assertEqual(logged, ['xp screen saver ended by a Shift', 'lookxp'])

    def test_a_boot_screen_still_there_after_the_shift_is_a_restart(self):
        flag = self.screen([(136, 114, 24, 26)])
        w, keys, logged = self.watch([flag, flag])
        self.assertTrue(w.boot)
        self.assertEqual(keys, ['shift'])
        self.assertEqual(logged, [])


TREE_IRQ_ROW = '    RdcUsbInterruptMode (advanced): 0 - automatic; default 0 - automatic\r\n'


TREE_ROWS_TEXT = (
    'Settings\r\n'
    '  USB 2.0 and 1.1 (rdcuehci)\r\n'
    '    RdcUsbForceBulkOnly: {fbo}; default 1 (Bulk-Only)\r\n'
    '    RdcUsbBulkOnlyOwnId (advanced): 1 (on); default 1 (on)\r\n'
    '    RdcUsbVendorConfig (advanced): {vc};\r\n'
    '    default 1 (choose the vendor-specific one)\r\n'
    '    RdcUsbUsb3Hubs (advanced): 1 (its SuperSpeed part too); default 1 (its\r\n'
    '                               SuperSpeed part too)\r\n'
    '    RdcUsbHubMultiTt (advanced): 0 (one translator for all its ports); default 0\r\n'
    '    RdcUsbIsoBeforeInterrupt (advanced): 1 (yes); default 1 (yes)\r\n'
    '    RdcUsbDisableControllers (advanced): 0; default 0\r\n'
    '    RdcUsbOhciOutPackets (advanced): 0; default 0\r\n'
    + TREE_IRQ_ROW)
TREE_ONE = TREE_ROWS_TEXT.format(fbo='0 (UAS where supported)', vc='1 (choose the vendor-specific one)')
TREE_TWO = TREE_ROWS_TEXT.format(fbo='1 (Bulk-Only)', vc='0 (keep the first configuration)')


def reg_text(vc, fbo, kind='REG_DWORD'):
    """REG.EXE QUERY /s of the USB class on XP: rdcuehci's EHCI and Windows'
    own UHCI companion; vc None: VendorConfig absent."""
    v = (lambda n: '0x%x' % n) if kind == 'REG_DWORD' else (lambda n: '%02X000000' % n)
    if vc is None:
        return reg_text(0, fbo, kind).replace('    RdcUsbVendorConfig\t%s\t%s\r\n' % (kind, v(0)), '')
    return ('\r\n! REG.EXE VERSION 3.0\r\n\r\n'
            'HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Control\\Class\\{36FC9E60-C465-11CF-8056-444553540000}\r\n'
            '    Class\tREG_SZ\tUSB\r\n\r\n'
            'HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Control\\Class\\{36FC9E60-C465-11CF-8056-444553540000}\\0000\r\n'
            '    DriverDesc\tREG_SZ\tIntel(r) 82801I USB Universal Host Controller - 2934\r\n\r\n'
            'HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Control\\Class\\{36FC9E60-C465-11CF-8056-444553540000}\\0003\r\n'
            '    DriverDesc\tREG_SZ\tUSB 2.0 Enhanced Host Controller (RDC)\r\n'
            '    RdcUsbVendorConfig\t%s\t%s\r\n'
            '    RdcUsbForceBulkOnly\t%s\t%s\r\n' % (kind, v(vc), kind, v(fbo)))


MW = ('\r\n! REG.EXE VERSION 3.0\r\n\r\nHKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\RdcUsb\r\n'
      '    RdcUsbVendorConfig\tREG_DWORD\t0x1\r\n    RdcUsbForceBulkOnly\tREG_DWORD\t0x0\r\n')
MW0 = MW.replace('RdcUsbVendorConfig\tREG_DWORD\t0x1', 'RdcUsbVendorConfig\tREG_DWORD\t0x0')
DENIED = '\r\nERROR: Access is denied.\r\n'
# RDCUDEV show of the EHCI: the "driver =" line, then its driver key heading
DRV = ('device PCI\\VEN_8086&DEV_293A&SUBSYS_11001AF4&REV_03\\3&13C0B0C5&0&EF\r\n'
       '  driver = {36FC9E60-C465-11CF-8056-444553540000}\\0003\r\n'
       '  driver key HKLM\\SYSTEM\\CurrentControlSet\\Control\\Class\\{36FC9E60-C465-11CF-8056-444553540000}\\0003:\r\n'
       'driver key [{36FC9E60-C465-11CF-8056-444553540000}\\0003]\r\n')
MWHEAD = 'HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\RdcUsb\r\n'


TREE_FOUR = TREE_ROWS_TEXT.format(fbo='0 (UAS where supported)', vc='0 (keep the first configuration)')


def tree_rec(one=TREE_ONE, two=TREE_TWO, three=TREE_ONE, four=TREE_FOUR, code=3, back=3, fb=3,
             shows=(0, 0, 0, 0), regs=None, mws=(MW, MW, MW, MW0, MW0), qcodes=None, drv=DRV):
    qcodes = qcodes or {}
    rec = good_rec()
    rec['tree'] = True
    lines = (rec['lines'][:4] +
             ['EH EXIT tree-show1 %d' % shows[0], 'EH EXIT tree-set %d' % code,
              'EH EXIT tree-show2 %d' % shows[1], 'EH EXIT tree-setback %d' % back,
              'EH EXIT tree-show3 %d' % shows[2], 'EH EXIT tree-show4 %d' % shows[3],
              'EH EXIT tree-setfb %d' % fb] +
             ['EH EXIT tree-%sq%d %d' % (q, k, qcodes.get((q, k), 0)) for k in range(1, 6) for q in ('reg', 'mw')] +
             rec['lines'][4:])
    with_lines(rec, lines)
    regs = regs or (reg_text(1, 0, 'REG_BINARY'), reg_text(0, 1), reg_text(1, 0), reg_text(None, 0),
                    reg_text(0, 0))
    logs = {'tree-set1': one, 'tree-set2': two, 'tree-set3': three, 'tree-set4': four}
    if drv is not None:
        logs['tree-drv'] = drv
    for k in range(5):
        logs['tree-reg%d' % (k + 1)] = regs[k]
        logs['tree-mw%d' % (k + 1)] = mws[k]
    return with_logs(rec, **logs)


class TreeSettings(unittest.TestCase):
    """Design record 0255: the Tree's rdcuehci tab on 2000 and XP."""

    def test_registry_passes_and_altered_copies_fail(self):
        res = E.evaluate(tree_rec())
        self.assertTrue(res['tree-registry']['ok'], res['tree-registry'])
        good = (reg_text(1, 0), reg_text(0, 1), reg_text(1, 0), reg_text(None, 0), reg_text(0, 0))

        def regs(k, text):
            out = list(good)
            out[k] = text
            return tuple(out)
        bad = (regs(1, reg_text(1, 0)), regs(2, reg_text(0, 1)), regs(0, reg_text(1, 1)),
               regs(1, reg_text(0, 1).replace('0003', '0004')),
               regs(1, reg_text(0, 1).replace('RdcUsbVendorConfig', 'X')), regs(0, ''),
               regs(1, reg_text(0, 1, 'REG_BINARY')), regs(2, reg_text(1, 0, 'REG_BINARY')),
               regs(3, reg_text(1, 0)), regs(4, reg_text(None, 0)), regs(4, reg_text(0, 0, 'REG_BINARY')),
               regs(1, reg_text(0, 1) + '\r\nERROR: Access is denied.\r\n'),
               # the override left in the key under another case, where the
               # fallback phase wants it absent; a name twice in two cases
               regs(3, reg_text(None, 0) + '    rdcusbvendorconfig\tREG_DWORD\t0x0\r\n'),
               regs(2, reg_text(1, 0) + '    RDCUSBVENDORCONFIG\tREG_DWORD\t0x1\r\n'),
               # a write to the UHCI companion's key as well
               regs(1, reg_text(0, 1).replace('Universal Host Controller - 2934\r\n',
                                              'Universal Host Controller - 2934\r\n    RdcUsbForceBulkOnly\tREG_DWORD\t0x1\r\n')),
               # the EHCI's key twice, a wrong reading first
               regs(1, reg_text(1, 0) + reg_text(0, 1).split('\r\n\r\n', 2)[2]))
        recs = [tree_rec(regs=r) for r in bad]
        recs += [tree_rec(mws=('', '', '', '', '')), tree_rec(mws=(DENIED,) * 5),
                 tree_rec(mws=(MW, MW, MW, MW, MW)), tree_rec(mws=(MW, MW0, MW, MW0, MW0)),
                 tree_rec(mws=(MW, MW + DENIED, MW, MW0, MW0)),
                 tree_rec(mws=(MW, MW.replace('HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\RdcUsb\r\n', ''), MW, MW0, MW0)),
                 tree_rec(qcodes={('mw', 2): 1}), tree_rec(qcodes={('reg', 5): 1})]
        # the machine-wide values under another key's heading, the RdcUsb
        # heading left empty; under a subkey's heading; the heading twice
        moved = MW.replace(MWHEAD, MWHEAD + '\r\nHKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Other\r\n')
        sub = MW.replace(MWHEAD, MWHEAD + '\r\nHKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\RdcUsb\\Enum\r\n')
        twice = MW + '\r\n' + MWHEAD
        recs += [tree_rec(mws=(moved, MW, MW, MW0, MW0)), tree_rec(mws=(MW, sub, MW, MW0, MW0)),
                 tree_rec(mws=(MW, MW, twice, MW0, MW0))]
        # the class key holding the values is not the EHCI's driver key
        recs += [tree_rec(drv=None), tree_rec(drv='  driver = (none)\r\n'),
                 tree_rec(drv=DRV.replace('\\0003\r\n', '\\0004\r\n'))]
        for rec in recs:
            self.assertFalse(E.evaluate(rec)['tree-registry']['ok'])
        for rec in (tree_rec(four=TREE_ONE), tree_rec(fb=1), tree_rec(shows=(0, 0, 0, 1)),
                    tree_rec(two=TREE_TWO.replace('  USB 2.0 and 1.1 (rdcuehci)\r\n',
                                                  '  USB 2.0 and 1.1 (rdcuehci)\r\n'
                                                  '    RdcUsbForceBulkOnly: 0 (UAS where supported); default 1 (Bulk-Only)\r\n'))):
            self.assertFalse(E.evaluate(rec)['tree-settings']['ok'])

    def test_listing_form(self):
        self.assertFalse(E.evaluate(tree_rec(three='garbage\r\n' + TREE_ONE))['tree-settings']['ok'])
        self.assertFalse(E.evaluate(tree_rec(three=TREE_ONE + '    junk\r\n'))['tree-settings']['ok'])
        self.assertFalse(E.evaluate(tree_rec(three=TREE_ONE + '    RdcUsbLogVerbosity: 1 (the\r\n'))['tree-settings']['ok'])
        self.assertFalse(E.evaluate(tree_rec(three=TREE_ONE[:-2]))['tree-settings']['ok'])
        self.assertNotEqual('', E.tree_list_faults('Settings\r\n    RdcUsbUsb3Hubs (advanced): 1; default 1\r\n'))
        self.assertEqual('', E.tree_list_faults(TREE_ONE))

    def test_wrapped_rows_are_joined(self):
        rows = E.tree_tab_rows(TREE_ONE)
        self.assertEqual(set(rows), set(E.TREE_ROWS))
        self.assertIn('choose the vendor-specific one', rows['RdcUsbVendorConfig'])
        self.assertEqual(rows['RdcUsbUsb3Hubs'], '1 (its SuperSpeed part too)')

    def test_passes(self):
        res = E.evaluate(tree_rec())
        self.assertTrue(res['tree-settings']['ok'], res['tree-settings'])
        self.assertEqual(E.verdict(res), 0)
        self.assertNotIn('tree-settings', E.evaluate(good_rec()))

    def test_altered_copies_fail(self):
        for rec in (tree_rec(one=''), tree_rec(two=TREE_ONE), tree_rec(code=1),
                    tree_rec(one=TREE_ONE.replace(TREE_IRQ_ROW, '')),
                    tree_rec(one=TREE_ONE.replace('USB 2.0 and 1.1 (rdcuehci)', 'USB (rdcuxhci)')),
                    tree_rec(one=TREE_TWO), tree_rec(three=TREE_TWO), tree_rec(back=1),
                    tree_rec(shows=(0, 1, 0, 0)), tree_rec(shows=(0, 0, 2, 0)),
                    tree_rec(two=TREE_TWO.replace('    RdcUsbUsb3Hubs (advanced)', '    RdcUsbUsb3HubsX (advanced)')),
                    tree_rec(one=TREE_ONE.replace('0 (UAS where supported)',
                                                  'absent (the driver uses 1 (Bulk-Only)) UAS where supported')),
                    tree_rec(one=TREE_ONE + '    RdcUsbLogVerbosity: 1 (the log); default 1 (the log)\r\n'),
                    # a controller's line contradicting its row
                    tree_rec(two=TREE_TWO.replace('    RdcUsbForceBulkOnly: 1 (Bulk-Only); default',
                                                  '    RdcUsbForceBulkOnly: 1 (Bulk-Only); default', 1)
                             .replace('    RdcUsbBulkOnlyOwnId', '      USB 2.0 Enhanced Host Controller (RDC): 0 (UAS where supported)\r\n    RdcUsbBulkOnlyOwnId', 1)),
                    # the right leading number, text saying another value is in force
                    tree_rec(four=TREE_FOUR.replace('0 (keep the first configuration)', '0 (the driver uses 1)')),
                    tree_rec(two=TREE_TWO.replace('1 (Bulk-Only)', '1 (UAS where supported)')),
                    tree_rec(two=TREE_TWO + '    RdcUsbDeviceIsolation (advanced): 0; default 0\r\n')):
            self.assertFalse(E.evaluate(rec)['tree-settings']['ok'])


class Scripts(unittest.TestCase):
    """The guest scripts carry the labels and paths the host and this
    evaluator read, and are ASCII (the repository's rule)."""

    def read(self, name, binary=False):
        with open(os.path.join(HERE, name), 'rb') as f:
            b = f.read()
        return b if binary else b.decode('ascii')

    def test_labels(self):
        t = self.read(os.path.join('guest', 'EHLEG.CMD'))
        for s in ('EH PHASE install', 'EH PHASE read', 'EH EXIT install-havedisk',
                  'EH PHASE failstart', 'EH END failstart', 'call :send ctrl-failstart',
                  'call :send ctrl-failstart-cleared', 'call :fsfault RFAIL.REG armed',
                  'call :fsfault RFAILOFF.REG disarmed', 'call :fsreport report-failstart',
                  'call :fsreport report-failstart-cleared', 'EH EXIT uas-havedisk', 'PKG\\RDCUAS.INF', 'uas-snap', 'EHUAS0001',
                  'EH CHECK kbd', 'EH CHECK stick-write', 'EH CHECK stick-read',
                  'EH LOG-BEGIN', 'EH LOG-END', 'EH END', 'EH POWEROFF', 'EH WANT kbd',
                  'PKG\\RDCUEHCI.INF', 'RDATA\\RAND.BIN', 'EHSTICK.BIN', 'USB\\RDCUEHCI_ROOT_HUB',
                  'EH EXIT tree-set ', 'tree-set1', 'tree-set2', 'tree-set3', 'EH EXIT tree-show3', 'tree-reg', 'tree-mw',
                  'tree-set4', 'EH EXIT tree-setfb', 'reg delete', 'call :treereg 5', 'call :send tree-drv', 'RdcUsbVendorConfig=0 ehci:RdcUsbForceBulkOnly=1'):
            self.assertIn(s, t)
        k = self.read(os.path.join('guest', 'EHKBD.CMD'))
        self.assertIn('KBD.ON', k)
        self.assertIn('EH KBD', k)

    def test_ascii_crlf(self):
        for f in ('ehci_eval.py', 'run_ehci.py', 'test_ehci_eval.py',
                  os.path.join('guest', 'EHLEG.CMD'), os.path.join('guest', 'EHKBD.CMD'),
                  os.path.join('guest', 'RFAIL.REG'), os.path.join('guest', 'RFAILOFF.REG'), 'README.md'):
            b = self.read(f, binary=True)
            self.assertTrue(all(c < 0x80 for c in b), f)
            self.assertEqual(b.count(b'\n'), b.count(b'\r\n'), f + ' has a line not ended CRLF')


class FailedStart(unittest.TestCase):
    VERSION = 0x00011300

    def dump(self, failed):
        show = good_show_ehci()
        words = [0x52465352, 1, 96, 2, self.VERSION]
        if failed:
            show = show.replace('0180000A, problem = 0 (started)', '01800402, problem = 10 (not started)')
            words += [14, 0xC0000001, 3, 0, 0xFEBF0000, 0, 0x400, 11, 0x93, 0x80000003, 1]
            words += [0x6568746F, 0x72]
        else:
            words += [0] * 9 + [0x80000000, 0, 0x61656C63, 0x00646572]
        words += [0] * 6
        return (show + '  driver key HKLM\\SYSTEM\\CurrentControlSet\\Control\\Class\\{USB}\\0001:\n'
                '    RdcUsbStartFailure = binary, 96 bytes: %s\n' % ' '.join('%08X' % w for w in words))

    def report(self, failed):
        return (
            'RDC USB Tree 0.1.19.0 - report\nMade by: /report\n\n'
            'USB host controllers (1)\n\nController 1 of 1: USB 2.0 Enhanced Host Controller (RDC)\n'
            '  Instance ID:   PCI\\VEN_8086&DEV_293A&SUBSYS_00000000\\3&11583659&0&EF\n'
            '  Problem code:  %d\n  Resources:     none allocated\n' % (10 if failed else 0)
            + ('  Start failure: another step of the start failed.\n'
               "  Detail:        the test build's RdcUsbQemuStartFailLate\n" if failed else '')
            + 'rdcuehci driver log\n'
            + ('  The log cannot be read while the controller is not started: on Windows 2000\n' if failed
               else '  Controller:  EHCI, PCI 8086:293A, running\n')
            + "\nSetup's log\n\nThe device tree\n\nUSB 2.0 Enhanced Host Controller (RDC)  (rdcuehci)"
            + ('  not started (Code 10)\n' if failed else '\n  Root hub - 6 ports\n')
            + '  Driver log (rdcuehci)\n    The driver log is in the USB host controllers part above.\n'
              '\nEnd of the report.\n'
        )

    def record(self, tree=True):
        def fault(value):
            return E.MW_KEY + '\n    RdcUsbQemuStartFailLate    REG_DWORD    0x%d\n' % value

        return {
            'fail_start': True, 'sfr_version': self.VERSION, 'tree': tree,
            'lines': ['EH EXIT install-havedisk 0', 'EH END'],
            'read_lines': ['EH END failstart', 'EH END', 'EH POWEROFF', 'EH EXIT report-failstart 0',
                           'EH EXIT report-failstart-cleared 0'],
            'read_boot': 'b2', 'shutdowns': {'b1': True, 'b2': True},
            'logs': {'failstart-armed': fault(1), 'failstart-disarmed': fault(0),
                     'ctrl-failstart': self.dump(True), 'ctrl-failstart-cleared': self.dump(False),
                     'report-failstart': self.report(True), 'report-failstart-cleared': self.report(False)},
        }

    def test_reading_with_and_without_tree(self):
        for tree in (False, True):
            rec = self.record(tree)
            if not tree:
                del rec['logs']['report-failstart']
                del rec['logs']['report-failstart-cleared']
            res = E.evaluate(rec)
            self.assertEqual(E.verdict(res), 0, E.summary(res))
            self.assertEqual('report-failstart' in res, tree)

    def test_altered_evidence_fails(self):
        for tag, check, old, new in (
            ('failstart-armed', 'failstart-armed', '0x1', '0x0'),
            ('failstart-disarmed', 'failstart-disarmed', '0x0', '0x1'),
            ('ctrl-failstart', 'failstart-code10', 'DEV_293A', 'DEV_2934'),
            ('ctrl-failstart', 'failstart-code10', 'problem = 10', 'problem = 22'),
            ('ctrl-failstart', 'failstart-record', '00000060 00000002', '00000060 00000001'),
            ('ctrl-failstart', 'failstart-record', '0000000E C0000001 00000003', '0000000E C0000001 00000004'),
            ('ctrl-failstart', 'failstart-record', '80000003', '00000003'),
            ('ctrl-failstart-cleared', 'failstart-restarted', 'problem = 0 (started)', 'problem = 10 (not started)'),
            ('ctrl-failstart-cleared', 'failstart-record-cleared', '61656C63 00646572', '6568746F 00000072'),
            ('report-failstart', 'report-failstart', 'Driver log (rdcuehci)', 'Driver log (rdcuxhci)'),
            ('report-failstart', 'report-failstart', 'RdcUsbQemuStartFailLate', 'RdcUsbAnotherFault'),
            ('report-failstart-cleared', 'report-failstart-cleared', 'Root hub', 'Other device'),
            ('report-failstart-cleared', 'report-failstart-cleared', 'End of the report.', ''),
        ):
            with self.subTest(tag=tag, old=old):
                rec = self.record()
                rec['logs'][tag] = rec['logs'][tag].replace(old, new)
                self.assertFalse(E.evaluate(rec)[check]['ok'])

    def test_report_exit_and_failed_start_end_are_required(self):
        rec = self.record()
        rec['read_lines'].remove('EH EXIT report-failstart 0')
        self.assertEqual(E.verdict(E.evaluate(rec)), 2)
        rec['read_lines'].remove('EH END failstart')
        self.assertEqual(E.verdict(E.evaluate(rec)), 1)


if __name__ == '__main__':
    unittest.main(verbosity=2)
