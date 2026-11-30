"""Host readback tests for the Device Manager wizard leg."""

import unittest

from inst_run import manual_driver_checks


class ManualRollback(unittest.TestCase):
    def setUp(self):
        self.lines = ['R EXIT manual-install 0', 'R EXIT manual-rollback 0']
        self.logs = {
            'ctrl-native-before': '    InfPath = "usbxhci.inf"',
            'ctrl-take-boot': '    InfPath = "oem42.inf"',
            'ctrl-take-afterrestart': '    InfPath = "USBXHCI.INF"',
            'manual-install': ('UI invoke Have Disk...\n'
                               'UI completed Windows has successfully updated your drivers'),
            'manual-rollback': ('UI invoke Roll Back Driver\n'
                                'UI completed Roll Back Driver confirmation'),
        }

    def test_driver_and_wizard_readback(self):
        self.assertTrue(all(manual_driver_checks(self.lines, self.logs).values()))

    def test_inbox_still_active_after_update(self):
        self.logs['ctrl-take-boot'] = self.logs['ctrl-native-before']
        self.assertFalse(manual_driver_checks(self.lines, self.logs)['active-infs'])

    def test_no_confirmed_rollback(self):
        self.logs['manual-rollback'] = 'UI invoke Roll Back Driver'
        self.assertFalse(manual_driver_checks(self.lines, self.logs)['roll-back-driver'])


if __name__ == '__main__':
    unittest.main()
