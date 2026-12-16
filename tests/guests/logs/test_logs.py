"""Host tests for the log reader."""

import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import run_logs


LEGACY = (
    '      Driver log (rdcuxhci)\r\n'
    '          | RDC USB driver log\r\n'
    '          |   Log (1 records since the start):\r\n'
    '          | start.bar=00000001\r\n'
    '      Root hub\r\n'
)
UNIFIED = (
    'RDC USB Tree 0.1.8.0 - report\r\nMade by: /report\r\n\r\n'
    'USB host controllers (2)\r\n========================\r\n'
    'Controller 1 of 2: QEMU xHCI\r\n'
    'rdcuxhci driver log\r\n'
    "  The controller's log, oldest first:\r\n"
    'start.bar=00000001\r\n'
    'Controller 2 of 2: Other xHCI\r\n'
    'rdcuxhci driver log\r\n'
    "  The controller's log, oldest first:\r\n"
    'start.bar=00000002\r\n'
    "Setup's log\r\n===========\r\n"
    'start.bar=00000003\r\n'
    'The device tree\r\n===============\r\n'
    '      Driver log (rdcuxhci)\r\n'
    '          | The driver log is in the USB host controllers part above.\r\n'
    'End of the report.\r\n'
)


class LogSection(unittest.TestCase):
    def test_both_report_layouts(self):
        for text in (LEGACY, UNIFIED):
            with self.subTest(text=text):
                self.assertEqual(run_logs.log_lines(run_logs.section(text)), ['start.bar=00000001'])

    def test_new_report_never_falls_back_to_the_tree_log(self):
        text = UNIFIED.replace('rdcuxhci driver log', 'no driver log')
        text = text.replace('End of the report.', LEGACY + 'End of the report.')
        self.assertEqual(run_logs.section(text), [])


if __name__ == '__main__':
    unittest.main()
