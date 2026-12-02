"""Result-shaped fixtures for the Windows 98 SE USB4 fault readings."""

from pathlib import Path
import struct
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch

import cm_eval as E
import run_cm as R
import cm_fault as F


def regbin(name, data):
    octets = [f'{b:02x}' for b in data]
    return f'"{name}"=hex:' + ',\\\n  '.join(
        ','.join(octets[i:i + 16]) for i in range(0, len(octets), 16)) + '\n'


def export(tag, values):
    return f'CM REG {tag} BEGIN\nREGEDIT4\n\n{values}CM REG {tag} END\n'


def fault(device, bdf, action, offset, original, value, count):
    return (f'usb4_cfg_fault_served {device} bdf={bdf:#06x} {action} '
            f'off={offset:#x} original={original:#010x} served={value:#010x} count={count}\n')


def cfg(kind, device, loc, offset, value):
    arrow = '->' if kind == 'read' else '<-'
    return f'pci_cfg_{kind} {device} {loc} @{offset:#x} {arrow} {value:#x}\n'


PORT = 'usb4-asm-pci-bridge'
TUNNEL = 'usb4-asm-tunnel-bridge'
REAL = 0x24231b21
MISMATCH = 0x24261b21
NHI = r'HKEY_LOCAL_MACHINE\Enum\PCI\VEN_1B21&DEV_2425&REV_01\BUS_04&DEV_01&FUNC_00'
PFW = r'HKEY_LOCAL_MACHINE\System\CurrentControlSet\Services\VxD\RDCUPFW'


def node(number, device, suffix, problem=0):
    return (f'[HKEY_DYN_DATA\\Config Manager\\Enum\\C123456{number}]\n'
            f'"HardWareKey"="PCI\\\\VEN_1B21&DEV_{device}\\\\{suffix}"\n'
            f'"Problem"=hex:{problem:02x},00,00,00\n"Status"=dword:19886ace\n\n')


def line_case(on=True, problem=0, other=10):
    mode = 'on' if on else 'off'
    outcome = 1 if on else 6
    pfw = f'[{PFW}]\n' + regbin('RdcUsbPfwLines', bytes([
        4, 8, 1, outcome, 7, 255 if on else 7, 0, 0,
        2, 24, 2, outcome, 9, 255 if on else 9, 1, 0]))
    pfw += regbin('RdcUsbPfwLineSwitch', struct.pack('<6I', 0, 0, 4, 4, on, on))
    serial = export('line', pfw) + 'CM SNAPU line BEGIN\nREGEDIT4\n'
    serial += node(0, '2425', 'BUS_04&DEV_01&FUNC_00', problem)
    serial += node(1, '2423', 'BUS_02&DEV_03&FUNC_00')
    serial += node(2, '2423', 'BUS_02&DEV_00&FUNC_00', 10)
    serial += 'CM SNAPU line END\n'
    trace = fault('d3', 0x218, 'fwline', 0x3c, 10, 9, 1)
    trace += fault('u4', 0x408, 'fwline', 0x3c, 10, 7, 1)
    trace += cfg('write', TUNNEL, '02:00.0', 0x3c, 10)
    trace += cfg('write', TUNNEL, '02:01.0', 0x3c, 10)
    trace += cfg('write', 'usb4-asm-xhci', '03:00.0', 0x3c, 10)
    trace += 'rdcupfw sys_critical_init order 00000000 00000000 00000000\n'
    if on:
        trace += cfg('write', PORT, '02:03.0', 0x3c, 255)
        trace += cfg('write', 'usb4-host', '04:01.0', 0x3c, 255)
    trace += 'rdcupfw scan result/functions/subjects 00000000 00000000 00000000\n'
    devices = {'u4': [0x408, 1, 255 if on else 7], 'd3': [0x218, 1, 255 if on else 9],
               'tp0': [0x200, 1, other], 'tp1': [0x208, 1, 10], 'asmxhci': [0x300, 1, 10]}
    ev = {'case': mode, 'pci': devices, 'served': {'u4': 1, 'd3': 1}}
    return serial, trace, ev


def route_case(case='mismatch', stolen=False, written=False, bad_diag=False):
    alternate = {'mismatch': MISMATCH, 'transient': 0xffffffff, 'vendor-ffff': 0x1b21ffff}[case]
    diag = [0] * 20
    diag[0:3] = [1, 0x200, 0 if case == 'mismatch' else 1]
    diag[16:18] = [2 if case == 'mismatch' else 4, alternate if case == 'mismatch' else REAL]
    if bad_diag:
        diag[1] += 8
    serial = export('before', f'[{NHI}]\n') + export(
        'after', f'[{NHI}]\n' + regbin('RdcUsbCmBridgeDiag', struct.pack('<20I', *diag)))
    trace = 'usb4_tp_insert tp0: insert endpoint gen 1 drive=nvme0 serial=USB4EMU01 cold=0\n'
    trace += fault('tp0', 0x200, 'seq=real', 0, REAL, REAL, 1)
    trace += cfg('read', TUNNEL, '02:00.0', 0, REAL)
    if stolen:
        trace += cfg('read', TUNNEL, '02:00.0', 0x18, 0x030302)
    trace += fault('tp0', 0x200, 'seq', 0, REAL, alternate, 2)
    trace += cfg('read', TUNNEL, '02:00.0', 0, alternate)
    ring = ('cm.profile=00000005\ncm.bridge.numbering=00000101\n'
            'flush.dropped=00000000\nflush.truncated=00000000\n')
    if case == 'mismatch':
        ring += f'cm.brnum.9x.pci-refused={alternate:08X}\n'
    else:
        trace += cfg('read', TUNNEL, '02:00.0', 0, REAL) * 2
        ring += f'cm.brnum.9x.pci-open={REAL:08X}\ncm.brnum.9x.outcome=00020001\n'
        ring += 'cm.brnum.9x.bridge=00000308\ncm.brnum.9x.buses=00050403\n'
    if written or case != 'mismatch':
        trace += cfg('write', 'usb4-asm2464-usp', '03:01.0', 0x18, 0x050403)
    ev = {'case': case, 'armed': f'0:4:seq=real/{alternate:08x}',
          'served': {'tp0': 2}, 'pci': {'tp0': [0x200, 1, 10]}, 'buses': [3, 50],
          'plugged': True}
    return ring, serial, trace, ev


class FaultResults(unittest.TestCase):
    def line(self, on=True, problem=0, other=10):
        serial, trace, ev = line_case(on, problem, other)
        return E.verdict(E.checks('x21line', '', serial, ev, model_trace=trace))[0]

    def route(self, case='mismatch', **kwargs):
        ring, serial, trace, ev = route_case(case, **kwargs)
        return E.verdict(E.checks('x17route', ring, serial, ev, model_trace=trace))[0]

    def test_line_both_switch_settings(self):
        self.assertEqual(self.line(), 'PASS')
        self.assertEqual(self.line(False), 'PASS')

    def test_line_requires_started_nhi_and_unchanged_unrelated_lines(self):
        self.assertEqual(self.line(problem=10), 'FAIL')
        self.assertEqual(self.line(problem=12), 'FAIL')
        self.assertEqual(self.line(other=11), 'RIG')

    def test_line_requires_independent_baseline_and_final_repair(self):
        serial, trace, ev = line_case()
        marker = 'rdcupfw scan result'
        rewritten = trace.replace(marker, cfg('write', TUNNEL, '02:00.0', 0x3c, 11) + marker)
        ev['pci']['tp0'][2] = 11
        self.assertEqual(E.verdict(E.checks('x21line', '', serial, ev, model_trace=rewritten))[0], 'FAIL')
        ev['pci']['tp0'][2] = 10
        missing_write = trace.replace(cfg('write', 'usb4-host', '04:01.0', 0x3c, 255), '')
        self.assertEqual(E.verdict(E.checks('x21line', '', serial, ev, model_trace=missing_write))[0], 'FAIL')
        ev['pci']['u4'][2] = 7
        self.assertEqual(E.verdict(E.checks('x21line', '', serial, ev, model_trace=trace))[0], 'RIG')
        missing_window = trace.replace('rdcupfw sys_critical', 'no sys_critical')
        self.assertEqual(E.verdict(E.checks('x21line', '', serial, ev, model_trace=missing_window))[0], 'RIG')

    def test_line_accepts_continued_devnode_values(self):
        serial, trace, ev = line_case()
        continued = serial.replace('hex:00,00,00,00', 'hex:00,00,\\\n  00,00')
        self.assertEqual(E.verdict(E.checks('x21line', '', continued, ev, model_trace=trace))[0], 'PASS')

    def test_line_devnode_matches_the_98_se_instance(self):
        snapshot = [
            r'[HKEY_DYN_DATA\Config Manager\Enum\C29A6B90]',
            r'"HardWareKey"="PCI\\VEN_1B21&DEV_2425&SUBSYS_00000000&REV_01\\BUS_04&DEV_01&FUNC_00"',
            '"Problem"=hex:00,00,00,00',
            '"Status"=hex:ce,6a,08,18',
        ]
        self.assertIs(E.started_9x(snapshot, 0x408, 'VEN_1B21&DEV_2425'), True)
        self.assertIsNone(E.started_9x(snapshot, 0x409, 'VEN_1B21&DEV_2425'))
        snapshot[1] = snapshot[1].replace('PCI', 'USB')
        self.assertIsNone(E.started_9x(snapshot, 0x408, 'VEN_1B21&DEV_2425'))

    def test_line_missing_export_is_incomplete(self):
        serial, trace, ev = line_case()
        missing = serial.split('CM SNAPU line BEGIN')[1]
        serial = 'CM SNAPU line BEGIN' + missing
        self.assertEqual(E.verdict(E.checks('x21line', '', serial, ev, model_trace=trace))[0], 'INCOMPLETE')

    def test_line_requires_exact_qmp_count(self):
        serial, trace, ev = line_case()
        ev['served']['u4'] = True
        self.assertEqual(E.verdict(E.checks('x21line', '', serial, ev, model_trace=trace))[0], 'RIG')

    def test_route_usable_mismatch(self):
        self.assertEqual(self.route(), 'PASS')

    def test_route_requires_matching_diag_and_no_writes(self):
        self.assertEqual(self.route(bad_diag=True), 'FAIL')
        self.assertEqual(self.route(written=True), 'FAIL')

    def test_route_transient_and_invalid_vendor(self):
        self.assertEqual(self.route('transient'), 'PASS')
        self.assertEqual(self.route('vendor-ffff'), 'PASS')

    def test_product_failure_survives_rig_failure(self):
        ring, serial, trace, ev = route_case(written=True)
        ev['crashed'] = True
        self.assertEqual(E.verdict(E.checks('x17route', ring, serial, ev, model_trace=trace))[0], 'FAIL')

    def test_route_missing_captures_do_not_prove_product_failure(self):
        for case in ('mismatch', 'transient'):
            ring, serial, trace, ev = route_case(case)
            with self.subTest(case=case):
                missing_diag = serial.split('CM REG after BEGIN')[0]
                incomplete = E.checks('x17route', ring, missing_diag, ev, model_trace=trace)
                self.assertEqual(E.verdict(incomplete)[0], 'INCOMPLETE')
                incomplete = E.checks('x17route', 'flush.dropped=00000001', serial, ev, model_trace=trace)
                self.assertEqual(E.verdict(incomplete)[0], 'INCOMPLETE')
                if case == 'mismatch':
                    _, _, bad_trace, _ = route_case(written=True)
                    bad = E.checks('x17route', '', missing_diag, ev, model_trace=bad_trace)
                    self.assertEqual(E.verdict(bad)[0], 'FAIL')

    def test_route_stolen_sequence_is_rig(self):
        self.assertEqual(self.route(stolen=True), 'RIG')
        self.assertEqual(self.route('transient', stolen=True), 'RIG')


    def test_route_diagnostic_includes_intervening_access(self):
        ring, serial, trace, ev = route_case(stolen=True)
        checks = E.checks('x17route', ring, serial, ev, model_trace=trace)
        detail = next(detail for name, _, detail in checks if name == 'route-model')
        self.assertIn('read pair', detail)
        self.assertIn('0x18', detail)

    def test_line_desktop_write_outside_pfw_window(self):
        serial, trace, ev = line_case()
        trace += cfg('write', PORT, '02:03.0', 0x3c, 12)
        ev['pci']['d3'][2] = 12
        self.assertEqual(E.verdict(E.checks('x21line', '', serial, ev, model_trace=trace))[0], 'PASS')


class FaultControl(unittest.TestCase):
    def test_fault_9x_copy_sources_include_the_install_cd(self):
        watcher = SimpleNamespace(copy_dirs=[], setup_media_dir=None)
        R.configure_9x_copy(watcher, fault=True)
        self.assertIn(r'E:\WIN98', watcher.copy_dirs)
        self.assertEqual(watcher.setup_media_dir, r'E:\WIN98')
        self.assertIn(r'D:\CM', watcher.copy_dirs)
        self.assertIn(r'C:\RDCUCM', watcher.copy_dirs)

    def test_missing_candidate_image_is_a_named_rig_fault(self):
        with TemporaryDirectory() as tmp:
            images = Path(tmp, 'x86', 'qemu')
            cm = images / 'cm'
            cm.mkdir(parents=True)
            for file in (cm / 'rdcucm.sys', cm / 'rdcucmf.inf', images / 'rdcuhlpr.sys'):
                file.touch()
            (cm / 'rdcucm.inf').write_bytes(
                b'HKR,,RdcUsbCmLogVerbosity,0x00010003,1\r\n'
                b'HKR,,RdcUsbCmLogDebugView,0x00010003,0\r\n'
                b'RdcUsbCmBridgeNumbering,0x00010003,1\r\n')
            fault = SimpleNamespace(package_9x=tmp, leg='x17route')
            with self.assertRaisesRegex(R.RigFault, r'missing .*rdcuxhci[.]sys'):
                R.make_medium(tmp, None, Path(tmp, 'medium'), E.LEGS['x17route'], fault=fault)

    def test_boot_arms_only_isolated_inta_functions(self):
        with TemporaryDirectory() as tmp:
            Path(tmp, 'disk.qcow2').touch()
            args = SimpleNamespace(dir=tmp, qemu_dll=tmp, port=44000,
                                   cdrom='guest.iso', leg='x21line')
            _, command, enclosure = F.launch(args, 'c', tmp)
            self.assertFalse(enclosure)
            self.assertIn('stdio,id=dbg,signal=off,logfile=' + str(Path(tmp, 'debugcon-c.log')), command)
            self.assertIn('pc,usb=off,acpi=off', command)
            fw = [v for v in command if 'fwline' in v]
            self.assertEqual(len(fw), 2)
            self.assertIn('shpc=on,x-cfg-fault=0x3c:1:fwline=9', fw[0])
            self.assertIn('bus=d3,addr=1', fw[1])
            self.assertTrue(fw[1].endswith('x-cfg-fault=0x3c:1:fwline=7'))

    def test_route_arms_and_checks_readout_before_releasing_guest(self):
        order = []

        def qmp(port, command, args=None):
            order.append((command, args))
            if command == 'qom-get':
                if args['property'] == 'x-cfg-fault':
                    return '0:4:seq=real/ffffffff'
                return 0

        def hmp(port, command):
            order.append(('hmp', command))
            return ''

        with patch.object(R.q, 'qmp', qmp), patch.object(R.q, 'hmp', hmp):
            F.armed_plug(44000, 'transient', F.ENCLOSURE)
        self.assertEqual([c for c, _ in order], ['stop', 'qom-set', 'qom-get',
                                                'qom-get', 'hmp', 'cont'])
        self.assertEqual(order[1][1], {'path': '/machine/peripheral/tp0',
                                      'property': 'x-cfg-fault', 'value': '0:4:seq=real/ffffffff'})
        self.assertEqual(order[3][1]['property'], 'cfg-fault-served')
        self.assertEqual(order[4][1], 'device_add ' + F.ENCLOSURE)

    def test_route_rejects_inexact_zero_counter_before_plug(self):
        with patch.object(R.q, 'qmp', side_effect=[None, None, '0:4:seq=real/ffffffff', False, None]), (
                patch.object(R.q, 'hmp')) as hmp:
            with self.assertRaisesRegex(RuntimeError, 'empty count'):
                F.armed_plug(44000, 'transient', F.ENCLOSURE)
        hmp.assert_not_called()

    def test_route_releases_guest_on_qmp_readback_error(self):
        with patch.object(R.q, 'qmp', return_value='incorrect') as qmp:
            with self.assertRaises(RuntimeError):
                F.armed_plug(44000, 'transient', F.ENCLOSURE)
        self.assertEqual(qmp.call_args_list[-1].args, (44000, 'cont'))

    def test_direct_endpoint_leaves_numbering_unread(self):
        ring, serial, trace, ev = route_case('transient')
        ev['direct_endpoint'] = True
        self.assertEqual(E.verdict(E.checks('x17route', ring, serial, ev, model_trace=trace))[0], 'RIG')


if __name__ == '__main__':
    unittest.main()
