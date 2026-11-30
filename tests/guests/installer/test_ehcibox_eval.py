"""EHCI box checks over synthetic logs in the guest readers' formats."""
import copy
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest
from types import SimpleNamespace
from unittest.mock import Mock, call, patch

import ehcibox_eval as E

EHCI = r'PCI\VEN_8086&DEV_293A\E'
UHCI = ['PCI\\' + v + r'\U' for v in E.COMP]


def fixture(family='nt', refuse=False, alone=False):
    prefix = 'E0 ' if family == '9x' else 'R '
    lines, logs = [prefix + 'END'], {}
    readback = {n: True for n in ('RAND1.BIN', 'RAND2.BIN', 'RAND3.BIN')}
    ehci = EHCI.replace('293A', '24CD') if alone else EHCI

    def block(name, text):
        logs[name] = text
        lines.extend([prefix + 'LOG-BEGIN ' + name, prefix + 'LOG-END ' + name])

    def code(name, val=0):
        lines.append(prefix + 'EXIT %s %s' % (name, val))

    def node(depth, did, name, status='00000008', problem=0):
        return '%d | status=%s | problem=%s | %s | %s' % (depth, status, problem, did, name)

    def state(tag):
        own = not refuse and tag not in ('before', 'final')
        svc = 'rdcuehci' if own else ('usbehci' if refuse else '')
        disabled = tag == 'disabled'
        t = [node(0, ehci, 'EHCI', '00000000' if disabled or tag == 'before' else '00000008',
                  22 if disabled else (28 if tag == 'before' else 0))]
        if tag in ('devices', 'replugged', 'enabled', 'unticked'):
            t += [node(1, r'USB\ROOT_HUB20\R', 'root hub'), node(2, E.STICK, 'USB stick'), node(3, r'USBSTOR\DISK\S', 'disk')]
        if not alone:
            for i, u in enumerate(UHCI):
                t.append(node(0, u, 'UHCI'))
                if i == 0 and tag in ('devices', 'replugged', 'enabled', 'unticked'):
                    t += [node(1, r'USB\ROOT_HUB\U', 'root hub'),
                          node(2, r'HID\K', 'USB Keyboard'), node(2, r'HID\M', 'USB Mouse')]
        block('tree-' + tag, '\n'.join(t))
        code('tree-' + tag)
        bs = [(ehci, svc)] + ([] if alone else [(u, 'uhcd') for u in UHCI])
        if family == 'nt':
            text = ['service | existing | type 0x1 | start 0x3 | error 0x1 | image "existing.sys" | group  | deleteflag ',
                    'driverfile | existing.sys | 10 bytes',
                    r'oeminf | none (C:\WINDOWS\inf\oem*.inf, error 2)']
            ctrl = []
            status = t[0].split(' | ')[1].split('=')[1]
            problem = 22 if disabled else (28 if tag == 'before' and not refuse else 0)
            # rdcudev.c show/prop and snap_devices printf formats. snap's
            # filter omits these controllers unless their service is RDC.
            for did, driver in bs:
                ctrl += ['device ' + did,
                         '  status = %s, problem = %d%s' % (
                             status if did == ehci else '00000008', problem if did == ehci else 0,
                             ' (not started)' if did == ehci and status == '00000000' else ' (started)'),
                         '  service = ' + driver]
                if driver.startswith('rdcu'):
                    text.append('device | %s | present | status %s | problem %d | service %s | driver x | inf x | section x'
                                % (did, status, problem, driver))
            block('ctrl-' + tag, '\n'.join(ctrl))
            code('ctrl-' + tag)
            block('snap-' + tag, '\n'.join(text))
            code('snap-' + tag)
        else:
            enum, cls = ['REGEDIT4'], ['REGEDIT4']
            for i, (did, driver) in enumerate(bs):
                # REGEDIT /e emits the hardware-id parent, instance,
                # then LogConfig below it, as in the saved 98 SE exports.
                parent = 'HKEY_LOCAL_MACHINE\\Enum\\' + did.rsplit('\\', 1)[0]
                enum += ['[' + parent + ']', '', '[' + parent + '\\' + did.rsplit('\\', 1)[1] + ']' ]
                if driver:
                    enum.append('"Driver"="USB\\\\%04d"' % i)
                    cls += ['[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\USB\\%04d]' % i,
                            '"NTMPDriver"="%s.sys"' % driver]
                enum += ['[' + parent + '\\' + did.rsplit('\\', 1)[1] + '\\LogConfig]' ,
                         '"0000"=hex:00,04,00,00']
            # A class snapshot includes Windows' root hub class even with
            # the isolated controller unbound.
            cls += [r'[HKEY_LOCAL_MACHINE\System\CurrentControlSet\Services\Class\USB\9999]',
                    '"NTMPDriver"="usbhub.sys"']
            block('enum-' + tag, '\n'.join(enum))
            block('class-' + tag, '\n'.join(cls))
            block('files-' + tag, '--- inf\nUSB.INF\n--- drivers\nUHCD.SYS\n--- install folder\nabsent')

    def run(name, out, log, val=0):
        code(name, val)
        block('out-' + name, out)
        block('log-' + name, log)

    state('before')
    if refuse:
        run('list', E.NUSB_PLAN if family == '9x' else E.WINDOWS_PLAN,
            'stack: EHCI rule: NUSB\'s, box not offered;')
        run('refuse', E.NUSB if family == '9x' else E.WINDOWS, 'run stopped', 1)
        state('refused')
    else:
        run('list', E.FREE + '\n' + E.ACT, E.OFFER + ' family 1')
        inst = ('ehci: %s helper verdict 0, outcome 0' % ehci if family == '9x' else
                'ehci: %s from D:\\PKG\\nt-x86\\rdcuehci.inf: 1' % ehci)
        if not alone:
            inst += '\n' + E.BESIDE % ('uhcd', 'openhci')
        run('install', 'Installing the RDC EHCI driver', inst)
        for tag in ('boot', 'devices', 'unplugged', 'replugged', 'disabled', 'enabled', 'unticked', 'final'):
            state(tag)
        for n in ('disable', 'enable'):
            code(n)
            block('out-' + n, 'done')
        run('noehci', E.UNTICK, E.UNTICK_LOG, 1)
        run('uninstall', 'done', 'uninstalled')
        for name in ('stick-hs', 'stick-replug', 'stick-enabled'):
            for op in ('read', 'write'):
                lines.append(prefix + 'CHECK ' + name + '-' + op + ' PASS')
        if not alone:
            lines.append(prefix + 'CHECK kbd PASS seen')
    return lines, logs, family, refuse, alone, readback


class Checks(unittest.TestCase):
    mutations = 0

    def test_uninstall_final_attempt_gates_cleanup(self):
        for family, prefix in (('nt', 'R '), ('9x', 'E0 ')):
            for first, retry, scheduled, exit_ok, final_ok in (
                    ('3', None, False, True, True),
                    ('4', None, False, False, None),
                    ('1', None, False, False, None),
                    ('4', None, True, None, None),
                    ('4', '4', True, False, None),
                    ('4', '0', True, True, True),
                    ('4', '3', True, True, True),
                    ('1', '0', True, True, None)):
                with self.subTest(family=family, first=first, retry=retry, scheduled=scheduled):
                    args = fixture(family)
                    lines, logs = args[:2]
                    lines[lines.index(prefix + 'EXIT uninstall 0')] = prefix + 'EXIT uninstall ' + first
                    if scheduled:
                        lines.append(prefix + 'NOTE uninstall-retry')
                    if retry is not None:
                        lines.append(prefix + 'EXIT uninstall-retry ' + retry)
                        for name in ('out-uninstall-retry', 'log-uninstall-retry'):
                            logs[name] = 'retry evidence'
                            lines.extend([prefix + 'LOG-BEGIN ' + name, prefix + 'LOG-END ' + name])
                    cs = {name: (ok, detail) for name, ok, detail in E.checks(*args)}
                    self.assertEqual(cs['exit-uninstall'], (exit_ok, retry or ('' if scheduled else first)))
                    self.assertIs(cs['binding-final'][0], final_ok)
                    self.assertIs(cs['uninstall-clean'][0], final_ok)
                    self.assertIs(cs['inventory-final'][0], final_ok)
                    if scheduled:
                        self.assertEqual(cs['exit-uninstall-first'], (first == '4', first))
                    if retry is not None:
                        self.assertTrue(cs['log-out-uninstall-retry'][0])
                        self.assertTrue(cs['log-log-uninstall-retry'][0])
                    self.assertTrue(cs['log-out-uninstall'][0])

    def test_uninstall_duplicate_final_exit_cannot_pass(self):
        args = fixture()
        args[0].append('R EXIT uninstall 0')
        cs = {name: ok for name, ok, _ in E.checks(*args)}
        self.assertFalse(cs['exit-uninstall'])
        self.assertIsNone(cs['binding-final'])

    def passes(self, args):
        cs = E.checks(*args)
        self.assertEqual(E.verdict(cs), ('PASS', []), E.verdict(cs))
        self.assertEqual(E.exit_status(cs), 0)

    def fails(self, args):
        self.assertNotEqual(E.exit_status(E.checks(*args)), 0)
        type(self).mutations += 1

    def cases(self):
        for family in ('nt', '9x'):
            for refuse in (False, True):
                for alone in (False, True):
                    yield fixture(family, refuse, alone)

    def test_reader_binding_forms(self):
        for refuse in (False, True):
            args = fixture('nt', refuse=refuse)
            # The snap filter in rdcudev.c cannot supply the before state.
            self.assertNotIn('device |', args[1]['snap-before'])
            self.assertIn('  service = ' + ('usbehci' if refuse else '') + '\n',
                          args[1]['ctrl-before'])
            b = E.bindings(args[1], 'before', 'nt')
            self.assertEqual(b[EHCI.upper()], 'usbehci' if refuse else '')
            self.assertEqual(len(E.selected(b, E.COMP)), 3)
            self.passes(args)
            bad = copy.deepcopy(args)
            bad[1]['ctrl-before'] = bad[1]['ctrl-before'].replace('  service = ', '  unread = ', 1)
            self.fails(bad)
        for tag, driver in (('before', ''), ('boot', 'rdcuehci'), ('final', '')):
            args = fixture('9x')
            b = E.bindings(args[1], tag, '9x')
            self.assertEqual(len(E.selected(b, E.CTRL)), 1)
            self.assertEqual(list(E.selected(b, E.CTRL).values()), [driver])
            self.assertEqual(len(b), 4)
            self.assertFalse(any(k.endswith('LOGCONFIG') for k in b))
            self.passes(args)

    def test_baselines(self):
        for args in self.cases():
            with self.subTest(mode=args[2:5]):
                self.passes(args)

    def test_every_block_and_boundary_removed(self):
        for args in self.cases():
            for key in args[1]:
                bad = copy.deepcopy(args)
                del bad[1][key]
                self.fails(bad)
                for word in ('LOG-BEGIN ', 'LOG-END '):
                    bad = copy.deepcopy(args)
                    bad[0][:] = [l for l in bad[0] if l != ('E0 ' if args[2] == '9x' else 'R ') + word + key]
                    self.fails(bad)
                bad = copy.deepcopy(args)
                bad[1][key] = ''
                self.fails(bad)

    def test_each_exit_and_check_removed_or_contrary(self):
        for args in self.cases():
            for i, line in enumerate(args[0]):
                if ' EXIT ' not in line and ' CHECK ' not in line and not line.endswith(' END'):
                    continue
                if ' CHECK stick-' in line and ' CHECK stick-hs-read ' not in line:
                    continue
                bad = copy.deepcopy(args)
                del bad[0][i]
                self.fails(bad)
                bad = copy.deepcopy(args)
                bad[0][i] = line.replace(' PASS', ' FAIL') if ' CHECK ' in line else line.rsplit(' ', 1)[0] + ' 9'
                self.fails(bad)

    def test_required_wording_removed_and_bad_success(self):
        for args in self.cases():
            targets = [('out-list', E.NUSB_PLAN if args[2] == '9x' else E.WINDOWS_PLAN),
                       ('log-list', 'box not offered;')] if args[3] else [
                           ('out-list', E.FREE), ('out-list', E.ACT), ('log-list', E.OFFER),
                           ('out-noehci', E.UNTICK), ('log-noehci', E.UNTICK_LOG)]
            for key, word in targets:
                bad = copy.deepcopy(args)
                bad[1][key] = bad[1][key].replace(word, 'contrary')
                self.fails(bad)
            if args[3]:
                bad = copy.deepcopy(args)
                bad[1]['out-refuse'] = 'something refused'
                self.fails(bad)
            else:
                for word in ('rdcuehci.inf: 1', 'outcome 0'):
                    if word in args[1]['log-install']:
                        bad = copy.deepcopy(args)
                        bad[1]['log-install'] = bad[1]['log-install'].replace(word, word[:-1] + '9')
                        self.fails(bad)
                if not args[4]:
                    bad = copy.deepcopy(args)
                    bad[1]['log-install'] = bad[1]['log-install'].replace('uhcd, openhci', 'other, other')
                    self.fails(bad)

    def test_bindings_topology_status_and_readback(self):
        for args in self.cases():
            for key, text in args[1].items():
                if key.startswith(('ctrl-', 'class-')):
                    for old, new in (('rdcuehci', 'other'), ('uhcd', 'rdcuehci'), ('usbehci', 'rdcuehci')):
                        if old in text:
                            bad = copy.deepcopy(args)
                            bad[1][key] = text.replace(old, new)
                            self.fails(bad)
                if key.startswith('tree-'):
                    # Every controller node is required, including final
                    # and unbound states: removing one cannot mean absent.
                    for i, line in enumerate(text.splitlines()):
                        if 'PCI\\' in line:
                            bad = copy.deepcopy(args)
                            bad[1][key] = '\n'.join(text.splitlines()[:i] + text.splitlines()[i + 1:])
                            self.fails(bad)
                    if 'Keyboard' in text:
                        for word in ('Keyboard', 'Mouse', E.STICK):
                            bad = copy.deepcopy(args)
                            bad[1][key] = text.replace(word, 'unknown')
                            # unticked does not ask for device operation.
                            if key != 'tree-unticked':
                                self.fails(bad)
                    if key in ('tree-devices', 'tree-enabled', 'tree-replugged'):
                        bad = copy.deepcopy(args)
                        bad[1][key] = text.replace('problem=0', 'problem=10')
                        self.fails(bad)
                        bad = copy.deepcopy(args)
                        bad[1][key] = text.replace('2 | status=', '0 | status=')
                        self.fails(bad)
            if not args[3]:
                for n in args[5]:
                    for value in (None, False):
                        bad = copy.deepcopy(args)
                        bad[5][n] = value
                        self.passes(bad)
                bad = copy.deepcopy(args)
                bad[1]['tree-unplugged'] += '\n0 | status=00000008 | problem=0 | ' + E.STICK + ' | stick'
                self.fails(bad)
                bad = copy.deepcopy(args)
                bad[1]['tree-disabled'] = bad[1]['tree-disabled'].replace('problem=22', 'problem=0')
                self.fails(bad)

    def test_refusal_staging_and_duplicate(self):
        for args in self.cases():
            bad = copy.deepcopy(args)
            key = 'out-refuse' if args[3] else 'out-install'
            bad[1][key + '#2'] = 'contrary'
            self.fails(bad)
            if args[3]:
                for key in (('snap-refused',) if args[2] == 'nt' else ('enum-refused', 'class-refused', 'files-refused')):
                    bad = copy.deepcopy(args)
                    bad[1][key] += '\nnew staged data'
                    self.fails(bad)

    def test_xp_companion_names(self):
        args = fixture('nt')
        args[1].update({k: v.replace('uhcd', 'usbuhci').replace('openhci', 'usbohci') for k, v in args[1].items()})
        self.passes(args)

    def test_saved_serial_cli(self):
        import contextlib
        import io
        for args in self.cases():
            with tempfile.TemporaryDirectory() as tmp:
                d = Path(tmp)
                prefix = 'E0 ' if args[2] == '9x' else 'R '
                serial = []
                for line in args[0]:
                    serial.append(line)
                    if line.startswith(prefix + 'LOG-BEGIN '):
                        serial.append(args[1][line.split(' ', 2)[2]])
                (d / 'serial-b1.log').write_text('\n'.join(serial), encoding='ascii')
                record = dict(boots=['b1'], rand_sha256='hash',
                              stick_readback_sha256={k: 'hash' for k in args[5]})
                (d / 'result.json').write_text(json.dumps(record), encoding='ascii')
                argv = ['ehcibox_eval.py', '--reading', tmp, '--family', args[2]]
                if args[3]:
                    argv += ['--ehci-refuse']
                if args[4]:
                    argv += ['--ehci-alone']
                with patch.object(sys, 'argv', argv), contextlib.redirect_stdout(io.StringIO()):
                    self.assertEqual(E.main(), 0)
                saved = json.loads((d / 'result.json').read_text())
                self.assertEqual(saved['ehcibox_verdict'], 'PASS')
                self.assertTrue(saved['ehcibox_checks'])

    def test_exit_codes(self):
        self.assertEqual(E.verdict([]), ('NOT READ', []))
        self.assertEqual(E.exit_status([]), 1)
        args = fixture()
        cs = E.checks(*args)
        self.assertEqual(E.exit_status(cs), 0)
        args[0].remove('R END')
        incomplete = E.checks(*args)
        self.assertEqual(E.exit_status(incomplete), 1)
        self.assertEqual(E.verdict(incomplete), ('FAIL', ['end']))
        args[0].append('R END')
        args[0][:] = [l for l in args[0] if 'CHECK stick-hs-read ' not in l]
        self.assertEqual(E.exit_status(E.checks(*args)), 2)

    @classmethod
    def tearDownClass(cls):
        print('EHCI evaluator rejected %d removed or contrary readings' % cls.mutations)


class SavedReadings(unittest.TestCase):
    def saved(self, name):
        return json.loads((Path(__file__).parent / 'fixtures/ehcibox' / name).read_text())

    def test_nusb_present_controllers(self):
        f = self.saved('nusb-present.json')
        b = E.bindings(f['logs'], f['tag'], '9x')
        self.assertEqual(len(E.selected(b, E.CTRL)), 1)
        self.assertEqual(len(E.selected(b, E.COMP)), 3)
        self.assertIn('DEV_24CD', f['logs']['enum-before'])
        self.assertFalse(any('DEV_24CD' in k for k in b))
        nodes = E.tree(f['logs']['tree-before'])
        self.assertEqual(sum(E.controller(n['id'], E.COMP) for n in nodes), 3)
        self.assertEqual(sum(any(i in n['id'] for i in E.COMP) for n in nodes), 6)
        args = fixture('9x', refuse=True)
        for tag in ('before', 'refused'):
            for k, v in f['logs'].items():
                args[1][k.replace('-before', '-' + tag)] = v
        self.assertEqual(E.verdict(E.checks(*args)), ('PASS', []))
        # A genuinely present second controller must still be rejected.
        args[1]['tree-before'] += '\n2 | status=00000008 | problem=0 | PCI\\VEN_8086&DEV_24CD\\EXTRA | EHCI'
        cs = dict((n, ok) for n, ok, _ in E.checks(*args))
        self.assertFalse(cs['ehci-present-before'])
        for did in (r'USB\ROOT_HUB\PCI&VEN_8086&DEV_293A',
                    r'PCI\VEN_8086&DEV_293AA\X', r'PCI\OTHER\VEN_8086&DEV_293A'):
            self.assertFalse(E.controller(did, E.CTRL))

    def test_no_storage_is_unread_and_separate(self):
        f = self.saved('98se-no-storage.json')
        self.assertTrue(E.no_storage(f['logs'], '9x'))
        args = fixture('9x')
        live = E.bindings(f['logs'], 'devices', '9x')
        replacements = [(EHCI, next(k for k in live if E.controller(k, E.CTRL)))]
        replacements += [(u, next(k for k in live if E.controller(k, (i,)))) for u, i in zip(UHCI, E.COMP)]
        for key in args[1]:
            for old, new in replacements:
                args[1][key] = args[1][key].replace(old, new)
        for tag in ('devices', 'replugged', 'enabled'):
            for kind in ('tree', 'enum', 'class'):
                args[1][kind + '-' + tag] = f['logs'][kind + '-devices']
        args[1]['files-devices'] = f['logs']['files-devices']
        args[0][:] = [l for l in args[0] if ' CHECK stick-' not in l]
        args[0].extend(f['lines'])
        args[5].clear()
        cs = E.checks(*args)
        self.assertEqual(E.verdict(cs)[0], 'NOT READ', E.verdict(cs))
        self.assertTrue(all(ok is True for n, ok, _ in cs if n.startswith(('ehci-', 'companions-'))))
        self.assertEqual(next(c[2] for c in cs if c[0] == 'stick-hs-read'),
                         'stick not read: no storage driver')
        # A carried front end with a failing stick remains a failed reading.
        args[1]['files-devices'] += '\nrdcumsc.sys'
        self.assertEqual(E.verdict(E.checks(*args))[0], 'FAIL')
        self.assertFalse(E.no_storage(f['logs'], 'nt'))
        good = fixture()
        good[5].clear()
        good[0][:] = [l.replace(' PASS', ' FAIL') if 'CHECK stick-' in l and 'stick-hs-read ' not in l else l
                      for l in good[0]]
        self.assertEqual(E.verdict(E.checks(*good)), ('PASS', []))
        self.assertTrue(any(ok is False for _, ok, _ in E.storage_checks(good[0], good[5])))

    def test_acting_profiles_and_other_modes(self):
        import inst_run as I
        saved = self.saved('setup-stops.json')
        for f in saved[:2]:
            self.assertFalse(any(' SETUP OK' in l for l in f['serial']))
            self.assertTrue(any('stopped:' in l for l in f['lines']))
            for acting, refuse in ((True, False), (False, True), (False, False)):
                a = SimpleNamespace(guest=f['guest'], ehci_box=acting, ehci_refuse=refuse,
                                    elevate=None, name=None, work='unused', port=1234, qemu='qemu')
                r = I.Install(a)
                expected = I.run_ehci.PROFILES[a.guest] if acting else I.run_rdcu.PROFILES[a.guest]
                self.assertEqual(r.p['hw'], expected['hw'])
                if acting and a.guest == 'xp':
                    self.assertEqual(f['hw'][f['hw'].index('-smp') + 1], '2')
                    self.assertEqual(r.p['hw'][r.p['hw'].index('-smp') + 1], '1')
                if acting and a.guest == '2000':
                    self.assertIn('pc,acpi=off', r.p['hw'])
                    self.assertIn('512', r.p['hw'])

    def test_failed_setup_retries_are_bounded(self):
        import inst_run as I
        for f in self.saved('setup-stops.json')[:2]:
            r = I.Install.__new__(I.Install)
            r.a = SimpleNamespace(ehci_box=True, guest=f['guest'], starts=16)
            r.note = lambda text: None
            with patch.object(r, 'ehci_setup_start', side_effect=[False] * 15 + [True]) as attempt:
                r.setup_boot()
                self.assertEqual(attempt.call_count, 16)
                self.assertEqual(attempt.call_args.args, ('setupp',))
            with patch.object(r, 'ehci_setup_start', return_value=False) as attempt:
                with self.assertRaisesRegex(RuntimeError, 'exhausted'):
                    r.setup_boot()
                self.assertEqual(attempt.call_count, 16)
        r.a.ehci_box = False
        with patch.object(I.run_rdcu.Reading, 'setup_boot') as ordinary:
            r.setup_boot()
            ordinary.assert_called_once()

    def test_setup_needs_its_own_ok_block(self):
        import inst_run as I
        for marker in ('R SETUP OK stale', 'R SETUP OK'):
            r = I.Install.__new__(I.Install)
            r.a = SimpleNamespace(guest='xp')
            r.dir, r.qmp, r.layout, r.shots = 'unused', 1234, 'qwerty', 'unused'
            r.note = lambda text: None
            proc = SimpleNamespace(poll=lambda: None)
            w = SimpleNamespace(cancel_fnh=lambda: 'no wizard open')
            clock = [0]
            def sleep(n):
                clock[0] += n
            with patch.object(r, 'start', return_value=proc), patch.object(r, 'wait_desktop', return_value=True), \
                 patch.object(r, 'run_box'), patch.object(r, 'shot'), patch.object(r, 'wait_off', return_value=True), \
                 patch.object(I.run_rdcu.screens, 'Watcher', return_value=w), \
                 patch.object(I.q, 'stop_qemu'), \
                 patch.object(I.q, 'serial_lines', return_value=[marker]) as serial, \
                 patch.object(I.time, 'time', side_effect=lambda: clock[0]), \
                 patch.object(I.time, 'sleep', side_effect=sleep):
                self.assertEqual(r.ehci_setup_start('setupb'), marker == 'R SETUP OK')
                self.assertTrue(all(c.args[0].endswith('serial-setupb.log') for c in serial.call_args_list))

    def test_acting_setup_types_with_the_layout_that_completes_on_com1(self):
        import inst_run as I
        for guest, keyboard, expected_layouts in (
            ('xp', 'qwerty', ['qwerty', 'qwerty']),
            ('xp', 'dvorak', ['qwerty'] * 3 + ['dvorak'] * 2),
            ('2000', 'qwerty', ['dvorak'] * 3 + ['qwerty'] * 2),
        ):
            with self.subTest(guest=guest, keyboard=keyboard):
                r = I.Install.__new__(I.Install)
                r.a = SimpleNamespace(guest=guest)
                r.p = I.run_ehci.PROFILES[guest]
                r.dir, r.qmp, r.layout, r.shots = 'unused', 1234, r.p['layout'], 'unused'
                r.note = lambda text: None
                proc = SimpleNamespace(poll=lambda: None)
                clock, serial, commands, chords = [0], [], [], []

                def sleep(n):
                    clock[0] += n

                def chord(port, keys, layout='qwerty'):
                    if keys == 'meta_l-r':
                        chords.append(I.q.chord_qcodes(keys, layout))

                def type_text(port, command, layout):
                    commands.append((command, layout))
                    if command == r'E:\RSETUP.CMD E' and layout == keyboard:
                        serial.append('R SETUP OK')

                with patch.object(r, 'start', return_value=proc), \
                     patch.object(r, 'wait_desktop', return_value=True), \
                     patch.object(I.run_rdcu.screens, 'Watcher'), patch.object(r, 'shot'), \
                     patch.object(r, 'wait_off', return_value=True) as off, patch.object(I.q, 'stop_qemu'), \
                     patch.object(I.q, 'serial_lines', return_value=serial), \
                     patch.object(I.q, 'send_chord', side_effect=chord), \
                     patch.object(I.q, 'send_text', side_effect=type_text), \
                     patch.object(I.time, 'time', side_effect=lambda: clock[0]), \
                     patch.object(I.time, 'sleep', side_effect=sleep):
                    self.assertTrue(r.ehci_setup_start('setupb'))
                    off.assert_called_once_with(proc)

                expected = [(r'%s:\RSETUP.CMD %s' % (letter, letter), layout)
                            for letter, layout in zip('DEFDE', expected_layouts)]
                if guest == 'xp':
                    expected.append(('shutdown -s -f -t 0', keyboard))
                self.assertEqual(commands, expected)
                self.assertEqual(chords, [['meta_l', 'r' if layout == 'qwerty' else 'o']
                                          for _, layout in expected])
                self.assertEqual(r.layout, keyboard)

    def test_live_setup_fail_stops_the_letter_search(self):
        import inst_run as I
        r = I.Install.__new__(I.Install)
        r.a = SimpleNamespace(guest='xp')
        r.dir, r.qmp, r.layout, r.shots = 'unused', 1234, 'qwerty', 'unused'
        r.note = lambda text: None
        proc = SimpleNamespace(poll=lambda: None)
        with patch.object(r, 'start', return_value=proc), \
             patch.object(r, 'wait_desktop', return_value=True), \
             patch.object(I.run_rdcu.screens, 'Watcher'), patch.object(r, 'shot'), \
             patch.object(r, 'run_box') as run, \
             patch.object(I.q, 'serial_lines', return_value=['R SETUP FAIL']), \
             patch.object(I.time, 'sleep', side_effect=AssertionError('waited after FAIL')), \
             patch.object(I.q, 'stop_qemu') as stop:
            with self.assertRaisesRegex(RuntimeError, 'setupb: RSETUP reported FAIL on D:'):
                r.ehci_setup_start('setupb')
            run.assert_called_once_with(r'D:\RSETUP.CMD D')
            stop.assert_called_once_with(proc, r.qmp)

    def test_setup_retries_qmp_errors_only_if_qemu_exits(self):
        import inst_run as I
        for error, exit_polls, retries in (
            (I.q.QmpError('connection closed'), [1], True),
            (ConnectionRefusedError('connection refused'), [None, 1], True),
            (ConnectionRefusedError('connection refused'), [None] * 16, False),
        ):
            with self.subTest(error=error, exit_polls=exit_polls):
                r = I.Install.__new__(I.Install)
                r.a = SimpleNamespace(guest='2000')
                r.p = I.run_ehci.PROFILES['2000']
                r.dir, r.qmp, r.layout, r.shots = 'unused', 1234, r.p['layout'], 'unused'
                r.note = lambda text: None
                proc = SimpleNamespace(poll=Mock(side_effect=[None] + exit_polls))

                with patch.object(r, 'start', return_value=proc), \
                     patch.object(r, 'wait_desktop', return_value=True), \
                     patch.object(I.run_rdcu.screens, 'Watcher'), patch.object(r, 'shot'), \
                     patch.object(r, 'run_box', side_effect=error) as run, \
                     patch.object(I.time, 'sleep') as sleep, \
                     patch.object(I.q, 'stop_qemu') as stop:
                    if retries:
                        self.assertFalse(r.ehci_setup_start('setupb'))
                    else:
                        with self.assertRaises(ConnectionRefusedError) as raised:
                            r.ehci_setup_start('setupb')
                        self.assertIs(raised.exception, error)
                    self.assertEqual(sleep.call_count, len(exit_polls) - 1)
                    run.assert_called_once_with(r'D:\RSETUP.CMD D')
                    stop.assert_called_once_with(proc, r.qmp)

    def test_dead_setup_never_uses_qmp(self):
        import inst_run as I
        r = I.Install.__new__(I.Install)
        r.a = SimpleNamespace(guest='2000')
        r.dir, r.qmp = 'unused', 1234
        proc = SimpleNamespace(poll=lambda: 0)
        with patch.object(r, 'start', return_value=proc), patch.object(r, 'wait_desktop', return_value=False), \
             patch.object(r, 'run_box') as run, patch.object(I.q, 'stop_qemu') as stop:
            self.assertFalse(r.ehci_setup_start('setupb'))
            run.assert_not_called()
            stop.assert_called_once()

    def test_me_setup_declines_recorded_restart(self):
        import ehcibox_9x as N
        M = N.run_matrix
        # The two standalone rigs each have a module named screens.
        import importlib.util
        spec = importlib.util.spec_from_file_location('ehci_test_screens', Path(__file__).parents[1] / 'screens.py')
        scr = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(scr)
        f = self.saved('me-restart.json')
        screen = SimpleNamespace(w=f['size'][0], h=f['size'][1])
        # These are the measured classifier inputs from the kept screen.
        with patch.object(scr, 'titlebar', return_value=f['titlebar']), \
             patch.object(scr, 'face_share', return_value=f['face_share']), \
             patch.object(scr, 'white_field', return_value=f['white_field']):
            self.assertEqual(scr.dialog98(screen), 'box')
        r = N.Ehci9x.__new__(N.Ehci9x)
        r.a = SimpleNamespace(guest='me', cdrom='windows.iso')
        r.p = dict(family='9x')
        r.dir, r.shots, r.qmp, r.layout = 'unused', 'unused', 1234, 'qwerty'
        r.note = lambda text: None
        elapsed = 0
        lines = []
        proc = Mock()
        proc.poll.return_value = None
        screen.digest = lambda: 'restart box'
        desktop = SimpleNamespace(w=screen.w, h=screen.h, px=lambda x, y: (255, 255, 255))

        def sleep(seconds):
            nonlocal elapsed
            elapsed += seconds

        def run_box(command):
            if command == r'D:\E0SETUP.BAT D':
                lines.append('E0 SETUP OK 9x')

        def wait_off(process, seconds):
            self.assertIs(process, proc)
            proc.poll.return_value = 0
            return True

        # Exercise the watcher with the recorded dialog, then show a
        # desktop and acknowledge the poller only after it is started.
        with patch.object(M.run_e0, 'screens', scr), patch.object(r, 'start', return_value=proc), \
                patch.object(r, 'copy_dirs', return_value=[]), patch.object(r, 'shot'), \
                patch.object(r, 'run_box', side_effect=run_box) as run, \
                patch.object(r, 'wait_off', side_effect=wait_off), \
                patch.object(scr, 'blue_message', return_value=False), \
                patch.object(scr, 'dialog98', side_effect=lambda image, **opts: f['dialog'] if image is screen else 'other'), \
                patch.object(M, 'desktop_up', return_value=True), \
                patch.object(scr.q, 'write_png'), patch.object(scr.q, 'send_chord') as key, \
                patch.object(M.q, 'grab', side_effect=lambda *args: desktop if key.called else screen), \
                patch.object(M.q, 'serial_lines', side_effect=lambda *args, **opts: list(lines)), \
                patch.object(M.q, 'stop_qemu'), patch.object(M.time, 'monotonic', side_effect=lambda: elapsed), \
                patch.object(M.time, 'sleep', side_effect=sleep):
            r.setup_boot()
        key.assert_called_once_with(r.qmp, 'alt-n', r.layout)
        self.assertEqual(run.call_args_list, [call(r'D:\E0SETUP.BAT D'), call('rundll32.exe shell32.dll,SHExitWindowsEx 5')])



class RigChecks(unittest.TestCase):
    def test_2000_logon_key_is_sent_once_on_each_acting_start(self):
        import inst_run as I
        r = I.Install.__new__(I.Install)
        r.a = SimpleNamespace(ehci_box=True, guest='2000', ehci_first_boot_only=False)
        r.qmp, r.dir = 1234, 'unused'
        watcher = Mock()
        watcher.cancel_fnh.return_value = 'no wizard'
        watcher.look.return_value = False
        with patch.object(I.run_rdcu.Reading, 'start'), patch.object(r, 'note'), \
             patch.object(r, 'enter_logon') as enter, patch.object(I.q, 'settled') as settled:
            for n, tag in enumerate(('b1', 'b2', 'b3'), 1):
                r.start(tag)
                settled.reset_mock()
                settled.return_value = True
                watcher.fnh = True

                def look():
                    self.assertFalse(watcher.fnh)
                    return False

                watcher.look.side_effect = look
                r.before_poller(watcher, tag, 119)
                watcher.look.side_effect = None
                settled.assert_not_called()
                self.assertEqual(enter.call_count, n - 1)
                watcher.look.return_value = True
                r.before_poller(watcher, tag, 120)
                settled.assert_not_called()
                self.assertEqual(enter.call_count, n - 1)
                watcher.look.return_value = False
                settled.return_value = False
                r.before_poller(watcher, tag, 120)
                self.assertEqual(enter.call_count, n - 1)
                settled.return_value = True
                r.before_poller(watcher, tag, 120)
                settled.assert_called_with(r.qmp, str(Path(r.dir) / 'g.ppm'), 8)
                r.before_poller(watcher, tag, 140)
                self.assertEqual(enter.call_count, n)
            self.assertEqual([c.args[0] for c in enter.call_args_list], ['b1', 'b2', 'b3'])

    def test_2000_setup_wait_sleeps_and_retries_a_msgina_restart(self):
        import inst_run as I
        for restart in (True, False):
            with self.subTest(restart=restart):
                r = I.Install.__new__(I.Install)
                r.a = SimpleNamespace(ehci_box=True, guest='2000')
                r.qmp, r.dir, r.boots = 1234, 'unused', ['setup']
                clock = [0]
                exit_at = [float('inf')]
                proc = SimpleNamespace(poll=lambda: 0 if clock[0] >= exit_at[0] else None)
                screen = object()

                def sleep(seconds):
                    clock[0] += seconds

                def send(port, key):
                    self.assertEqual((port, key), (r.qmp, 'ret'))
                    if restart:
                        exit_at[0] = clock[0] + 12

                with patch.object(I.run_ehci.time, 'monotonic', side_effect=lambda: clock[0]), \
                     patch.object(I.run_ehci.time, 'sleep', side_effect=sleep) as delay, \
                     patch.object(r, 'shot', return_value=screen) as shot, patch.object(r, 'note') as note, \
                     patch.object(I, 'msgina_failure', return_value=restart) as detect, \
                     patch.object(I.q, 'send_chord', side_effect=send) as chord, \
                     patch.object(I.q, 'settled', return_value=True) as settled:
                    self.assertEqual(r.wait_desktop(proc, 6, 20), not restart)
                self.assertEqual(delay.call_args_list[:3], [call(2)] * 3)
                detect.assert_called_once_with(screen)
                chord.assert_called_once()
                self.assertEqual(settled.call_count, 1 if restart else 2)
                self.assertEqual([c.args[0] for c in shot.call_args_list],
                                 ['desktop-1-logon'] if restart else ['desktop-1-logon', 'desktop-1-desktop'])
                if restart:
                    self.assertIn('msgina.dll failed to load', note.call_args.args[0])

    def test_xp_acting_start_never_sends_2000_logon_key(self):
        import inst_run as I
        r = I.Install.__new__(I.Install)
        r.a = SimpleNamespace(ehci_box=True, guest='xp')
        r.logon_sent = False
        watcher = Mock()
        watcher.look.return_value = False
        watcher.cancel_fnh.return_value = 'no wizard'
        with patch.object(r, 'note'), patch.object(r, 'enter_logon') as enter, \
             patch.object(I.q, 'settled') as settled:
            r.before_poller(watcher, 'b1', 120)
        settled.assert_not_called()
        enter.assert_not_called()
        watcher.cancel_fnh.assert_called_once_with(2)

    def test_xp_short_leg_stops_after_the_start_following_install(self):
        import inst_run as I
        r = I.Install.__new__(I.Install)
        r.a = SimpleNamespace(ehci_first_boot_only=True)
        with patch.object(I.run_rdcu.Reading, 'start'), patch.object(r, 'all_lines', return_value=[]) as lines:
            for tag in ('b1', 'b2'):
                r.start(tag)
                self.assertFalse(r.stop_after_boot())
            lines.return_value = ['R PHASE 1 ehci-install', 'R NOTE ehci-install-started']
            r.start('b3')
            self.assertTrue(r.stop_after_boot())

    def test_xp_short_leg_reads_only_the_post_install_start(self):
        import inst_run as I
        r = I.Install.__new__(I.Install)
        r.first_post_install = True
        r.boots = ['b1', 'b2']
        evidence = ['R PHASE 2 ehci-devices', 'R EXIT ctrl-boot 0', 'R LOG-BEGIN ctrl-boot',
                    'R LOG-END ctrl-boot', 'R NOTE ehci-first-boot', 'R END']
        with tempfile.TemporaryDirectory() as d:
            r.dir = d
            boot = Path(d) / 'serial-b2.log'
            # Setup may restart the guest before RDCUINST prints its exit.
            boot.write_text('\n'.join(evidence) + '\n', encoding='ascii')
            self.assertEqual(r.first_boot_evidence(evidence), (True, None))
            self.assertEqual(r.first_boot_evidence(['R EXIT install 3'] + evidence), (True, 3))
            for missing in ('R EXIT ctrl-boot 0', 'R LOG-END ctrl-boot', 'R NOTE ehci-first-boot'):
                boot.write_text('\n'.join(line for line in evidence if line != missing) + '\n',
                                encoding='ascii')
                self.assertEqual(r.first_boot_evidence(['R EXIT install 0'] + evidence), (False, 0))

    def test_xp_short_leg_exit_status(self):
        import inst_run as I
        argv = ['inst_run.py', '--guest', 'xp', '--base', 'base', '--package', 'pkg',
                '--bin', 'bin', '--work', 'work', '--port', '1234', '--ehci-box',
                '--ehci-first-boot-only', '--seven-zip', sys.executable]
        for ended, snapshot, install_exit, collection_error, expected in (
                (False, False, None, 'extract failed', 1),
                (False, False, 1, None, 1),
                (True, True, 0, 'extract failed', 4),
                (True, True, 1, 'extract failed', 2),
                (True, True, 1, None, 2),
                (True, False, 0, None, 2),
                (True, True, 0, None, 0),
                (True, True, 3, None, 0),
                (True, True, None, None, 0)):
            with self.subTest(ended=ended, snapshot=snapshot, install_exit=install_exit,
                              collection_error=collection_error):
                with patch.object(sys, 'argv', argv), patch.object(I, 'Install') as make:
                    r = make.return_value
                    r.leg.return_value = ended
                    r.ehci_first_boot_read = snapshot
                    r.ehci_install_exit = install_exit
                    r.xp_collection_error = collection_error
                    r.ehcibox_verdict = r.upgrade_verdict = r.tb_verdict = 'PASS'
                    self.assertEqual(I.main(), expected)
                    r.note.assert_any_call('reading ended (END seen)' if ended else
                                           'reading did not reach its end')

    def test_xp_artifact_tools_and_temporary_image_cleanup(self):
        import ehcibox_rig as R
        real_run = subprocess.run
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            stub = root / 'tool.py'
            stub.write_text(
                'from pathlib import Path\n'
                'import sys\n'
                'args = sys.argv[1:]\n'
                'if args[0] == "convert":\n'
                '    Path(args[-1]).write_bytes(b"standalone")\n'
                'elif args[0] == "x":\n'
                '    assert Path(args[3]).read_bytes() == b"standalone"\n'
                '    (Path(args[2][2:]) / "boot.ini").write_text("boot options")\n'
                'else:\n'
                '    raise SystemExit(99)\n', encoding='ascii')
            disk = root / 'disk.qcow2'
            results = root / 'logs'
            tools = [str(root / name) for name in ('qemu-img', '7z')]

            def run(args, **kwargs):
                if args[0] == missing:
                    return real_run(args, **kwargs)
                if args[0] == failing:
                    return real_run([sys.executable, '-c', 'print("stub error"); raise SystemExit(7)'],
                                    **kwargs)
                return real_run([sys.executable, str(stub)] + args[1:], **kwargs)

            failing = missing = None
            with patch.object(R.subprocess, 'run', side_effect=run) as launch:
                self.assertEqual(R.xp_boot_artifacts(*tools, str(disk), results), ['boot.ini'])
                convert, extract = [c.args[0] for c in launch.call_args_list]
                image = convert[-1]
                self.assertEqual(convert, [tools[0], 'convert', '-f', 'qcow2', '-O', 'qcow2', str(disk), image])
                self.assertEqual(extract, [tools[1], 'x', '-y', '-o' + str(results), image, 'boot.ini',
                                           'WINDOWS/ntbtlog.txt', 'WINDOWS/MEMORY.DMP', 'WINDOWS/Minidump/*.dmp'])
                self.assertFalse(Path(image).exists())
                for failing in tools:
                    with self.assertRaisesRegex(RuntimeError, 'exit 7: stub error'):
                        R.xp_boot_artifacts(*tools, str(disk), results)
                    self.assertEqual(list(root.glob('xp-disk-*.qcow2')), [])
                failing = None
                for missing in tools:
                    with self.assertRaises(FileNotFoundError):
                        R.xp_boot_artifacts(*tools, str(disk), results)
                    self.assertEqual(list(root.glob('xp-disk-*.qcow2')), [])

    def test_xp_capture_starts_and_is_joined_on_leg_failure(self):
        import inst_run as I
        r = I.Install.__new__(I.Install)
        r.a = SimpleNamespace(ehci_box=True, guest='xp')
        calls = []
        with patch.object(I.threading, 'Event', return_value=Mock()) as event, \
             patch.object(I.threading, 'Thread') as thread, \
             patch.object(I.run_rdcu.Reading, 'leg') as leg:
            stop = event.return_value
            capture = thread.return_value
            capture.start.side_effect = lambda: calls.append('start')
            stop.set.side_effect = lambda: calls.append('stop')
            capture.join.side_effect = lambda: calls.append('join')

            def fail():
                calls.append('leg')
                raise RuntimeError('test leg failure')

            leg.side_effect = fail
            with self.assertRaisesRegex(RuntimeError, 'test leg failure'):
                r.leg()
            thread.assert_called_once_with(target=r.capture_xp_screens, args=(stop,))
            self.assertEqual(calls, ['start', 'leg', 'stop', 'join'])

    def test_xp_capture_cadence_resets_at_each_start(self):
        import inst_run as I
        r = I.Install.__new__(I.Install)
        r.dir = r.shots = 'unused'
        r.qmp, r.boots = 1, ['setup']
        seconds = 0

        def advance(delay):
            nonlocal seconds
            self.assertEqual(delay, 1)
            seconds += delay
            if seconds in (3, 18):
                r.boots.append('b1' if seconds == 3 else 'b2')

        stop = SimpleNamespace(is_set=lambda: seconds > 28, wait=advance)
        shots = []
        with patch.object(r, 'phase_seen', side_effect=lambda n: n == 1 and seconds >= 4), \
             patch.object(I.time, 'monotonic', side_effect=lambda: seconds), \
             patch.object(I.q, 'shot', side_effect=lambda _, path, __: shots.append((seconds, Path(path).name))):
            r.capture_xp_screens(stop)
        self.assertEqual(shots, [(4, 'b1-xp-boot-0001.png'), (14, 'b1-xp-boot-0002.png'),
                                 (18, 'b2-xp-boot-0001.png'), (28, 'b2-xp-boot-0002.png')])

    def test_acting_watcher_answers_signing_dialogs_on_each_start(self):
        import inst_run as I
        r = I.Install.__new__(I.Install)
        r.qmp, r.layout, r.shots, r.note = 1, 'qwerty', 'unused', Mock()
        r.p = {'watch': 'xp'}
        W = I.load_ehci_screens()
        # The two XP prompts use the same yellow icon at different positions.
        # The 2000 prompt uses its teal picture.
        for guest, tag, size, color, at, key, log in (
                ('xp', 'b1', (640, 480), (255, 220, 0), (137, 114), 'alt-c', 'Continue Anyway'),
                ('xp', 'b2', (1024, 768), (255, 220, 0), (336, 270), 'alt-c', 'Continue Anyway'),
                ('2000', 'b3', (640, 480), (0, 128, 128), (112, 80), 'ret', 'Digital Signature Not Found: Yes')):
            with self.subTest(guest=guest, tag=tag):
                r.a = SimpleNamespace(ehci_box=True, guest=guest)
                w = r.boot_watcher(tag)
                self.assertIsInstance(w, W.Watcher)
                self.assertEqual(w.any_size_logo, guest == 'xp')
                width, height = size
                blank = bytes((58, 110, 165)) * (width * height)
                rgb = bytearray(blank)
                height_of_icon = 29 if guest == 'xp' else 96
                for row in range(height_of_icon):
                    half = row // 2 if guest == 'xp' else 0
                    length = 2 * half + 1 if guest == 'xp' else 96
                    start = ((at[1] + row) * width + at[0] - half) * 3
                    rgb[start:start + length * 3] = bytes(color) * length
                screen = I.q.Screen(width, height, bytes(rgb))
                desktop = I.q.Screen(width, height, blank)
                if guest == 'xp':
                    self.assertFalse(W.xp_fnh_no_driver(screen))
                    with patch.object(W.q, 'grab', return_value=screen), patch.object(W.q, 'send_chord') as send:
                        self.assertIn('signing dialog visible', w.cancel_fnh())
                        send.assert_not_called()
                events = []
                retry = tag == 'b2'
                grabs = iter((screen, screen, desktop) if retry else (screen, desktop))

                def grab(*args):
                    events.append('grab')
                    return next(grabs)

                with patch.object(W.q, 'grab', side_effect=grab), \
                     patch.object(W.q, 'send_chord',
                                  side_effect=lambda port, key, *args: events.append(key)), \
                     patch.object(W.q, 'write_png') as keep, patch.object(W.time, 'sleep'):
                    self.assertTrue(w.look())
                expected = ['grab', key]
                if guest == 'xp':
                    expected.append('grab')
                if retry:
                    expected.extend(['alt-tab', 'alt-c', 'grab'])
                self.assertEqual(events, expected)
                self.assertTrue(Path(keep.call_args.args[0]).name.startswith(tag + '-w001-'))
                self.assertIn(log, r.note.call_args.args[0])
        r.a.ehci_box = False
        self.assertIsInstance(r.boot_watcher('b1'), I.run_rdcu.screens.Watcher)

    def test_xp_wizard_no_driver_uses_escape_instead_of_logo_key(self):
        import inst_run as I
        W = I.load_ehci_screens()
        w = W.Watcher(1, 'qwerty', 'xp', 'unused', Mock(), any_size_logo=True)
        width, height = 640, 480
        for x, y in ((44, 54), (22, 29), (0, 0)):
            rgb = bytearray(bytes((236, 233, 216)) * (width * height))

            def fill(dx, dy, length, color):
                start = ((y + dy) * width + x + dx) * 3
                rgb[start:start + length * 3] = bytes(color) * length

            # The question mark is wider at the top and was large
            # enough for the former yellow-pixel-count detector.
            for row in range(105, 114):
                fill(48, row, 20, (255, 255, 0))
            for row in range(114, 122):
                fill(55, row, 9, (255, 255, 0))
            for row in range(126, 131):
                fill(55, row, 6, (255, 255, 0))
            fill(60, 69, 381, (255, 255, 255))
            fill(490, 56, 1, (0, 0, 255))
            fill(174, 16, 53, (0, 88, 238))
            screen = I.q.Screen(width, height, bytes(rgb))
            self.assertEqual(W.xp_logo(screen, True), '')
            with patch.object(W.q, 'grab', return_value=screen), \
                    patch.object(W.q, 'send_chord') as send, patch.object(w, 'keep'):
                self.assertTrue(w.lookxp(screen))
                send.assert_called_once_with(1, 'esc')

        desktop = I.q.Screen(width, height, bytes(width * height * 3))
        with patch.object(W.q, 'grab', side_effect=[screen, screen, desktop]), \
                patch.object(W.q, 'send_chord') as send, patch.object(w, 'keep'), patch.object(W.time, 'sleep'):
            self.assertIn('no wizard open', w.cancel_fnh())
            send.assert_called_once_with(1, 'esc')
        with patch.object(w, 'fnh_title', return_value=(180, 38)), \
                patch.object(W.q, 'grab', side_effect=[screen, screen]), \
                patch.object(W.q, 'send_chord') as send, patch.object(w, 'keep'), patch.object(W.time, 'sleep'):
            w.walk_fnh(screen)
            self.assertEqual(send.call_args_list, [call(1, 'alt-t', 'qwerty'), call(1, 'ret'), call(1, 'esc')])
        # A single blue pixel cannot establish focus, and losing the page
        # after detection must keep Escape away from the foreground.
        fill(174, 16, 53, (236, 233, 216))
        fill(200, 16, 1, (0, 88, 238))
        inactive = I.q.Screen(width, height, bytes(rgb))
        self.assertFalse(W.xp_fnh_no_driver(inactive))
        with patch.object(W.q, 'grab', return_value=inactive), patch.object(W.q, 'send_chord') as send:
            self.assertTrue(w.lookxp(screen))
            send.assert_not_called()

    def test_nt_leg_reads_terminal_serial_when_qmp_closes(self):
        import inst_run as I
        for stop_seen, running, rc, ended in ((True, False, 0, True), (False, False, 0, True),
                                              (False, False, 0, False), (False, False, 1, True),
                                              (False, True, None, True)):
            with self.subTest(stop_seen=stop_seen, running=running, rc=rc, ended=ended):
                r = I.run_rdcu.Reading.__new__(I.run_rdcu.Reading)
                r.p = {'watch': 'xp', 'board': 'i440'}
                r.dir, r.qmp, r.quiet_done, r.boot_times = 'unused', 1, False, {}
                r.max_boots = 2
                proc = Mock()
                proc.returncode = rc
                proc.poll.side_effect = [None, None if running else rc]
                if running:
                    proc.wait.side_effect = subprocess.TimeoutExpired('qemu', 5)
                else:
                    proc.wait.return_value = rc
                r.start = Mock(return_value=proc)
                r.wait_off = Mock(return_value=True)
                r.note = Mock()
                r.shot = Mock()
                w = Mock()
                w.look.side_effect = ConnectionRefusedError('QMP down')
                r.boot_watcher = Mock(return_value=w)
                r.install_seen = Mock(return_value=True)
                r.phase_seen = Mock(return_value=True)
                final = ['R BOOT', 'R END', 'R POWEROFF'] if ended else ['R BOOT']
                r.all_lines = Mock(return_value=final)
                reads = [final] if stop_seen else [final[:1], final]
                with patch.object(I.run_rdcu.q, 'serial_lines', side_effect=reads), \
                        patch.object(I.run_rdcu.q, 'stop_qemu') as stop:
                    if rc == 0 and ended:
                        self.assertTrue(r.leg())
                        r.note.assert_any_call('guest: R END')
                        r.note.assert_any_call('boot b1 ended (poweroff, exit 0)')
                    else:
                        with self.assertRaisesRegex(ConnectionRefusedError, 'QMP down'):
                            r.leg()
                    stop.assert_called_once_with(proc, 1)
                    r.start.assert_called_once_with('b1')
                    if stop_seen:
                        w.look.assert_not_called()
                        proc.wait.assert_not_called()

    def test_shared_ehci_machine_import_does_not_load_screens(self):
        guests = Path(__file__).resolve().parents[1]
        code = ('import sys; sys.path[:0] = %r; import ehcibox_rig; '
                'assert "rig98" not in sys.modules' %
                [str(guests / 'installer'), str(guests / 'rdcu-nt')])
        result = subprocess.run([sys.executable, '-I', '-c', code], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_guest_echo_never_redirects_a_numeric_exit_handle_to_com1(self):
        unsafe = re.compile(r'\becho(?:[ .]).*[ \t](?:[0-9]|%XE%|%ERRORLEVEL%|!ERRORLEVEL!)'
                            r'>\s*COM1\b', re.IGNORECASE)
        variable = re.compile(r'\becho(?:[ .]).*[ \t](?:%[0-9]|%\w+%|!\w+!)>\s*COM1\b',
                              re.IGNORECASE)
        self.assertRegex('if errorlevel 1 echo R EXIT 1>COM1', unsafe)
        self.assertRegex('if defined N echo R EXIT %N%>COM1', variable)
        self.assertNotRegex('echo R NOTE mouse4>COM1', unsafe)
        self.assertNotRegex('echo R EXIT 1 >COM1', unsafe)
        guests = Path(__file__).resolve().parents[1]
        for path in guests.rglob('*'):
            if path.suffix.lower() in ('.cmd', '.bat'):
                for number, line in enumerate(path.read_text('ascii').splitlines(), 1):
                    if not line.lstrip().lower().startswith(('rem ', '::')):
                        location = '%s:%d' % (path, number)
                        self.assertNotRegex(line, unsafe, location)
                        if path.name == 'ELEG.CMD' or path.parent == guests / 'rdcu-nt' / 'guest':
                            self.assertNotRegex(line, variable, location)

    def test_acting_media_disables_the_screen_saver_at_setup(self):
        import inst_run as I
        setup = Path(I.RDCU_GUEST, 'RSETUP.CMD').read_text('ascii')
        self.assertIn(r'if exist %1:\YSAVER.VBS (', setup)
        self.assertRegex(setup, r'cscript //nologo %1:\\YSAVER\.VBS[^\n]*\n'
                         r'    if errorlevel 1 \(\n'
                         r'        call :send screen-saver %XL%\\YSAVER\.TXT\n'
                         r'        goto fail\n'
                         r'    \)')
        self.assertRegex(setup, r'(?s)\n:fail\n[^:]*echo R SETUP FAIL>COM1')
        self.assertLess(setup.index('echo R NOTE screen saver disabled'), setup.index('echo R SETUP OK'))
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            package = root / 'package'
            package.mkdir()
            (root / 'bin' / 'x86').mkdir(parents=True)
            (root / 'bin' / 'x86' / 'RDCUDEV.EXE').write_bytes(b'stub')
            for guest, acting in (('2000', True), ('xp', True), ('xp', False)):
                r = I.Install.__new__(I.Install)
                work = root / ('%s-%s' % (guest, acting))
                r.dir, r.shots = str(work), str(work / 'screens')
                r.p, r.qimg, r.note = {'arch': 'x86'}, 'qemu-img', Mock()
                r.a = SimpleNamespace(
                    guest=guest, ehci_box=acting, ehci_refuse=not acting, ehci_alone=False,
                    ehci_first_boot_only=False, base='base', package=str(package), bin=str(root / 'bin'),
                    two_runs=False, other=False, short=False, two_xhci=False, take=False, mixed=False,
                    control=False)
                with patch.object(I.q, 'image_format', return_value='qcow2'), \
                     patch.object(I.q, 'new_overlay'), patch.object(I.q, 'make_fat_image'):
                    r.prepare()
                script = Path(r.medium) / 'YSAVER.VBS'
                self.assertEqual(script.exists(), acting)
                if script.exists():
                    self.assertIn(r'Control Panel\Desktop\ScreenSaveActive", "0", "REG_SZ"',
                                  script.read_text('ascii'))

    def test_xp_guest_boot_diagnostics_and_first_boot_branches(self):
        root = Path(__file__).parent
        leg = (root / 'guest' / 'ELEG.CMD').read_text('ascii')
        setup = (root.parent / 'rdcu-nt' / 'guest' / 'RSETUP.CMD').read_text('ascii')
        self.assertRegex(setup, r'(?s)if exist %1:\\EXPBOOT\.TXT \(.*'
                         r'/v AutoReboot /t REG_DWORD /d 0 .*'
                         r'>COM1 echo R NOTE XP CrashControl AutoReboot set to 0')
        phase1, phase2 = leg.split('\n:ph2\n', 1)
        self.assertRegex(phase1, r'(?s)if exist %XC%:\\EXPBOOT\.TXT \(\n'
                         r'    call :xpboot\n    if errorlevel 1 goto diagnostic_fail.*'
                         r'echo x>%XL%\\P2\.ON\n    echo R NOTE ehci-install-started>COM1\n\)'
                         r'\ncall :run install /ehci /yes')
        self.assertIn('bootcfg /raw "/sos /bootlog" /a /id 1', phase1)
        self.assertRegex(phase2, r'call :state boot\nif exist %XC%:\\EFIRST\.TXT \(\n'
                         r'    echo R NOTE ehci-first-boot>COM1\n    echo x>%XL%\\P9\.ON\n'
                         r'    echo R END>COM1\n    goto off\n\)')

    def test_actual_nt_machine_and_9x_machine(self):
        import inst_run
        import ehcibox_9x
        for cls in (inst_run.Install, ehcibox_9x.Ehci9x):
            for alone in (False, True):
                r = cls.__new__(cls)
                r.a = SimpleNamespace(ehci_box=True, ehci_refuse=False, ehci_alone=alone,
                                      name=None, guest='xp' if cls is inst_run.Install else '98se',
                                      bare_setup=True, two_xhci=False, mixed=False, upgrade=None,
                                      tb=None, upgrade_mark=False, cdrom=None)
                r.p = dict(hw=['-machine', 'pc'], vga='VGA', family='9x')
                r.qmp, r.vnc = 1, 2
                r.dir = r.disk = r.medium = 'input'
                r.cur_leg, r.cold_hub = None, False
                for tag in ('setup', 'setupb', 'b1', 'b2', '<tag>'):
                    args = r.qemu_args(tag)
                    self.assertFalse(any('qemu-xhci' in a for a in args))
                    self.assertEqual(sum(a.startswith('usb-ehci,') for a in args), int(alone))
                    self.assertEqual(sum(a.startswith('ich9-usb-uhci') for a in args), 0 if alone else 3)
                    if not alone:
                        self.assertIn('ich9-usb-ehci1,id=xh,addr=1d.7,multifunction=on', args)
                    if cls is inst_run.Install:
                        self.assertIn('ide-hd,drive=hd0,bus=ide.0,unit=0', args)
                        self.assertIn('ide-hd,drive=md0,bus=ide.0,unit=1', args)
                        self.assertEqual(args[args.index('-serial') + 1],
                                         'file:' + str(Path('input') / ('serial-%s.log' % tag)))

    def test_9x_enumeration_start_is_staged_for_me(self):
        import ehcibox_9x as N
        with tempfile.TemporaryDirectory() as d:
            for guest, refuse in (('me', False), ('98se', False), ('98se', True)):
                r = N.Ehci9x.__new__(N.Ehci9x)
                r.a = SimpleNamespace(guest=guest, ehci_box=not refuse, ehci_refuse=refuse, ehci_alone=False)
                r.medium = Path(d) / ('refusal' if refuse else guest)
                r.medium.mkdir()
                with patch.object(N.run_matrix.Matrix, 'prepare'):
                    r.prepare()
                self.assertEqual((r.medium / 'EWAIT.TXT').is_file(), guest == 'me')
                self.assertEqual((r.medium / 'EREFUSE.TXT').is_file(), refuse)

    def test_9x_preflight_precedes_the_binding_reading(self):
        # The host cannot run COMMAND.COM here. Check the batch's branches
        # and that the evaluator accepts either topology after a warm start.
        leg = (Path(__file__).parent / 'guest' / 'ELEG9.BAT').read_text()
        refusal = leg.index(r'if exist %XC%:\EREFUSE.TXT goto refstart')
        preflight = leg.index('echo E0 NOTE ehci-preflight>COM1')
        waited = leg.index(r'if exist C:\E0\EWAIT.ON goto install')
        wait = leg.index(r'if exist %XC%:\EWAIT.TXT goto enumwait')
        find = leg.index(r'%XC%:\E0CM.EXE find')
        self.assertLess(refusal, preflight)
        self.assertLess(preflight, waited)
        self.assertLess(waited, wait)
        self.assertLess(wait, find)
        self.assertIn('%XC%:\\E0CM.EXE find %XHC%>NUL\nif errorlevel 1 goto enumwait\ngoto install', leg)
        self.assertIn('goto off\n:install\necho E0 PHASE 1', leg)
        self.assertIn('goto before\n:refstart', leg)
        self.assertIn(r':before' + '\n' + r'call %XC%:\E9ST.BAT before', leg)
        import ehcibox_9x as N
        enumwait = leg.split(':enumwait' + '\n', 1)[1].split(':install' + '\n', 1)[0].splitlines()
        self.assertIn(r'echo x>C:\E0\EWAIT.ON', enumwait)
        restart_echo = next(line for line in enumwait
                            if line.startswith('echo E0 NOTE ') and line.endswith('>COM1'))
        restart_note = restart_echo[len('echo '):-len('>COM1')]
        warm = ['E0 BOOT 9x', 'E0 NOTE ehci-preflight', restart_note, 'E0 POWEROFF']
        r = N.Ehci9x.__new__(N.Ehci9x)
        with patch.object(r, 'all_lines', return_value=warm[:2]) as lines:
            self.assertFalse(r.install_seen())
            lines.return_value = warm
            self.assertTrue(r.install_seen())
        for alone in (False, True):
            args = fixture('9x', alone=alone)
            args[0][:0] = warm
            self.assertEqual(E.verdict(E.checks(*args)), ('PASS', []))

    def test_9x_preflight_marks_the_first_start_installed(self):
        import ehcibox_9x as N
        r = N.Ehci9x.__new__(N.Ehci9x)
        r.note = lambda text: None
        with patch.object(N.run_matrix.Watch, 'installed', False):
            r.on_line('E0 NOTE ehci-preflight', None)
            self.assertTrue(N.run_matrix.Watch.installed)

    def test_qmp_handoff_and_stick(self):
        # A fake QMP endpoint reads the actual mixin's requests. Nothing
        # launches a process or opens a socket.
        import inst_run
        import ehcibox_rig as R
        for guest in ('xp', '98se'):
            r = inst_run.Install.__new__(inst_run.Install)
            r.a = SimpleNamespace(ehci_box=True, ehci_refuse=False, ehci_alone=False, guest=guest)
            r.plugged, r.stick, r.qmp = set(), 'input', 1
            r.note = lambda *args: None
            with patch.object(R.q, 'qmp') as qmp, patch.object(R.q, 'hmp', return_value='USB'), patch.object(R.time, 'sleep'):
                for what in ('kbd', 'mouse', 'stick'):
                    r.plug(what)
                adds = [c.args[2] for c in qmp.call_args_list if c.args[1] == 'device_add']
                self.assertEqual([a['port'] for a in adds], ['1', '2', '3'])
                self.assertTrue(all(a['bus'] == 'xh.0' for a in adds))
                self.assertEqual([a['usb_version'] for a in adds[:2]], [1, 1])
                self.assertEqual(adds[0]['display'], 'rvga' if guest == 'xp' else 'e0vga')
                self.assertEqual(adds[2]['drive'], 'rstk' if guest == 'xp' else 'e0stk')

    def test_alone_enable_diagnostics_read_port_three(self):
        import ehcibox_rig as R
        base = 0xfebff000
        bar = {'bar': 0, 'type': 'memory', 'address': base, 'size': 4096}
        dev = {'slot': 10, 'function': 0, 'id': {'vendor': 0x8086, 'device': 0x24cd}, 'regions': [bar]}
        vm = R.EhciMachine()
        vm.qmp, vm.boots, vm.note = 1, ['b3'], Mock()
        vm.a = SimpleNamespace(ehci_box=True, ehci_alone=True)
        with tempfile.TemporaryDirectory() as d:
            vm.dir = d
            with patch.object(R.q, 'qmp', return_value=[{'bus': 0, 'devices': [dev]}]) as qmp, \
                    patch.object(R.q, 'hmp', side_effect=[
                        'Port 3, Speed 480 Mb/s', 'febff000: 0x20', 'febff06c: 0x00001001',
                        'Port 3, Speed 480 Mb/s', 'febff000: 0xff']) as hmp, \
                    patch.object(R.q, 'serial_lines', return_value=['R NOTE enabling-ehci']):
                vm.on_line('R WANT ehci-port before-enable', None)
                vm.on_line('R WANT ehci-port after-enable', None)
            self.assertEqual(qmp.call_args_list, [call(1, 'query-pci', timeout=5)] * 2)
            self.assertEqual([c.args[1] for c in hmp.call_args_list],
                             ['info usb', 'xp /1bx 0xfebff000', 'xp /1wx 0xfebff06c',
                              'info usb', 'xp /1bx 0xfebff000'])
            before = (Path(d) / 'ehci-b3-before-enable.txt').read_text('ascii')
            after = (Path(d) / 'ehci-b3-after-enable.txt').read_text('ascii')
            self.assertIn('Timing is uncertain', before)
            self.assertIn('Port 3, Speed 480 Mb/s', before)
            self.assertIn('PORTSC febff06c: 0x00001001', before)
            self.assertIn('Port 3, Speed 480 Mb/s', after)
            self.assertIn('unread: invalid CAPLENGTH', after)

    def test_pnp_request_walks_the_wizard(self):
        import inst_run as I
        r = I.Install.__new__(I.Install)
        r.a, r.note = SimpleNamespace(ehci_box=True), Mock()
        w = Mock()
        w.fnh = False
        r.on_line('R WANT finish-pnp', w)
        self.assertTrue(w.fnh)
        w.look.assert_called_once_with()
        w.cancel_fnh.assert_not_called()

    def test_guest_leg_labels_and_program(self):
        root = Path(__file__).parent
        for name, suffix in (('ELEG.CMD', ':eof'), ('ELEG9.BAT', 'end')):
            text = (root / 'guest' / name).read_text()
            labels = [l[1:].strip().lower() for l in text.splitlines() if l.startswith(':')]
            self.assertEqual(len(labels), len(set(labels)))
            for m in E.re.finditer(r'(?im)\bgoto\s+([:\w]+)', text):
                self.assertTrue(m[1].lower() in labels or m[1].lower() == suffix, m[0])
            if name == 'ELEG.CMD':
                self.assertIn('show PCI\\', text)
                self.assertIn('call :send ctrl-%1', text)
            self.assertIn('RDCUINST.EXE', text)
            self.assertNotIn('RDCUSCR.EXE', text)
            for word in ('/list', '/ehci /yes', '/noehci /yes', '/uninstall /yes', 'WANT unplug stick'):
                self.assertIn(word, text)

    def test_package_override(self):
        import contextlib
        import io
        import make_pkg
        # All files are made up; the default folder's different bytes
        # detect an accidental fallback to the ordinary installer.
        with tempfile.TemporaryDirectory() as tmp, contextlib.ExitStack() as stack:
            d = Path(tmp)
            out, cls, proof, dest = (d / x for x in ('out', 'class', 'proof', 'package'))
            source = d / 'src/installer'
            source.mkdir(parents=True)
            parts = source / 'rdcu_inst_parts.c'
            parts.write_bytes(b'#define INST_CARRIES_UAS 0\r\n')
            for name, prefix, sections in (
                ('INSTALL.BAT', b'rem ', (b'console', b'boot-systems')),
                ('README.TXT', b'', (b'legacy', b'helper')),
            ):
                text = b''
                for section in sections:
                    marker = prefix + b'@SCOPE:' + section + b':'
                    text += (marker + b'full@\r\n' + prefix + b'full fixture\r\n' +
                             marker + b'98-up@\r\n' + prefix + b'98-up fixture\r\n' +
                             marker + b'end@\r\n')
                (source / name).write_bytes(text)
            stack.enter_context(patch.object(make_pkg, '__file__', str(d / 'tests/guests/installer/make_pkg.py')))

            # Model a class pin from before storage receipts were required.
            pin = '1' * 40
            pin_file = source.parent / 'wdm/class.commit'
            pin_file.parent.mkdir()
            pin_file.write_bytes(pin.encode('ascii') + b'\r\n')
            git_command = ['git', '-C', str(cls), 'ls-tree', '--name-only', pin,
                           '--', 'scripts/msboot-receipt.ps1']

            def class_tree(args, **kwargs):
                self.assertEqual(args, git_command)
                self.assertEqual(kwargs, dict(check=True, capture_output=True, text=True))
                return subprocess.CompletedProcess(args, 0, stdout='', stderr='')

            stack.enter_context(patch.object(make_pkg.subprocess, 'run', side_effect=class_tree))
            for path in ('wdm/x86/release/rdcuxhci.inf', 'wdm/x86/release/rdcuxhci.sys',
                         'wdm/x86/release/rdcuhlpr.sys', 'ehci/x86/release/rdcuehci.inf',
                         'ehci/x86/release/rdcuehci.sys', 'class/uac1/rdcuuac1.inf',
                         'class/uac1/rdcuuac1.sys', 'class/uac1/README.TXT', 'installer/x86/RDCUINST.EXE',
                         'class/msc/rdcumsc.sys', 'class/msc/rdcumsio.pdr',
                         'class/msc/rdcumsc.inf', 'class/msc/rdcumsio.inf', 'tree/x86/RDCUTR32.EXE'):
                p = out / path
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_bytes(b'ordinary')
            for path in ('src/class/inf/rdcuflpn.inf', 'src/class/inf/rdcucdc.inf', 'src/class/inf/rdcurnds.inf',
                         'src/class/inf/rdcuflp9.inf', 'src/class/inf/rdcuflpm.inf', 'src/class/inf/rdcuprnm.inf',
                         'src/class/inf/rdcuptpm.inf', 'src/manufacturer/inf/rdcucdcm.inf'):
                p = cls / path
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_bytes(b'inf')
            bus_inf = out / 'wdm/x86/release/rdcuxhci.inf'
            bus_inf.write_bytes(b'[Version]\r\nDriverVer=02/29/2028,1.0\r\n')
            class_inf = cls / 'src/class/inf/rdcuflp9.inf'
            template = b'[Version]\r\nDriverVer=@DRIVERVER_DATE@,2.0\r\n'
            class_inf.write_bytes(template)
            (cls / 'src/manufacturer/inf/rdcucdcm.inf').write_bytes(
                b'[Version]\r\n dRiVeRvEr = 01/01/2026 ,3.0\r\n')
            (out / 'class/uac1/rdcuuac1.inf').write_bytes(template)
            for arch, name in (('x86', 'RDCUINST.EXE'), ('x86', 'RDCUWIZ.EXE'), ('x86', 'RDCUSCR.EXE'),
                               ('x86', 'RDCUFIN.EXE'), ('x86', 'SETUP.EXE'), ('win16', 'RDCUDI.EXE')):
                p = proof / arch / name
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_bytes(b'proof')
            uas = out / 'class/uas'
            uas.mkdir()
            uas_files = {
                'rdcuas.sys': b'x86 UAS driver',
                'rdcuas.inf': b'[Version]\r\nDriverVer=02/29/2028,4.0\r\n',
                'rdcuasio.pdr': b'x86 IOS port driver',
                'rdcuasio.inf': b'[Version]\r\nDriverVer=02/29/2028,5.0\r\n',
            }
            for name, payload in uas_files.items():
                (uas / name).write_bytes(payload)
            argv = ['make_pkg.py', '--out', str(out), '--to', str(dest), '--class', str(cls), '--inst-dir', str(proof)]
            with patch.object(sys, 'argv', argv), contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(make_pkg.main(), 0)
            self.assertEqual((dest / 'tools/rdcuinst/RDCUINST.EXE').read_bytes(), b'proof')
            self.assertEqual((dest / 'tools/rdcuinst/RDCUDI.EXE').read_bytes(), b'proof')
            for fam in ('98-me', 'nt-x86'):
                self.assertTrue((dest / fam / 'rdcuehci.sys').exists())
            for n in ('rdcumsc.sys', 'rdcumsio.pdr', 'rdcumsc.inf', 'rdcumsio.inf'):
                self.assertTrue((dest / '98-me' / n).exists())
                self.assertFalse((dest / 'nt-x86' / n).exists())
            manifest = dict(line.split('  ', 1)[::-1] for line in (dest / 'PACKAGE.TXT').read_text().splitlines())
            self.assertIn('98-me/rdcuehci.sys', manifest)
            self.assertEqual((dest / 'tools/rdcutree/RDCUTR32.EXE').read_bytes(), b'ordinary')
            stamped = b'[Version]\r\nDriverVer=02/29/2028,2.0\r\n'
            self.assertEqual((dest / 'USBDRV/floppy/98-me/rdcuflp9.inf').read_bytes(), stamped)
            self.assertEqual((dest / 'USBDRV/test/uac1/98-me/rdcuuac1.inf').read_bytes(), stamped)
            self.assertEqual((dest / 'USBDRV/cdc/nt-x86/rdcucdcm.inf').read_bytes(),
                             b'[Version]\r\n dRiVeRvEr = 02/29/2028 ,3.0\r\n')
            self.assertEqual(class_inf.read_bytes(), template)
            shipped = {p.relative_to(dest).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
                       for p in dest.rglob('*') if p.is_file() and p.name != 'PACKAGE.TXT'}
            self.assertEqual(manifest, shipped)

            self.assertFalse(any(dest.rglob('rdcuas*')))
            parts.write_bytes((Path(__file__).resolve().parents[3] /
                               'src/installer/rdcu_inst_parts.c').read_bytes())
            uas_dest = d / 'package-uas'
            uas_argv = argv.copy() + ['--uas']
            uas_argv[uas_argv.index('--to') + 1] = str(uas_dest)
            with patch.object(sys, 'argv', uas_argv), contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(make_pkg.main(), 0)
            manifest = (uas_dest / 'PACKAGE.TXT').read_text().splitlines()
            for name, payload in uas_files.items():
                families = ('98-me', 'nt-x86') if name in ('rdcuas.sys', 'rdcuas.inf') else ('98-me',)
                for fam in families:
                    rel = f'USBDRV/uas/{fam}/{name}'
                    self.assertEqual((uas_dest / rel).read_bytes(), payload)
                    self.assertIn('%s  %s' % (hashlib.sha256(payload).hexdigest(), rel), manifest)
            missing_dest = d / 'package-uas-incomplete'
            uas_argv[uas_argv.index('--to') + 1] = str(missing_dest)
            (uas / 'rdcuasio.pdr').unlink()
            with patch.object(sys, 'argv', uas_argv), self.assertRaisesRegex(SystemExit, 'rdcuasio[.]pdr'):
                make_pkg.main()
            self.assertFalse(missing_dest.exists())
            (uas / 'rdcuasio.pdr').write_bytes(uas_files['rdcuasio.pdr'])
            for leaf in ('rdcuas.inf', 'rdcuas.sys'):
                (uas / leaf).unlink()
            with patch.object(sys, 'argv', uas_argv), self.assertRaisesRegex(SystemExit, 'rdcuas[.]sys'):
                make_pkg.main()
            self.assertFalse(missing_dest.exists())

            parts.write_bytes(b'#define INST_CARRIES_UAS 0\r\n')
            built_inf = out / 'ehci/x86/release/rdcuehci.inf'
            rejected = d / 'bad-date-package'
            argv[argv.index('--to') + 1] = str(rejected)
            for value, error in ((b'@DRIVERVER_DATE@', 'still carries @DRIVERVER_DATE@'),
                                 (b'02/30/2028', 'MM/dd/yyyy'),
                                 (b'01/01/2026', 'different dates')):
                with self.subTest(driverver=value):
                    built_inf.write_bytes(b'DriverVer=' + value + b',1.0\r\n')
                    with patch.object(sys, 'argv', argv), contextlib.redirect_stdout(io.StringIO()):
                        with self.assertRaisesRegex(SystemExit, error):
                            make_pkg.main()
                    self.assertFalse(rejected.exists())
            built_inf.write_bytes(b'ordinary')
            (out / 'class/msc/rdcumsio.pdr').unlink()
            argv[argv.index('--to') + 1] = str(d / 'missing-storage-package')
            with patch.object(sys, 'argv', argv), contextlib.redirect_stdout(io.StringIO()):
                with self.assertRaisesRegex(SystemExit, 'rdcumsio.pdr'):
                    make_pkg.main()


class StandbyChecks(unittest.TestCase):
    def test_retained_path_and_io(self):
        from ehcibox_9x import standby_checks

        lines, logs, _, _, _, back = fixture('9x')
        for name in tuple(logs):
            if name.endswith('-devices'):
                logs[name[:-len('devices')] + 'wake'] = logs[name]
        lines = ['E0 CHECK ' + key + ' PASS for test' for key in
                 ('kbd', 'kbd-s3', 'stick-hs-write', 'stick-hs-read',
                  'stick-s3-write', 'stick-s3-read')]
        lines += ['E0 END standby', 'E0 EXIT suspend-s3 0']
        logs['psleep-s3'] = 'PSLEEP: retained read PASS'
        power = {'s3': {'status': 'suspended', 'status_after': 'running'}}
        self.assertTrue(all(standby_checks(lines, logs, power, back).values()))
        self.assertFalse(standby_checks(lines[:-2], logs, power, back)['end'])
        self.assertFalse(standby_checks(lines[:-1], logs, power, back)['slept-and-woke'])
        self.assertFalse(standby_checks(lines[1:], logs, power, back)['before-and-after-io'])
        logs['psleep-s3'] = 'PSLEEP: retained read LOST'
        logs['tree-wake'] = ''
        rows = standby_checks(lines, logs, power, back)
        self.assertFalse(rows['same-mounted-stick'])
        self.assertFalse(rows['same-ehci-and-companion-path'])


if __name__ == '__main__':
    unittest.main(verbosity=1)
