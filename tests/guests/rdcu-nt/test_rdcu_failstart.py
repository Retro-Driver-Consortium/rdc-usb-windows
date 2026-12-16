"""Host fixtures for the unified failed-start reports."""
import os
import sys
import unittest
from unittest.mock import Mock

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import run_rdcu as rig        # noqa: E402


REPORT = (
    'RDC USB Tree 0.1.8.0 - report\r\n'
    'Windows 5.1, 2001-01-01 00:00, 1 minutes since Windows started\r\n'
    'Made by: /report\r\n\r\n'
    'USB host controllers (1)\r\n\r\nController 1 of 1: QEMU xHCI\r\n'
    '  Problem code:  10\r\n  Resources:     none allocated\r\n'
    '  Start failure: another step of the start failed.\r\n'
    "  Detail:        the test build's RdcUsbQemuStartFailLate\r\n\r\n"
    'rdcuxhci driver log\r\n  The log cannot be read while the controller is not started\r\n'
    "\r\nSetup's log\r\n\r\nThe device tree\r\n"
    '0 USB devices, 0 Thunderbolt/USB4 devices\r\nLogging levels\r\nSettings\r\n'
    'QEMU xHCI  (rdcuxhci)  not started (Code 10)\r\n  Driver log (rdcuxhci)\r\n'
    '    The driver log is in the USB host controllers part above.\r\n\r\nEnd of the report.\r\n'
)
CLEARED = REPORT.replace('  not started (Code 10)', '').replace(
    '  The log cannot be read while the controller is not started', '  Controller:  xHCI').replace(
    'End of the report.', '  Root hub - 4 ports\r\nEnd of the report.')


LOGIN_CHECKS = ('failstart-login-nofile', 'failstart-cleared-nofile', 'failstart-collect-refused')


def report_checks(checks=None, exit_code='2', **logs):
    reading = Mock()
    reading.logs.return_value = dict({
        'report-failstart': REPORT, 'report-failstart-cleared': CLEARED,
        'collect-failstart': REPORT, 'collect-refused': 'Unknown switch /collect.',
    }, **logs)
    reading.all_lines.return_value = [
        'R EXIT %s 0' % tag for tag in ('report-failstart', 'report-failstart-cleared', 'collect-failstart')
    ] + ['R CHECK %s' % check for check in (
        ('%s PASS' % name for name in LOGIN_CHECKS) if checks is None else checks)]
    if exit_code is not None:
        reading.all_lines.return_value.append('R EXIT collect-refused ' + exit_code)
    return [line for line in rig.check_fail_start(reading, tree=True)
            if not line.startswith(('HOST CHECK failstart record:', 'HOST CHECK failstart cleared record:'))]


class UnifiedReport(unittest.TestCase):
    def test_failed_and_cleared_reports_pass(self):
        self.assertEqual(report_checks(), [])

    def test_failed_report_requires_content_in_the_right_parts(self):
        log = 'rdcuxhci driver log'
        record = 'Start failure: another step of the start failed.'
        for body in (REPORT.replace(log, '').replace('Settings', 'Settings\r\n' + log),
                     REPORT.replace(record, '').replace('Settings', 'Settings\r\n' + record),
                     REPORT.replace('The driver log is in the USB host controllers part above.', ''),
                     REPORT.replace("Setup's log", 'The report'),
                     REPORT.replace('End of the report.', 'End of the report. Incomplete: device tree.')):
            with self.subTest(body=body):
                self.assertTrue(any(line.startswith('HOST CHECK report-failstart:')
                                    for line in report_checks(**{'report-failstart': body})))

    def test_second_report_requires_report_origin(self):
        body = REPORT.replace('Made by: /report', 'Made by: File > Save Report')
        self.assertTrue(any(line.startswith('HOST CHECK collect-failstart:')
                            for line in report_checks(**{'collect-failstart': body})))

    def test_cleared_report_requires_log_in_controllers_and_pointer_in_tree(self):
        for field in ('rdcuxhci driver log', 'The driver log is in the USB host controllers part above.'):
            self.assertTrue(any(line.startswith('HOST CHECK report-failstart-cleared:')
                                for line in report_checks(**{'report-failstart-cleared': CLEARED.replace(field, '')})))

    def test_boot_interrupt_notes_are_in_the_controllers_part(self):
        body = CLEARED.replace('rdcuxhci driver log', 'rdcuxhci driver log\r\nintr.delivery=00000001')
        body = body.replace('Settings', 'Settings\r\nintr.delivery=00000002')
        legacy = ('      Driver log (rdcuxhci)\r\n'
                  '          | RDC USB driver log\r\n'
                  '          | intr.delivery=00000001\r\n'
                  '      Root hub\r\n'
                  'end of device report\r\n')
        for report in (body, legacy):
            with self.subTest(report=report):
                self.assertEqual(rig.interrupt_notes(rig.tree_report.xhci_log_text(report)), {'intr.delivery': [1]})

class LoginChecks(unittest.TestCase):
    def test_both_phases_and_collect_refusal_pass(self):
        self.assertEqual(report_checks(), [])

    def test_each_guest_check_requires_pass(self):
        for name in LOGIN_CHECKS:
            other_checks = ['%s PASS' % other for other in LOGIN_CHECKS if other != name]
            for result in ([], ['%s FAIL' % name], ['%s PASS' % name, '%s FAIL' % name]):
                with self.subTest(name=name, result=result):
                    self.assertEqual(report_checks(checks=other_checks + result),
                                     ['HOST CHECK %s not passed' % name])

    def test_collect_refusal_requires_unknown_switch_and_nonzero_exit(self):
        for code, output in (('0', 'Unknown switch /collect.'), (None, 'Unknown switch /collect.'),
                             ('2', ''), ('2', 'Other error')):
            with self.subTest(code=code, output=output):
                self.assertEqual(report_checks(exit_code=code, **{'collect-refused': output}),
                                 ['HOST CHECK failstart-collect-refused: expected Unknown switch and a nonzero exit'])


if __name__ == '__main__':
    unittest.main()
