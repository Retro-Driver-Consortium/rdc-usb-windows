"""Host self-tests for the split211 guest readings. No guest is started."""

import argparse
import json
import shutil
import struct
import sys
import unittest
from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import Mock, patch

sys.path.insert(0, str(Path(__file__).resolve().parent))

import evidence as E
import run_9x as N
import run_hosted as H

FIRED = 'qemu inject: fired=01050000\n'
MATCHED = 'No Op self-test completion matched TRB=03F7D000\n'
SUCCESS = 'No Op self-test completion code=00000001\n'
INVALIDATED = 'hcd: slots invalidated, dropping every device\n'
RESET = MATCHED + SUCCESS + INVALIDATED
MARKS = ['RIG BEGIN', 'RIG BASE OK', 'RIG CUT BEGIN', 'RIG COPY RETURNED', 'RIG GONE',
         'RIG POST', 'RIG READ OK', 'RIG WRITE OK', 'RIG END']
STICK_NODE = ['-blockdev', 'driver=qcow2,node-name=stk,file.driver=file,file.filename=stick.qcow2']
STICK_DEVICE = ['-device', 'usb-storage,id=dev1,bus=x1.0,drive=stk,removable=on']
ARM_STALL = ['RIG BEGIN', 'RIG BASE OK', 'RIG FIRE', 'RIG ARM ENTER']
PROBE = ARM_STALL + ['RIG ARM RETURN', 'RIG DELAY ENTER', 'RIG DELAY RETURN',
                    'RIG CLEAR ENTER', 'RIG CLEAR RETURN', 'RIG VOLUME PROBE ENTER']
FAULT_COMPARES = PROBE + ['RIG VOLUME PROBE RETURN', 'RIG VOLUME PROBE LETTER Q', *MARKS[-4:-1]]
FAULT_MARKS = [*FAULT_COMPARES, *H.FINAL_WAIT, 'RIG END']
NT_FAULT_MARKS = [*MARKS[:2], 'RIG FIRE', *MARKS[-4:]]


def controller_trace(trace, copies):
    return ''.join(('rdcuxhci: ' + line) * copies for line in trace.splitlines(keepends=True))


def storage(lines=MARKS, ended=True, equal=True, cut=H.CUT_MIN, removed=True, replugged=True):
    return H.storage_checks(lines, ended, {'status': 'matched' if equal else 'mismatched'},
                            True, cut, removed, replugged)


def rig_clock():
    clock = Mock()
    clock.monotonic.return_value = 0

    def advance(seconds):
        clock.monotonic.return_value += seconds

    clock.sleep.side_effect = advance
    return clock


def read_result(work):
    result = json.loads((work / 'result.json').read_text('ascii'))
    host_log = work / 'host.log'
    return result, host_log.read_text('ascii') if host_log.is_file() else ''


class Fault(unittest.TestCase):
    def test_existing_trigger_value(self):
        self.assertEqual(E.FAULT, 0x01050000)
        self.assertIn(b'\\Services\\RdcUsb]', E.FAULT_REG)
        self.assertIn(b'"RdcUsbQemuInject"=dword:01050000\r\n', E.FAULT_REG)
        self.assertIn(b'"RdcUsbQemuInject"=-\r\n', E.FAULT_OFF)

    def test_one_fault_with_recovery(self):
        for recovery in (RESET, INVALIDATED + MATCHED + SUCCESS):
            with self.subTest(recovery=recovery):
                trace = FIRED + recovery
                self.assertEqual(list(E.fault_checks(trace, trace).values()), [True, True, True])

    def test_missing_post_reports_recovery_and_unread_boundary(self):
        trace = FIRED + RESET
        self.assertEqual(list(E.fault_checks(trace, None).values()), [True, True, None])
        self.assertEqual(list(E.fault_checks(trace, '').values()), [True, True, False])

    def test_reject_no_fault_and_wrong_fault(self):
        for trace in (RESET, FIRED.replace('05', '06') + RESET):
            with self.subTest(trace=trace):
                self.assertFalse(any(E.fault_checks(trace, trace).values()))

    def test_reject_second_fault(self):
        for second in (FIRED, FIRED.replace('05', '06')):
            with self.subTest(second=second):
                trace = FIRED + RESET + second
                self.assertFalse(any(E.fault_checks(trace, trace).values()))

    def test_reject_recovery_before_firing(self):
        for trace in (RESET + FIRED, INVALIDATED + FIRED + MATCHED + SUCCESS,
                      MATCHED + SUCCESS + FIRED + INVALIDATED, MATCHED + FIRED + SUCCESS + INVALIDATED):
            with self.subTest(trace=trace):
                self.assertEqual(list(E.fault_checks(trace, trace).values()), [True, False, False])

    def test_reject_recovery_after_post_marker(self):
        for prefix in (FIRED, FIRED + MATCHED, FIRED + MATCHED + SUCCESS):
            self.assertEqual(list(E.fault_checks(FIRED + RESET, prefix).values()), [True, True, False])

    def test_reject_incomplete_recovery(self):
        for recovery in (MATCHED + SUCCESS, INVALIDATED, SUCCESS + INVALIDATED,
                         MATCHED + INVALIDATED + SUCCESS,
                         MATCHED + SUCCESS.replace('00000001', '00000005') + SUCCESS + INVALIDATED):
            with self.subTest(recovery=recovery):
                trace = FIRED + recovery
                self.assertEqual(list(E.fault_checks(trace, trace).values()), [True, False, False])

    def test_error_fails_result_even_after_checks_pass(self):
        with TemporaryDirectory() as tmp, redirect_stdout(StringIO()):
            work = Path(tmp)
            self.assertEqual(E.finish(work, {'error': 'cleanup failed'}, {'check': True}), 1)
            result, _ = read_result(work)
        self.assertFalse(result['passed'])
        self.assertEqual(result['checks'], {'check': True})


class Hosted(unittest.TestCase):
    def storage(self, unplug=True):
        guest = SimpleNamespace(q=Mock())
        with patch.object(H, 'writes', return_value=0):
            return H.Storage(guest, lambda: H.q.serial_lines('serial', 'RIG '),
                             'debug', Mock(), unplug, 'RDCSTOR0001')

    def run_fault(self, args=STICK_NODE + STICK_DEVICE, exit_code=None, qmp_error=None,
                  lines=MARKS[:2], image=None, guest_name='95-osr2', trace=FIRED + RESET,
                  expected=1):
        with TemporaryDirectory() as tmp:
            work = Path(tmp) / 'run'
            driver = Path(tmp) / 'rdcuxhci.sys'
            driver.write_bytes(b'RDCUXHCI_FLAVOUR_QEMU')
            (Path(tmp) / H.W95_FAULT_HELPER).write_bytes(b'probe')
            a = SimpleNamespace(clswdm=None, guest=guest_name, case='fault', package=tmp, fault_driver=driver,
                                boot=str(driver), base='base', work=str(work), qemu='qemu', port=46100, seconds=1)
            guest = Mock()
            guest.p.poll.return_value = exit_code
            guest.q.cmd.side_effect = [qmp_error] if qmp_error else [{}, [{'name': 'dev1'}], {'status': 'running'}]

            def shot(path):
                if Path(path).name == 'run-timeout.png':
                    self.assertIn('Reached the 1 s deadline waiting for RIG END',
                                  (work / 'host.log').read_text('ascii'))
                Path(path).write_bytes(b'screen')

            guest.shot.side_effect = shot
            ww = Mock(W95_ARGS=[])
            ww.w95_boot.return_value = True
            markers = ('\r\n'.join(lines) + '\r\n').encode('ascii')
            debug_name = 'run-debugcon.log' if guest_name == '95-osr2' else 'debugcon.log'

            def launch(*_):
                (work / debug_name).write_bytes(trace.encode('ascii'))
                (work / 'run-serial.log').write_bytes(markers)
                return guest

            def readback(*_, strict):
                self.assertTrue(strict)
                if ww.Guest.called:
                    guest.quit.assert_called_once()
                if isinstance(image, Exception):
                    raise image
                return image

            def say(run, message):
                with Path(run, 'host.log').open('a', encoding='ascii') as log:
                    log.write(message + '\n')

            ww.Guest.side_effect = launch
            ww.say.side_effect = say
            rig = Mock(STICK_SERIAL='RDCSTOR0001')
            floppy = Mock()
            floppy.get.return_value = markers
            rig.load_windows.return_value = floppy, None, ww
            rig.nt_qemu_args.return_value = ['-serial', 'placeholder', *args]
            if guest_name == 'nt40':
                guest.q.cmd.side_effect = [{'status': 'running'}]
                ww.NtRun.return_value.dead.return_value = None
            rig.check_package.return_value = {'rdcuxhci.sys': 'sha'}, []
            rig.stick_image.return_value = 'stick.qcow2'
            rig.stick_args.return_value = args.copy()
            rig.data_files.return_value = {'RAND.BIN': b'seeded output'}
            with patch.object(H, 'load_hosted', return_value=rig), \
                    patch.object(H, 'hosted_media', return_value=('boot.img', 'data.img')), \
                    patch.object(H.q, 'fat_read_file', side_effect=readback) as read_image, \
                    patch.object(H, 'time', rig_clock()), redirect_stdout(StringIO()):
                self.assertEqual(H.run(a), expected)
            read_image.assert_called_once()
            if ww.Guest.called:
                guest.quit.assert_called_once()
            if exit_code is None and not qmp_error and ww.Guest.called and H.COMPLETE not in lines:
                self.assertEqual((work / 'run-timeout.png').read_bytes(), b'screen')
            if ww.Guest.called:
                self.assertEqual((work / 'run-serial.log').read_bytes(), markers)
                self.assertEqual((work / debug_name).read_bytes(), trace.encode('ascii'))
            return read_result(work)

    def test_complete_unplug(self):
        self.assertTrue(all(storage().values()))

    def test_hosted_fault_counts_with_single_writes_and_echo(self):
        for copies in (1, 2):
            for fires in (1, 2):
                with self.subTest(copies=copies, fires=fires):
                    raw = controller_trace(FIRED * fires + RESET, copies)
                    trace = H.hosted_trace(raw)
                    self.assertEqual(trace, controller_trace(FIRED * fires + RESET, 1))
                    self.assertEqual(list(E.fault_checks(trace, trace).values()), [fires == 1] * 3)

    def test_single_write_trace_keeps_incidental_duplicates(self):
        repeated = controller_trace('same event\n', 2)
        raw = repeated + controller_trace(FIRED * 2 + RESET, 1)
        self.assertEqual(H.hosted_trace(raw), raw)
        self.assertFalse(any(E.fault_checks(raw, raw).values()))

    def test_nt40_fault_run_with_echo(self):
        for fires in (1, 2):
            with self.subTest(fires=fires):
                trace = controller_trace(FIRED * fires + RESET, 2)
                result, _ = self.run_fault(guest_name='nt40', lines=NT_FAULT_MARKS, trace=trace,
                                           image=b'seeded output', expected=fires - 1)
                self.assertEqual(result['guest'], 'nt40')
                self.assertEqual(result['guest_markers'], NT_FAULT_MARKS)
                self.assertIsNone(result['error'])
                self.assertEqual(list(result['checks'].values()), [True, True] + [fires == 1] * 3)

    def test_post_prefix_uses_echo_mode_from_full_trace(self):
        other = controller_trace('first\nsecond\nthird\nfourth\n', 1)
        post = other + controller_trace(FIRED + RESET, 2)
        later = controller_trace(''.join(f'later {i}\n' for i in range(12)), 2)
        run = self.storage(unplug=False)
        run.lines = NT_FAULT_MARKS
        with patch.object(H, 'tail', return_value=post + later):
            run.post_at = len(post)
            self.assertTrue(all(run.checks(True, {'status': 'matched'}).values()))
            run.post_at = len(post) - len(controller_trace(INVALIDATED, 2))
            self.assertEqual(list(run.checks(True, {'status': 'matched'}).values()),
                             [True, True, True, True, False])

    def test_guest_must_still_be_running(self):
        self.assertFalse(all(storage(ended=False).values()))

    def test_guest_compare_cannot_replace_disk_readback(self):
        self.assertFalse(all(storage(equal=False).values()))

    def test_required_markers_are_ordered(self):
        for i in range(len(MARKS)):
            with self.subTest(mark=MARKS[i]):
                self.assertFalse(all(storage(MARKS[:i] + MARKS[i + 1:]).values()))
        self.assertFalse(all(storage(MARKS[:3] + MARKS[3:5][::-1] + MARKS[5:]).values()))

    def test_guest_failure_marker_fails_run(self):
        self.assertFalse(all(storage(MARKS + ['RIG FAIL']).values()))

    def test_need_both_monitor_operations(self):
        self.assertFalse(all(storage(removed=False).values()))
        self.assertFalse(all(storage(replugged=False).values()))

    def test_cut_needs_partial_payload(self):
        for cut in (None, 0, H.CUT_MIN - 1, H.CUT_BYTES):
            with self.subTest(cut=cut):
                self.assertFalse(all(storage(cut=cut).values()))

    def test_cut_waits_for_payload_and_guest_absence(self):
        run = self.storage()
        lines = MARKS[:3]
        with patch.object(H.q, 'serial_lines', side_effect=lambda *_: lines), \
                patch.object(H, 'writes', side_effect=(H.CUT_MIN - 1, H.CUT_MIN)), \
                patch.object(H, 'attached', side_effect=(False, True)):
            self.assertFalse(run.poll())
            run.g.q.cmd.assert_not_called()
            run.poll()
            run.g.q.cmd.assert_called_once_with('device_del', id='dev1')
            self.assertTrue(run.removed)
            self.assertFalse(run.replugged)
            lines = MARKS[:5]
            run.poll()
            run.g.q.cmd.assert_called_with('device_add', driver='usb-storage', id='dev1', bus='x1.0',
                                          drive='cutblk', removable=True, serial='RDCSTOR0001')
        self.assertTrue(run.replugged)

    def test_returned_copy_is_never_cut(self):
        run = self.storage()
        with patch.object(H.q, 'serial_lines', return_value=MARKS[:4]), \
                patch.object(H, 'writes', return_value=H.CUT_MIN):
            with self.assertRaisesRegex(RuntimeError, 'returned'):
                run.poll()
        run.g.q.cmd.assert_not_called()

    def test_full_payload_is_never_cut(self):
        run = self.storage()
        with patch.object(H.q, 'serial_lines', return_value=MARKS[:3]), \
                patch.object(H, 'writes', return_value=H.CUT_BYTES):
            with self.assertRaisesRegex(RuntimeError, 'full length'):
                run.poll()
        run.g.q.cmd.assert_not_called()

    def test_throttle_node_survives_device_removal(self):
        actual = H.cut_args(STICK_NODE + STICK_DEVICE)
        self.assertIn('driver=throttle,node-name=cutblk,file=stk,throttle-group=cutrate', actual)
        self.assertIn('usb-storage,id=dev1,bus=x1.0,drive=cutblk,removable=on', actual)

    def test_cut_identifies_missing_node_and_device(self):
        with self.assertRaisesRegex(ValueError, r'arguments lack the stk QCOW2 backing node\.$'):
            H.cut_args(STICK_DEVICE.copy())
        with self.assertRaisesRegex(ValueError, r'arguments lack the dev1 USB storage device\.$'):
            H.cut_args(STICK_NODE.copy())

    def test_95_missing_device_is_recorded(self):
        result, log = self.run_fault(args=STICK_NODE)
        self.assertIn('arguments lack the dev1 USB storage device.', result['error'])
        self.assertIn(result['error'], log)
        self.assertFalse(result['passed'])

    def test_qmp_refusal_is_recorded(self):
        result, log = self.run_fault(qmp_error=H.q.QmpError('device_add refused'))
        self.assertEqual(result['error'], 'device_add refused')
        self.assertIn(result['error'], log)
        self.assertFalse(result['passed'])

    def test_timeout_and_exit_record_last_guest_lines(self):
        for exit_code, reason in ((None, '1 s deadline'), (7, 'QEMU exited with code 7')):
            with self.subTest(exit_code=exit_code):
                result, log = self.run_fault(exit_code=exit_code)
                self.assertIn(reason, result['error'])
                self.assertIn('waiting for RIG END. Last guest lines: RIG BEGIN / RIG BASE OK', result['error'])
                self.assertIn(result['error'], log)
                self.assertFalse(result['passed'])

    def test_timed_out_readback_is_always_reported(self):
        for status, image in (('absent', None), ('unreadable', OSError('bad image')),
                              ('mismatched', b'wrong'), ('matched', b'seeded output')):
            with self.subTest(status=status):
                result, log = self.run_fault(lines=ARM_STALL, image=image)
                self.assertEqual(result['stick_readback']['status'], status)
                self.assertIn('AFTER.BIN: ' + status, log)
                self.assertIn('RIG ARM ENTER', result['error'])
                self.assertNotIn('RIG ARM RETURN', result['guest_markers'])
                self.assertEqual(list(result['checks'].values()), [False, status == 'matched', False,
                                                                  True, True, None])
                self.assertFalse(result['passed'])

    def test_95_timeout_after_write_preserves_both_compare_results(self):
        for tail in ([], [H.FINAL_WAIT[0]], list(H.FINAL_WAIT)):
            with self.subTest(tail=tail):
                result, log = self.run_fault(lines=FAULT_COMPARES + tail, image=b'seeded output')
                self.assertIn('1 s deadline waiting for RIG END', result['error'])
                self.assertIn('RIG WRITE OK', result['error'])
                self.assertIn('AFTER.BIN: matched', log)
                self.assertEqual(list(result['checks'].values()), [False, True, True, True, True, True])
                self.assertFalse(result['passed'])

    def test_95_end_requires_ordered_final_wait_without_failure(self):
        enter, returned, ok = H.FINAL_WAIT
        for tail in ([enter, 'RIG END', returned, ok], [returned, enter, ok, 'RIG END'],
                     [enter, returned, 'RIG END', ok], ['RIG END'], [enter, returned, 'RIG END'],
                     [enter, returned, H.FINAL_WAIT_FAILED, 'RIG END'],
                     [enter, returned, ok, H.FINAL_WAIT_FAILED, 'RIG END'],
                     [enter, returned, ok, 'RIG FAIL', 'RIG END']):
            with self.subTest(tail=tail):
                result, _ = self.run_fault(lines=FAULT_COMPARES + tail, image=b'seeded output')
                self.assertIsNone(result['error'])
                self.assertEqual(list(result['checks'].values()), [False, True, True, True, True, True])
                self.assertFalse(result['passed'])

    def test_strict_fat_readback_rejects_malformed_images(self):
        image = bytearray(5000 * 512)
        struct.pack_into('<HBHBHH', image, 11, 512, 1, 1, 1, 16, 5000)
        struct.pack_into('<H', image, 22, 20)
        image[510:512] = b'\x55\xaa'
        struct.pack_into('<HHHH', image, 512, 0xfff8, 0xffff, 3, 0xffff)
        root = 21 * 512
        data = root + 512
        image[root:root + 11] = b'AFTER   BIN'
        struct.pack_into('<HI', image, root + 26, 2, 513)
        image[data:data + 513] = b'x' * 513

        def convert(args, **_):
            shutil.copyfile(args[-2], args[-1])

        def changed(offset, value):
            return image[:offset] + value + image[offset + len(value):]

        cases = (
            ('bad signature', changed(510, b'\x00\x00'), 'boot sector'),
            ('bad sectors per cluster', changed(13, b'\x03'), 'boot sector'),
            ('truncated cluster', image[:data + 511], 'truncated FAT cluster'),
            ('cluster loop', changed(516, b'\x02\x00'), 'loop in FAT cluster chain'),
            ('short chain', changed(516, b'\xff\xff'), 'short FAT cluster chain'),
        )
        with TemporaryDirectory() as tmp, patch.object(H.q.subprocess, 'run', side_effect=convert):
            stick = str(Path(tmp, 'stick.img'))
            Path(stick).write_bytes(image)
            self.assertEqual(H.stick_readback('qemu-img', stick, tmp, b'x' * 513)['status'], 'matched')
            for label, malformed, error in cases:
                with self.subTest(label=label):
                    Path(stick).write_bytes(malformed)
                    with self.assertRaisesRegex(ValueError, error):
                        H.q.fat_read_file('qemu-img', stick, 'AFTER.BIN', tmp, strict=True)
                    result = H.stick_readback('qemu-img', stick, tmp, b'x' * 513)
                    self.assertEqual(result['status'], 'unreadable')
                    self.assertIn(error, result['error'])

    def test_no_matching_volume_does_not_reach_post(self):
        lines = PROBE + ['RIG VOLUME PROBE RETURN', 'RIG VOLUME PROBE FAILED', 'RIG FAIL', 'RIG END']
        result, _ = self.run_fault(lines=lines)
        self.assertEqual(result['guest_markers'], lines)
        self.assertFalse(result['passed'])

    def test_reassigned_letter_completes_with_matching_image(self):
        result, _ = self.run_fault(lines=FAULT_MARKS, image=b'seeded output', expected=0)
        self.assertTrue(result['passed'])
        self.assertEqual(result['stick_readback']['status'], 'matched')
        self.assertIn('RIG VOLUME PROBE LETTER Q', result['guest_markers'])
        self.assertIn('RIG FINAL WAIT OK', result['guest_markers'])
        self.assertTrue(all(result['checks'].values()))

    def test_95_fault_batch_uses_volume_probe_and_step_breadcrumbs(self):
        script = H.guest_batch(None, True, 'fault').decode('ascii').splitlines()
        steps = [('arm', 'ARM'), ('delay', 'DELAY'), ('clear', 'CLEAR'), ('post', 'VOLUME PROBE')]
        expected = ['echo RIG FIRE>COM1']
        for command, tag in steps:
            expected += ['echo RIG %s ENTER>COM1' % tag,
                         r'start /w /m C:\ST\RDCU95F.EXE ' + command,
                         'echo RIG %s RETURN>COM1' % tag]
        expected += [r'call C:\ST\VOL.BAT', 'echo RIG VOLUME PROBE LETTER %S%>COM1', 'echo RIG POST>COM1',
                     r'fc /b C:\ST\TESTDATA.BIN %S%:\TESTDATA.BIN >C:\ST\FC.TXT',
                     'echo RIG READ OK>COM1', 'echo RIG WRITE OK>COM1',
                     r'if exist C:\ST\STEP.OK del C:\ST\STEP.OK',
                     r'if exist C:\ST\STEP.OK goto failed',
                     'echo RIG FINAL WAIT ENTER>COM1', r'start /w /m C:\ST\RDCU95F.EXE settle',
                     'echo RIG FINAL WAIT RETURN>COM1', r'if exist C:\ST\STEP.OK goto settleok',
                     'echo RIG FINAL WAIT FAILED>COM1', 'goto failed', ':settleok',
                     'echo RIG FINAL WAIT OK>COM1', 'goto done', ':failed', 'echo RIG FAIL>COM1',
                     ':done', 'echo RIG END>COM1']
        self.assertTrue(E.ordered(script, *expected))
        self.assertFalse(any('regedit' in line or '%L%:' in line or 'choice' in line.lower()
                             for line in script))

    def test_95_copy_is_between_serial_markers(self):
        script = H.guest_batch(None, True, 'unplug').decode('ascii').splitlines()
        self.assertTrue(E.ordered(script, 'echo RIG CUT BEGIN>COM1',
                                 r'copy /b C:\ST\BIG0.BIN %S%:\CUT.BIN >NUL',
                                 'echo RIG COPY RETURNED>COM1', 'echo RIG GONE>COM1'))
        self.assertEqual(sum('+' in line for line in script if line.startswith('copy /b ')), 11)
        self.assertIn(r'find "no differences" C:\ST\FC.TXT >NUL', script)

    def test_nt_fault_starts_after_hosted_install(self):
        rig = SimpleNamespace(nt_run_cmd=lambda _: 'install\nstart\n' + 'echo ST BEGIN >COM1\n')
        script = H.guest_batch(rig, False, 'fault').decode('ascii').splitlines()
        self.assertTrue(E.ordered(script, 'install', 'start', 'echo RIG BASE OK>COM1',
                                 r'start /wait regedit.exe /s A:\FIRE.REG',
                                 r'start /wait regedit.exe /s A:\OFF.REG', 'echo RIG POST>COM1',
                                 'echo RIG END>COM1'))
        self.assertIn(r'echo RIG END>>A:\MARKS.TXT', script)

    def test_nt_floppy_markers_exclude_an_incomplete_tail(self):
        fl = SimpleNamespace(get=lambda *_: b'RIG BEGIN\r\nRIG BASE OK\r\nRIG CU')
        self.assertEqual(H.floppy_markers(fl, 'floppy.img'), MARKS[:2])


class Native(unittest.TestCase):
    def test_fault_trace_uses_first_post_boundary(self):
        with TemporaryDirectory() as tmp:
            work = Path(tmp)
            (work / 'E0DATA').mkdir()
            (work / 'E0DATA/RAND.BIN').write_bytes(b'expected')
            reading = object.__new__(N.Native)
            reading.a = SimpleNamespace(case='fault')
            reading.observed = []
            reading.post_at = None
            reading.medium = work
            reading.debug = work / 'debug.log'
            reading.debug.write_text(FIRED, encoding='ascii')
            reading.on_line('E0 NOTE post-fault-compare', None)
            reading.debug.write_text(FIRED + RESET, encoding='ascii')
            reading.on_line('E0 NOTE post-fault-compare', None)
            self.assertEqual(list(reading.checks().values())[3:6], [True, True, False])
            reading.post_at = None
            self.assertEqual(list(reading.checks().values())[3:6], [True, True, None])

    def run_tablet(self, boots, exit_code=None, qmp_error=None):
        with TemporaryDirectory() as tmp:
            proc = Mock()
            proc.poll.return_value = exit_code
            args = ['run_9x.py', '--guest', 'me', '--case', 'tablet', '--base', 'base',
                    '--package', 'pkg', '--e0cm', 'cm', '--work', tmp, '--seconds', '1']

            def prepare(reading):
                Path(reading.dir).mkdir()

            def start(reading, tag):
                reading.boots.append(tag)
                Path(reading.serial).write_bytes(boots[tag])
                return proc

            with patch.object(sys, 'argv', args), patch.object(N, 'check_inputs', return_value='sha'), \
                    patch.object(N.Native, 'prepare', prepare), patch.object(N.Native, 'setup_boot'), \
                    patch.object(N.Native, 'start', start), patch.object(N.Native, 'shot'), \
                    patch.object(N.run_matrix, 'Watch'), patch.object(N, 'time', rig_clock()), \
                    patch.object(N.q, 'qmp', side_effect=qmp_error), patch.object(N.q, 'stop_qemu') as stop, \
                    redirect_stdout(StringIO()):
                self.assertEqual(N.main(), 1)
            self.assertEqual(stop.call_count, len(boots))
            return read_result(Path(tmp, 'me'))

    def test_qmp_refusal_is_recorded(self):
        result, log = self.run_tablet({'b1': b'E0 BOOT 9x\r\nE0 WANT plug tablet\r\n'},
                                      qmp_error=N.q.QmpError('tablet port is busy'))
        self.assertEqual(result['error'], 'tablet port is busy')
        self.assertIn(result['error'], log)
        self.assertFalse(result['passed'])

    def test_timeout_and_exit_record_last_guest_lines(self):
        for exit_code, reason in ((None, '1 s deadline'), (7, 'QEMU exited with code 7')):
            with self.subTest(exit_code=exit_code):
                result, log = self.run_tablet({'b1': b'E0 BOOT 9x\r\nE0 PHASE 1 install\r\n'}, exit_code)
                self.assertIn('b1', result['error'])
                self.assertIn(reason, result['error'])
                self.assertIn('Last guest lines: E0 BOOT 9x / E0 PHASE 1 install', result['error'])
                self.assertIn(result['error'], log)
                self.assertFalse(result['passed'])

    def test_poweroff_handoff_continues_to_the_next_boot(self):
        result, _ = self.run_tablet({'b1': b'E0 NEXT installed\r\nE0 POWEROFF\r\n',
                                     'b2': b'E0 END\r\nE0 POWEROFF\r\n'}, exit_code=0)
        self.assertEqual(result['boots'], ['b1', 'b2'])
        self.assertIsNone(result['error'])

    def test_qemu_tablet_must_be_active(self):
        self.assertTrue(N.active_tablet('* Mouse #2: QEMU HID Tablet\n  Mouse #1: PS/2 Mouse'))
        self.assertFalse(N.active_tablet('  Mouse #2: QEMU HID Tablet\n* Mouse #1: PS/2 Mouse'))
        self.assertFalse(N.active_tablet('* Mouse #2: QEMU HID Mouse'))

    def test_absolute_positions_match_at_two_resolutions(self):
        self.assertEqual(N.tablet_position('HT POS x=140 y=115\n', (640, 480), N.TARGETS[0]), (140, 115))
        self.assertEqual(N.tablet_position('HT POS x=778 y=522\n', (1024, 768), N.TARGETS[1]), (778, 522))

    def test_wrong_axis_or_stale_position_fails(self):
        for txt in ('HT POS x=115 y=140\n', '', 'HT POS x=140 y=115\nHT POS x=400 y=300\n'):
            with self.subTest(txt=txt):
                self.assertIsNone(N.tablet_position(txt, (640, 480), N.TARGETS[0]))

    def test_targets_move_away_and_back(self):
        self.assertEqual(N.TARGETS[0], N.TARGETS[-1])
        self.assertNotEqual(N.TARGETS[0], N.TARGETS[1])

    def test_batch_targets_exist(self):
        script = (N.HERE / 'NLEG.BAT').read_text('ascii')
        labels = set(line.strip()[1:] for line in script.splitlines() if line.lstrip().startswith(':'))
        jumps = [line.rsplit(' goto ', 1)[-1] if ' goto ' in line else line[5:]
                 for line in script.splitlines() if ' goto ' in line or line.startswith('goto ')]
        self.assertFalse(set(jumps) - labels)

    def test_9x_swap_and_probe_before_the_reading(self):
        script = (N.HERE / 'NLEG.BAT').read_text('ascii').splitlines()
        self.assertTrue(E.ordered(script, ':swap', r'if exist %windir%\WININIT.INI goto failed',
                                 r'echo [Rename]>%windir%\WININIT.INI', 'echo E0 NEXT fault>COM1',
                                 ':test', 'echo E0 CHECK image PASS>COM1',
                                 'echo E0 WANT plug tablet>COM1', r'start %XC%:\RDCUHIT.EXE',
                                 'echo E0 WANT absolute tablet>COM1'))

    def test_9x_fault_uses_one_dynamic_trigger_and_checks_io(self):
        script = (N.HERE / 'NLEG.BAT').read_text('ascii').splitlines()
        self.assertEqual(sum('FIRE.REG' in line for line in script), 1)
        self.assertTrue(E.ordered(script, r'call %XC%:\E0STICK.BAT before xxxxxxxxxxxx BEFORE.BIN',
                                 r'start /w regedit.exe /s %XC%:\FIRE.REG',
                                 r'start /w regedit.exe /s %XC%:\OFF.REG',
                                 r'call %XC%:\E0STICK.BAT after xxxxxxxxxxxx AFTER.BIN'))


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('suite', choices=('all', 'hosted', 'native'), nargs='?', default='all')
    a = p.parse_args()
    classes = {'all': (Fault, Hosted, Native), 'hosted': (Fault, Hosted), 'native': (Fault, Native)}
    loader = unittest.defaultTestLoader
    suite = unittest.TestSuite(loader.loadTestsFromTestCase(cls) for cls in classes[a.suite])
    sys.exit(not unittest.TextTestRunner(verbosity=2).run(suite).wasSuccessful())
