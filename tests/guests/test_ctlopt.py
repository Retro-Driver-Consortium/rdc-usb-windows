"""Host self-test of ctlopt.py and of the rigs' use of it (no QEMU, no guest).

  python test_ctlopt.py

Exit 0 when every check passes, 1 otherwise. Python 3, standard library only.
"""

import os
import sys
import textwrap
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import ctlopt as C   # noqa: E402

XH = C.XHCI_DEVICE
BASE = ['-name', 'x', '-device', XH, '-boot', 'order=c']

TREE_OK = '\n'.join([
    '0 | status=0180200A | problem=0 | ROOT\\ACPI_HAL\\0000 | PC',
    '1 | status=0180200A | problem=0 | PCI\\VEN_8086&DEV_293A&SUBSYS_11001AF4&REV_03\\3&0 | EHCI',
    '2 | status=0180200A | problem=0 | USB\\ROOT_HUB20\\4&1 | Root',
    '3 | status=0180200A | problem=0 | USB\\VID_46F4&PID_0001\\1 | Stick',
])
PNP_OK = 'code=0 | service=rdcuehci | USB 2.0 Controller | PCI\\VEN_8086&DEV_293A&SUBSYS_11001AF4&REV_03\\3&0\n'
ENUM = 'HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Enum\\PCI\\'
REG_OTHER = ('[%sVEN_8086&DEV_2934&SUBSYS_11001AF4&REV_03\\3&1]\r\n"Service"="usbuhci"\r\n\r\n'
             '[%sVEN_8086&DEV_293A0&SUBSYS_11001AF4&REV_03\\3&2]\r\n"Service"="wrongdev"\r\n\r\n') % (ENUM, ENUM)
REG_EHCI = ('Windows Registry Editor Version 5.00\r\n\r\n[HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Enum\\PCI]\r\n\r\n'
            + REG_OTHER +
            '[%sVEN_8086&DEV_293A&SUBSYS_11001AF4&REV_03\\3&0]\r\n'
            '"Service"="rdcuehci"\r\n') % ENUM


def verdicts(res):
    return dict((n, v) for n, v, _ in res)


class Resolve(unittest.TestCase):
    def test_default(self):
        c = C.resolve()
        self.assertTrue(c['default'] and c['matches'])
        self.assertEqual(c['switches'], '')
        self.assertEqual(c['service'], 'rdcuxhci')

    def test_ehci(self):
        for k in ('ehci', 'ich9'):
            c = C.resolve(k)
            self.assertEqual(c['inf'], 'rdcuehci.inf')
            self.assertEqual(c['switches'], ' /ehci /noxhci')
            self.assertTrue(c['matches'] and not c['default'])
        self.assertEqual(C.resolve('ich9')['pci'], 'PCI\\VEN_8086&DEV_293A')
        self.assertEqual(C.resolve('ehci')['pci'], 'PCI\\VEN_8086&DEV_24CD')

    def test_mismatch(self):
        c = C.resolve('ehci', 'rdcuxhci.inf')
        self.assertFalse(c['matches'])
        self.assertEqual(c['switches'], ' /xhci /noehci')
        c = C.resolve('xhci', 'rdcuehci.inf')
        self.assertFalse(c['matches'])
        self.assertEqual(c['switches'], ' /ehci /noxhci')

    def test_unknown(self):
        self.assertRaises(ValueError, C.resolve, 'uhci')
        self.assertRaises(ValueError, C.resolve, 'ehci', 'nothing.inf')


class Qemu(unittest.TestCase):
    def test_default_unchanged(self):
        self.assertEqual(C.qemu_args(BASE, C.resolve()), BASE)

    def test_ehci(self):
        a = C.qemu_args(BASE, C.resolve('ehci'))
        self.assertEqual(a, ['-name', 'x', '-device', 'usb-ehci,id=xh', '-boot', 'order=c'])

    def test_ich9(self):
        a = C.qemu_args(BASE, C.resolve('ich9'))
        self.assertEqual(a.count('-device'), 4)
        self.assertIn('ich9-usb-ehci1,id=xh,addr=1d.7,multifunction=on', a)
        self.assertEqual(sum(1 for x in a if x.startswith('ich9-usb-uhci')), 3)
        self.assertNotIn(XH, a)

    def test_xhci_not_once(self):
        self.assertRaises(ValueError, C.qemu_args, ['-name', 'x'], C.resolve('ehci'))
        self.assertRaises(ValueError, C.qemu_args, BASE + ['-device', XH], C.resolve('ehci'))


class Guest(unittest.TestCase):
    def read(self, rig, name):
        with open(os.path.join(HERE, rig, 'guest', name), encoding='latin-1') as f:
            return f.read()

    def test_default_as_is(self):
        t = self.read('names', 'NLEG.CMD')
        self.assertEqual(C.guest_text(t, C.resolve()), t)

    def test_ehci_scripts(self):
        for rig, names in (('names', ('NLEG.CMD', 'NLEG.BAT')), ('tree', ('TLEG.CMD', 'TLEG.BAT'))):
            for n in names:
                t = self.read(rig, n)
                self.assertTrue('/yes /nopause' in t, n)
                g = C.guest_text(t, C.resolve('ich9'))
                self.assertTrue('/yes /ehci /noxhci /nopause' in g, n)
                self.assertFalse('1B36' in g, n)
                self.assertFalse('rdcuxhci.sys' in g.lower(), n)
                self.assertEqual(g.count('/yes /ehci /noxhci /nopause'), t.count('/yes /nopause'), n)

    def test_controller_id_in_the_tree_scripts(self):
        for n in ('TLEG.CMD', 'TLEG.BAT'):
            t = self.read('tree', n)
            self.assertTrue('PCI\\VEN_1B36&DEV_000D' in t)
            self.assertTrue('PCI\\VEN_8086&DEV_293A' in C.guest_text(t, C.resolve('ich9')))

    def test_uninstall_keeps_its_switches(self):
        for n in ('KLEG.CMD', 'KLEG.BAT'):
            t = self.read('tree', n)
            g = C.guest_text(t, C.resolve('ich9'))
            self.assertTrue('/uninstall /yes /nopause' in g, n)
            self.assertFalse('/uninstall /yes /ehci' in g, n)
            self.assertTrue('/yes /ehci /noxhci /nopause' in g, n)

    def test_door_text(self):
        for n in ('TLEG.CMD', 'TLEG.BAT'):
            t = self.read('tree', n)
            d = C.door_text(t)
            self.assertTrue(d.index('goto tdone') > d.index('snapshot1 box'), n)
            self.assertTrue(d.index(':tdone') > d.index('goto tdone'), n)
            self.assertTrue(d.index(':tdone') < d.index('E0 END>COM1'), n)
            self.assertIn('\\W\\*.*', d[d.index(':tdone'):].splitlines()[1])
            self.assertFalse('/restart' in d[:d.index('goto tdone')], n)
            self.assertTrue(d.count('\n') == t.count('\n') + 2, n)
            self.assertTrue('probe box' in t and d.index('probe box') < d.index(':tdone'), n)

    def test_ehci_door_uses_a_stick_without_hid_or_mass_storage_io(self):
        for n in ('TLEG.CMD', 'TLEG.BAT'):
            with self.subTest(script=n):
                source = self.read('tree', n).replace('\n', '\r\n')
                staged = C.door_text(source, ehci=True)
                reached = staged[:staged.index('goto tdone')]
                self.assertEqual(reached.count('E0 WANT plug stick'), 2)
                self.assertNotIn('E0 WANT plug hub', reached)
                self.assertNotIn('E0 WANT plug kbd', reached)
                self.assertNotIn('RAND1.BIN', reached)
                self.assertNotIn('RAND2.BIN', reached)
                self.assertTrue('tree-before' in reached or 'M9SNAP.BAT before' in reached)
                self.assertNotIn('\n', staged.replace('\r\n', ''))

    def test_door_text_needs_its_place(self):
        self.assertRaises(ValueError, C.door_text, 'echo x\n')
        self.assertRaises(ValueError, C.door_text, 'call :tree snapshot1 box /snapshot TS1\necho y\n')

    def test_names_driver_file(self):
        t = self.read('names', 'NLEG.CMD')
        g = C.guest_text(t, C.resolve('ehci'))
        self.assertTrue('drivers\\rdcuehci.sys' in g)
        b = C.guest_text(self.read('names', 'NLEG.BAT'), C.resolve('ehci'))
        self.assertTrue('rdcuehci.sys' in b.lower())


class Controller(unittest.TestCase):
    def logs(self, **kw):
        d = {'tree-after': TREE_OK, 'pnp-names': PNP_OK}
        d.update(kw)
        return d

    def test_all_pass(self):
        r = verdicts(C.check_controller(self.logs(), {'driver-file': ('PASS', '')}, C.resolve('ich9')))
        self.assertEqual(r, {'controller': 'PASS', 'service': 'PASS', 'root-hub': 'PASS', 'stick': 'PASS',
                             'guest:driver-file': 'PASS'})

    def test_no_controller_node(self):
        r = verdicts(C.check_controller(self.logs(**{'tree-after': ''}), {}, C.resolve('ich9')))
        self.assertEqual(r['controller'], 'FAIL')
        self.assertEqual(r['root-hub'], 'FAIL')
        self.assertEqual(r['stick'], 'FAIL')

    def test_controller_problem(self):
        t = TREE_OK.replace('problem=0 | PCI', 'problem=28 | PCI')
        r = verdicts(C.check_controller(self.logs(**{'tree-after': t}), {}, C.resolve('ich9')))
        self.assertEqual(r['controller'], 'FAIL')

    def test_ehci_door_requires_the_rdc_root_and_its_stick(self):
        t = TREE_OK.replace(r'USB\ROOT_HUB20', r'USB\RDCUEHCI_ROOT_HUB')
        ctl = C.resolve('ich9')
        for tree, root, stick in (
                (t, 'PASS', 'PASS'),
                (TREE_OK, 'FAIL', 'FAIL'),
                (t.replace('3 |', '2 |'), 'PASS', 'FAIL')):
            r = verdicts(C.check_controller(self.logs(**{'tree-before': tree}), {}, ctl, strict_profile='xp'))
            self.assertEqual((r['root-hub'], r['stick']), (root, stick))
        t = t.replace(r'problem=0 | USB\VID_46F4', r'problem=28 | USB\VID_46F4')
        for profile, verdict in (('xp', 'FAIL'), ('98se', 'PASS')):
            res = C.check_controller(self.logs(**{'tree-before': t}), {}, ctl, strict_profile=profile)
            self.assertEqual(verdicts(res)['stick'], verdict)

        evidence = {'tree-before': t.replace('| EHCI', '| USB 2.0 Enhanced Host Controller (RDC)')}
        for profile, verdict in (('xp', 'FAIL'), ('98se', 'PASS')):
            res = C.check_controller(evidence, {}, ctl, strict_profile=profile)
            self.assertEqual(verdicts(res)['service'], verdict)

    def test_wrong_service(self):
        r = verdicts(C.check_controller(self.logs(**{'pnp-names': PNP_OK.replace('rdcuehci', 'usbehci')}),
                                        {}, C.resolve('ich9')))
        self.assertEqual(r['service'], 'FAIL')

    def test_service_from_registry(self):
        lg = self.logs(ctlreg=REG_EHCI)
        del lg['pnp-names']
        self.assertEqual(verdicts(C.check_controller(lg, {}, C.resolve('ich9')))['service'], 'PASS')

    def test_registry_of_utf16_read_as_latin1(self):
        t = ('\xff\xfe' + REG_EHCI).encode('utf-16-le').decode('latin-1')
        lg = self.logs(ctlreg=t)
        del lg['pnp-names']
        self.assertEqual(verdicts(C.check_controller(lg, {}, C.resolve('ich9')))['service'], 'PASS')

    def test_registry_of_other_devices_only(self):
        t = 'Windows Registry Editor Version 5.00\r\n\r\n' + REG_OTHER
        lg = self.logs(ctlreg=t)
        del lg['pnp-names']
        self.assertEqual(verdicts(C.check_controller(lg, {}, C.resolve('ich9')))['service'], 'NOT READ')

    def test_xhci_root_hub(self):
        t = TREE_OK.replace('PCI\\VEN_8086&DEV_293A&SUBSYS_11001AF4&REV_03', 'PCI\\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_00')
        t = t.replace('USB\\ROOT_HUB20', 'USB\\RDCUXHCI_ROOT_HUB')
        lg = {'tree-after': t, 'pnp-names': PNP_OK.replace('rdcuehci', 'rdcuxhci').replace('VEN_8086&DEV_293A', 'VEN_1B36&DEV_000D')}
        r = verdicts(C.check_controller(lg, {}, C.resolve()))
        self.assertEqual(r['root-hub'], 'PASS')
        self.assertEqual(r['service'], 'PASS')

    def test_ehci_root_hub(self):
        t = TREE_OK.replace('USB\\ROOT_HUB20', 'USB\\RDCUEHCI_ROOT_HUB')
        r = verdicts(C.check_controller(self.logs(**{'tree-after': t}), {}, C.resolve('ich9')))
        self.assertEqual(r['root-hub'], 'PASS')

    def test_guest_failure_counts(self):
        r = verdicts(C.check_controller(self.logs(), {'stick-before-write': ('FAIL', 'copy exit 1'),
                                                      'kbd-before': ('PASS', 'token')}, C.resolve('ich9')))
        self.assertEqual(r['guest:stick-before-write'], 'FAIL')
        self.assertEqual(r['guest:kbd-before'], 'PASS')
        self.assertEqual(C.verdict_code(C.check_controller(self.logs(), {'x': ('FAIL', '')}, C.resolve('ich9'))), 1)

    def test_find_prints_bare_ids(self):
        lg = {'ctl': 'PCI\\VEN_8086&DEV_293A&SUBSYS_11001AF4&REV_03\\3&0\n', 'stk': 'USB\\VID_46F4&PID_0001\\1\n'}
        r = verdicts(C.check_controller(lg, {}, C.resolve('ich9')))
        self.assertEqual(r['controller'], 'PASS')
        self.assertEqual(r['stick'], 'PASS')
        for diag in ('\n', 'E0CM: CFGMGR32.DLL lacks the tree functions\n'):
            lg = {'ctl': diag, 'stk': diag}
            r = verdicts(C.check_controller(lg, {}, C.resolve('ich9')))
            self.assertEqual(r['controller'], 'FAIL')
            self.assertEqual(r['stick'], 'FAIL')

    def test_service_not_read(self):
        lg = self.logs()
        del lg['pnp-names']
        self.assertEqual(verdicts(C.check_controller(lg, {}, C.resolve('ich9')))['service'], 'NOT READ')

    def test_no_stick_wanted(self):
        r = verdicts(C.check_controller(self.logs(), {}, C.resolve('ich9'), want_stick=False))
        self.assertNotIn('stick', r)

    def test_stick_problem(self):
        t = TREE_OK.replace('problem=0 | USB\\VID_46F4', 'problem=10 | USB\\VID_46F4')
        r = verdicts(C.check_controller(self.logs(**{'tree-after': t}), {}, C.resolve('ich9')))
        self.assertEqual(r['stick'], 'FAIL')

    def test_driver_file_fail_passed_on(self):
        r = verdicts(C.check_controller(self.logs(), {'driver-file': ('FAIL', 'no file')}, C.resolve('ich9')))
        self.assertEqual(r['guest:driver-file'], 'FAIL')

    def test_mismatched_inf_must_not_bind(self):
        c = C.resolve('ich9', 'rdcuxhci.inf')
        lg = self.logs(**{'pnp-names': PNP_OK.replace('rdcuehci', 'usbehci')})
        r = verdicts(C.check_controller(lg, {}, c))
        self.assertEqual(r['service'], 'PASS')
        self.assertEqual(r['root-hub'], 'NOT READ')
        lg = self.logs(**{'pnp-names': PNP_OK.replace('rdcuehci', 'rdcuxhci')})
        self.assertEqual(verdicts(C.check_controller(lg, {}, c))['service'], 'FAIL')


PARENT = ('[HKEY_CURRENT_USER\\Software\\RDC]\r\n"RigMark"="1"\r\n\r\n')
HEAD = 'Windows Registry Editor Version 5.00\r\n\r\n'
OLDK = ('[HKEY_CURRENT_USER\\Software\\RDC\\RDCUTREE]\r\n'
        '"View"=dword:00000002\r\n"Splitter"=dword:000000c8\r\n"Window"=hex:0a,00,00,00,14,00,00,00,\\\r\n'
        '  80,02,00,00,e0,01,00,00\r\n"QuickSaveKey"=dword:0003007a\r\n\r\n')
NEWK = OLDK.replace('RDCUTREE]', 'RDCUTR32]')
TAIL = ('[HKEY_CURRENT_USER\\Software\\RDC\\ZZRIG]\r\n"RigMark"="1"\r\n\r\n')
RDC0 = HEAD + PARENT + OLDK + TAIL
RDC1 = HEAD + PARENT + NEWK + TAIL
RDC2 = HEAD + PARENT + TAIL
LINES_OK = ['E0 EXIT install 3', 'E0 EXIT start1 0', 'E0 EXIT uninstall-list 0',
            'E0 TREE-FIXTURE genuine', 'E0 FILE 0 present', 'E0 FILE list present',
            'E0 EXIT uninstall 0', 'E0 FILE 2 absent', 'E0 END']
REMOVED = r'C:\RDCUSB\RDCUTREE.EXE removed.'
DEFERRED = r'C:\RDCUSB\RDCUTREE.EXE is in use: it will be deleted at the restart.'
LINES_RESTART = LINES_OK[:-3] + [
    'E0 EXIT uninstall 3', 'E0 FILE 2 present', 'E0 RESTART trkey', 'E0 POWEROFF',
    'E0 BOOT 9x', 'E0 PHASE 3 trkey-restart', 'E0 FILE 3 absent', 'E0 END',
]
LIST = '\n'.join([
    r"(/list) (HKCU\Software\RDC\RDCUTREE) would be removed.",
    r"(/list) (HKCU\Software\RDC\RDCUTR32) would be removed.",
    r'(/list) C:\RDCUSB\RDCUTREE.EXE would be closed and deleted.',
])


def trlogs(**kw):
    both = HEAD + PARENT + OLDK + NEWK + TAIL
    d = {'rdc0': RDC0, 'list': LIST, 'rdc1': RDC1, 'rdc2': RDC2,
         'rdcbeforelist': both, 'rdcafterlist': both, 'uninstall': REMOVED}
    d.update(kw)
    return d


class Trkey(unittest.TestCase):
    def test_all_pass(self):
        r = verdicts(C.check_trkey(trlogs(), LINES_OK))
        self.assertEqual(set(r.values()), {'PASS'})
        self.assertEqual(len(r), 12)

    def test_foreign_fixture(self):
        lines = [line.replace('genuine', 'foreign').replace('2 absent', '2 present')
                 for line in LINES_OK]
        log = trlogs(list='\n'.join(LIST.splitlines()[:2]),
                     uninstall=r'C:\RDCUSB\RDCUTREE.EXE: no RDC USB Tree identity; kept')
        self.assertEqual(set(verdicts(C.check_trkey(log, lines, 'foreign')).values()), {'PASS'})
        self.assertEqual(verdicts(C.check_trkey(log, lines))['tree-fixture'], 'FAIL')
        self.assertEqual(verdicts(C.check_trkey(dict(log, list=LIST), lines, 'foreign'))['list-names'], 'FAIL')
        self.assertEqual(verdicts(C.check_trkey(dict(log, uninstall=''), lines, 'foreign'))['uninstall-exe'], 'FAIL')

    def test_uninstall_log_timestamps(self):
        cases = (
            ('genuine', REMOVED, 'absent'),
            ('foreign', r'C:\RDCUSB\RDCUTREE.EXE: no RDC USB Tree identity; kept', 'present'),
        )
        for fixture, message, state in cases:
            with self.subTest(fixture=fixture):
                lines = [line.replace('genuine', fixture).replace('2 absent', '2 ' + state)
                         for line in LINES_OK] + ['E0 POWEROFF']
                preview = LIST if fixture == 'genuine' else '\n'.join(LIST.splitlines()[:2])
                log = trlogs(list=preview, uninstall='[15:13:46.123] ' + message + '\r\n')
                self.assertEqual(verdicts(C.check_trkey(log, lines, fixture))['uninstall-exe'], 'PASS')
                for bad in ('Earlier: ' + message, message + ' Failed.'):
                    log['uninstall'] = '[15:13:46.123] ' + bad + '\r\n'
                    self.assertEqual(verdicts(C.check_trkey(log, lines, fixture))['uninstall-exe'], 'FAIL')

    def test_preview_wraps_at_79_columns(self):
        # The longer preview form wraps before "would be removed".
        preview_lines = [line.replace('(/list) (HKCU', "(/list) RDC USB Tree's settings for this user (HKCU")
                         for line in LIST.splitlines()]
        console = [part for line in preview_lines
                   for part in textwrap.wrap(line, width=79, break_long_words=False)]
        self.assertGreater(len(console), len(preview_lines))
        stamped = ['[15:13:45.012] ' + line for line in console]
        for preview in (stamped, console + stamped):
            log = trlogs(list='\r\n'.join(preview) + '\r\n')
            self.assertEqual(verdicts(C.check_trkey(log, LINES_OK))['list-names'], 'PASS')

    def test_wrapped_uninstall_log(self):
        log = trlogs(uninstall='[15:13:46.123] ' + DEFERRED.replace(
            'restart.', '\r\n[15:13:46.124]   restart.') + '\r\n')
        self.assertEqual(verdicts(C.check_trkey(log, LINES_RESTART))['uninstall-exe'], 'PASS')

    def test_restart_allows_final_poweroff(self):
        for message, state in ((DEFERRED, 'present'), (REMOVED, 'absent')):
            with self.subTest(state=state):
                lines = [line.replace('2 present', '2 ' + state)
                         for line in LINES_RESTART] + ['E0 POWEROFF']
                log = trlogs(uninstall=message)
                self.assertEqual(verdicts(C.check_trkey(log, lines))['uninstall-exe'], 'PASS')
                bad = lines[:-2] + ['E0 POWEROFF'] + lines[-2:]
                self.assertEqual(verdicts(C.check_trkey(log, bad))['uninstall-exe'], 'FAIL')

    def test_9x_capture_order(self):
        # 98 SE and ME emitted the same REGEDIT4 sections after /report
        # and /list. ZZRIG precedes the keys created during phase 2.
        migrated = HEAD + PARENT + TAIL + NEWK.replace(',\\\r\n  ', ',')
        around_list = migrated + OLDK.replace(',\\\r\n  ', ',')
        logs = trlogs(rdc1=migrated, rdcbeforelist=around_list, rdcafterlist=around_list)
        lines = [line.replace('2 present', '2 absent') for line in LINES_RESTART] + ['E0 POWEROFF']
        self.assertEqual(set(verdicts(C.check_trkey(logs, lines)).values()), {'PASS'})

    def test_list_snapshots_independent_of_migration_export(self):
        log = trlogs()
        del log['rdc1']
        result = verdicts(C.check_trkey(log, LINES_OK))
        self.assertEqual(result['list-kept'], 'PASS')
        self.assertEqual(result['moved'], 'FAIL')
        self.assertEqual(result['old-gone'], 'FAIL')

    def test_truncated_export_with_parent_mark(self):
        for post_start in (HEAD + PARENT + NEWK, HEAD + PARENT + NEWK +
                           TAIL.replace('"RigMark"="1"\r\n', '')):
            log = trlogs(rdc1=post_start, rdc2=HEAD + PARENT)
            result = verdicts(C.check_trkey(log, LINES_OK))
            for check in ('moved', 'old-gone', 'uninstall-keys'):
                with self.subTest(check=check, export=post_start):
                    self.assertEqual(result[check], 'FAIL')

    def test_genuine_requires_a_successful_copy_marker(self):
        lines = [line for line in LINES_OK if not line.startswith('E0 TREE-FIXTURE')]
        for markers in ([], ['E0 TREE-FIXTURE copy-failed'], ['E0 TREE-FIXTURE foreign'],
                        ['E0 TREE-FIXTURE genuine'] * 2):
            self.assertEqual(verdicts(C.check_trkey(trlogs(), lines + markers))['tree-fixture'], 'FAIL')
        self.assertEqual(verdicts(C.check_trkey(trlogs(), LINES_OK, None))['tree-fixture'], 'FAIL')

    def test_restart_requires_new_boot_and_final_absence(self):
        log = trlogs(uninstall=DEFERRED)
        self.assertEqual(set(verdicts(C.check_trkey(log, LINES_RESTART)).values()), {'PASS'})
        for i in range(len(LINES_OK) - 2, len(LINES_RESTART)):
            with self.subTest(missing=LINES_RESTART[i]):
                bad = LINES_RESTART[:i] + LINES_RESTART[i + 1:]
                self.assertEqual(verdicts(C.check_trkey(log, bad))['uninstall-exe'], 'FAIL')
        for bad in (
            [line.replace('3 absent', '3 present') for line in LINES_RESTART],
            LINES_RESTART[:-2] + ['E0 FILE 3 present'] + LINES_RESTART[-2:],
            LINES_RESTART[:-4] + ['E0 FILE 3 absent'] + LINES_RESTART[-4:-2] + LINES_RESTART[-1:],
        ):
            self.assertEqual(verdicts(C.check_trkey(log, bad))['uninstall-exe'], 'FAIL')

    def test_restart_requires_installer_disposition_for_the_legacy_file(self):
        for log in ('', REMOVED, DEFERRED.replace('RDCUTREE.EXE', 'RDCUTR32.EXE')):
            self.assertEqual(verdicts(C.check_trkey(trlogs(uninstall=log), LINES_RESTART))['uninstall-exe'], 'FAIL')
        self.assertEqual(verdicts(C.check_trkey(trlogs(uninstall=''), LINES_OK))['uninstall-exe'], 'FAIL')

    def test_parse_continuation(self):
        k = C.parse_reg(RDC0)['software\\rdc\\rdcutree']
        self.assertEqual(k['window'], 'hex:0a,00,00,00,14,00,00,00,80,02,00,00,e0,01,00,00')
        self.assertEqual(k['quicksavekey'], 'dword:0003007a')

    def test_not_moved(self):
        r = verdicts(C.check_trkey(trlogs(rdc1=HEAD + PARENT + OLDK + TAIL), LINES_OK))
        self.assertEqual(r['moved'], 'FAIL')
        self.assertEqual(r['old-gone'], 'FAIL')

    def test_both_keys_after_the_start(self):
        r = verdicts(C.check_trkey(trlogs(rdc1=HEAD + PARENT + NEWK + OLDK + TAIL), LINES_OK))
        self.assertEqual(r['moved'], 'PASS')
        self.assertEqual(r['old-gone'], 'FAIL')

    def test_value_lost(self):
        r = verdicts(C.check_trkey(trlogs(rdc1=RDC1.replace('"Splitter"=dword:000000c8\r\n', '')), LINES_OK))
        self.assertEqual(r['moved'], 'FAIL')

    def test_value_changed(self):
        r = verdicts(C.check_trkey(trlogs(rdc1=RDC1.replace('00000002', '00000003')), LINES_OK))
        self.assertEqual(r['moved'], 'FAIL')

    def test_nothing_planted(self):
        r = verdicts(C.check_trkey(trlogs(rdc0=HEAD + PARENT + TAIL), LINES_OK))
        self.assertEqual(r['planted'], 'FAIL')
        self.assertEqual(r['moved'], 'FAIL')

    def test_new_key_there_before_start(self):
        r = verdicts(C.check_trkey(trlogs(rdc0=HEAD + PARENT + OLDK + NEWK + TAIL), LINES_OK))
        self.assertEqual(r['planted'], 'FAIL')

    def test_planted_exe_missing(self):
        r = verdicts(C.check_trkey(trlogs(), ['E0 FILE 2 absent']))
        self.assertEqual(r['planted'], 'FAIL')

    def test_uninstall_leaves_a_key(self):
        r = verdicts(C.check_trkey(trlogs(rdc2=HEAD + PARENT + OLDK + TAIL), LINES_OK))
        self.assertEqual(r['uninstall-keys'], 'FAIL')
        r = verdicts(C.check_trkey(trlogs(rdc2=HEAD + PARENT + NEWK + TAIL), LINES_OK))
        self.assertEqual(r['uninstall-keys'], 'FAIL')

    def test_uninstall_leaves_exe(self):
        r = verdicts(C.check_trkey(trlogs(), ['E0 FILE 0 present', 'E0 FILE 2 present']))
        self.assertEqual(r['uninstall-exe'], 'FAIL')

    def test_list_names_one_only(self):
        r = verdicts(C.check_trkey(trlogs(**{'list': 'Software\\RDC\\RDCUTR32 only'}), LINES_OK))
        self.assertEqual(r['list-names'], 'FAIL')

    def test_list_must_leave_both_keys_and_the_file(self):
        for after in (RDC0, RDC1, HEAD + PARENT + OLDK + NEWK.replace('00000002', '00000001') + TAIL):
            r = verdicts(C.check_trkey(trlogs(rdcafterlist=after), LINES_OK))
            self.assertEqual(r['list-kept'], 'FAIL')
        self.assertEqual(verdicts(C.check_trkey(trlogs(), [line for line in LINES_OK if 'FILE list' not in line]))['list-kept'], 'FAIL')

    def test_commands_must_return_expected_status(self):
        for name in ('install', 'start1', 'uninstall-list', 'uninstall'):
            lines = [line for line in LINES_OK if not line.startswith('E0 EXIT %s ' % name)]
            for status in ('missing', '1'):
                recorded = lines if status == 'missing' else lines + ['E0 EXIT %s %s' % (name, status)]
                self.assertEqual(verdicts(C.check_trkey(trlogs(), recorded))['exit:' + name], 'FAIL')

    def test_failed_export_is_no_evidence(self):
        # Both marks are needed to check that a key is gone.
        for bad in (None, '', HEAD, HEAD + TAIL, HEAD + PARENT + TAIL.replace('="1"', '="0"')):
            lg = trlogs()
            if bad is None:
                del lg['rdc2']
                del lg['rdc1']
            else:
                lg['rdc2'] = bad
                lg['rdc1'] = bad
            r = verdicts(C.check_trkey(lg, LINES_OK))
            self.assertEqual(r['uninstall-keys'], 'FAIL')
            self.assertEqual(r['old-gone'], 'FAIL')
            self.assertEqual(r['moved'], 'FAIL')

    def test_both_marks_must_be_in_hkcu(self):
        log = trlogs(rdc2=RDC2.replace('HKEY_CURRENT_USER', 'HKEY_LOCAL_MACHINE', 1))
        self.assertEqual(verdicts(C.check_trkey(log, LINES_OK))['uninstall-keys'], 'FAIL')

    def test_matching_list_snapshots_must_contain_both_keys_and_values(self):
        partial = HEAD + PARENT + OLDK + NEWK.replace('"Splitter"=dword:000000c8\r\n', '') + TAIL
        for snapshot in (RDC0, RDC1, partial):
            logs = trlogs(rdcbeforelist=snapshot, rdcafterlist=snapshot)
            self.assertEqual(verdicts(C.check_trkey(logs, LINES_OK))['list-kept'], 'FAIL')

    def test_missing_evidence_fails(self):
        lg = trlogs()
        del lg['list']
        r = verdicts(C.check_trkey(lg, ['E0 FILE 0 present']))
        self.assertEqual(r['list-names'], 'FAIL')
        self.assertEqual(r['uninstall-exe'], 'FAIL')
        self.assertEqual(C.verdict_code(C.check_trkey(lg, ['E0 FILE 0 present'])), 1)

    def test_utf16_export(self):
        t = ('\xff\xfe' + RDC1).encode('utf-16-le').decode('latin-1')
        r = verdicts(C.check_trkey(trlogs(rdc1=t), LINES_OK))
        self.assertEqual(r['moved'], 'PASS')


class Sources(unittest.TestCase):
    """The rigs' files carry the option and the steps."""

    def src(self, *p):
        with open(os.path.join(HERE, *p), encoding='latin-1') as f:
            return f.read()

    def test_tree_takes_the_options(self):
        self.assertIn('ctlopt.add_args', self.src('tree', 'run_tree.py'))

    def test_trkey_files_said(self):
        self.assertTrue('E0 FILE' in self.src('tree', 'guest', 'KLEG.CMD'))
        self.assertTrue('E0 FILE' in self.src('tree', 'guest', 'K9FILES.BAT'))
        self.assertTrue('K9FILES' in self.src('tree', 'guest', 'KLEG.BAT'))

    def test_trkey_scripts(self):
        for n in ('KLEG.CMD', 'KLEG.BAT'):
            t = self.src('tree', 'guest', n)
            t = '\n'.join(line for line in t.lower().splitlines() if not line.startswith('rem '))
            markers = ('start1 none /report', 'rdc1', 'rdcblist', '/uninstall /list',
                       'rdcalist', '/uninstall /yes', 'rdc2')
            self.assertEqual(sorted(t.index(w) for w in markers), [t.index(w) for w in markers], n)
            for w in ('rdcutree.reg', '/uninstall', 'e0 end'):
                self.assertTrue(w in t, n + ' ' + w)


if __name__ == '__main__':
    unittest.main()
