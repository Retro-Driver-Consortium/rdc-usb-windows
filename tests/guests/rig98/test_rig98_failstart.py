"""Host tests of failed-start snapshots, reports and login file checks.
Run with python -B -I; no guest."""
import os
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..'))
import run_rig98 as rig        # noqa: E402
from rigcore import sfr        # noqa: E402

VER = sfr.version_word(0, 1, 7, 0)


def rec(step, status, detail, text, flags, attempt, bar=True):
    w = [0x52465352, 1, 96, 1, VER, step, status, detail, 0,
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


def snap(problem, status, record):
    pci = ('[HKEY_LOCAL_MACHINE\\Enum\\PCI\\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01\\BUS_00&DEV_04&FUNC_00]\r\n'
           '"Driver"="USB\\\\0001"\r\n')
    cls = '[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\USB\\0001]\r\n"DriverDesc"="x"\r\n'
    if record is not None:
        cls += hexval(record) + '\r\n'
    dyn = ('[HKEY_DYN_DATA\\Config Manager\\Enum\\C29A1234]\r\n'
           '"HardWareKey"="PCI\\\\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01\\\\BUS_00&DEV_04&FUNC_00"\r\n'
           '"Problem"=hex:%02x,00,00,00\r\n"Status"=hex:%02x,00,00,00\r\n' % (problem, status))
    return {'enum-pci': pci, 'class-usb': cls, 'dyn': dyn}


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

        reading = rig.Rig.__new__(rig.Rig)
        reading.a = SimpleNamespace(controller='ich9', msd_trace=False)
        reading.dir = 'run'
        reading.real = None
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


class CollectedReport(unittest.TestCase):
    def test_report_passes(self):
        self.assertEqual(rig.collect_row(FREP)['status'], 'PASS')

    def test_report_requires_origin_and_ordered_sections(self):
        for body in (FREP.replace("Setup's log", ''), FREP.replace('Made by: /report', 'Made by: File > Save Report')):
            with self.subTest(body=body):
                self.assertEqual(rig.collect_row(body)['status'], 'FAIL')
        self.assertEqual(rig.collect_row('')['status'], 'not read')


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
