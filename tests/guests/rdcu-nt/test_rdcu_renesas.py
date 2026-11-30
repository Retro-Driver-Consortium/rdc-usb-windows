"""Host checks for the XP Renesas start probe."""

import unittest
from types import SimpleNamespace
from unittest.mock import Mock, patch

from run_rdcu import Reading, renesas_model, renesas_verdict


PCI = r'PCI\VEN_1912&DEV_0014'
NOTE = 'rdcuxhci: start.renesas.nofirmware=00141912\n'
RING = 'rdcuxhci: susp.done.pool=00000002\n'
END = ['R PHASE 2 read', 'R END renesas', 'R POWEROFF']
HUB = 'device USB\\RDCUXHCI_ROOT_HUB\\0\n  status = 00000008, problem = 0 (started)\n'


def ctrl(status, problem):
    return 'device %s&REV_01\\0\n  status = %08X, problem = %d\n' % (PCI, status, problem)


class RenesasTests(unittest.TestCase):
    def test_model_args(self):
        self.assertEqual(renesas_model('norom', 'x-other', 0x15),
                         (r'PCI\VEN_1912&DEV_0015', 'x-other=0x0015'))
        self.assertEqual(renesas_model('ready', 'x-renesas-cnr', 0x14),
                         (PCI, 'x-renesas-cnr=0,x-pci-vendor-id=0x1912,x-pci-device-id=0x0014'))

    def test_norom(self):
        for debug, device, hub, lines, expected in (
                (NOTE, ctrl(1, 10), '', END, 'PASS'),
                ('', ctrl(1, 10), '', END, 'FAIL'),
                (NOTE.replace('00141912', '00151912'), ctrl(1, 10), '', END, 'FAIL'),
                (NOTE, ctrl(9, 0), '', END, 'FAIL'),
                (NOTE, ctrl(1, 10).replace('0014', '0015'), '', END, 'FAIL'),
                (NOTE, ctrl(1, 10), HUB, END, 'FAIL'),
                (NOTE, ctrl(1, 10), '', END[:-1], 'FAIL')):
            self.assertEqual(renesas_verdict('norom', PCI, device, hub, {'b2': debug}, lines)[0], expected)
        self.assertEqual(renesas_verdict('norom', PCI, ctrl(1, 10), '',
                                        {'b1': NOTE, 'b2': RING}, END)[0], 'FAIL')
        self.assertEqual(renesas_verdict('norom', PCI, ctrl(1, 10), '',
                                        {'b1': RING, 'b2': NOTE}, END)[0], 'PASS')

    def test_ready(self):
        for rings, hub, expected in (
                ({'b1': RING, 'b2': RING}, HUB, 'PASS'),
                ({'b1': NOTE, 'b2': RING}, HUB, 'FAIL'),
                ({'b1': RING, 'b2': NOTE}, HUB, 'FAIL'),
                ({'b2': RING}, HUB, 'FAIL'),
                ({'b1': RING, 'b2': ''}, HUB, 'FAIL'),
                ({'b1': RING, 'b2': RING}, '', 'FAIL')):
            self.assertEqual(renesas_verdict('ready', PCI, ctrl(9, 0), hub, rings, END)[0], expected)

    def test_poweroff(self):
        for cold_polls, expected in (([0, 0], True), ([1, 1], False),
                                     ([None, 0], True), ([None, None], False)):
            with self.subTest(cold_polls=cold_polls):
                reading = Reading.__new__(Reading)
                reading.a = SimpleNamespace(renesas='ready')
                reading.p = {'watch': 'xp'}
                reading.dir = '.'
                reading.qmp = 0
                reading.max_boots = 2
                reading.phase_seen = Mock(return_value=False)
                reading.boot_watcher = Mock()
                reading.on_line = Mock()
                reading.note = Mock()
                reading.shot = Mock()
                reading.wait_off = Mock()
                reading.ended = Mock(side_effect=[False, True, True])
                first = Mock()
                first.poll.return_value = first.returncode = 0
                cold = Mock(returncode=0)   # the host's quit can exit 0 as well
                cold.poll.side_effect = cold_polls
                reading.start = Mock(side_effect=[first, cold])

                def serial(path, prefix):
                    return END if path.endswith('b2.log') else ['R POWEROFF']

                with patch('run_rdcu.q.serial_lines', side_effect=serial), patch('run_rdcu.q.stop_qemu'):
                    self.assertTrue(reading.leg())
                self.assertEqual(reading.renesas_off, expected)


if __name__ == '__main__':
    unittest.main()
