"""Replay retained Windows 9x exception screens without a guest."""

import hashlib
import os
import re
from contextlib import ExitStack
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import Mock, call, patch

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE / 'matrix'))

import qemuguest as q
from screens_selftest import load, message

import run_matrix as matrix

screens = matrix.run_e0.screens
if sys.argv[1:2] == ['--screens']:
    screens = load(Path(sys.argv[2]))
    del sys.argv[1:3]


FATAL_FRAMES = (('98se', '0E', '0028:C00312EE'), ('me', '0E', '0028:C0030BA2'))
NONFATAL_FRAMES = (('98se', '0E', '0028:C003C316'), ('me', '0D', '0028:C0009489'))
FAULT_REGISTERS = (
    '\r\nCPU#0\r\n'
    'EAX=00000204 EBX=c2920074 ECX=d2f638bb EDX=c14bb6e4\r\n'
    'ESI=c020303f EDI=c15375c0 EBP=d36b7f70 ESP=d2f63858\r\n'
    'EIP=c0001dd5 EFL=00000246 [---Z-P-] CPL=0 II=1 A20=1 SMM=0 HLT=0\r\n'
    'CR0=8000001b CR2=000a1000 CR3=007ae000 CR4=00000200\r\n'
)
FAULT_READS = (
    'x/256xw 0xd2f63858', 'x/32xw 0xc15375c0', 'x/32xw 0xc020303f',
    'x/32xw 0xc2920074', 'x/16xb 0xc0001dd5',
)
SKIPPED_READS = (
    'SKIPPED x/256xw: could not parse ESP', 'SKIPPED x/32xw: could not parse EDI',
    'SKIPPED x/32xw: could not parse ESI', 'SKIPPED x/32xw: could not parse EBX',
    'SKIPPED x/16xb: could not parse EIP',
)


class FatalException(unittest.TestCase):
    def frame(self, guest, variant='fatal'):
        return q.read_rig_png(HERE / 'screen-templates' / ('%s-exception-%s.png' % (variant, guest)))

    def test_retained_frames(self):
        self.check_retained_frames('fatal', FATAL_FRAMES)

    def test_nonfatal_frames(self):
        self.check_retained_frames('nonfatal', NONFATAL_FRAMES)

    def test_titled_frame(self):
        # A fault in a DOS program's virtual machine: the title names the
        # program (E0POLL), not Windows.
        self.check_retained_frames('titled', (('98se', '0E', '0028:C003C316'),))

    def test_any_title(self):
        for variant, frames in (('fatal', FATAL_FRAMES), ('nonfatal', NONFATAL_FRAMES)):
            for guest, code, address in frames:
                with self.subTest(variant=variant, guest=guest):
                    screen = self.frame(guest, variant)
                    rgb = bytearray(screen.rgb)
                    # The title's letters (row 8 or 9, columns 36 to 44) painted
                    # over with the title bar's own grey: another title.
                    painted = 0
                    for row in (8, 9):
                        grey = screen.px(36 * 9, row * 16)
                        if grey == screen.px(0, 0):
                            continue
                        for y in range(16):
                            start = ((row * 16 + y) * screen.w + 36 * 9) * 3
                            rgb[start:start + 9 * 9 * 3] = bytes(grey) * (9 * 9)
                        painted += 1
                    self.assertGreater(painted, 0)
                    changed = q.Screen(screen.w, screen.h, rgb)
                    self.assertNotEqual(changed.rgb, screen.rgb)
                    self.assertEqual(screens.fatal_exception98(changed), (code, address))

    def test_98se_head_shift_bounds(self):
        for variant, head_row, fault in (
                ('fatal', 9, FATAL_FRAMES[0][1:]),
                ('nonfatal', 8, NONFATAL_FRAMES[0][1:])):
            screen = self.frame('98se', variant)
            stride = screen.w * 3
            start = head_row * 16 * stride
            end = start + 48 * stride
            blank = bytes(screen.px(0, 0)) * (48 * screen.w)
            for dy, expected in ((-48, None), (-32, fault), (-16, fault),
                                 (0, fault), (16, fault), (32, None)):
                with self.subTest(variant=variant, dy=dy):
                    rgb = bytearray(screen.rgb)
                    rgb[start:end] = blank
                    offset = dy * stride
                    rgb[start + offset:end + offset] = screen.rgb[start:end]
                    changed = q.Screen(screen.w, screen.h, rgb)
                    self.assertEqual(screens.fatal_exception98(changed), expected)

    def check_retained_frames(self, variant, frames):
        for guest, code, address in frames:
            with self.subTest(guest=guest):
                screen = self.frame(guest, variant)
                self.assertTrue(screens.blue_message(screen))
                self.assertEqual(screens.modal98(screen), 'fatal-exception')
                self.assertEqual(screens.fatal_exception98(screen), (code, address))

    def test_nonfatal_two_line_message(self):
        screen = self.frame('98se', 'nonfatal')
        rgb = bytearray(screen.rgb)
        row_bytes = screen.w * 16 * 3
        # Move the title, blank row and first line down one row. Keep the
        # last line's continuation text with the first line's VxD offset.
        rgb[9 * row_bytes:12 * row_bytes] = screen.rgb[8 * row_bytes:11 * row_bytes]
        rgb[8 * row_bytes:9 * row_bytes] = screen.rgb[:row_bytes]
        self.copy_cells(rgb, screen, 11, 5, 12, 5, 8)
        changed = q.Screen(screen.w, screen.h, rgb)
        self.assertEqual(screens.fatal_exception98(changed), ('0E', '0028:C003C316'))
        self.assertEqual(screens.modal98(changed), 'fatal-exception')

    def test_fatal_message_with_vxd_wrap(self):
        screen = self.frame('98se')
        vxd = self.frame('98se', 'nonfatal')
        rgb = bytearray(screen.rgb)
        # Follow the first address with the VxD name and plus sign. Build
        # the wrapped line "0000146E.  The current application will be terminated."
        self.copy_cells(rgb, vxd, 10, 50, 11, 55, 25)
        self.copy_cells(rgb, vxd, 11, 0, 12, 0, 16)
        self.copy_cells(rgb, screen, 11, 58, 12, 16, 11)
        self.copy_cells(rgb, screen, 12, 4, 12, 27, 32)
        changed = q.Screen(screen.w, screen.h, rgb)
        self.assertEqual(screens.fatal_exception98(changed), ('0E', '0028:C00312EE'))
        self.assertEqual(screens.modal98(changed), 'fatal-exception')

    def copy_cells(self, rgb, source, src_row, src_col, dst_row, dst_col, count):
        stride = source.w * 3
        width = count * 9 * 3
        for y in range(16):
            start = (src_row * 16 + y) * stride + src_col * 9 * 3
            left = (dst_row * 16 + y) * stride + dst_col * 9 * 3
            rgb[left:left + width] = source.rgb[start:start + width]

    def test_nonfatal_variable_code_and_vxd(self):
        screen = self.frame('98se', 'nonfatal')
        rgb = bytearray(screen.rgb)
        # Copy 28 from the segment to the code and clear the I in IOS.
        for y in range(160, 176):
            code = (y * screen.w + 18 * 9) * 3
            digits = (y * screen.w + 39 * 9) * 3
            rgb[code:code + 54] = screen.rgb[digits:digits + 54]
        changed = self.blank_cell(q.Screen(screen.w, screen.h, rgb), 10, 58)
        self.assertEqual(screens.fatal_exception98(changed), ('28', '0028:C003C316'))

    def test_nonfatal_unreadable_address(self):
        original = self.frame('me', 'nonfatal')
        for column in (37, 42):
            with self.subTest(column=column):
                screen = self.blank_cell(original, 10, column)
                self.assertEqual(screens.fatal_exception98(screen), ('0D', '?'))
                self.assertEqual(screens.modal98(screen), 'fatal-exception')

    def test_variable_address_and_cursor(self):
        screen = self.frame('98se')
        rgb = bytearray(screen.rgb)
        # Put the last E in the first offset cell and blank the blinking cursor.
        for y in range(176, 192):
            left = (y * screen.w + 47 * 9) * 3
            source = (y * screen.w + 54 * 9) * 3
            rgb[left:left + 27] = screen.rgb[source:source + 27]
        for y in range(288, 304):
            left = (y * screen.w + 53 * 9) * 3
            rgb[left:left + 27] = bytes((0, 0, 168)) * 9
        changed = q.Screen(screen.w, screen.h, rgb)
        self.assertEqual(screens.modal98(changed), 'fatal-exception')
        self.assertEqual(screens.fatal_exception98(changed), ('0E', '0028:E00312EE'))

    def blank_cell(self, screen, row, column):
        rgb = bytearray(screen.rgb)
        for y in range(row * 16, (row + 1) * 16):
            left = (y * screen.w + column * 9) * 3
            rgb[left:left + 27] = bytes((0, 0, 168)) * 9
        return q.Screen(screen.w, screen.h, rgb)

    def test_unreadable_fields_still_match(self):
        for guest, row, columns, address in (
                ('98se', 11, (23, 42, 47), 'C00312EE'),
                ('me', 17, (12, 17, 24), 'C0030BA2')):
            original = self.frame(guest)
            for column, fault in zip(columns, (
                    ('??', '0028:' + address),
                    ('0E', '????:' + address),
                    ('0E', '0028:????????'))):
                with self.subTest(guest=guest, column=column):
                    screen = self.blank_cell(original, row, column)
                    self.assertEqual(screens.fatal_exception98(screen), fault)
                    self.assertEqual(screens.modal98(screen), 'fatal-exception')

    def test_watcher_logs_an_unreadable_offset(self):
        screen = self.blank_cell(self.frame('98se'), 11, 47)
        w = screens.ModalWatcher(1234, 'qwerty', '9x', 'SHOTS', Mock())
        with patch.object(q, 'write_png') as keep, patch.object(q, 'send_chord') as send, \
                patch.object(w, 'save_fault_registers'):
            with self.assertRaisesRegex(screens.GuestFault,
                                        re.escape('GUEST-FAULT 0E 0028:????????')):
                w.look9x(screen)
        keep.assert_called_once_with(os.path.join('SHOTS', 'w001-fatal-exception.png'), screen)
        send.assert_called_once_with(1234, 'ret', 'qwerty')
        w.log.assert_called_once_with('FATAL-EXCEPTION 0E at 0028:????????')

    def test_parse_fault_registers(self):
        self.assertEqual(screens.parse_fault_registers(FAULT_REGISTERS), {
            'EAX': '00000204', 'EBX': 'c2920074', 'ECX': 'd2f638bb', 'EDX': 'c14bb6e4',
            'ESI': 'c020303f', 'EDI': 'c15375c0', 'EBP': 'd36b7f70', 'ESP': 'd2f63858',
            'EIP': 'c0001dd5', 'CR3': '007ae000',
        })
        self.assertEqual(screens.parse_fault_registers(
            'XESP=00000001 EDI=bad-value ESI=123xyz EIP = 0000ABCD\nESP=00000000'),
            {'EIP': '0000ABCD', 'ESP': '00000000'})

    def test_watcher_saves_fault_registers(self):
        self.check_fault_registers(FAULT_REGISTERS,
                                   [(cmd, 'canned text') for cmd in FAULT_READS], '')

    def test_watcher_skips_missing_or_malformed_registers(self):
        self.check_fault_registers('EDI=123xyz ESP=00000000 EIP=0000abcd', [
            ('x/256xw 0x00000000', 'stack'),
            (SKIPPED_READS[1], None),
            (SKIPPED_READS[2], None),
            (SKIPPED_READS[3], None),
            ('x/16xb 0x0000abcd', 'code'),
        ], 'could not save RAM')

    def test_watcher_records_non_string_fault_registers(self):
        self.check_fault_registers({'eax': 42}, [(note, None) for note in SKIPPED_READS], '')

    def test_watcher_records_failed_register_listing_and_attempts_dump(self):
        error = q.QmpError('monitor closed')
        self.check_fault_registers(error, [(note, None) for note in SKIPPED_READS], error)

    def test_watcher_continues_after_failed_memory_read_and_dump(self):
        reads = [(cmd, 'canned text') for cmd in FAULT_READS]
        reads[1] = (FAULT_READS[1], q.QmpError('memory read failed'))
        self.check_fault_registers(FAULT_REGISTERS, reads, q.QmpError('dump failed'))

    def test_watcher_deletes_dump_when_size_or_hash_fails(self):
        for operation in ('size', 'hash'):
            with self.subTest(operation=operation):
                self.check_fault_registers(FAULT_REGISTERS, [(cmd, 'read') for cmd in FAULT_READS],
                                           '', fail_receipt=operation)

    def check_fault_registers(self, registers, reads, ram, fail_receipt=None):
        screen = self.frame('98se')
        with TemporaryDirectory(dir=HERE, prefix='fault test ') as work:
            shots = Path(work, 'shots')
            shots.mkdir()
            scratch = Path(work, 'scratch')
            scratch.mkdir()
            watch = screens.Watcher(1234, 'qwerty', '9x', shots, Mock())
            watch.prefix = 'boot-'
            path = Path(shots) / 'boot-fault-regs.txt'
            dump = scratch / 'boot-fault-ram.bin'
            payload = b'partial RAM' if isinstance(ram, Exception) else b'captured RAM'
            if isinstance(ram, str) and ram:
                payload = None
            sections = [('info registers', registers), *reads,
                        ('pmemsave 0 268435456 "%s"' % dump.as_posix(), ram)]
            commands = []
            responses = []
            expected = []
            for line, response in sections:
                expected.append(line)
                if response is not None:
                    commands.append(call(1234, line))
                    responses.append(response)
                    if isinstance(response, Exception):
                        response = 'FAILED %r' % response
                    expected.extend(str(response).splitlines() or [''])

            captured = []

            def hmp(port, command):
                if command.startswith('pmemsave') and payload is not None:
                    self.assertFalse(dump.is_relative_to(shots))
                    dump.write_bytes(payload)
                response = responses.pop(0)
                if isinstance(response, Exception):
                    raise response
                return response

            def send_enter(*args):
                self.assertFalse(dump.exists())
                self.assertEqual(list(shots.iterdir()), [path])
                if payload is not None:
                    size = "size failed OSError('size unavailable')" if fail_receipt == 'size' else (
                        '%d bytes' % len(payload))
                    digest = ("failed OSError('hash unavailable')" if fail_receipt == 'hash'
                              else hashlib.sha256(payload).hexdigest())
                    watch.log.assert_any_call('boot-fault-ram.bin: %s, SHA-256 %s, deleted' %
                                              (size, digest))
                if path.exists():
                    captured.append(path.read_text(encoding='utf-8').splitlines())

            with ExitStack() as stack, \
                    patch.object(screens.tempfile, 'TemporaryDirectory') as temp, \
                    patch.object(q, 'hmp', side_effect=hmp) as monitor, \
                    patch.object(q, 'write_png'), \
                    patch.object(q, 'send_chord', side_effect=send_enter) as send:
                if fail_receipt == 'size':
                    stack.enter_context(patch.object(os.path, 'getsize', side_effect=OSError('size unavailable')))
                if fail_receipt == 'hash':
                    stack.enter_context(patch.object(q, 'sha256_file', side_effect=OSError('hash unavailable')))
                temp.return_value.__enter__.return_value = str(scratch)
                with self.assertRaisesRegex(screens.GuestFault, 'GUEST-FAULT 0E 0028:C00312EE'):
                    watch.look9x(screen)

            self.assertEqual(captured, [expected])
            self.assertEqual(monitor.call_args_list, commands)
            send.assert_called_once_with(1234, 'ret', 'qwerty')
            watch.log.assert_any_call('fault registers saved (boot-fault-regs.txt)')

    def test_watcher_tries_enter_when_fault_register_file_cannot_be_opened(self):
        watch = screens.Watcher(1234, 'qwerty', '9x', 'SHOTS', Mock())
        with patch.object(screens, 'open', side_effect=OSError('open failed'), create=True), \
                patch.object(q, 'hmp') as monitor, patch.object(q, 'write_png'), \
                patch.object(q, 'send_chord') as send:
            with self.assertRaisesRegex(screens.GuestFault, 'GUEST-FAULT 0E 0028:C00312EE'):
                watch.look9x(self.frame('98se'))
        monitor.assert_not_called()
        send.assert_called_once_with(1234, 'ret', 'qwerty')

    def test_unrelated_blue_and_disk_error_priority(self):
        self.assertTrue(screens.blue_message(message()))
        self.assertIsNone(screens.modal98(message()))
        for variant in ('fatal', 'nonfatal'):
            screen = self.frame('98se', variant)
            for kind in ('disk-read-error', 'disk-write-error'):
                with self.subTest(variant=variant, kind=kind), patch.object(
                        screens, 'fixed_match', side_effect=lambda s, name: name == kind):
                    self.assertEqual(screens.modal98(screen), kind)
                    self.assertIsNone(screens.fatal_exception98(screen))

    def test_rejects_desktop_and_plain_blue(self):
        desktop = q.read_rig_png(HERE / 'screen-templates' / 'desktop-98se-sl.png')
        for screen in (desktop, message(band=False)):
            self.assertIsNone(screens.fatal_exception98(screen))
            self.assertIsNone(screens.modal98(screen))

    def test_rejects_protection_error_banner(self):
        banner = q.read_rig_png(HERE / 'screen-templates' / 'windows-protection-error.png')
        original = self.frame('98se', 'nonfatal')
        rgb = bytearray(original.rgb)
        stride = original.w * 3
        # Only the protection-error banner was retained. Put it over the
        # exception text so the title and prompts still satisfy the blue guard.
        start = 160 * stride
        end = 208 * stride
        rgb[start:end] = bytes(original.px(0, 0)) * (original.w * 48)
        for row in range(banner.h):
            left = start + row * stride + 45 * 3
            width = banner.w * 3
            rgb[left:left + width] = banner.rgb[row * width:(row + 1) * width]
        screen = q.Screen(original.w, original.h, rgb)
        self.assertTrue(screens.blue_message(screen))
        self.assertIsNone(screens.fatal_exception98(screen))
        self.assertIsNone(screens.modal98(screen))

    def test_watcher_keeps_frame_and_tries_enter_once(self):
        for variant, frames in (('fatal', FATAL_FRAMES), ('nonfatal', NONFATAL_FRAMES)):
            for guest, code, address in frames:
                for watcher_class in (screens.Watcher, screens.ModalWatcher):
                    with self.subTest(variant=variant, guest=guest, watcher=watcher_class):
                        screen = self.frame(guest, variant)
                        watch = watcher_class(1234, 'qwerty', '9x', 'SHOTS', Mock())
                        with patch.object(q, 'grab', return_value=screen), \
                                patch.object(q, 'write_png') as keep, \
                                patch.object(q, 'send_chord') as send, \
                                patch.object(watch, 'save_fault_registers') as save, \
                                patch.object(screens.time, 'sleep') as sleep:
                            for _ in range(2):
                                with self.assertRaisesRegex(screens.GuestFault, 'GUEST-FAULT %s %s' % (code, address)):
                                    watch.look()
                        keep.assert_called_once_with(os.path.join('SHOTS', 'w001-fatal-exception.png'), screen)
                        send.assert_called_once_with(1234, 'ret', 'qwerty')
                        watch.log.assert_called_once_with('FATAL-EXCEPTION %s at %s' % (code, address))
                        save.assert_called_once_with()
                        sleep.assert_not_called()

    def test_matrix_setup_stops_when_enter_fails(self):
        for variant, frames in (('fatal', FATAL_FRAMES), ('nonfatal', NONFATAL_FRAMES)):
            guest, code, address = frames[1]
            with self.subTest(variant=variant):
                self.check_matrix_setup_stops(self.frame(guest, variant), code, address)

    def check_matrix_setup_stops(self, screen, code, address):
        rig = object.__new__(matrix.Matrix)
        rig.a = Mock(guest='me')
        rig.dir, rig.qmp = 'WORK', 1234
        rig.prepare, rig.leg, rig.note, rig.finish = Mock(), Mock(), Mock(), Mock()
        rig.dismiss_shell = Mock(return_value=False)
        watch = screens.ModalWatcher(rig.qmp, 'qwerty', '9x', 'SHOTS', rig.note)
        proc = Mock()
        proc.poll.return_value = None
        rig.setup_boot = lambda: rig.setup_poller(proc, watch, 'serial.log', 10)
        with patch.object(matrix, 'Matrix', return_value=rig), \
                patch.object(matrix.time, 'monotonic', return_value=0), \
                patch.object(matrix.time, 'sleep') as sleep, \
                patch.object(q, 'serial_lines', return_value=[]), \
                patch.object(q, 'grab', return_value=screen) as grab, \
                patch.object(q, 'write_png') as keep, \
                patch.object(watch, 'save_fault_registers'), \
                patch.object(q, 'send_chord', side_effect=q.QmpError('monitor closed')) as send:
            self.assertEqual(matrix.one(rig.a), 1)
        grab.assert_called_once()
        send.assert_called_once_with(1234, 'ret', 'qwerty')
        keep.assert_called_once()
        sleep.assert_not_called()
        rig.leg.assert_not_called()
        rig.finish.assert_called_once()
        self.assertEqual(rig.note.call_args_list, [
            call('FATAL-EXCEPTION %s at %s' % (code, address)),
            call('GUEST-FAULT %s %s' % (code, address)),
        ])


if __name__ == '__main__':
    unittest.main()
