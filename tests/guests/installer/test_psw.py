"""Offline fixtures for the XP Intel port-switch installer reading."""
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

from inst_run import Install, psw_checks, psw_snapshot


class PswTests(unittest.TestCase):
    def setUp(self):
        self.absent = 'ERROR: The system was unable to find the specified registry key or value.'
        self.values = ['    RdcUsbIntelPortSwitch    REG_DWORD    0x%x\n' % n for n in (0, 1)]
        self.logs = {'psw-before': self.absent, 'psw-installed': self.values[1],
                     'psw-final': self.values[1], 'psw-before-update': self.values[0],
                     'out-psw-install': 'Results:\n  Installed: 1\nRdcUsbIntelPortSwitch set to 1 for all controllers.'}
        self.write_line = (r"  wrote HKLM\System\CurrentControlSet\Services\RdcUsb\RdcUsbIntelPortSwitch"
                           " = 1 (absent; Setup's proposal, task 49.47)")
        self.logs['log-psw-install'] = '[12:00:00.000] Results:\n[12:00:01.000] ' + self.write_line
        self.lines = ['R EXIT psw-install 3', 'R CHECK psw-stick-write PASS E:\\RAND1.BIN',
                      'R CHECK psw-stick-read PASS', 'R END psw']
        self.snapshots = {'before': dict(route='ehci', attached=True),
                          'final': dict(route='partner', attached=True)}
        self.route = 'hcd: port switchover, XUSB2PR now=00000001'
        self.logs.update({'psw-guard': self.values[1], 'psw-guard-driver': 'psw.setup.verdict=0000020D'})
        self.snapshots['before']['boot'] = 'b1'
        self.snapshots['guard'] = dict(route='ehci', attached=True, boot='b2')
        self.snapshots['final']['boot'] = 'b3'
        self.boots = ['b1', 'b2', 'b3']
        self.routes = dict.fromkeys(self.boots, ['ehci'])

    def checks(self, leg='fresh', readback=True):
        return psw_checks(leg, self.logs, self.lines, self.snapshots, self.route, readback,
                          self.boots, self.routes)

    def test_machine_and_live_stick(self):
        rig = Install.__new__(Install)
        rig.a = SimpleNamespace(psw='fresh', name='g3', guest='xp')
        rig.p = dict(hw=['-machine', 'pc'], vga='VGA')
        rig.dir, rig.disk, rig.medium, rig.stick = 'work', 'disk', 'medium', 'stick'
        rig.vnc, rig.qmp = 1, 49000
        with patch.object(rig, 'ehci_args', side_effect=lambda a: a):
            args = rig.qemu_args('b1')
        ehci, xhci, stick = [next(i for i, a in enumerate(args) if a.startswith(prefix))
                             for prefix in ('ich9-usb-ehci1,id=ehci,', 'qemu-xhci,id=xh,',
                                            'usb-storage,id=pswstick,')]
        self.assertLess(ehci, xhci)
        self.assertLess(xhci, stick)
        self.assertIn('x-intel-psw=on,x-psw-ehci=ehci,x-pci-vendor-id=0x8086,x-pci-device-id=0x1e31',
                      args[xhci])
        self.assertIn('bus=ehci.0,port=1,drive=rstk', args[stick])
        usb = '  Device 0.2, Port 1, Speed 480 Mb/s, Product QEMU USB MSD, ID: pswstick'
        tree = ('    bus: ehci.0\n      type usb-bus\n      dev: usb-storage, id "pswstick"\n'
                '        addr 0.2, port 1, speed 480, name QEMU USB MSD, attached\n'
                '        bus: pswstick.0\n          type SCSI\n          dev: scsi-hd, id ""\n'
                '            drive = "rstk"\n')
        trace = 'usb_ehci_mux port 0 -> ehci (speed 2)\nusb_ehci_mux port 0 -> partner (speed 2)\n'
        self.assertEqual(psw_snapshot(usb, tree, trace)['route'], 'partner')
        self.assertTrue(psw_snapshot(usb, tree, trace)['attached'])
        self.assertFalse(psw_snapshot(usb.replace('pswstick', 'other'), tree, trace)['attached'])
        for inventory, qtree in (
                (usb.replace('Port 1', 'Port 2'), tree),
                (usb, tree.replace('ehci.0', 'xh.0')),
                (usb, tree.replace(', attached', '')),
                (usb, tree.replace('port 1', 'port 2')),
                (usb, tree + tree.replace('pswstick', 'extra'))):
            self.assertFalse(psw_snapshot(inventory, qtree, trace)['attached'])

    def test_fresh(self):
        self.assertTrue(all(self.checks().values()))

    def test_guard_verdict_in_unified_report(self):
        report = ('RDC USB Tree 0.1.8.0 - report\r\nMade by: /report\r\n\r\n'
                  'USB host controllers (1)\r\n========================\r\n'
                  'Controller 1 of 1: QEMU xHCI\r\nrdcuxhci driver log\r\n'
                  'psw.setup.verdict=0000020D\r\n'
                  "Setup's log\r\n===========\r\npsw.setup.verdict=0000030D\r\n"
                  'The device tree\r\n===============\r\nEnd of the report.\r\n')
        self.logs['psw-guard-driver'] = report
        self.assertTrue(all(self.checks().values()))
        self.logs['psw-guard-driver'] = report.replace('0000020D', '00000200')
        self.assertFalse(self.checks()['first-session-guard'])

    def test_fresh_requires_the_guard_on_a_separate_boot(self):
        good = self.logs.pop('psw-guard-driver')
        self.assertFalse(all(self.checks().values()))
        self.logs['psw-guard-driver'] = good
        self.snapshots['guard']['boot'] = self.snapshots['final']['boot']
        self.assertFalse(all(self.checks().values()))

    def test_guest_restarts_after_recording_the_guard(self):
        script = (Path(__file__).parent / 'guest' / 'XLEG.CMD').read_text()
        section = script.split(':psw\n', 1)[1].split(':psw-update\n', 1)[0]
        self.assertIn('goto psw-guard', section)
        guard = section.split(':psw-guard\n', 1)[1]
        self.assertLess(guard.index('call :psw-report psw-guard-driver'), guard.index('goto psw-restart'))

    def test_fresh_requires_write_after_results(self):
        self.logs['out-psw-install'] = self.logs['out-psw-install'].replace('Results:', '') + '\nResults:'
        self.assertFalse(all(self.checks().values()))

    def test_fresh_rejects_early_duplicate_or_unanchored_write_marker(self):
        good = self.logs['out-psw-install']
        marker = good.splitlines()[-1]
        for output in (marker + '\n' + good, good + '\n' + marker,
                       good.replace('Results:', 'earlier prompt mentioned Results:'),
                       good.replace(marker, 'prefix ' + marker)):
            with self.subTest(output=output):
                self.logs['out-psw-install'] = output
                self.assertFalse(self.checks()['written-after-results'])

    def test_fresh_requires_successful_registry_write_after_results(self):
        for log in ('Results:', self.write_line + '\nResults:',
                    'Results:\n' + self.write_line + '\n' + self.write_line):
            with self.subTest(log=log):
                self.logs['log-psw-install'] = log
                self.assertFalse(self.checks()['written-after-results'])

    def test_fresh_requires_route_and_io(self):
        self.assertFalse(all(self.checks(readback=False).values()))
        self.snapshots['final']['route'] = 'ehci'
        self.assertFalse(all(self.checks().values()))

    def test_update_preserves_explicit_zero(self):
        self.logs.update({k: self.values[0] for k in ('psw-before', 'psw-installed', 'psw-final', 'psw-updated')})
        self.lines += ['R EXIT psw-update 0']
        self.snapshots.update({'before-update': dict(route='ehci', attached=True),
                               'final': dict(route='ehci', attached=True)})
        self.route = ''
        self.assertTrue(all(self.checks('update').values()))
        for bad in ([], ['ehci', 'partner', 'ehci'], ['ehci', 'none']):
            self.routes['b2'] = bad
            self.assertFalse(self.checks('update')['all-starts-ehci'])
        del self.routes['b2']
        self.assertFalse(self.checks('update')['all-starts-ehci'])
        self.routes['extra'] = ['ehci']
        self.assertFalse(self.checks('update')['all-starts-ehci'])
        del self.routes['extra']
        self.routes['b2'] = ['ehci']
        self.logs['psw-updated'] = self.values[1]
        self.assertFalse(all(self.checks('update').values()))

    def test_update_requires_connected_stick(self):
        self.logs.update({k: self.values[0] for k in ('psw-before', 'psw-installed', 'psw-final', 'psw-updated')})
        self.lines += ['R EXIT psw-update 0']
        self.snapshots.update({'before-update': dict(route='ehci', attached=True),
                               'final': dict(route='ehci', attached=False)})
        self.assertFalse(all(self.checks('update').values()))


if __name__ == '__main__':
    unittest.main()
