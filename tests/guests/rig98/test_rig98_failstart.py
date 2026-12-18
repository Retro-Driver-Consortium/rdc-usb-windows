"""Host tests of failed-start snapshots, reports and login file checks.
Run with python -I -B; no guest."""
import os
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..'))
import run_rig98 as rig        # noqa: E402
from rigcore import sfr        # noqa: E402

VER = sfr.version_word(0, 1, 7, 0)


def rec(step, status, detail, text, flags, attempt, bar=True, driver=sfr.DRV_XHCI):
    w = [0x52465352, 1, 96, driver, VER, step, status, detail, 0,
         0xFEBF0000 if bar else 0, 0, 0x4000 if bar else 0, 11 if bar else 0, 0x93 if bar else 0, flags, attempt]
    return b''.join(x.to_bytes(4, 'little') for x in w) + text + b'\0' * (32 - len(text))


FAILED = rec(14, 0xC0000001, 3, b'other', 0x80000003, 1)
CLEARED = rec(0, 0, 0, b'cleared', 0x80000000, 0, bar=False)


def hexval(b):
    h = ','.join('%02x' % x for x in b)
    parts, line = [], '"RdcUsbStartFailure"=hex:'
    for x in h.split(','):
        if len(line) > 70:
            parts.append(line + ',\\')
            line = '  ' + x
        else:
            line += ('' if line.endswith(':') else ',') + x
    return '\r\n'.join(parts + [line])


def snap(problem, status, record, kind='xhci'):
    pci = ('[HKEY_LOCAL_MACHINE\\Enum\\PCI\\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01\\BUS_00&DEV_04&FUNC_00]\r\n'
           '"Driver"="USB\\\\0001"\r\n')
    cls = '[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\USB\\0001]\r\n"DriverDesc"="x"\r\n'
    if record is not None:
        cls += hexval(record) + '\r\n'
    status_bytes = ','.join('%02x' % b for b in status.to_bytes(4, 'little'))
    dyn = ('[HKEY_DYN_DATA\\Config Manager\\Enum\\C29A1234]\r\n'
           '"HardWareKey"="PCI\\\\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01\\\\BUS_00&DEV_04&FUNC_00"\r\n'
           '"Problem"=hex:%02x,00,00,00\r\n"Status"=hex:%s\r\n' % (problem, status_bytes))
    c = rig.ev.CONTROLLERS[kind]
    hw = 'VEN_%s&DEV_%s' % c['ids']
    return {'enum-pci': pci.replace('VEN_1B36&DEV_000D', hw), 'class-usb': cls.replace('"x"', '"%s"' % c['desc']),
            'dyn': dyn.replace('VEN_1B36&DEV_000D', hw)}


FREP = (
    'RDC USB Tree 0.1.8.0 - report\r\n'
    'Windows 4.10 (98/ME), 2001-01-01 00:00, 1 minutes since Windows started\r\n'
    'Made by: /report\r\n\r\n'
    'USB host controllers (1)\r\n\r\nController 1 of 1: QEMU xHCI\r\n'
    '  Problem code:  10\r\n  Resources:     none allocated\r\n'
    '  Start failure: another step of the start failed.\r\n'
    "  Detail:        the test build's RdcUsbQemuStartFailLate\r\n\r\n"
    'rdcuxhci driver log\r\n  Controller:  xHCI, PCI 1B36:000D\r\n'
    "\r\nSetup's log\r\n\r\nThe device tree\r\n"
    '0 USB devices, 0 Thunderbolt/USB4 devices\r\nLogging levels\r\nSettings\r\n'
    'QEMU xHCI  (rdcuxhci)  not started (Code 10)\r\n  Driver log (rdcuxhci)\r\n'
    '    The driver log is in the USB host controllers part above.\r\n\r\nEnd of the report.\r\n'
)
CREP = FREP.replace('  not started (Code 10)', '').replace('  Problem code:  10', '  Problem code:  0').replace(
    '  Start failure: another step of the start failed.\r\n'
    "  Detail:        the test build's RdcUsbQemuStartFailLate\r\n", '').replace(
    'End of the report.', '  Root hub - 4 ports\r\nEnd of the report.')


def rows(**kw):
    a = dict(fsnap=snap(10, 0x02, FAILED), frep=FREP, csnap=snap(0, 0x0B, CLEARED), crep=CREP)
    a.update(kw)
    return {r['name']: r['status'] for r in rig.fail_rows('xhci', a['fsnap'], a['frep'], a['csnap'], a['crep'], VER)}


class StickTrace(unittest.TestCase):
    def test_trace_preserves_the_keyboard_and_stick(self):
        from types import SimpleNamespace

        reading = rig.Rig(SimpleNamespace(controller='ich9', guest='98se', stick_rw='drive',
                                          work='run', msd_trace=False))
        normal = reading.boot_args('use', True)
        reading.a.msd_trace = True
        traced = reading.boot_args('use', True)
        self.assertEqual(traced[:len(normal)], normal)
        self.assertIn('usb_msd_data_out', traced)
        self.assertEqual(os.path.basename(traced[-1]), 'msd-trace-use.log')


class FailStartRows(unittest.TestCase):
    def test_the_whole_reading_passes(self):
        self.assertEqual(set(rows().values()), {'PASS'})

    def test_the_record_is_read_from_the_controller_class_key(self):
        self.assertEqual(sfr.parse(rig.record_of('xhci', snap(10, 2, FAILED))), sfr.parse(FAILED))
        self.assertIsNone(rig.record_of('xhci', snap(10, 2, None)))

    def test_each_row_fails_on_its_own(self):
        self.assertEqual(rows(fsnap=snap(0, 0x0B, FAILED))['fail-code'], 'FAIL')
        self.assertEqual(rows(fsnap=snap(10, 2, rec(13, 0xC0000001, 3, b'other', 0x80000003, 1)))['fail-record'],
                         'FAIL')
        self.assertEqual(rows(frep=FREP.replace('not started', 'running'))['fail-tree'], 'FAIL')
        self.assertEqual(rows(frep=FREP.replace('  Controller:  xHCI, PCI 1B36:000D',
                                                '  The log cannot be read'))['fail-door-log'], 'FAIL')
        self.assertEqual(rows(csnap=snap(10, 2, CLEARED))['started'], 'FAIL')
        self.assertEqual(rows(csnap=snap(0, 0x0B, FAILED))['clear-record'], 'FAIL')
        self.assertEqual(rows(crep=FREP)['clear-tree'], 'FAIL')
        self.assertEqual(rows(frep='')['fail-tree'], 'not read')
        self.assertEqual(rows(fsnap=snap(22, 0x02, FAILED))['fail-code'], 'FAIL')
        nostatus = snap(10, 0x02, FAILED)
        nostatus['dyn'] = nostatus['dyn'].replace('"Status"=hex:02,00,00,00\r\n', '')
        self.assertEqual(rows(fsnap=nostatus)['fail-code'], 'FAIL')
        self.assertEqual(rows(frep=FREP.replace("RdcUsbQemuStartFailLate", 'thread'))['fail-tree'], 'FAIL')
        self.assertEqual(rows(frep=FREP.replace('(Code 10)', '(Code 22)'))['fail-tree'], 'FAIL')

    def test_the_log_and_record_belong_in_the_controllers_part(self):
        log = 'rdcuxhci driver log\r\n  Controller:  xHCI, PCI 1B36:000D'
        record = 'Start failure: another step of the start failed.'
        self.assertEqual(rows(frep=FREP.replace(log, '').replace('Settings', 'Settings\r\n' + log))['fail-door-log'],
                         'FAIL')
        self.assertEqual(rows(frep=FREP.replace(record, '').replace('Settings', 'Settings\r\n' + record))['fail-tree'],
                         'FAIL')
        for field in ('rdcuxhci driver log', 'The driver log is in the USB host controllers part above.'):
            self.assertEqual(rows(crep=CREP.replace(field, ''))['clear-tree'], 'FAIL')

    def test_the_fault_value_is_read_back(self):
        exp = '[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\RdcUsb]\r\n'
        self.assertEqual(rig.fault_value(exp + '"RdcUsbQemuStartFailLate"=dword:00000001\r\n'), 1)
        self.assertEqual(rig.fault_value(exp + '"RdcUsbQemuStartFailLate"=dword:00000000\r\n'), 0)
        self.assertIsNone(rig.fault_value(exp))
        other = '[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Other]\r\n'
        self.assertIsNone(rig.fault_value(other + '"RdcUsbQemuStartFailLate"=dword:00000001\r\n'))


class EhciFailStartRows(unittest.TestCase):
    def test_failed_door_has_the_shared_log_without_controller_identity(self):
        kind = 'ich9'
        failed = rec(14, 0xC0000001, 3, b'other', 0x80000003, 1, driver=sfr.DRV_EHCI)
        cleared = rec(0, 0, 0, b'cleared', 0x80000000, 0, bar=False, driver=sfr.DRV_EHCI)
        fsnap = snap(10, 2, failed, kind)
        csnap = snap(0, 0x0B, cleared, kind)
        desc = rig.ev.CONTROLLERS[kind]['desc']
        frep = FREP.replace('QEMU xHCI', desc).replace('rdcuxhci', 'rdcuehci').replace(
            '  Controller:  xHCI, PCI 1B36:000D', "  The driver's lines, oldest first:\r\n  (empty)")
        crep = CREP.replace('QEMU xHCI', desc).replace('rdcuxhci', 'rdcuehci').replace(
            'Controller:  xHCI, PCI 1B36:000D', 'Controller:  EHCI, PCI 8086:293A')
        self.assertEqual(rig.ev.check_install(kind, fsnap)['status'], 'PASS')
        self.assertEqual({r['status'] for r in rig.fail_rows(kind, fsnap, frep, csnap, crep, VER)}, {'PASS'})
        self.assertEqual(rig.collect_row(frep, kind, fsnap)['status'], 'PASS')

        for snapshot, report, check in (
            (snap(10, 2, FAILED, kind), frep, 'fail-record'),
            (fsnap, frep.replace('Driver log (rdcuehci)', 'Driver log (rdcuxhci)'), 'fail-tree'),
            (fsnap, frep.replace("The driver's lines, oldest first:", 'The log could not be read'), 'fail-door-log'),
        ):
            statuses = {r['name']: r['status'] for r in rig.fail_rows(kind, snapshot, report, csnap, crep, VER)}
            self.assertEqual(statuses[check], 'FAIL')

    def test_core_fault_and_altered_copies(self):
        kind = 'ich9'
        detail = 0xFFFFFFF3
        failed = rec(13, 0xC0000182, detail, b'controller initialisation', 0x80000003, 1,
                     driver=sfr.DRV_EHCI)
        cleared = rec(0, 0, 0, b'cleared', 0x80000000, 0, bar=False, driver=sfr.DRV_EHCI)
        fsnap, csnap = snap(10, 2, failed, kind), snap(0, 0x0B, cleared, kind)
        desc = rig.ev.CONTROLLERS[kind]['desc']
        frep = FREP.replace('QEMU xHCI', desc).replace('rdcuxhci', 'rdcuehci').replace(
            '  Controller:  xHCI, PCI 1B36:000D', "  The driver's lines, oldest first:\r\n  (empty)").replace(
            'another step of the start failed.', "the controller's initialisation failed.").replace(
            "the test build's RdcUsbQemuStartFailLate", 'code -13')
        crep = CREP.replace('QEMU xHCI', desc).replace('rdcuxhci', 'rdcuehci').replace(
            'Controller:  xHCI, PCI 1B36:000D', 'Controller:  EHCI, PCI 8086:293A')

        def read(snapshot, report, debugcon='', core_fail=True):
            return {r['name']: r['status'] for r in
                    rig.fail_rows(kind, snapshot, report, csnap, crep, VER, core_fail=core_fail, debugcon=debugcon)}

        self.assertEqual(set(read(fsnap, frep).values()), {'PASS'})
        self.assertEqual(rig.collect_row(frep, kind, fsnap, core_fail=True)['status'], 'PASS')

        deferred_snap = snap(33, 0x199866C6, failed, kind)
        deferred_report = frep.replace('Problem code:  10', 'Problem code:  33').replace('(Code 10)', '(Code 33)')
        self.assertEqual(read(deferred_snap, deferred_report)['fail-tree'], 'PASS')
        deferred = 'usbnt: controller take-over deferred: registers at febf1000, VMM state 00000000\n'
        reported = 'usbnt: power: the controller at febf1000 is reported failed\n'
        debugcon = deferred + reported
        self.assertEqual(set(read(deferred_snap, deferred_report, debugcon).values()), {'PASS'})
        self.assertEqual(rig.collect_row(deferred_report, kind, deferred_snap, core_fail=True)['status'], 'PASS')
        for altered_log in (reported, deferred, ''):
            with self.subTest(debugcon=altered_log):
                self.assertEqual(read(deferred_snap, deferred_report, altered_log)['fail-code'], 'FAIL')
        started_snap = snap(33, 0x199866CE, failed, kind)
        self.assertEqual(read(started_snap, deferred_report, debugcon)['fail-code'], 'FAIL')
        self.assertEqual(read(deferred_snap, deferred_report, debugcon, core_fail=False)['fail-code'], 'FAIL')
        for old, new in (('Problem code:  33', 'Problem code:  10'), ('(Code 33)', '(Code 10)')):
            with self.subTest(field=old):
                altered = deferred_report.replace(old, new)
                self.assertEqual(read(deferred_snap, altered, debugcon)['fail-tree'], 'FAIL')
                self.assertEqual(rig.collect_row(altered, kind, deferred_snap, core_fail=True)['status'], 'FAIL')
        for word in (5, 6, 7):
            changed = failed[:4 * word] + bytes(4) + failed[4 * word + 4:]
            self.assertEqual(read(snap(10, 2, changed, kind), frep)['fail-record'], 'FAIL')
        self.assertEqual(read(snap(3, 2, failed, kind), frep)['fail-code'], 'FAIL')
        altered = frep.replace('code -13', 'code -130')
        self.assertEqual(read(fsnap, altered)['fail-tree'], 'FAIL')
        self.assertEqual(rig.collect_row(altered, kind, fsnap, core_fail=True)['status'], 'FAIL')
        reg = ('[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\RdcUsb]\r\n'
               '"RdcUsbQemuStartFailLate"=dword:00000001\r\n'
               '"RdcUsbQemuCoreFail"=dword:00000000\r\n')
        self.assertEqual(rig.fault_value(reg, 'RdcUsbQemuCoreFail'), 0)
        self.assertEqual(rig.fault_value(reg), 1)


class CollectedReport(unittest.TestCase):
    snapshot = snap(10, 2, FAILED)

    def test_report_passes(self):
        self.assertEqual(rig.collect_row(FREP, 'xhci', self.snapshot)['status'], 'PASS')

    def test_report_requires_origin_and_ordered_sections(self):
        for body in (FREP.replace("Setup's log", ''), FREP.replace('Made by: /report', 'Made by: File > Save Report')):
            with self.subTest(body=body):
                self.assertEqual(rig.collect_row(body, 'xhci', self.snapshot)['status'], 'FAIL')
        self.assertEqual(rig.collect_row('', 'xhci', self.snapshot)['status'], 'not read')


class LoginNoFile(unittest.TestCase):
    def test_absence_is_checked_at_each_login(self):
        for name in ('login-nofile', 'clear-login-nofile'):
            with self.subTest(name=name):
                row = rig.login_nofile_row(name, ['RD CHECK failstart-login-nofile PASS'])
                self.assertEqual(row['name'], name)
                self.assertEqual(row['status'], 'PASS')

    def test_existing_file_fails_at_either_login(self):
        for name in ('login-nofile', 'clear-login-nofile'):
            with self.subTest(name=name):
                row = rig.login_nofile_row(name, ['RD CHECK failstart-login-nofile FAIL'])
                self.assertEqual(row['status'], 'FAIL')

    def test_no_result_is_not_read(self):
        for lines in ([], ['RD END'], ['RD CHECK failstart-login-nofile ']):
            with self.subTest(lines=lines):
                self.assertEqual(rig.login_nofile_row('login-nofile', lines)['status'], 'not read')


if __name__ == '__main__':
    unittest.main()
