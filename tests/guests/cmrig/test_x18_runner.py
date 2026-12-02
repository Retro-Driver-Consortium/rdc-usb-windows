"""Host checks for the X18 launch and capture paths. Starts no emulator."""

import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import Mock, call, patch

import run_cm as R


# The launcher selects an ASM4242 host and an ASM2464 enclosure.
ENC = 'usb4-device,id=enc0,bus=u4.0,port=1,serial=USB4EMU01,dialect=usb4,device-model=asm2464,drive=nvme0'
OLD_EXE = 'D:/old bundle/qemu-system-x86_64.exe'
G4_EXE = 'D:/new bundle/qemu-system-x86_64.exe'
DRY_RUN = (f'"{OLD_EXE}" -machine q35 -accel tcg -L "D:/old bundle/share"\n'
           f'enc: {ENC}\n')
PLACE_OPTIONS = {'alignment': ',x-x98-sib=4M,,1M',
                 'budget': ',x-x98-sib=4M,x-x98-bar=usp:16K',
                 'budget-dsp': ',x-x98-sib=4M,x-x98-bar=dsp:16K'}
# The first field builds the topology at plug. The second and third
# arm the retained-topology stimulus while the cable is out.
REOPEN_CASES = {
    'overlap': (',x-x98-sib=1M', 'x-x98-overlap', True),
    'hide': (',x-x98-sib=1M', 'x-x98-hide-ms', 600),
    'active': (',x-x98-bar=dsp:1M:64', 'x-x98-hide-ms', 1),
    'norestore': (',x-x98-bar=dsp:1M:64', 'x-x98-trig', 'fn=dsp off=0x10 nth=1 act=norestore'),
    'idswap': (',x-x98-bar=dsp:1M:64', 'x-x98-trig', 'fn=dsp off=0x04 nth=1 act=idswap'),
}


class X18Runner(unittest.TestCase):
    def args(self, folder, leg, case, exe=None):
        return SimpleNamespace(leg=leg, case=case, work=folder, dir=folder, port=4210,
                               launcher='launch-q35.ps1', qemu_exe=exe, base='98se.qcow2',
                               cdrom='98se.iso', images='images', qemu_dll='D:/new bundle')

    def test_launcher_dry_run(self):
        fixture_options = {'x18place': PLACE_OPTIONS,
                           'x18reopen': {case: data[0] for case, data in REOPEN_CASES.items()}}
        for leg, cases in fixture_options.items():
            self.assertEqual(cases.keys(), R.X18_FIXTURES[leg].keys())
            for case, options in cases.items():
                with self.subTest(leg=leg, case=case), tempfile.TemporaryDirectory(prefix='X18 trace, ') as folder:
                    a = self.args(folder, leg, case, G4_EXE)
                    with patch.object(R, 'subprocess') as launcher:
                        launcher.run.return_value = subprocess.CompletedProcess([], 0, DRY_RUN, '')
                        exe, argv, enc = R.launch_line(a, R.E.LEGS[leg], 'c', 'medium')
                    self.assertEqual(launcher.run.call_args.args[0], [
                        'powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', a.launcher,
                        '-Os', 'w98se', '-Dir', folder, '-Qmp', '4210', '-Tag', 'c',
                        '-Usb4', 'asm4242', '-Enc', 'orico', '-Xfer', 'medium', '-DryRun',
                        '-Base', '98se.qcow2', '-Iso', '98se.iso'])
                    self.assertEqual(exe, G4_EXE)
                    self.assertEqual(enc, ENC + options)
                    events = Path(folder) / 'trace-events.txt'
                    self.assertEqual(argv, ['-machine', 'q35', '-accel', 'tcg', '-L', 'D:/old bundle/share',
                                            '-trace', 'events=' + str(events).replace(',', ',,')])
                    self.assertEqual(events.read_text().splitlines(),
                                     ['pci_cfg_read', 'pci_cfg_write', 'usb4_x98pci_trigger'])

    def test_launcher_executable_selection_and_extra_output(self):
        stdout = 'Progress: preparing overlay\n' + DRY_RUN + 'WARNING: using cached qemu-system image\n'
        with patch.object(R, 'subprocess') as launcher:
            launcher.run.return_value = subprocess.CompletedProcess([], 0, stdout, '')
            for leg, case, expected in [('x17chain', None, OLD_EXE), ('x18place', 'alignment', R.X18_QEMU)]:
                with self.subTest(leg=leg):
                    a = self.args('unused', leg, case)
                    exe, _, _ = R.launch_line(a, R.E.LEGS[leg], 'a', 'medium')
                    self.assertEqual(exe, expected)

    def test_launcher_refusal_and_missing_records(self):
        failures = [
            (1, DRY_RUN, 'overlay failed', 'overlay failed'),
            (0, DRY_RUN.splitlines()[0], '', 'no enclosure spec'),
            (0, f'enc: {ENC}\n"D:/other.exe" -machine q35\n', '', 'no command line'),
        ]
        a = self.args('unused', 'x18place', 'alignment', G4_EXE)
        with patch.object(R, 'subprocess') as launcher:
            for code, stdout, stderr, message in failures:
                with self.subTest(message=message):
                    launcher.run.return_value = subprocess.CompletedProcess([], code, stdout, stderr)
                    with self.assertRaisesRegex(R.RigFault, message):
                        R.launch_line(a, R.E.LEGS[a.leg], 'c', 'medium')

    def test_wrapper_cli_forwards_runtime_inputs(self):
        with patch.object(R, 'Reading', autospec=True) as reading:
            reading.return_value.run.return_value = 2
            code = R.main(['--leg', 'x18place', '--case', 'budget', '--launcher', 'launch-q35.ps1',
                           '--images', 'images', '--base', '98se.qcow2', '--cdrom', '98se.iso',
                           '--qemu-exe', G4_EXE, '--qemu-dll', 'D:/new bundle',
                           '--work', 'unused', '--port', '4210'])
        self.assertEqual(code, 2)
        args, = reading.call_args.args
        self.assertEqual((args.images, args.qemu_dll, args.qemu_exe), ('images', 'D:/new bundle', G4_EXE))

    def test_place_reads_aperture_and_bar_size(self):
        ep = {'bus': 5, 'slot': 0, 'function': 0, 'qdev_id': '',
              'regions': [{'bar': 0, 'size': 16384}]}
        tunnel = {'bus': 2, 'slot': 0, 'function': 0, 'qdev_id': 'tp0', 'pci_bridge': {
            'bus': {'memory_range': {'base': 0x80000000, 'limit': 0x807fffff}}}}
        other_ep = dict(ep, slot=1, regions=[{'bar': 0, 'size': 4096}])
        other_bridge = dict(tunnel, slot=1, qdev_id='tp1', pci_bridge={
            'bus': {'memory_range': {'base': 0x90000000, 'limit': 0x90ffffff}}})
        before = [{'devices': [other_bridge, tunnel]}]
        bridge = dict(tunnel['pci_bridge'], devices=[other_ep, ep])
        after = [{'devices': [dict(tunnel, pci_bridge=bridge)]}]
        state = {'functions': {'ep': {'bdf': None, 'BDF': 0x500, 'present': True}}}
        reading = R.Reading(self.args('unused', 'x18place', 'alignment'))
        with patch.object(R.q, 'qmp', side_effect=[before, '4M,1M', state, after]) as qmp:
            reading.x18_preflight()
            reading.x18_place()
        self.assertEqual(qmp.call_args_list, [
            call(4210, 'query-pci'),
            call(4210, 'qom-get', {'path': '/machine/peripheral/enc0', 'property': 'x-x98-sib'}),
            call(4210, 'qom-get', {'path': '/machine/peripheral/enc0', 'property': 'x-x98-state'}),
            call(4210, 'query-pci'),
        ])
        self.assertEqual(reading.events['x18'], {
            'port': (2 << 8), 'aperture': [0x80000000, 0x80800000],
            'options': {'x-x98-sib': '4M,1M'}, 'nvme-bar-size': 16384, 'final': state,
        })

    def test_qmp_replug_and_trace_boundary(self):
        before = {'functions': {'dsp': {'bar-writes-mem-on': 2}}}
        old = b'pci_cfg_write tp0 02:00.0 @0x19 <- 0x03\n'
        read = b'pci_cfg_read dsp2 04:01.0 @0x18 -> 0x050504\n'
        malformed = b'pci_cfg_read dsp2 04:01.0 @0x18 => 0x050504\n'
        after_end = b'pci_cfg_write tp0 02:00.0 @0x18 <- 0x03\n'
        for case, (_, prop, value) in REOPEN_CASES.items():
            with self.subTest(case=case), tempfile.TemporaryDirectory() as folder:
                reading = R.Reading(self.args(folder, 'x18reopen', case))
                Path(reading.dir).mkdir()
                raw = Path(reading.dir, 'qemu-c.out')
                raw.write_bytes(old)
                with patch.object(R.q, 'qmp', side_effect=[before, None, None, None]) as qmp, \
                        patch.object(R, 'time'):
                    reading.x18_replug()
                path = {'path': '/machine/peripheral/enc0'}
                self.assertEqual(qmp.call_args_list, [
                    call(4210, 'qom-get', dict(path, property='x-x98-state')),
                    call(4210, 'qom-set', dict(path, property='x-cable', value=False)),
                    call(4210, 'qom-set', dict(path, property=prop, value=value)),
                    call(4210, 'qom-set', dict(path, property='x-cable', value=True)),
                ])
                self.assertIs(reading.events.get('replugged'), True)
                self.assertEqual(reading.events['x98_state_before'], before)
                raw.write_bytes(old + b'unrelated output\n' + read + malformed)
                captured = raw.stat()
                with raw.open('ab') as log:
                    log.write(after_end)
                with patch.object(R, 'os', Mock(wraps=os)) as file_os:
                    file_os.fstat.return_value = captured
                    reading.x18_trace()
                trace_file = Path(reading.dir, 'pci-config.trace')
                self.assertEqual(trace_file.read_bytes(), read + malformed)
                trace = trace_file.read_text()
                self.assertEqual(len(R.E.model_records(trace)[1]), 1)
                reading.events['x98_state'] = after = {'trigger-count': 1}
                reading.read_ring = ''
                with patch.object(R.E, 'checks', autospec=True, return_value=[]) as checks, \
                        patch.object(R.Reading, 'note', autospec=True):
                    self.assertEqual(reading.judge(), 0)
                checks.assert_called_once_with('x18reopen', '', '', reading.events, '', trace)
                result = json.loads(Path(reading.dir, 'result.json').read_text())
                self.assertEqual(result['verdict'], 'PASS')
                self.assertEqual(result['x98_state_before'], before)
                self.assertEqual(result['x98_state'], after)

    def test_rejected_qmp_trigger_leaves_cable_out(self):
        reading = R.Reading(self.args('unused', 'x18reopen', 'idswap'))
        with patch.object(R, 'time'), patch.object(
                R.q, 'qmp', side_effect=[{}, None, R.q.QmpError('QMP rejected trigger')]) as qmp:
            with self.assertRaisesRegex(R.q.QmpError, 'QMP rejected trigger'):
                reading.x18_replug()
        self.assertEqual(qmp.call_count, 3)
        self.assertTrue(reading.events['unplugged'])
        self.assertNotIn('replugged', reading.events)

    def test_judge_returns_nonpass_verdicts(self):
        for value, verdict, status in [(False, 'FAIL', 2), (None, 'INCOMPLETE', 2), ('RIG', 'RIG', 3)]:
            with self.subTest(verdict=verdict), tempfile.TemporaryDirectory() as folder:
                reading = R.Reading(self.args(folder, 'x18place', 'budget'))
                Path(reading.dir).mkdir()
                reading.read_ring = ''
                with patch.object(R.E, 'checks', autospec=True, return_value=[['fixture', value, 'test']]), \
                        patch.object(R.Reading, 'note', autospec=True):
                    self.assertEqual(reading.judge(), status)
                result = json.loads(Path(reading.dir, 'result.json').read_text())
                self.assertEqual(result['verdict'], verdict)
                self.assertEqual(result['not_passed'], ['fixture'])

    @unittest.skipUnless(shutil.which('powershell'), 'Windows PowerShell unavailable')
    def test_guestq_guard_accepts_single_character_id(self):
        # A missing remote staging root stops the wrapper before it can run anything.
        script = str(Path(__file__).with_name('x18-leg.ps1'))
        env = dict(os.environ, GUESTQ_ID='a', GUESTQ_MACHINE='remote', GUESTQ_OWNER='x98simg4')
        env.pop('GUESTQ_RROOT', None)
        for port, message in [('65535', 'remote guestq staging root'), ('65536', 'with an assigned port'),
                              ('x', 'with an assigned port')]:
            with self.subTest(port=port):
                result = subprocess.run(['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass',
                                         '-File', script, 'alignment'], capture_output=True, text=True,
                                        env=dict(env, GUESTQ_PORTBASE=port), timeout=20)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(message, result.stderr)


if __name__ == '__main__':
    unittest.main()
