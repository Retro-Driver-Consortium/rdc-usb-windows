"""Host checks for the S5 verdicts and PCI evidence parser."""

import unittest
from pathlib import Path

import s5_eval as E
from make_fixture import capture, instrument, live_notes

MOUNT = 'RD CHECK s5-write PASS E:\\RAND1.BIN\nRD CHECK s5-read PASS\n'
RETURN = 'S5LIVE shut.handback=00000000\nS5LIVE bios.return=00000008\n'


class Verdicts(unittest.TestCase):
    def code(self, guest='98se', controller='xhci', scenario='s5', model=False,
             serial=MOUNT, debug=RETURN, ended='guest shutdown', before=None,
             after=None, trace=(), elapsed=180, fault_build=False):
        return E.exit_code(E.evaluate(guest, controller, scenario, model, serial,
                                      debug, ended, before, after, trace, elapsed, 180, fault_build))

    def test_stock(self):
        self.assertEqual(self.code(), 0)
        self.assertEqual(self.code(debug=RETURN.replace('00000008', '00000007')), 0)
        self.assertEqual(self.code(debug='\n'.join(reversed(RETURN.splitlines()))), 1)
        self.assertEqual(self.code(debug=RETURN.replace('00000008', 'ffff0008')), 1)
        self.assertEqual(self.code(debug='S5LIVE bios.return=00000008\n' + RETURN), 1)
        self.assertEqual(self.code(debug=RETURN + 'rdcuxhci: bios.return=00000008\n'), 0)
        self.assertEqual(self.code(debug=RETURN.replace('shut.handback=00000000', 'shut.handback=00000008')), 1)
        self.assertEqual(self.code(debug=RETURN + 'S5LIVE shut.handback.late=00000001\n'), 1)
        self.assertEqual(self.code(serial='RD CHECK s5-read PASS\n'), 1)
        self.assertEqual(self.code(ended='guest-reset'), 1)

    def test_ownership(self):
        debug = RETURN.replace('00000008', '00000001')
        self.assertEqual(self.code(model=True, debug=debug, trace=['OS owned', 'BIOS owned']), 0)
        self.assertEqual(self.code(model=True, debug=debug, trace=['BIOS owned', 'OS owned']), 1)
        self.assertEqual(self.code(model=True, trace=['OS owned', 'BIOS owned']), 1)

    def test_pmcsr(self):
        args = dict(scenario='dos', ended='dos', before=(0x54, 0), after=(0x54, 3))
        self.assertEqual(self.code(**args, trace=['hand-back note', 'D3']), 0)
        self.assertEqual(self.code(**args, trace=['D3', 'hand-back note']), 1)
        self.assertEqual(self.code(**dict(args, after=None)), 2)
        ehci = '00:07.0: hand-back to the firmware at S5 answered 0 (outcome 2)'
        self.assertEqual(self.code(**args, controller='ehci', debug=ehci,
                                   trace=['hand-back note', 'D3']), 0)
        self.assertEqual(self.code(controller='ehci', debug=ehci.replace('outcome 2', 'outcome 8')), 1)
        self.assertEqual(self.code(controller='ehci', debug=ehci.replace('outcome 2', 'outcome 1'),
                                   model=True, trace=['OS owned', 'BIOS owned']), 0)

    def test_busy(self):
        self.assertEqual(self.code(scenario='busy'), 2)
        args = dict(scenario='busy', serial=MOUNT + 'S5FIX busy armed\n')
        marker = 'S5FIX busy queued at bar\nS5LIVE shut.handback=00000008\n'
        self.assertEqual(self.code(**args, debug=marker), 0)
        self.assertEqual(self.code(**args, debug='\n'.join(reversed(marker.splitlines())) + '\n'), 1)
        self.assertEqual(self.code(**args, debug=marker + 'S5LIVE bios.return=00000008\n'), 1)
        self.assertEqual(self.code(**args, debug=marker, ended='running'), 1)

    def test_stuck(self):
        args = dict(scenario='stuck', serial=MOUNT + 'S5FIX stuck armed\n')
        marker = 'S5LIVE shut.handback=00000000\nS5FIX stop entered and held\n'
        self.assertEqual(self.code(**args, debug=marker, ended='running'), 0)
        self.assertEqual(self.code(**args, debug='\n'.join(reversed(marker.splitlines())) + '\n', ended='running'), 1)
        self.assertEqual(self.code(**args, debug=marker, ended='running', elapsed=179), 1)
        self.assertEqual(self.code(**args, debug=marker + 'S5FIX stop released\n', ended='running'), 1)
        host = (
            'shutdown begun: 3 started stack(s), waited for up to 65 s\n' + marker +
            'PCI\\VEN_1B36&DEV_000D\\0: system power shutdown not answered in 10 s, passed over\n'
            'shutdown: a shutdown IRP still out at the whole bound\n'
            'PCI\\VEN_1B36&DEV_000D\\0: contained: bus mastering off, command 0402\n')
        self.assertEqual(self.code(**args, guest='95osr2', debug=host), 0)
        self.assertEqual(self.code(**args, guest='95osr2', debug=host.replace('0402', '0406')), 1)
        self.assertEqual(self.code(**args, guest='95osr2', debug=host.replace('65 s', '45 s')), 1)
        self.assertEqual(self.code(**args, guest='95osr2', debug=host, ended='running'), 1)

    def test_pci_cap_chain(self):
        config = bytearray(256)
        config[6], config[0x34] = 0x10, 0x41
        config[0x40:0x42] = b'\x05\x50'
        config[0x50], config[0x54] = 1, 0x83
        self.assertEqual(E.pmcsr(config), (0x54, 3))
        config[0x50:0x52] = b'\x05\x40'
        self.assertIsNone(E.pmcsr(config))
        self.assertIsNone(E.pmcsr(b'\xff' * 256))

    def test_instrumented_worker(self):
        args = dict(scenario='busy', fault_build=True)
        debug = 'S5LIVE s5.fixture.armed=00000001\nS5LIVE s5.fixture.busy=00000001\nS5LIVE shut.handback=00000008\n'
        self.assertEqual(self.code(**args, debug=debug), 0)
        self.assertEqual(self.code(**args, debug=debug.replace('armed', 'other')), 2)
        args = dict(scenario='stuck', fault_build=True, ended='running')
        debug = ('S5LIVE s5.fixture.armed=00000002\nS5LIVE s5.fixture.held=00000001\n'
                 'S5LIVE shut.handback=00000000\nS5LIVE s5.fixture.join=00000001\n')
        wait = 'S5LIVE s5.fixture.wait=00000001\n'
        self.assertEqual(self.code(**args, debug=debug + wait * 2), 0)
        self.assertEqual(self.code(**args, debug=debug + wait), 1)
        self.assertEqual(self.code(**args, debug=debug + wait * 2 + 's5.fixture.joined=00000001'), 1)

    def test_fixture_source(self):
        source_file = Path(__file__).resolve().parents[3] / 'src' / 'wdm' / 'rdcu_hcd_susp.c'
        source = source_file.read_text(encoding='ascii')
        busy = instrument(source, 'busy')
        stuck = instrument(source, 'stuck')
        self.assertIn('InsertTailList(&hc->SuspDonePending, &pending);', busy)
        self.assertIn('RemoveEntryList(&pending);', busy)
        self.assertNotIn('s5.fixture.busy', stuck)
        self.assertIn('s5.fixture.join', stuck)
        self.assertNotIn('s5.fixture.join', busy)
        self.assertIn('? 1UL : 0UL;', stuck)
        with self.assertRaises(ValueError):
            instrument(busy, 'busy')
        self.assertIn('S5FixtureNote(w->Hc, "s5.fixture.wait", 1);',
                      live_notes(stuck, {'s5.fixture.wait': 1}))
        log = capture(source_file.with_name('rdcu_hcd_log.c').read_text(encoding='ascii'))
        self.assertIn('xhciDbgPortLine(0xEA, (const char *)line, count);', log)
        self.assertIn('XhciLogNote(&hc->Core->Hc, label, value);', log)

    def test_trace(self):
        trace = ['usb_legsup xhci: smm released USBLEGSUP=0x01000001 USBLEGCTLSTS=0x00002001',
                 'usb_legsup xhci: os lets go, smm took back USBLEGSUP=0x00010001 USBLEGCTLSTS=0x00002001']
        for byte in b'S5LIVE bios.return=00000001\n':
            trace.append("memory_region_ops_write cpu 0 mr 0000 addr 0x0 value 0x%x size 1 name 'isa-debugcon'" % byte)
        trace += ['pci_cfg_write qemu-xhci 00:06.0 @0x54 <- 0x3',
                  'pci_cfg_write qemu-xhci 00:05.0 @0x54 <- 0x8003']
        self.assertEqual(E.trace_events(trace, '00:05.0', 0x54),
                         ['OS owned', 'BIOS owned', 'hand-back note', 'D3'])


if __name__ == '__main__':
    unittest.main()
