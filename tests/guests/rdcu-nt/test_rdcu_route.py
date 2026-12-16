"""Host fixtures for route readings and the screen watcher."""

from pathlib import Path
import tempfile
import unittest

import run_rdcu as r
from screens_selftest import BLACK, TEALDESK, WHITE, Canvas, copy_files, window, wizard


PARTNER = b"usb_xhci_psw XUSB2PR=0x00000003\nusb_ehci_mux port 0 -> partner\n"
EHCI = b"usb_xhci_psw XUSB2PR=0x00000000\nusb_ehci_mux port 0 -> ehci\n"


class Reading:
    def __init__(self, root, action, start, window=b'', shutdown=b'', problem=0):
        self.dir = root
        self.route_mark = ('read', len(start))
        if action in ('disable', 'remove'):
            self.route_end = len(start + window)
        self.renesas_off = action == 'shutdown'
        self.lines = ['R END route-' + action, 'R EXIT route-' + action + ' 0',
                      'R EXIT route-armed 0']
        status = '00000000' if problem else '00000008'
        started = 'not started' if problem else 'started'
        self.state = {'ctrl-boot': 'device PCI\\VEN_8086&DEV_1E31\\1\n'
                                   '  status = %s, problem = %d (%s)\n'
                                   '  service = rdcuxhci' % (status, problem, started),
                      'ctrl-route-after': '  status = 00000000, problem = 22 (not started)'}
        if action == 'shutdown':
            self.lines.append('R POWEROFF')
        Path(root, 'qemu-read.err').write_bytes(start + window + shutdown)

    def all_lines(self):
        return self.lines

    def logs(self):
        return self.state


class RouteAction(unittest.TestCase):
    def test_disable_bracket(self):
        with tempfile.TemporaryDirectory() as root:
            r1 = Reading(root, 'disable', PARTNER, EHCI)
            self.assertTrue(all(r.check_route_action(r1, 'disable')['checks'].values()))
            r2 = Reading(root, 'disable', PARTNER, shutdown=EHCI)
            self.assertFalse(r.check_route_action(r2, 'disable')['checks']['restored-in-bracket'])

    def test_failed_start(self):
        with tempfile.TemporaryDirectory() as root:
            r1 = Reading(root, 'failed-start', PARTNER + EHCI, problem=10)
            self.assertTrue(all(r.check_route_action(r1, 'failed-start')['checks'].values()))
            r2 = Reading(root, 'failed-start', EHCI, problem=10)
            self.assertFalse(r.check_route_action(r2, 'failed-start')['checks']['after-route-switch'])
            r3 = Reading(root, 'failed-start', PARTNER + EHCI, problem=0)
            self.assertFalse(r.check_route_action(r3, 'failed-start')['checks']['start-failed'])

    def test_shutdown_reads_to_end_and_requires_poweroff(self):
        with tempfile.TemporaryDirectory() as root:
            reading = Reading(root, 'shutdown', PARTNER, shutdown=EHCI)
            self.assertFalse(hasattr(reading, 'route_end'))
            self.assertTrue(all(r.check_route_action(reading, 'shutdown')['checks'].values()))
            reading.renesas_off = False
            self.assertFalse(r.check_route_action(reading, 'shutdown')['checks']['shutdown'])

    def test_remove_requires_missing_devnode(self):
        with tempfile.TemporaryDirectory() as root:
            reading = Reading(root, 'remove', PARTNER, EHCI)
            self.assertFalse(r.check_route_action(reading, 'remove')['checks']['removed'])
            reading.state['ctrl-route-after'] = 'RDCUDEV: no present device starts with PCI address'
            self.assertTrue(all(r.check_route_action(reading, 'remove')['checks'].values()))


class WindowsMeDialogs(unittest.TestCase):
    def test_console_with_white_toolbar_field(self):
        canvas = Canvas(640, 480, TEALDESK)
        window(canvas, 30, 26, 404, 270)
        canvas.rect(32, 70, 432, 294, BLACK)
        canvas.rect(60, 54, 220, 68, WHITE)
        self.assertEqual(r.screens.dialog98(canvas.screen()), 'other')

    def test_copy_files_and_wizard(self):
        self.assertEqual(r.screens.dialog98(copy_files(TEALDESK)), 'copy-files')
        self.assertEqual(r.screens.dialog98(wizard(TEALDESK)), 'wizard')


if __name__ == '__main__':
    unittest.main()
