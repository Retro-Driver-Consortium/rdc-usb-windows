
"""Host-only stress evidence, dialog and keyguard tests."""
import base64
import contextlib
import hashlib
import importlib.util
import io
import itertools
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
from threading import Event, Thread
from time import monotonic
from types import SimpleNamespace
import unittest
from unittest.mock import Mock, call, patch

HERE = Path(__file__).resolve().parent
FIXTURES = HERE / 'fixtures'
sys.path[:0] = [str(HERE), str(HERE.parent), str(FIXTURES / 'keyguard')]

import crashdump
import dialogs
import guest_stage
import stress_stream as helper_stream
import judge
import keyguard
from pngread import read_png
import qemuguest as q
import report_removal_dirty
import run_stress
from run_e0 import screens
import setup_guest
import stall_console
import titlerefs

LEGS = {leg['id']: leg for leg in json.loads((HERE / 'suite.json').read_text())['legs']}
CASES = json.loads((FIXTURES / 'cases.json').read_text())
CANDIDATE = 'a' * 64
PPM = FIXTURES / 'dialogs'
UAS_ID = r'USB\VID_46F4&PID_0003\SDUAS'
CLEAN_EJECT = [
    f'E0 SD UAS BOUND rdcuas {UAS_ID}',
    'E0 SD UP LOAD F UAS',
    'E0 SD COMPARE LOAD 3145728 2097152 OK',
    f'E0 SD EJECT BEGIN UAS F {UAS_ID}',
    'E0 SD ASK KEYS 8-eject-UAS',
    'E0 SD KEYS DONE 8-eject-UAS',
    'E0 SD EJECT RC UAS 0',
    'E0 SD EJECT GONE UAS F',
    'E0 SD ASK UNPLUG UAS',
]


def text(root, name, content):
    (root / name).write_text(content, encoding='ascii')


def wire(line):
    return b'\xfe' + bytes(nibble for byte in line + b'\n'
                          for nibble in (0x80 | (byte >> 4), 0x80 | (byte & 15))) + b'\xff'


def vga_page(*lines, rows=25, attr=7):
    data = bytearray(b' \x07' * (rows * 80))
    for row, line in enumerate(lines):
        for col, char in enumerate(line.encode('cp437')):
            offset = (row * 80 + col) * 2
            data[offset:offset + 2] = bytes((char, attr))
    return bytes(data)


def hmp_words(address, data, word_size=8):
    return ''.join(
        f'{address + start:016x}: ' + ' '.join(
            f'0x{int.from_bytes(data[i:i + word_size], "little"):0{word_size * 2}x}'
            for i in range(start, min(len(data), start + 32), word_size)) + '\r\n'
        for start in range(0, len(data), 32))


class StallConsoleTests(unittest.TestCase):
    question = 'Abort, Retry, Fail?'

    def test_hmp_bytes_and_text_page_follow_geometry(self):
        for rows in (25, 50):
            data = vga_page('A' + chr(0x00e9), *([''] * (rows - 2)), self.question, rows=rows)
            screen = SimpleNamespace(w=720, h=400)
            head = hmp_words(0x484, bytes([rows - 1]), word_size=1)
            dump = hmp_words(0xb8000, data)
            with patch.object(q, 'hmp', side_effect=[head, dump]) as hmp:
                page = stall_console.read_page(1, screen)
                hmp.assert_has_calls([call(1, 'xp /1bx 0x484', timeout=4),
                                      call(1, f'xp /{rows * 20}gx 0xb8000', timeout=4)])
            self.assertEqual('A' + chr(0x00e9) + '\n' * (rows - 1) + self.question, page[0])
            self.assertEqual(data[1::2], page[1])
            for bad in (dump.splitlines()[0], dump.replace('00000000000b8000:', '00000000000b7000:'),
                        dump.replace('0x', 'garbage', 1)):
                with self.assertRaises(ValueError):
                    stall_console.xp_bytes(bad, 0xb8000, len(data), 8)
        with patch.object(q, 'hmp') as hmp:
            for w, h in ((640, 480), (640, 400), (800, 600)):
                self.assertIsNone(stall_console.read_page(1, SimpleNamespace(w=w, h=h)))
            hmp.assert_not_called()

    def test_classification_checks_last_line_and_blue_layout(self):
        cases = [
            (None, 'graphics'),
            (vga_page(), 'blank'),
            (vga_page('General failure reading drive F', self.question), 'dos-question'),
            (vga_page('Abort, Retry, Ignore, Fail?'), 'dos-question'),
            (vga_page(self.question + ' r'), 'text'),
            (vga_page(self.question, 'C:\\>'), 'text'),
            (vga_page('   Windows', 'Press any key to continue', attr=0x1f), 'windows-blue'),
            (vga_page('Disk Write Error', 'Press any key to continue', attr=0x1f), 'disk-write-error'),
            (vga_page('Windows', 'A fatal exception 0E has occurred',
                      'Press any key to terminate the current application.', attr=0x1f),
             'fatal-exception'),
            (vga_page('Windows', 'Error reading from drive F:', 'Press any key to continue', attr=0x1f),
             'storage-error'),
            (vga_page('Windows', 'Press any key to continue'), 'text'),
            (vga_page('Press any key to continue', attr=0x1f), 'text'),
            (vga_page('Windows', 'Press ENTER for OK or ESC to Cancel', attr=0x1f), 'text'),
        ]
        for raw, kind in cases:
            with self.subTest(kind=kind, raw=raw[:80] if raw else None):
                page = stall_console.decode_page(raw) if raw is not None else None
                self.assertEqual(kind, stall_console.classify(page))

    def test_only_new_dos_echo_or_disappeared_windows_message_verifies_delivery(self):
        before = self.question + 'r\n' + self.question
        self.assertTrue(stall_console.delivered(before, self.question + 'r\n' + self.question + 'r\n'
                                               + self.question, 'r'))
        self.assertTrue(stall_console.delivered(before, self.question + 'f\nSTALL COPY ENDED', 'f'))
        for after in (before, 'completed', self.question + 'f', stall_console.GRAPHICS, None):
            self.assertFalse(stall_console.delivered(before, after, 'r'))
        blue = 'Windows\nPress any key to continue'
        self.assertFalse(stall_console.delivered(blue, 'other text\n' + blue, 'ret'))
        self.assertFalse(stall_console.delivered(blue, None, 'ret'))
        self.assertFalse(stall_console.delivered('Disk Write Error\n' + blue, 'Disk Write Error', 'ret'))
        self.assertTrue(stall_console.delivered(blue, stall_console.GRAPHICS, 'ret'))

    def test_release_looks_guard_keys_and_use_fail_after_five_delivered_retries(self):
        receipt = Mock()
        console = stall_console.Console(1, 'watch.ppm', Path('screens'), receipt)
        prompt = stall_console.decode_page(vga_page(self.question))
        blue = stall_console.decode_page(vga_page('Windows', 'Press any key to continue', attr=0x1f))
        send = Mock()
        screen = SimpleNamespace(w=720, h=400)
        with (patch.object(console, 'sample') as sample,
              patch.object(stall_console.time, 'sleep'),
              patch.object(stall_console, 'read_page') as reread,
              patch.object(q, 'grab', return_value=screen),
              patch.multiple(keyguard, _q=q, _armed={}, _log=[], _stop_page=None),
              patch.object(q, 'send_chord', keyguard._guarded(send, 'send_chord'))):
            sample.return_value = prompt
            console.look(0, released=False)
            send.assert_not_called()
            reread.assert_not_called()
            self.assertEqual('held', receipt.call_args.kwargs['phase'])

            # The send boundary saw different text. Even a QMP call must be withheld.
            reread.return_value = blue
            console.look(1, released=True)
            send.assert_not_called()
            self.assertFalse(receipt.call_args.kwargs['delivered'])
            self.assertEqual(0, console.retries)

            reread.return_value = prompt
            console.look(2, released=True)
            send.assert_called_once_with(1, 'r')
            self.assertFalse(receipt.call_args.kwargs['delivered'])
            self.assertEqual(0, console.retries)

            for index, key in enumerate(('r', 'r', 'r', 'r', 'r', 'f'), 3):
                sample.side_effect = [prompt, (self.question + ' ' + key, b'')]
                console.look(index, released=True)
                self.assertEqual(key, receipt.call_args.kwargs['key'])
                self.assertTrue(receipt.call_args.kwargs['delivered'])
                self.assertEqual(self.question, receipt.call_args.kwargs['before'])
                self.assertEqual(self.question + ' ' + key, receipt.call_args.kwargs['after'])
            self.assertEqual(5, console.retries)
            sample.side_effect = [prompt]
            console.look(9, released=True)
            self.assertIsNone(receipt.call_args.kwargs['key'])

            reread.return_value = blue
            sample.side_effect = [blue, None]
            console.look(10, released=True)
            self.assertTrue(receipt.call_args.kwargs['delivered'])
            for index, page in enumerate((None, ('', b''), ('just text', b'\x07' * 9)), 11):
                sample.side_effect = [page]
                console.look(index, released=True)
                self.assertIsNone(receipt.call_args.kwargs['key'])
            self.assertEqual([call(1, 'r')] * 6 + [call(1, 'f'), call(1, 'ret')], send.call_args_list)
            self.assertEqual(14, receipt.call_count)

    def test_throttle_key_uses_the_live_full_screen_wait_line(self):
        receipt = Mock()
        console = stall_console.Console(1, 'watch.ppm', Path('screens'), receipt)
        waiting = stall_console.decode_page(vga_page(stall_console.READY, stall_console.WAITING))
        screen = SimpleNamespace(w=720, h=400)
        send = Mock()
        release = stall_console.decode_page(vga_page(stall_console.RELEASE))
        with (patch.object(stall_console, 'read_page', side_effect=[None, waiting, waiting, release]),
              patch.object(q, 'grab', return_value=screen),
              patch.multiple(keyguard, _q=q, _armed={}, _log=[], _stop_page=None),
              patch.object(q, 'send_chord', keyguard._guarded(send, 'send_chord'))):
            console.batch_key(3)
            send.assert_not_called()
            self.assertFalse(receipt.call_args.kwargs['sent'])
            console.batch_key(4)
            send.assert_called_once_with(1, 'g')
            self.assertTrue(receipt.call_args.kwargs['sent'])
            console.batch_key(5, release=True)
            self.assertFalse(receipt.call_args.kwargs['sent'])
            console.batch_key(6, release=True)
            self.assertEqual([call(1, 'g'), call(1, 'u')], send.call_args_list)
            self.assertEqual('stall-release-key', receipt.call_args.args[0])
            self.assertTrue(receipt.call_args.kwargs['sent'])

    def test_windows_error_seen_after_dos_answer_is_kept(self):
        receipt = Mock()
        console = stall_console.Console(1, 'watch.ppm', Path('screens'), receipt)
        prompt = stall_console.decode_page(vga_page(self.question))
        error = stall_console.decode_page(vga_page('Disk Write Error', 'Press any key to continue', attr=0x1f))
        with (patch.object(console, 'sample', side_effect=[prompt, error, None]),
              patch.object(console, 'key'), patch.object(stall_console.time, 'sleep')):
            console.look(1, released=True)
        self.assertEqual('disk-write-error', receipt.call_args.kwargs['after_classification'])
        self.assertEqual(error[0], receipt.call_args.kwargs['after'])

    def test_look_stores_png_and_decoded_text(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            screen = q.Screen(720, 400, bytes(720 * 400 * 3))
            console = stall_console.Console(1, str(root / 'watch.ppm'), root, Mock())
            with (patch.object(q, 'grab', side_effect=[OSError('transient'), screen]) as grab,
                  patch.object(stall_console.time, 'sleep'),
                  patch.object(stall_console, 'read_page', return_value=(self.question, b''))):
                console.look(4, released=False)
            self.assertEqual(2, grab.call_count)
            self.assertIsNone(console.evidence.call_args.kwargs['error'])
            self.assertEqual(self.question + '\n', (root / 'stall-text-1.txt').read_text(encoding='utf-8'))
            self.assertEqual((720, 400), tuple(getattr(q.read_rig_png(root / 'stall-text-1.png'), a)
                                               for a in ('w', 'h')))

    def test_console_proof_requires_active_caption_and_full_screen_ready_line(self):
        batch = keyguard_png('98-stall-batch.png')
        pixels = bytearray(batch.rgb)
        offset = (200 * batch.w + 100) * 3
        pixels[offset:offset + 3] = b'\xff\xff\xff'
        batch_with_text = q.Screen(batch.w, batch.h, bytes(pixels))
        wrong = keyguard_png('98-rc8-setup-console.png')
        full = SimpleNamespace(w=720, h=400)
        ready = stall_console.decode_page(vga_page(stall_console.READY))
        receipt, send = Mock(), Mock()
        console = stall_console.Console(1, 'watch.ppm', Path('screens'), receipt)
        with (patch.object(stall_console.time, 'sleep'),
              patch.multiple(keyguard, _q=q, _screens=screens, REFS=titlerefs.REFS, _armed={}, _log=[],
                             _stop_page=None),
              patch.object(q, 'grab') as grab,
              patch.object(console, 'sample') as sample,
              patch.object(stall_console, 'read_page', return_value=ready),
              patch.object(q, 'send_chord', keyguard._guarded(send, 'send_chord'))):
            for observed, at_send, page, expected_keys in (
                (wrong, wrong, ready, []),
                (batch, wrong, ready, []),
                (batch, batch, None, [call(1, 'alt-ret')]),
                (batch_with_text, batch_with_text, ready, [call(1, 'alt-ret'), call(1, 'x')]),
                (keyguard_png('98-stall-batch-at-45.png'), batch, ready, [call(1, 'alt-ret'), call(1, 'x')]),
            ):
                with self.subTest(observed=observed, expected=expected_keys):
                    grab.side_effect = None
                    grab.return_value = wrong
                    if observed is not wrong:
                        grab.side_effect = [observed, at_send, full]
                    sample.return_value = page
                    self.assertEqual(len(expected_keys) == 2, console.prove(2))
                    self.assertEqual(expected_keys, send.call_args_list)
                    self.assertEqual(len(expected_keys) == 2, receipt.call_args.kwargs['sent'])
                    send.reset_mock()

    def test_reader_requires_guest_x_receipt_before_throttling_either_disk(self):
        for lid, dev in (('98se-uas-stall', 'UAS'), ('98se-bot-stall', 'BOTSTALL')):
            reading = run_stress.Reading.__new__(run_stress.Reading)
            reading.a = SimpleNamespace(old=True, leg_row=LEGS[lid])
            reading.qmp, reading.root, reading.evidence = 1, Path('run'), Mock()
            flow = Mock()
            reading.stall = flow.throttle
            watcher = SimpleNamespace(scratch='watch.ppm')
            with patch.object(stall_console, 'Console') as factory:
                console = factory.return_value
                console.prove.return_value = True
                console.batch_key = flow.batch_key
                state = {}
                reading.handle('E0 SD ASK STALL CONSOLE', state, watcher, serial_index=2)
                with self.assertRaisesRegex(RuntimeError, 'proof failed'):
                    reading.handle(f'E0 SD ASK STALL {dev}', state, watcher)
                reading.stall.assert_not_called()
                reading.handle('E0 SD STALL CONSOLE KEY x', state, watcher)
                flow.throttle.side_effect = RuntimeError('query-block did not confirm')
                with self.assertRaisesRegex(RuntimeError, 'query-block'):
                    reading.handle(f'E0 SD ASK STALL {dev}', state, watcher, serial_index=4)
                flow.batch_key.assert_not_called()
                flow.reset_mock()
                flow.throttle.side_effect = None
                reading.handle(f'E0 SD ASK STALL {dev}', state, watcher, serial_index=4)
                reading.handle('E0 SD ASK STALL LOOK', state, watcher, serial_index=5)
                reading.handle('E0 SD ASK STALL CHECK', state, watcher, serial_index=6)
                reading.handle('E0 SD ASK STALL RELEASE', state, watcher, serial_index=6)
                reading.handle(f'E0 SD ASK UNSTALL {dev}', state, watcher, serial_index=6)
                reading.handle('E0 SD ASK STALL CHECK', state, watcher, serial_index=7)
                reading.handle('E0 SD ASK STALL RELEASE', state, watcher, serial_index=8)
                self.assertEqual([call.throttle(dev, True, serial_index=4), call.batch_key(4),
                                  call.throttle(dev, False, serial_index=6), call.batch_key(8, release=True)],
                                 flow.mock_calls)
                self.assertEqual([call(5, released=False), call(6, released=False), call(7, released=True)],
                                 console.look.call_args_list)


class RelayTests(unittest.TestCase):
    def test_e9_frames_liveness_and_diagnostic_timeline(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            timeline = helper_stream.DebugTimeline(root, 'stress', 0)
            serial = root / 'serial-stress.log'
            stream = helper_stream.GuestStream(serial, timeline.raw)
            beat = wire(b'E0 HB 42 12:34:56')
            marker = wire(b'E0 SD SETTLE')
            bad = bytearray(wire(b'E0 SD BAD'))
            bad[5] = 0x90
            with timeline.raw.open('wb') as out:
                out.write(b'E0 driver diagnostic\n' + bad + marker[:-1] + beat[:8])
            self.assertEqual([], stream.poll(10, timeline.sample()))
            self.assertIsNone(stream.last_at)
            with timeline.raw.open('ab') as out:
                out.write(b'driver ASCII between nibbles\n' + beat[8:] + marker)
            self.assertEqual(['E0 HB 42 12:34:56', 'E0 SD SETTLE'], stream.poll(11, timeline.sample()))
            serial.write_bytes(b'E0 separate COM1 traffic\n')
            with timeline.raw.open('ab') as out:
                out.write(b'driver only\n' + wire(b'E0 SD INCOMPLETE')[:-1])
            self.assertEqual([], stream.poll(20, timeline.sample()))
            self.assertTrue(stream.overdue(132, 120))
            self.assertEqual([(11, 42)], stream.heartbeats)
            self.assertIn('\tdriver\tdriver ASCII between nibbles\n', timeline.timed.read_text())

    def test_98se_stress_waits_for_helper_boot_to_lock_transport(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            serial, debug = root / 'serial.log', root / 'debug.log'
            serial.write_bytes(b'firmware diagnostic\n')
            debug.write_bytes(b'E0 driver diagnostic\n')
            stream = helper_stream.GuestStream(serial, debug, require_9x_boot=True)
            self.assertEqual([], stream.poll(1))
            self.assertIsNone(stream.transport)
            debug.write_bytes(debug.read_bytes() + wire(b'E0 BOOT 9x'))
            self.assertEqual(['E0 BOOT 9x'], stream.poll(2))
            self.assertEqual('e9', stream.transport)

            serial.write_bytes(b'E0 stray dispatcher\r\n')
            debug.unlink()
            stream = helper_stream.GuestStream(serial, debug, require_9x_boot=True)
            with self.assertRaisesRegex(ValueError, 'COM1.*before.*BOOT'):
                stream.poll(1)
            serial.write_bytes(b'E0 BOOT 9x\r\nE0 HB 1 12:34:56\r\n')
            stream = helper_stream.GuestStream(serial, debug, require_9x_boot=True)
            self.assertEqual(['E0 BOOT 9x', 'E0 HB 1 12:34:56'], stream.poll(1))
            self.assertEqual('com1', stream.transport)

    def test_e9_and_com1_judge_replay_agree_on_complete_run(self):
        case = dict(leg='98se-xhci')
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            emit(root, case)
            leg = LEGS['98se-xhci']
            expected = judge.judge_leg(leg, root, CANDIDATE, None)
            plain = root / 'serial-stress.log'
            records = plain.read_bytes().splitlines()
            plain.write_bytes(b'')
            (root / 'debugcon-stress.log').write_bytes(b''.join(map(wire, [
                b'E0 BOOT 9x', b'E0 HB 1 12:34:56', *records,
            ])))
            self.assertEqual('INCOMPLETE', judge.judge_leg(leg, root, CANDIDATE, None)['verdict'])
            text(root, 'serial-setup.log', judge.LEGACY_HELPER_RECEIPT + '\nE0 SETUP OK 9x\n')
            self.assertEqual('PASS', expected['verdict'])
            self.assertEqual(expected, judge.judge_leg(leg, root, CANDIDATE, None))

            text(root, 'serial-setup.log', guest_stage.HELPER_RECEIPT + '\nE0 SETUP OK 9x\n')
            self.assertEqual('INCOMPLETE', judge.judge_leg(leg, root, CANDIDATE, None)['verdict'])
            receipts = judge.rows(root / 'host-evidence.jsonl')
            shutdown = next(row for row in receipts if row['boot'] == 'stress' and row['event'] == 'shutdown')
            shutdown['qmp_shutdown'] = {'event': 'SHUTDOWN', 'data': {'reason': 'host-qmp-quit'}}
            text(root, 'host-evidence.jsonl', ''.join(json.dumps(row) + '\n' for row in receipts))
            self.assertEqual('INCOMPLETE', judge.judge_leg(leg, root, CANDIDATE, None)['verdict'])
            shutdown['qmp_shutdown']['data']['reason'] = 'guest-shutdown'
            text(root, 'host-evidence.jsonl', ''.join(json.dumps(row) + '\n' for row in receipts))
            records = helper_stream.boot_records(root, 'stress')
            archive = 'helper-stress.timed.tsv'
            text(root, archive, ''.join(f'1.000\t{line}\n' for line in records))
            self.assertEqual(expected, judge.judge_leg(leg, root, CANDIDATE, None))
            text(root, archive, ''.join(f'{1 if i == 0 else 31}.000\t{line}\n'
                                        for i, line in enumerate(records)))
            self.assertIn('gap reached 30 s', judge.judge_leg(leg, root, CANDIDATE, None)['reason'])
            text(root, archive, '1.000\tE0 incomplete record')
            self.assertIn('invalid timed helper', judge.judge_leg(leg, root, CANDIDATE, None)['reason'])

    def test_treeleg_relay_receipts(self):
        # Design record 0153 distinguishes exit receipts from rig errors.
        leg = LEGS['98se-xhci']
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            emit(root, dict(leg=leg['id']))
            serial = root / 'serial-stress.log'
            original = serial.read_text(encoding='ascii')
            receipts = judge.rows(root / 'host-evidence.jsonl')
            shutdown = next(row for row in receipts if row['boot'] == 'stress' and row['event'] == 'shutdown')
            shutdown['qmp_shutdown'] = {'event': 'SHUTDOWN', 'data': {'reason': 'guest-shutdown'}}
            text(root, 'host-evidence.jsonl', ''.join(json.dumps(row) + '\n' for row in receipts))

            cases = (
                ('snapshot exit 0', False),
                ('snapshot exit 7', False),
                ('launch failed', True),
                ('snapshot launch failed 2', True),
                ('snapshot status failed 6', True),
            )
            for helper in (guest_stage.HELPER_RECEIPT, judge.OLD_HELPER_RECEIPT):
                text(root, 'serial-setup.log', helper + '\nE0 SETUP OK 9x\n')
                for suffix, rig_error in cases:
                    with self.subTest(helper=helper, marker=suffix):
                        line = 'E0 SD HELPER TREELEG ' + suffix
                        text(root, serial.name, original.replace('E0 SD GO\n', 'E0 SD GO\n' + line + '\n', 1))
                        records = helper_stream.boot_records(root, 'stress')
                        self.assertIn(line, records)
                        archive = root / 'helper-stress.timed.tsv'
                        text(root, archive.name, ''.join(f'1.000\t{item}\n' for item in records))
                        outcome = judge.judge_leg(leg, root, CANDIDATE, None)
                        if rig_error:
                            self.assertEqual('INCOMPLETE', outcome['verdict'], outcome)
                            self.assertEqual(line[6:], outcome['reason'])
                        else:
                            result = json.loads((root / 'result.json').read_text(encoding='ascii'))
                            _, evidence_error, fail_reason = judge.read_checks(leg, root, result['flakes'], result)
                            self.assertIsNone(evidence_error)
                            self.assertIsNone(fail_reason)
                            self.assertEqual('PASS', outcome['verdict'], outcome)
                            archive.unlink()
                            outcome = judge.judge_leg(leg, root, CANDIDATE, None)
                            self.assertEqual('INCOMPLETE', outcome['verdict'], outcome)
                            self.assertEqual('missing or invalid timed helper receipts', outcome['reason'])

    def test_helper_liveness_boundaries(self):
        beat = lambda tick: f'E0 HB {tick} 12:34:56'
        receipts = [(0, beat(0)), (4, beat(4999)), (9, beat(9999)), (28, beat(39998))]
        summary = helper_stream.liveness(receipts)
        self.assertEqual(dict(warnings=2, max_warning_s=29.999, max_guest_s=29.999,
                              max_host_s=19, stalled=False), summary)
        stalled = helper_stream.liveness(receipts + [(29, beat(69998))])
        self.assertTrue(stalled['stalled'])
        self.assertEqual(29.999, stalled['max_warning_s'])
        self.assertTrue(helper_stream.liveness(receipts + [(58, 'E0 SD GO')])['stalled'])
        wrap = helper_stream.liveness([(0, beat(0xffffff00)), (1, beat(144))])
        self.assertEqual(0.4, wrap['max_guest_s'])
        stream = helper_stream.GuestStream(None, None)
        stream.observe(1)
        self.assertFalse(stream.overdue(30.999, helper_stream.STALL_S))
        self.assertTrue(stream.overdue(31, helper_stream.STALL_S))

    def test_load_markers_track_integer_cycles(self):
        reading = run_stress.Reading.__new__(run_stress.Reading)
        reading.a = SimpleNamespace(old=False)
        state = {'cycle': None}
        for mode, cycle in (('buf', 1), ('nb', 2)):
            with self.subTest(mode=mode):
                reading.handle(f'E0 SD UASLOAD BEGIN {mode}', state, None)
                self.assertEqual(cycle, state['cycle'])
                reading.handle(f'E0 SD UASLOAD END {mode}', state, None)
                self.assertIsNone(state['cycle'])

    def test_recovered_118_second_freeze_fails_step_and_reports(self):
        for old in (True, False):
            with self.subTest(old=old), tempfile.TemporaryDirectory() as directory:
                reading = run_stress.Reading.__new__(run_stress.Reading)
                reading.root = Path(directory)
                reading.shots = reading.root / 'screens'
                reading.receipts = reading.root / 'host-evidence.jsonl'
                reading.tag = 'stress'
                reading.qmp = 1
                reading.a = SimpleNamespace(guest='98se' if old else 'xp', old=old)
                reading.result = {}
                reading.blue = None
                reading.shot = lambda *_: None
                notes = []
                reading.note = notes.append
                stream = SimpleNamespace(resume_at=lambda: None)

                def samples(name, count):
                    self.assertEqual(8, count)
                    text(reading.root, name + '.txt', registers())
                    if not old:
                        stream.resume_at = lambda: 128
                    return registers()

                def sleep(seconds):
                    if old and seconds == 0.25:
                        stream.resume_at = lambda: 128

                reading.samples = samples
                with (patch.object(run_stress.time, 'sleep', side_effect=sleep),
                      patch.object(q, 'hmp', return_value='VM status: running'),
                      patch.object(q, 'grab', return_value=None)):
                    self.assertTrue(reading.capture_stall(
                        'stress', dict(step=1, cycle=2), stream, (10, None), SimpleNamespace(poll=lambda: None),
                        0))
                episode, = reading.result['stall_forensics']['episodes']
                self.assertEqual((1, 2, 'FREEZE', 118),
                                 tuple(episode[key] for key in ('step', 'cycle', 'classification', 'duration_s')))
                self.assertIn('STALL-RECOVERED 1: boot=stress step=1 cycle=2 classification=FREEZE', notes[0])
                self.assertIn('freeze-regs-stress-stall1.txt', episode['forensics'])
                self.assertTrue((reading.root / 'freeze-regs-stress-stall1.txt').exists())
                results = ['E0 SD RESULT 1 PASS all copies matched', 'E0 SD RESULT 1 FAIL separate copy mismatch']
                step = run_stress.recovered_steps([episode], 'stress', results)['1']
                self.assertEqual('STALL-RECOVERED', step['status'])
                self.assertEqual(results, step['workload'])
                receipt, = judge.rows(reading.receipts)
                self.assertEqual('helper-stall-recovered', receipt['event'])
                self.assertEqual(episode, {k: v for k, v in receipt.items() if k != 'event'})

    def test_recovered_serial_does_not_hide_diagnostic_error(self):
        with tempfile.TemporaryDirectory() as directory:
            reading = run_stress.Reading.__new__(run_stress.Reading)
            reading.root = Path(directory)
            reading.result, reading.blue = {}, None
            reading.a = SimpleNamespace(guest='98se', old=True)
            reading.note = Mock()
            reading.evidence = Mock()
            reading.diagnose_stall = Mock(side_effect=OSError('screen unavailable'))
            reading.shots = reading.root / 'screens'
            stream = SimpleNamespace(resume_at=Mock(side_effect=[None, 35]))
            with self.assertRaisesRegex(OSError, 'screen unavailable'):
                reading.capture_stall('stress', dict(step=1, cycle=1), stream, (0, None), Proc(), 0)
            reading.evidence.assert_not_called()

    def test_counted_recovery_row_fails_an_otherwise_passing_leg(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            leg = LEGS['98se-xhci']
            emit(root, dict(leg=leg['id']))
            log = root / 'host-evidence.jsonl'
            (root / 'serial-stress-retry.log').write_bytes((root / 'serial-stress.log').read_bytes())
            counted = [dict(row, boot='stress-retry') if row['boot'] == 'stress' else row
                       for row in judge.rows(log)]
            original = ''.join(json.dumps(row) + '\n' for row in counted)
            recovered = dict(event='helper-stall-recovered', boot='stress', step=1, cycle=2,
                             classification='FREEZE', duration_s=118)
            text(root, log.name, original + json.dumps(recovered) + '\n')
            self.assertEqual('PASS', judge.judge_leg(leg, root, CANDIDATE, None)['verdict'])
            recovered['boot'] = 'stress-retry'
            text(root, log.name, original + json.dumps(recovered) + '\n')
            result = judge.judge_leg(leg, root, CANDIDATE, None)
            self.assertEqual('FAIL', result['verdict'])
            self.assertIs(False, result['checks']['hotplug'])
            self.assertIn('STALL-RECOVERED: step 1 cycle 2 FREEZE 118 s', result['reason'])

    def test_modal_takes_priority_over_ring_zero_and_needs_two_frames(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / 'screens').mkdir()
            modal = bytearray(b'\x00\x00\xa8' * (720 * 400))
            modal[720 * 3 * 196:720 * 3 * 204] = b'\xa8' * (720 * 3 * 8)
            names = ['screens/freeze-0.png', 'screens/freeze-1.png']
            q.write_png(root / names[0], q.Screen(720, 400, modal))
            text(root, 'freeze-regs.txt', registers())
            event = dict(event='modal-error', boot='stress', step=5, screenshots=names)
            freeze = dict(event='freeze', boot='stress', step=5, registers='freeze-regs.txt')
            text(root, 'host-evidence.jsonl', json.dumps(event) + '\n' + json.dumps(freeze) + '\n')
            leg = LEGS['98se-xhci']
            self.assertFalse(judge.read_checks(leg, root, [])[0]['no-freeze'])
            q.write_png(root / names[1], q.Screen(720, 400, modal))
            text(root, 'freeze-1.ocr.txt', 'Windows\nA fatal exception 0E has occurred\n')
            checks, _, cause = judge.read_checks(leg, root, [])
            self.assertIsNone(checks['no-freeze'])
            self.assertIn('MODAL-ERROR', cause)
            self.assertIn('A fatal exception 0E has occurred', cause)

    def test_step_deadline_checks_for_a_modal_while_helper_is_live(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            reading = run_stress.Reading.__new__(run_stress.Reading)
            reading.root = root
            reading.a = SimpleNamespace(guest='98se', old=True, leg='98se-xhci', variant=None)
            reading.result = {'steps': {}}
            reading.tag = 'stress'
            reading.qmp = 1
            reading.shots = root / 'screens'
            reading.shots.mkdir()
            reading.receipts = root / 'host-evidence.jsonl'
            reading.start = lambda _: SimpleNamespace(poll=lambda: None)
            reading.watcher = lambda *_args, **_options: SimpleNamespace(
                look=lambda: False, restart_requested=False, scratch='unused.ppm')
            reading.samples = lambda *_: registers()
            modal = bytearray(b'\x00\x00\xa8' * (720 * 400))
            modal[720 * 3 * 196:720 * 3 * 204] = b'\xa8' * (720 * 3 * 8)
            screen = q.Screen(720, 400, modal)

            def shot(name):
                q.write_png(reading.shots / (name + '.png'), screen)
                return screen

            reading.shot = shot
            (root / 'debugcon-stress.log').write_bytes(b''.join(map(wire, [
                b'E0 BOOT 9x', b'E0 HB 1 12:34:56',
                b'E0 SD STEP 5 BEGIN tree', b'E0 SD TL capture',
            ])))
            with (patch.dict(run_stress.STEP_LIMITS, {5: -1}), patch.object(run_stress.time, 'sleep'),
                  patch.object(run_stress, 'ShutdownEvents'), patch.object(q, 'stop_qemu'),
                  patch.object(q, 'hmp', return_value='VM status: running'),
                  patch.object(run_stress.cdm_watch, 'ocr_png', return_value=[{'text': 'Disk Write Error'}])):
                self.assertFalse(reading.capture('stress'))
            self.assertEqual(['modal-error'], [row['event'] for row in judge.rows(reading.receipts)])


class ThreadedRelayTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.serial = self.root / 'com1'
        self.debug = self.root / 'e9'
        self.archive = self.root / 'helper-timed.tsv'
        self.now = 0
        self.sampled = Event()

    def reader(self, debug_log=None):
        worker = helper_stream.Reader(self.serial, self.debug, self.archive, 0,
                                      debug_log or (lambda *_: self.sampled.set()),
                                      clock=lambda: self.now)
        worker.start()
        self.addCleanup(worker.close)
        return worker

    def scan(self):
        self.sampled.clear()
        self.assertTrue(self.sampled.wait(5))

    def test_35_second_host_block_with_heartbeats(self):
        for path, encode in ((self.serial, lambda line: line + b'\n'), (self.debug, wire)):
            with self.subTest(path=path.name):
                self.now = 0
                self.archive.unlink(missing_ok=True)
                path.write_bytes(encode(b'E0 HB 0 00:00:00'))
                reader = self.reader()
                dispatch = helper_stream.Dispatch(reader)
                received = []
                handle = lambda at, line: received.append((at, line))
                self.scan()
                self.assertIsNone(dispatch.advance(handle))
                for tick in range(1, 71):
                    self.now = tick / 2
                    with path.open('ab') as out:
                        out.write(encode(f'E0 HB {tick * 500} 00:00:00'.encode()))
                    self.scan()
                    # A pass already in flight may have read before the write.
                    self.scan()
                self.assertIsNone(dispatch.advance(handle))
                reader.close()
                self.assertFalse(reader.thread.is_alive())
                self.assertEqual(71, len(received))
                self.assertEqual(35, received[-1][0] - received[0][0])
                self.assertLess(max(b[0] - a[0] for a, b in itertools.pairwise(received)), 5)
                self.assertEqual(received, helper_stream.timed_receipts(self.archive))
                path.unlink()

    def test_guest_silence_is_detected_before_first_resumed_marker(self):
        self.serial.write_bytes(b'E0 SD STEP 1 BEGIN hotplug\nE0 SD CYCLE 2 S1\n')
        reader = self.reader()
        self.scan()
        dispatch = helper_stream.Dispatch(reader)
        seen = []
        handle = lambda at, line: seen.append(line)
        self.assertIsNone(dispatch.advance(handle))
        self.now = 35
        self.scan()
        self.scan()
        self.assertEqual((0, None), dispatch.advance(handle))
        with self.serial.open('ab') as out:
            out.write(b'E0 SD STEP 1 END\n')
        deadline = monotonic() + 5
        # A reader pass already in flight may miss the appended marker.
        while True:
            self.sampled.clear()
            gap = dispatch.advance(handle)
            if gap is not None and gap[1] is not None:
                break
            remaining = deadline - monotonic()
            self.assertTrue(remaining > 0 and self.sampled.wait(remaining),
                            'reader did not report the resumed marker within 5 seconds')
        self.assertEqual((0, 35), gap)
        self.assertEqual(['E0 SD STEP 1 BEGIN hotplug', 'E0 SD CYCLE 2 S1'], seen)
        reading = run_stress.Reading.__new__(run_stress.Reading)
        reading.result = {}
        reading.tag = 'stress'
        reading.receipts = self.root / 'host-evidence.jsonl'
        reading.a = SimpleNamespace(old=True)
        reading.note = lambda *_: None
        state = {}
        for index, line in enumerate(seen):
            reading.handle(line, state, None, serial_index=index)
        self.assertTrue(reading.capture_stall('stress', state, dispatch, (0, 35), None, 0))
        episode, = reading.result['stall_forensics']['episodes']
        self.assertEqual(('UNKNOWN', 35, 1, 2), tuple(episode[key] for key in
                                                    ('classification', 'duration_s', 'step', 'cycle')))
        self.assertEqual(['helper-stress.timed.tsv'], episode['forensics'])
        dispatch.last_at = None
        self.assertIsNone(dispatch.advance(handle))
        self.assertEqual('E0 SD STEP 1 END', seen[-1])

    def test_concurrent_partial_markers_dispatch_in_order_once(self):
        markers = [f'E0 SD UASLOAD OP id={i}' for i in range(100)]
        reader = self.reader()
        written, dispatched = Event(), Event()
        completed = Event()

        def produce():
            for start in range(0, len(markers), 10):
                payload = b''.join(wire(line.encode()) for line in markers[start:start + 10])
                with self.debug.open('ab') as out:
                    out.write(b'interleaved driver line\n' + payload[:-1])
                self.sampled.clear()
                if not self.sampled.wait(5):
                    return
                with self.debug.open('ab') as out:
                    out.write(payload[-1:])
                written.set()
                if not dispatched.wait(5):
                    return
                dispatched.clear()
            completed.set()

        producer = Thread(target=produce)
        producer.start()
        dispatch = helper_stream.Dispatch(reader)
        seen = []
        try:
            for end in range(10, len(markers) + 1, 10):
                self.assertTrue(written.wait(5))
                written.clear()
                while len(seen) < end:
                    self.scan()
                    self.assertIsNone(dispatch.advance(lambda at, line: seen.append(line)))
                dispatched.set()
            self.assertTrue(completed.wait(5))
        finally:
            dispatched.set()
            producer.join()
        # A final record written just before VM exit must survive the stop event.
        tail = 'E0 SD ALLDONE'
        with self.debug.open('ab') as out:
            out.write(wire(tail.encode()))
        reader.close()
        self.assertIsNone(dispatch.advance(lambda at, line: seen.append(line)))
        self.assertEqual(markers + [tail], seen)
        self.assertEqual(seen, [line for _, line in helper_stream.timed_receipts(self.archive)])

    def test_open_silence_waits_for_completed_reads_of_both_files(self):
        self.serial.write_bytes(b'E0 HB 0 00:00:00\n')
        release, entered = Event(), Event()
        read = helper_stream.Records.read

        def delayed(records, size):
            if self.now == 35 and records.path == self.serial:
                entered.set()
                release.wait(5)
            yield from read(records, size)

        with patch.object(helper_stream.Records, 'read', delayed):
            reader = self.reader()
            try:
                self.scan()
                dispatch = helper_stream.Dispatch(reader)
                self.assertIsNone(dispatch.advance(lambda *_: None))
                self.now = 35
                self.assertTrue(entered.wait(5))
                self.assertIsNone(dispatch.advance(lambda *_: None))
                release.set()
                self.scan()
                self.assertEqual((0, None), dispatch.advance(lambda *_: None))
            finally:
                release.set()
                reader.close()

    def test_shake4_xp_continuous_receipt_model(self):
        old = helper_stream.timed_receipts(FIXTURES / 'shake4-xp-wizard.timed.tsv')
        first, end = 0, len(old) - 1
        self.assertAlmostEqual(old[1][0] - old[0][0], 34.894, places=3)
        # The serial log uses LF. Interpolate between heartbeat anchors by byte offset.
        offsets = list(itertools.accumulate(len(line.encode('latin-1')) + 1 for _, line in old))
        base = int(helper_stream.HEARTBEAT.fullmatch(old[first][1])[1])
        anchors = [(i, old[first][0] + (int(beat[1]) - base) / 1000)
                   for i in range(first, end) if (beat := helper_stream.HEARTBEAT.fullmatch(old[i][1]))]
        self.assertEqual(81, len(anchors))
        anchors.append((end, old[end][0]))
        replay = old[:]
        for (left, start_at), (right, end_at) in itertools.pairwise(anchors):
            for i in range(left, right):
                fraction = (offsets[i] - offsets[left]) / (offsets[right] - offsets[left])
                replay[i] = (start_at + fraction * (end_at - start_at), old[i][1])
        self.assertTrue(helper_stream.liveness(old)['stalled'])
        self.assertLess(helper_stream.liveness(replay)['max_host_s'], 5)
        stream = helper_stream.Dispatch(SimpleNamespace(drain=lambda: ((), replay[-1][0])))
        stream.pending.extend(replay)
        seen = []
        self.assertIsNone(stream.advance(lambda at, line: seen.append((at, line))))
        self.assertEqual(replay, seen)


def registers(hlt=0):
    return ''.join(f'--- sample {i}\nEIP=c000a881 CPL=0 HLT={hlt if i == 5 else 0}\n'
                   for i in range(8))


def frame(name):
    return read_png(base64.b64decode((PPM / (name + '.png.b64')).read_bytes()), q.Screen)


def timed_pass(pass_number=1, seconds=1800):
    return [f'E0 SD LOAD PASS BEGIN {pass_number}',
            'E0 SD UASLOAD END buf errors=0 verify=0 MBps_w=1',
            'E0 SD UASLOAD END nb errors=0 verify=0 MBps_w=1',
            'E0 SD LOADRC 0', f'E0 SD LOAD PASS END {pass_number} {seconds}']


def load_receipt_times(lines, seconds):
    return list(itertools.accumulate(seconds if line.startswith('E0 SD LOAD PASS END ') else 1
                                     for line in lines))


def write_load_receipts(root, lines, seconds=1800):
    receipts = zip(load_receipt_times(lines, seconds), lines)
    text(root, 'helper-stress.timed.tsv', ''.join(f'{at}\t{line.rstrip()}\n'
                                                 for at, line in receipts if line.strip()))


def emit(root, case):
    leg = LEGS[case['leg']]
    xhci = leg['controller'] == 'xhci'
    receipts = []
    lines = [f'E0 SD CONTROLLER MATCH rdcu{leg["controller"]}', 'E0 SD GO']
    (root / 'screens').mkdir()
    sample = q.Screen(2, 2, bytes(12))
    q.write_png(root / 'screens' / 'receipt.png', sample)

    def record(event, boot='stress', **values):
        receipts.append(dict(event=event, boot=boot, **values))

    def step(number, name, payload, result=True):
        if case.get('omit') == name:
            return
        lines.append(f'E0 SD STEP {number} BEGIN {name}')
        lines.extend(payload)
        if result:
            lines.append(f'E0 SD RESULT {number} {"FAIL" if case.get("fail") == number else "PASS"} sample')
        if case.get('openStep') != number:
            lines.append(f'E0 SD STEP {number} END')

    def add(dev, speed=480):
        port = judge.PORTS[leg['controller']][dev]
        record('plug', device=dev, line=f'Device 0.0, Port {port}, Speed {speed} Mb/s, ID: {dev.lower()}')

    def key(number, name, action, command=None):
        if case.get('omitDialog') == name:
            return
        record('dialog', step=number, name=name, key=action, command=command,
               screenshot='screens/receipt.png')

    plug = []
    for index, dev in enumerate(('S1', 'S2', 'S3') * 2, 1):
        plug.extend(f'E0 SD {body}' for body in (f'CYCLE {index} {dev}', f'ASK PLUG {dev}',
                    f'UP {dev} F 1s', f'ASK UNPLUG {dev}', f'GONE {dev} 2s'))
        add(dev)
        record('unplug', device=dev)
    step(1, 'hotplug', plug)
    step(2, 'bot-copy', ['E0 SD ASK PLUG S1', 'E0 SD COMPARE BOT 3145728 2097152 OK'])
    add('S1')
    if xhci:
        binding = [r'E0 SD UAS BOUND rdcuas USB\VID_46F4&PID_0003\SDUAS']
        if leg['os'] == '98se' and not case.get('omitBridge'):
            binding.insert(0, 'E0 SD UAS BRIDGE MATCH rdcuasio.pdr')
        step(3, 'uas-copy', ['E0 SD ASK PLUG UAS'] + binding + ['E0 SD COMPARE UAS 3145728 2097152 OK'])
        if case.get('omit') != 'uas-copy':
            add('UAS', 5000)
    step(4, 'safe-remove', ['E0 SD EJECT RC 0', 'E0 SD EJECT GONE F', 'E0 SD ASK UNPLUG S1'])
    if case.get('omit') != 'safe-remove':
        record('unplug', device='S1')
    key(4, 'safe-remove', 'ret')
    tree = []
    if case.get('omit') != 'tree-report':
        tree += ['E0 TREE BEGIN capture', 'E0 TREE RETURN 0 300']
        length = 0 if case.get('emptyReport') else 390
        tree += [fr'E0 TREE FILE {length} C:\E0\HUBTREE.TXT', 'E0 TREE END',
                 'E0 LOG-BEGIN tree-report', 'Sample USB Tree report', 'E0 LOG-END tree-report']
    quick = (FIXTURES / 'tree-quick.txt').read_text().splitlines()
    snapshot = 'NOT complete'
    if xhci and not case.get('omitSnapshot'):
        for ext in ('DEV', 'TXT', 'BIN', 'PSC'):
            quick.insert(-1, fr'E0 TREE FILE 37 C:\USBTEST\Reports\one\TEST.{ext}')
        snapshot = 'saved'
    quick.insert(-1, f"E0 TREE MANIFEST TEST.* the driver's snapshots, a set for each controller ({snapshot})")
    step(5, 'tree', tree + quick, result=False)
    if xhci:
        phases = {phase: [f'E0 SD RESTART {phase} {dev} {letter}'
                          for dev, letter in zip(('S1', 'S2', 'S3', 'UAS'), 'FGHI')
                          if case.get('omitDisk') != f'{phase} {dev}']
                  for phase in ('BEFORE', 'AFTER')}
        detached = [line.replace(' BEFORE ', ' DETACHED ') for line in phases['BEFORE']
                    if case.get('omitDisk') != 'DETACHED ' + line.split()[-2]]
        answer = [] if case.get('omitMessage') else ['E0 SD RESTART TEXT It has started again.']
        step(6, 'restart-controller', phases['BEFORE'] + detached + ['E0 SD RESTART RC 0'] +
             answer + phases['AFTER'])
        for dev in ('S1', 'S2', 'S3', 'UAS'):
            key(6, 'safe-remove', 'ret', '6-eject-' + dev)
        key(6, 'restart-confirm', 'shift-tab')
        key(6, 'restart-confirm', 'ret')
    else:
        answer = [] if case.get('omitMessage') else [
            r'E0 SD RESTART TEXT No rdcuxhci controller has the instance ID PCI\EHCI\0.']
        step(6, 'restart-controller-refused-cleanly',
             [f'E0 SD RESTART RC {case.get("restartRc", 2)}'] + answer,
             result='restartRc' not in case)
    record('shutdown', boot='install', mode='guest', exit=0)
    lines += ['E0 SD ALLDONE', 'E0 POWEROFF']
    flakes = []
    if case.get('flake'):
        flakes.append('FLAKE-0031 stress: stuck in VMM shutdown')
        text(root, 'poweroff-stress.txt', registers())
        q.write_png(root / 'screens' / 'poweroff-stress.png', sample)
        record('shutdown', mode='FLAKE-0031', registers='poweroff-stress.txt',
               screenshot='screens/poweroff-stress.png')
    else:
        record('shutdown', mode='guest', exit=0)
    if case.get('extraFlake'):
        flakes.append(case['extraFlake'])
    if 'freeze' in case:
        text(root, 'freeze-regs.txt', registers(case['freeze']))
        record('freeze', step=5, registers='freeze-regs.txt')
    text(root, 'serial-stress.log', '\n'.join(lines) + '\n')
    install = (FIXTURES / 'serial-install.txt').read_text()
    if leg['id'] == 'xp-ehci' and not case.get('omitHaveDisk'):
        install += 'E0 EXIT ehci-havedisk 0\n'
    text(root, 'serial-install.log', install)
    text(root, 'host-evidence.jsonl', ''.join(json.dumps(row) + '\n' for row in receipts))
    result = dict(schema=1, leg=leg['id'], checks=dict.fromkeys(leg['required_checks'], True),
                  flakes=flakes, rig_error=case.get('rig'), previous_sha256=None,
                  candidate_sha256='b' * 64 if case.get('wrongHash') else CANDIDATE)
    if case.get('reportedFalse'):
        result['checks'][case['reportedFalse']] = False
    if case.get('override'):
        result['driver_override'] = 'c' * 64
    text(root, 'result.json', json.dumps(result))
    return leg


class StressTests(unittest.TestCase):
    def test_stall_plans_stage_and_attach_the_requested_transport(self):
        uas = LEGS['98se-uas-stall']
        bot = LEGS['98se-bot-stall']
        for k in ('os', 'controller', 'machine', 'bases', 'max_minutes', 'allowed_flakes'):
            self.assertEqual(uas[k], bot[k])
        self.assertTrue(bot['explicit_only'])
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            text(root, 'site.json', json.dumps(dict(bases=directory, qemu_qhub2='qemu-system-x86_64.exe')))
            for leg, dev, transport, event in (
                (uas, 'UAS', 'uas', 'usb_uas_command'),
                (bot, 'BOTSTALL', 'bot', 'usb_msd_cmd_submit'),
            ):
                lid = leg['id']
                self.assertFalse(leg['required'])
                self.assertEqual([lid], leg['args'])
                self.assertEqual(150, leg['max_minutes'])
                self.assertEqual([transport + '-copy', 'stall-timeout', 'no-freeze', 'clean-shutdown'],
                                 leg['required_checks'])
                argv = ['run_stress.py', lid, '--stage', directory, '--work', str(root / 'run'),
                        '--machine', 'local', '--port', '9000', '--dry-run']
                with patch.dict(os.environ), patch.object(sys, 'argv', argv), patch('builtins.print') as shown:
                    self.assertEqual(0, run_stress.main())
                plan = json.loads(shown.call_args.args[0])
                command = plan['qemu']
                self.assertIn('timestamp=on', command)
                self.assertEqual('timestamp=on', command[command.index('-msg') + 1])
                self.assertIn(event, command)
                if dev == 'BOTSTALL':
                    self.assertIn('usb_msd_cmd_cancel', command)
                self.assertIn('scsi_req_parsed_lba', command)
                self.assertTrue(command[command.index('-D') + 1].endswith(f'{transport}-trace-stress.log'))
                nodes = [json.loads(command[i + 1])['node-name'] for i, arg in enumerate(command) if arg == '-blockdev']
                self.assertEqual([dev.lower()], nodes)

                reading = runner(root, lid)
                reading.a.sleg = 'xhci'
                reading.a.guest = '98se'
                reading.spec = plan['devices']
                reading.a.load, reading.a.uas, reading.a.old = False, dev == 'UAS', True
                self.assertEqual([dev], guest_stage.stress_disks(reading.a))
                self.assertEqual(['xhci', '3', '6', '98se', 'candidate', 'stall-' + transport, 'capture-driver-log'],
                                 guest_stage.sd_config(reading.a))
                self.assertEqual(1900, run_stress.step_limit(reading.a, 3))
                self.assertEqual(900, run_stress.step_limit(reading.a, 2))
                self.assertEqual(1500, run_stress.step_limit(SimpleNamespace(leg_row={}), 3))
                ident = dev.lower()
                disk, child = plan['devices'][dev]
                self.assertEqual(f'usb-{transport}', disk.split(',')[0])
                self.assertIn(',port=1.3,serial=SD' + dev, disk)
                self.assertEqual(f'scsi-hd,id={ident}disk,bus={ident}.0,drive={ident}', child)
                reading.hmp = Mock()
                with patch.object(q, 'hmp', return_value=f'Device 0.0, Port 1.3, Speed 5000 Mb/s, ID: {ident}'):
                    reading.add(dev)
                self.assertEqual([call('device_add ' + disk), call('device_add ' + child),
                                  call(f'qom-set /machine/peripheral/{ident} attached true')],
                                 reading.hmp.call_args_list)
                def block(rate):
                    return [dict(qdev=ident + 'disk', inserted=dict(
                        bps_rd=rate, bps=0, bps_wr=0, iops=0, iops_rd=0, iops_wr=0))]

                if dev == 'BOTSTALL':
                    reading.plugged.add('S1')
                    with self.assertRaisesRegex(RuntimeError, 'one attached USB disk'):
                        reading.stall(dev, True)
                    reading.plugged.remove('S1')
                with (patch.object(q, 'patient'),
                      patch.object(q, 'qmp', side_effect=[{}, block(0), {}, block(1500), {}, block(0)]) as qmp,
                      patch.object(run_stress.time, 'sleep')):
                    with self.assertRaisesRegex(RuntimeError, 'query-block did not confirm'):
                        reading.stall(dev, True)
                    reading.stall(dev, True)
                    reading.stall(dev, False)
                    throttle = [c.args[2] for c in qmp.call_args_list if c.args[1] == 'block_set_io_throttle']
                    self.assertEqual([(ident + 'disk', 1500)] * 2 + [(ident + 'disk', 0)],
                                     [(row['id'], row['bps_rd']) for row in throttle])

    def test_stall_stage_uses_identical_disk_contents_and_console_batches(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            helper = root / 'helper.exe'
            helper.touch()
            contents = []
            for lid in ('98se-uas-stall', '98se-bot-stall'):
                medium = root / lid
                medium.mkdir()
                args = SimpleNamespace(sleg='xhci', load=False, guest='98se', leg=lid, variant=None, old=True,
                                       scratch=root, leg_row=LEGS[lid], settings=dict(
                                           tools=dict(treeleg=str(helper), dbgview=str(helper))))
                reading = SimpleNamespace(a=args, qimg='unused', medium=medium, sticks={})
                with patch.object(guest_stage.load_disk, 'create') as create:
                    guest_stage.stage_stress(reading)
                create.assert_called_once()
                dev = guest_stage.stall_device(LEGS[lid])
                self.assertEqual({dev: root / (dev.lower() + '.qcow2')}, reading.sticks)
                payload = create.call_args.args[2]
                self.assertEqual({'SDSTALL.ID', 'FROMSTK.BIN', 'STALLRD.BIN'}, payload.keys())
                self.assertEqual(192 << 10, len(payload['STALLRD.BIN']))
                self.assertEqual(payload['SDSTALL.ID'], (medium / 'E0DATA' / 'SDSTALL.ID').read_bytes())
                contents.append(payload)
                stall = (medium / 'SDSTALL.BAT').read_text().splitlines()
                self.assertEqual(['@echo off', 'ctty con', 'echo STALL CONSOLE READY',
                                  'choice /c:tx /n /t:t,30'], stall[:4])
                self.assertIn(r'ren C:\E0\STALL.KTM STALL.KEY', stall)
                choice = 'choice /c:tg /n /t:t,90 >nul'
                wait = stall.index(choice)
                self.assertEqual(2, stall.count(choice))
                self.assertEqual('echo STALL WAITING FOR THROTTLE', stall[wait - 1])
                self.assertEqual('if errorlevel 2 goto read', stall[wait + 2])
                self.assertIn(r'echo timeout>C:\E0\START.TMP', stall)
                self.assertFalse(any('STALL.GO' in line for line in stall))
                start = stall.index(r'copy %1:\STALLRD.BIN C:\E0\STALLRD.BIN')
                self.assertEqual([r'echo g>C:\E0\START.TMP', r'ren C:\E0\START.TMP STALL.RUN'],
                                 stall[start - 2:start])
                self.assertEqual(r'if not exist C:\E0\STALLRD.BIN goto failed', stall[start + 1])
                release_wait = stall.index('echo STALL COPY ENDED')
                self.assertEqual(['echo STALL COPY ENDED', 'echo STALL WAITING FOR RELEASE',
                                  r'ren C:\E0\STALL.TMP STALL.DON',
                                  *(['choice /c:tu /n /t:t,90 >nul', 'if errorlevel 3 goto end',
                                     'if errorlevel 2 goto released'] * 3),
                                  'goto end', ':released', r'echo u>C:\E0\REL.TMP',
                                  r'ren C:\E0\REL.TMP STALL.REL', ':end'], stall[release_wait:])
                probe = (medium / 'SDPROBE.BAT').read_text()
                self.assertLess(probe.index(r'if not exist %1:\%2 goto gone'), probe.index(':attach'))
                self.assertLess(probe.index(r'echo gone>C:\E0\PROBER.GON'), probe.index(':attach'))
                self.assertLess(probe.index(':attach'), probe.index(r'echo found>C:\E0\PROBER.UP'))
                self.assertIn(r'dir %SDLETTER%:\%2 >>C:\E0\PROBE%3.OUT', probe)
                self.assertIn(r'copy %SDLETTER%:\%2 C:\E0\PROBE%3.ID >>C:\E0\PROBE%3.OUT', probe)
                self.assertIn(r'ren C:\E0\PROBE%3.TMP PROBE%3.DON', probe)
                self.assertFalse((medium / 'UASLOAD.EXE').exists())
            self.assertEqual(contents[0], contents[1])

    def test_bot_stall_preflight_requires_front_end_and_bridge_package_files(self):
        leg = LEGS['98se-bot-stall']
        args = SimpleNamespace(sys=None, ehci_sys=None)
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            bot_files = ['98-me/rdcumsc.sys', '98-me/rdcumsc.inf', '98-me/rdcumsio.pdr', '98-me/rdcumsio.inf']
            for name in ['SETUP.EXE', 'TOOLS/RDCUINST/RDCUINST.EXE', 'TOOLS/RDCUTREE/RDCUTR32.EXE',
                         '98-me/rdcuxhci.sys', '98-me/rdcuxhci.inf', *bot_files]:
                path = root / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(b'candidate')
            result = {'steps': {}}
            run_stress.preflight(root, leg, args, result)
            self.assertTrue(set(bot_files) <= result['steps']['payload'].keys())
            for name in bot_files:
                path = root / name
                path.write_bytes(b'')
                with self.assertRaisesRegex(ValueError, name):
                    run_stress.preflight(root, leg, args, result)
                path.write_bytes(b'candidate')

    def test_stall_judge_checks_copy_binding_and_receipts_for_both_legs(self):
        for lid, dev, kind in (('98se-uas-stall', 'UAS', 'uas'), ('98se-bot-stall', 'BOTSTALL', 'bot')):
            with self.subTest(leg=lid), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                leg = emit(root, dict(leg=lid))
                original = [r for r in judge.rows(root / 'host-evidence.jsonl') if r['event'] == 'shutdown']
                binding = ([r'BOT BOUND rdcumsc USB\VID_46F4\SDBOTSTALL', 'BOT BRIDGE MATCH rdcumsio.pdr']
                           if dev == 'BOTSTALL' else [r'UAS BOUND rdcuas USB\VID_46F4\SDUAS',
                                                      'UAS BRIDGE MATCH rdcuasio.pdr'])
                ack = ['ASK STALL RELEASE', 'STALL RELEASE KEY u']
                head = ['CONTROLLER MATCH rdcuxhci', 'STEP 3 BEGIN ' + kind + '-copy', 'ASK PLUG ' + dev,
                        *binding, f'COMPARE {kind.upper()} 3145728 2097152 OK', 'ASK STALL CONSOLE',
                        'STALL CONSOLE KEY x', 'STALL IDLE BEGIN', 'E0 HB 2000 12:00:02', 'STALL IDLE END',
                        f'ASK STALL {dev}',
                        'STALL LOAD BEGIN', 'STALL ENDED 120s', 'ASK STALL LOOK', f'ASK UNSTALL {dev}', *ack]
                tail = ['STALL OUTCOME complete', 'STALL RECOVERY BEGIN', 'COMPARE STALL 3145728 2097152 OK',
                        'STALL RECOVERY END', 'STALL RECOVERED direct', 'RESULT 3 PASS sample', 'STEP 3 END', 'ALLDONE']
                question = StallConsoleTests.question
                lba = guest_stage.STALL_READ_LBA
                if kind == 'uas':
                    submit = 'usb_uas_command dev 4, tag 0x9, lun 0, lun64 0x00000000-0x00000000'
                    reset = 'usb_uas_reset dev 4'
                    complete = 'usb_uas_scsi_complete dev 4, tag 0x9, status 0x0, residue 0'
                else:
                    submit = 'usb_msd_cmd_submit lun 0, tag 0x9, flags 0x00000080, len 10, data-len 4096'
                    reset = 'usb_msd_reset'
                    complete = 'usb_msd_cmd_complete status 0, tag 0x9'
                parsed = f'scsi_req_parsed_lba target 0 lun 0 tag 9 command 40 lba {lba}'

                def trace_line(secs, event):
                    return f'2000-01-01T00:00:{secs:02}.000000Z {event}\n'

                good_trace = trace_line(6, submit) + trace_line(6, parsed) + trace_line(21, reset)

                def elapsed(index):
                    return index * 2 + (45 if index >= head.index('STALL IDLE END') else 0)

                def replay(lines, actions=(), *, console=True, held='text', missing=None, extra=(), install=True,
                           shutdown=True, trace=good_trace, late_release=False, sample_fault=None, idle=True,
                           registry=False):
                    def when(index):
                        if not idle or 'STALL IDLE END' not in lines:
                            return index * 2
                        end = lines.index('STALL IDLE END')
                        if index >= end:
                            return index * 2 + 45
                        return index * 2 + (22 if index == end - 1 and lines[index].startswith('E0 HB ') else 0)

                    def row(event, **fields):
                        return dict(event=event, boot='stress', **fields)

                    def save_sample(name, value, fault=None):
                        path = 'screens/' + name
                        image = root / (path + '.png')
                        image.unlink(missing_ok=True)
                        if fault != 'png':
                            q.write_png(image, q.Screen(1, 1, bytes(3)))
                        (root / (path + '.txt')).unlink(missing_ok=True)
                        if fault != 'txt':
                            text(root, path + '.txt', ('wrong' if fault == 'text' else value) + '\n')
                        return path + '.png'

                    host = original + [row('plug', device=dev, line='Device 0.0, Port 1.3, Speed 5000 Mb/s')]
                    for event, command in (('stall', 'STALL'), ('stall-start', 'STALL'), ('unstall', 'UNSTALL')):
                        ask = 'ASK ' + command + ' ' + dev
                        if ask in lines:
                            index = lines.index(ask)
                            at = when(index) + (10 if late_release and event == 'unstall' else 1)
                            fields = {'sent': True} if event == 'stall-start' else dict(
                                device=dev, unix_s=946684800 + (5 if event == 'stall' else 55), elapsed_s=at)
                            host.append(row(event, serial_index=index, **fields))
                    if 'ASK STALL RELEASE' in lines:
                        host.append(row('stall-release-key', sent=True, serial_index=lines.index('ASK STALL RELEASE')))
                    if 'ASK STALL CONSOLE' in lines:
                        host.append(row('stall-console', sent=console, serial_index=lines.index('ASK STALL CONSOLE')))
                    for index, line in enumerate(lines):
                        if line == 'ASK STALL LOOK':
                            before = question if held == 'dos-question' else '[graphics]' if held == 'graphics' else ''
                            host.append(row('stall-key', phase='held', classification=held, serial_index=index,
                                            key=None, delivered=False, before=before,
                                            screenshot=save_sample('stall-text-1', before, sample_fault),
                                            error='VGA read failed' if held == 'unreadable' else None))
                    checks = (i for i, line in enumerate(lines) if line == 'ASK STALL CHECK')
                    for look, (index, action) in enumerate(zip(checks, actions), 2):
                        fields = (dict(classification='dos-question', key=action[0], delivered=action[1],
                                       before=question, after=question + action[0])
                                  if isinstance(action, tuple) else dict(action))
                        fields['screenshot'] = save_sample(f'stall-text-{look}', fields['before'])
                        if isinstance(after := fields.get('after'), str):
                            fields['after_screenshot'] = save_sample(
                                f'stall-text-{look}-after-1', after, 'text' if sample_fault == 'after-text' else None)
                        host.append(row('stall-key', phase='released', serial_index=index, **fields))
                    host.extend(extra)
                    if registry:
                        next(r for r in host if r['event'] == 'shutdown' and r['boot'] == 'stress')[
                            'qmp_shutdown'] = dict(event='SHUTDOWN', data=dict(reason='guest-shutdown'))
                    if missing:
                        host = [r for r in host if r['event'] != missing]
                    text(root, 'host-evidence.jsonl', ''.join(json.dumps(r) + '\n' for r in host))
                    receipts = [line if line.startswith('E0 HB ') else 'E0 SD ' + line for line in lines]
                    if shutdown:
                        receipts.append('E0 POWEROFF')
                    timed = [(when(i), line) for i, line in enumerate(receipts)]
                    if registry:
                        timed.insert(1, (1, r'devnode' + '\t' +
                                         r'HKEY_LOCAL_MACHINE\Enum\USB\RDCUXHCI_HUB30&VID_0409&PID_55AD'
                                         r'\314159-0000:00:03.0-1'))
                    text(root, 'serial-stress.log', '\n'.join(line for _, line in timed) + '\n')
                    text(root, 'helper-stress.timed.tsv', ''.join(f'{at}\t{line}\n' for at, line in timed))
                    text(root, 'serial-install.log', (FIXTURES / 'serial-install.txt').read_text() if install else '')
                    text(root, 'serial-setup.log', (judge.LEGACY_HELPER_RECEIPT if shutdown and not registry else judge.HELPER_RECEIPT)
                         + '\nE0 SETUP OK 9x\n')
                    text(root, 'debugcon-stress.log', 'rdcumsis: unit 0: IOS timeout\n')
                    text(root, f'{kind}-trace-stress.log', trace)
                    return judge.judge_leg(leg, root, CANDIDATE, None)

                outcome = replay(head + tail, registry=True)
                self.assertEqual('PASS', outcome['verdict'], outcome)
                self.assertIn('no DOS question observed, 0 delivered Retries', outcome['stall_detail'])
                self.assertIn('direct comparison', outcome['reason'])
                self.assertEqual('INCOMPLETE', replay(head[:-len(ack)] + tail)['verdict'])
                pending = ['STALL HELD 120s' if line == 'STALL ENDED 120s' else line for line in head[:-len(ack)]]
                self.assertEqual('PASS', replay(pending + ack + tail)['verdict'])
                self.assertEqual('INCOMPLETE', replay(pending + tail)['verdict'])
                self.assertEqual('INCOMPLETE', replay(pending + ack + tail, missing='stall-release-key')['verdict'])
                replug = head + tail[:2] + [f'ASK UNPLUG {dev}', f'ASK PLUG {dev}', *binding] + tail[2:]
                replug = [line.replace('STALL RECOVERED direct', 'STALL RECOVERED replug') for line in replug]
                detach_at = replug.index(f'ASK UNPLUG {dev}')
                attach_at = replug.index(f'ASK PLUG {dev}', detach_at + 1)
                detached = dict(boot='stress', event='unplug', device=dev,
                                serial_index=detach_at, elapsed_s=elapsed(detach_at) + 1)
                attached = dict(boot='stress', event='plug', device=dev,
                                serial_index=attach_at, elapsed_s=elapsed(attach_at) + 1,
                                line='Device 0.0, Port 1.3, Speed 5000 Mb/s')
                self.assertEqual('PASS', replay(replug, extra=[detached, attached])['verdict'])
                for receipts in ([], [detached], [attached], [attached, detached],
                                 [detached, dict(attached, serial_index=2)],
                                 [detached, dict(attached, line=attached['line'].replace('5000', '480'))],
                                 [detached, dict(attached, elapsed_s=elapsed(attach_at + 1))],
                                 [detached, dict(attached, elapsed_s=elapsed(attach_at) + 3)]):
                    self.assertEqual('INCOMPLETE', replay(replug, extra=receipts)['verdict'])
                for index in range(attach_at + 1, attach_at + 4):
                    self.assertEqual('INCOMPLETE', replay(replug[:index] + replug[index + 1:],
                                                         extra=[detached, attached])['verdict'])
                self.assertEqual('INCOMPLETE', replay(
                    head + [line.replace('direct', 'replug') for line in tail])['verdict'])

                driver = 'UAS DRIVER LOG 00000028\t65.0\trdcumsis: unit 0: IOP answered 1e'
                for invalid in (
                    '',
                    good_trace.replace(f'lba {lba}', 'lba 63'),
                    good_trace.replace('command 40', 'command 42'),
                    good_trace.replace('tag 9 command', 'tag 8 command'),
                    good_trace.replace('00:00:06', '00:00:04'),
                    good_trace.replace('00:00:21', '00:00:20'),
                    good_trace.replace('00:00:21', '00:00:56'),
                    trace_line(6, submit) + trace_line(6, parsed) + trace_line(20, complete) + trace_line(21, reset),
                ):
                    outcome = replay(head + tail + [driver], trace=invalid)
                    self.assertEqual('INCOMPLETE', outcome['verdict'], outcome)
                if kind == 'uas':
                    outcome = replay(head + tail, trace=good_trace.replace(reset, 'usb_uas_reset dev 5'))
                    self.assertEqual('INCOMPLETE', outcome['verdict'], outcome)
                    other = trace_line(20, complete.replace('dev 4', 'dev 5'))
                    trace = trace_line(6, submit) + trace_line(6, parsed) + other + trace_line(21, reset)
                    self.assertEqual('PASS', replay(head + tail, trace=trace)['verdict'])
                for lines, options in (
                    ([line for line in head if line != 'STALL IDLE END'] + tail, {}),
                    (head + tail, dict(idle=False)),
                    (head + tail, dict(late_release=True)),
                    (head + tail, dict(held='graphics')),
                    (head + tail, dict(held='unreadable')),
                    *((head + tail, dict(sample_fault=fault)) for fault in ('png', 'txt', 'text')),
                ):
                    outcome = replay(lines, **options)
                    self.assertEqual('INCOMPLETE', outcome['verdict'], outcome)
                for after in ('STALL IDLE END', 'STALL LOAD BEGIN', 'ASK STALL LOOK'):
                    i = head.index(after) + 1
                    lines = head[:i] + ['E0 HB 2000 12:00:02'] + head[i:] + tail
                    outcome = replay(lines)
                    self.assertEqual('PASS', outcome['verdict'], outcome)

                open_recovery = head + tail[:2]
                early = open_recovery + ['E0 HB 2000 12:00:02', 'E0 HB 4000 12:00:04']
                overall = dict(boot='stress', event='stall-step-timeout', step=3, elapsed_s=elapsed(len(early)))
                outcome = replay(early, extra=[overall], shutdown=False)
                self.assertEqual('INCOMPLETE', outcome['verdict'], outcome)
                self.assertIn('rig error: Stress step 3 timed out', outcome['reason'])
                open_recovery += [f'E0 HB {seconds * 1000} 12:00:00'
                                  for seconds in range(2, guest_stage.STALL_COMPARE_LIMIT + 1, 2)]
                deadline = dict(overall, event='stall-recovery-timeout', elapsed_s=elapsed(len(open_recovery) - 1))
                outcome = replay(open_recovery, extra=[deadline], shutdown=False)
                self.assertEqual('FAIL', outcome['verdict'], outcome)
                self.assertIn('recovery I/O did not return', outcome['reason'])
                for lines, options in (
                    (early, dict(extra=[dict(overall, event='stall-recovery-timeout')])),
                    (open_recovery, dict(extra=[])),
                    (open_recovery, dict(extra=[dict(deadline, elapsed_s=deadline['elapsed_s'] + 30)])),
                    ([line for line in open_recovery if line != 'STALL RECOVERY BEGIN'], dict(extra=[deadline])),
                    (open_recovery + ['STALL RECOVERY END'], dict(extra=[dict(deadline, elapsed_s=deadline['elapsed_s'] + 2)])),
                    (open_recovery, dict(extra=[deadline], install=False)),
                    (open_recovery, dict(extra=[deadline], missing='unstall')),
                    (open_recovery, dict(extra=[deadline], trace='')),
                    ([line for line in open_recovery if line != binding[0]], dict(extra=[deadline])),
                ):
                    outcome = replay(lines, shutdown=False, **options)
                    self.assertEqual('INCOMPLETE', outcome['verdict'], outcome)

                with_retry = head + ['ASK STALL CHECK'] + tail
                outcome = replay(with_retry, [('r', True)], held='dos-question')
                self.assertEqual('PASS', outcome['verdict'], outcome)
                self.assertIn('DOS question shown, 1 delivered Retries', outcome['stall_detail'])
                if kind == 'uas':
                    before = ('\nSTALL CONSOLE READY\nX\nSTALL WAITING FOR THROTTLE\n\n'
                              'General failure reading drive F\nAbort, Retry, Fail?')
                    retry = dict(classification='dos-question', key='r', delivered=True, before=before,
                                 after=before + 'r\n        1 file(s) copied', after_classification='text')
                    reading = pending + ['ASK STALL CHECK'] + ack + tail + [
                        'STALL DRIVER LOG 43 00000041\t121.52313232\t'
                        'rdcumsis: IOP 163 callback IOR/SRB 1e00']
                    outcome = replay(reading, [retry], held='dos-question', registry=True)
                    self.assertEqual('PASS', outcome['verdict'], outcome)
                    self.assertIn('1 delivered Retries, driver logged 1e', outcome['stall_detail'])
                for lines, actions, options in (
                    (head + tail, [], dict(console=False)),
                    (head + tail, [], dict(missing='stall-key')),
                    (head + tail, [], dict(held='dos-question')),
                    ([line for line in head if line != 'STALL CONSOLE KEY x'] + tail, [], {}),
                    (with_retry, [('r', False)], {}),
                ):
                    outcome = replay(lines, actions, **options)
                    self.assertEqual('INCOMPLETE', outcome['verdict'], outcome)
                    self.assertIn('rig error:', outcome['reason'])
                    self.assertIsNone(outcome['checks'][kind + '-copy'])
                for proof in (*binding, 'COMPARE STALL 3145728 2097152 OK'):
                    outcome = replay([line for line in head + tail if line != proof])
                    self.assertEqual('INCOMPLETE', outcome['verdict'], outcome)
                for event in ('stall', 'unstall', 'stall-start'):
                    self.assertEqual('INCOMPLETE', replay(head + tail, missing=event)['verdict'])
                self.assertEqual('INCOMPLETE', replay(
                    [line for line in head + tail if line != 'STALL LOAD BEGIN'])['verdict'])
                self.assertEqual('INCOMPLETE', replay(
                    with_retry, [('r', True)], sample_fault='after-text')['verdict'])

                false_delivery = dict(classification='dos-question', key='r', delivered=True, before=question)
                for after in (None, '[graphics]', 'STALL COPY ENDED', question):
                    outcome = replay(with_retry, [dict(false_delivery, after=after)])
                    self.assertEqual('INCOMPLETE', outcome['verdict'], outcome)
                for kind_name, message in (('disk-write-error', 'Disk Write Error'),
                                           ('fatal-exception', 'A fatal exception has occurred'),
                                           ('storage-error', 'Error writing to drive F')):
                    blue = dict(classification=kind_name, key='ret', delivered=True,
                                before=f'Windows\n{message}\nPress any key to continue', after='[graphics]')
                    outcome = replay(with_retry, [blue])
                    self.assertEqual('FAIL', outcome['verdict'], outcome)
                    self.assertIn(kind_name, outcome['stall_detail'])
                    self.assertIn(message, outcome['stall_detail'])
                    outcome = replay(with_retry, [blue], sample_fault='after-text')
                    self.assertEqual('INCOMPLETE', outcome['verdict'], outcome)
                    for lines, install in (
                        (with_retry, False),
                        (with_retry[1:], True),
                        ([line for line in with_retry if line != binding[0]], True),
                    ):
                        outcome = replay(lines, [blue], install=install)
                        self.assertEqual('INCOMPLETE', outcome['verdict'], outcome)
                        self.assertIn(message, outcome['reason'])
                q.write_png(root / 'screens' / 'popup.png', frame('shake2-disk-write'))
                popup = dict(event='disk-error', boot='stress', step=3, screenshot='screens/popup.png')
                self.assertEqual('FAIL', replay(head + tail, extra=[popup])['verdict'])
                outcome = replay(head + tail, extra=[popup], install=False)
                self.assertEqual('INCOMPLETE', outcome['verdict'], outcome)
                self.assertIn('Disk Write Error', outcome['reason'])
                generic = dict(blue, classification='windows-blue', before='Windows\nPress any key to continue')
                self.assertEqual('PASS', replay(with_retry, [generic])['verdict'])
                self.assertEqual('INCOMPLETE', replay(with_retry, [dict(generic, after=None)])['verdict'])

                recovered = dict(event='helper-stall-recovered', boot='stress', step=3, classification='FREEZE')
                outcome = replay(head + tail, missing='stall-key', extra=[recovered])
                self.assertEqual('FAIL', outcome['verdict'], outcome)
                self.assertIn('STALL-RECOVERED', outcome['reason'])
                failure = ['STALL OUTCOME timeout', 'STALL PROBE direct no answer 90s', f'ASK UNPLUG {dev}',
                           'STALL PROBE old marker gone', f'ASK PLUG {dev}', 'STALL PROBE marker returned',
                           'STALL PROBE replug ok 12s', 'RESULT 3 FAIL sample', 'STEP 3 END', 'ALLDONE']
                partial_probe = pending + failure[:2]
                outcome = replay(partial_probe, shutdown=False, extra=[popup])
                self.assertEqual('FAIL', outcome['verdict'], outcome)
                self.assertIn('Disk Write Error', outcome['reason'])
                combined = pending + failure
                unlink = combined.index(f'ASK UNPLUG {dev}')
                attach = combined.index(f'ASK PLUG {dev}', unlink + 1)
                removed = dict(boot='stress', event='unplug', device=dev, serial_index=unlink, elapsed_s=elapsed(unlink) + 1)
                added = dict(boot='stress', event='plug', device=dev, serial_index=attach, elapsed_s=elapsed(attach) + 1)
                outcome = replay(combined, extra=[removed, added])
                self.assertEqual('FAIL', outcome['verdict'], outcome)
                self.assertIn('probe replug ok 12s', outcome['stall_detail'])
                self.assertNotIn('replug unproven', outcome['stall_detail'])
                for extra in ([], [added, removed], [removed, dict(added, elapsed_s=elapsed(attach + 3))]):
                    outcome = replay(combined, extra=extra)
                    self.assertEqual('FAIL', outcome['verdict'], outcome)
                    self.assertIn('replug unproven', outcome['stall_detail'])
                self.assertIn('replug unproven', replay(
                    [line for line in combined if line != 'STALL PROBE old marker gone'],
                    extra=[removed, added])['stall_detail'])
                self.assertEqual('INCOMPLETE', replay(combined, install=False)['verdict'])
                self.assertEqual('INCOMPLETE', replay(combined, missing='unstall')['verdict'])
                for receipt in binding:
                    self.assertEqual('INCOMPLETE', replay([line for line in combined if line != receipt])['verdict'])
                if dev == 'BOTSTALL':
                    prefix = head[:3]
                    suffix = ['STEP 3 END', 'ALLDONE']
                    for receipt in ('RIG STALL BOT fixture did not enumerate',
                                    'RIG STALL BOT fixture binding unreadable'):
                        self.assertEqual('INCOMPLETE', replay(prefix + [receipt] + suffix)['verdict'])
                    for receipt in ('BOT bound to usbstor.sys',
                                    'BOT candidate rdcumsc.sys differs from package',
                                    'BOT candidate rdcumsio.pdr differs from package'):
                        outcome = replay(prefix + ['RESULT 3 FAIL ' + receipt] + suffix)
                        self.assertEqual('FAIL', outcome['verdict'], outcome)
                        self.assertIn(receipt, outcome['reason'])
                # A returned file or PASS from the worker cannot erase a delivered Fail.
                outcome = replay(head + ['ASK STALL CHECK'] * 6 + tail, [('r', True)] * 5 + [('f', True)])
                self.assertEqual('FAIL', outcome['verdict'], outcome)
                self.assertIn('5 delivered Retries, Fail key delivered', outcome['stall_detail'])
                outcome = replay(pending + ['ASK STALL CHECK'] + failure, [('r', False)])
                self.assertEqual('INCOMPLETE', outcome['verdict'], outcome)

    def test_stall_trace_replays_the_98se_bot_cancel(self):
        # Saved Bulk-Only stress-retry trace around the cancel of tag 0x1c8.
        trace = (
            '2026-12-17T20:56:44.628417Z usb_msd_data_out 512/512\n'
            '2026-12-17T20:56:44.629348Z usb_msd_cmd_complete status 0, tag 0x1c7\n'
            '2026-12-17T20:56:44.632433Z usb_msd_send_status status 0, tag 0x1c7, len 13\n'
            '2026-12-17T20:56:44.694416Z usb_msd_cmd_submit lun 0, tag 0x1c8, flags 0x00000080, len 10, data-len 61440\n'
            '2026-12-17T20:56:44.694416Z scsi_req_parsed_lba target 0 lun 0 tag 456 command 40 lba 12519\n'
            '2026-12-17T20:56:44.695415Z usb_msd_data_in 32768/61440 (scsi 0)\n'
            '2026-12-17T20:56:44.695415Z usb_msd_packet_async \n'
            '2026-12-17T20:57:22.843853Z usb_msd_cmd_cancel tag 0x1c8\n'
            '2026-12-17T20:57:22.914380Z usb_msd_cmd_submit lun 0, tag 0x1c9, flags 0x00000000, len 6, data-len 0\n'
            '2026-12-17T20:57:22.914380Z scsi_req_parsed_lba target 0 lun 0 tag 457 command 0 lba 0\n'
        )
        on = dict(event='stall', device='BOTSTALL', unix_s=1797541001.7164583)
        off = dict(event='unstall', device='BOTSTALL', unix_s=1797541185.5808433)
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)

            def replay(value, released=off):
                text(root, 'bot-trace-stress-retry.log', value)
                return judge.stall_timeout(root, 'stress-retry', [on, released], 'BOTSTALL')

            self.assertTrue(replay(trace))
            self.assertFalse(replay(trace.replace('cancel tag 0x1c8', 'cancel tag 0x1c7')))
            self.assertFalse(replay(trace.replace('20:57:22.843853', '20:56:59.694415')))
            self.assertFalse(replay(trace, dict(off, unix_s=1797541042)))
            cancel = '2026-12-17T20:57:22.843853Z usb_msd_cmd_cancel tag 0x1c8'
            complete = '2026-12-17T20:57:21.000000Z usb_msd_cmd_complete status 0, tag 0x1c8'
            self.assertFalse(replay(trace.replace(cancel, complete + '\n' + cancel)))

    def test_stall_runner_uses_the_first_of_the_two_deadlines(self):
        for limit, event, when, message in (
            (3, 'stall-step-timeout', 3.25, 'Stress step 3 timed out'),
            (8, 'stall-recovery-timeout', 4.0, 'Stall recovery timed out'),
        ):
            with self.subTest(event=event), tempfile.TemporaryDirectory() as directory:
                reading = runner(Path(directory), '98se-uas-stall')
                reading.a.guest, reading.a.old = '98se', True
                clock = Clock()
                watcher = SimpleNamespace(scratch='unused.ppm', look=lambda: False, restart_requested=False)

                def receipts(clock):
                    lines = ['E0 SD START', 'E0 SD STEP 3 BEGIN uas-copy', 'E0 SD ASK STALL CONSOLE',
                             'E0 SD STALL CONSOLE KEY x', 'E0 SD ASK UNSTALL UAS',
                             'E0 SD STALL OUTCOME complete', 'E0 SD STALL RECOVERY BEGIN']
                    for seconds in range(1, int(clock.now() - 1000) + 1):
                        lines.append(f'E0 HB {seconds * 1000} 12:00:{seconds:02}')
                    return lines

                with (scripted_reader(receipts, clock), patch.object(reading, 'start', return_value=Proc()),
                      patch.object(reading, 'watcher', return_value=watcher), patch.object(reading, 'stall'),
                      patch.object(reading, 'disk_error', return_value=False), patch.object(reading, 'shot', return_value=None),
                      patch.object(reading, 'last_look'), patch.object(q, 'stop_qemu'),
                      patch.object(stall_console, 'Console'),
                      patch.object(guest_stage, 'STALL_COMPARE_LIMIT', 4),
                      patch.object(run_stress, 'ShutdownEvents'), patch.object(run_stress, 'step_limit', return_value=limit),
                      patch.object(run_stress.time, 'monotonic', clock.now), patch.object(run_stress.time, 'sleep', clock.sleep)):
                    with self.assertRaisesRegex(RuntimeError, message):
                        reading.capture('stress')
                deadline = judge.rows(reading.receipts)[-1]
                self.assertEqual((event, 'stress', 3, when),
                                 (deadline['event'], deadline['boot'], deadline['step'], deadline['elapsed_s']))

    def test_screen_watcher_resumes_at_every_terminal_stall_outcome(self):
        for outcome in ('complete', 'failed', 'timeout'):
            with self.subTest(outcome=outcome), tempfile.TemporaryDirectory() as directory:
                reading = runner(Path(directory), '98se-uas-stall')
                reading.a.guest, reading.a.old = '98se', True
                clock = Clock()
                watcher = SimpleNamespace(scratch='unused.ppm', look=lambda: False, restart_requested=False)
                popup = frame('shake2-disk-write')

                def receipts(clock):
                    lines = ['E0 SD START', 'E0 SD STEP 3 BEGIN uas-copy', 'E0 SD ASK STALL CONSOLE']
                    if clock.now() >= 1001:
                        lines += [f'E0 SD STALL OUTCOME {outcome}', 'E0 SD STALL PROBE direct begin']
                    return lines

                with (scripted_reader(receipts, clock), patch.object(reading, 'start', return_value=Proc()),
                      patch.object(reading, 'watcher', return_value=watcher), patch.object(reading, 'last_look'),
                      patch.object(reading, 'shot', return_value=None), patch.object(q, 'stop_qemu'),
                      patch.object(q, 'grab', return_value=popup), patch.object(run_stress.cdm_watch, 'ocr'),
                      patch.object(stall_console, 'Console'), patch.object(run_stress, 'ShutdownEvents'),
                      patch.object(run_stress, 'step_limit', return_value=3),
                      patch.object(run_stress.time, 'monotonic', clock.now),
                      patch.object(run_stress.time, 'sleep', clock.sleep)):
                    self.assertFalse(reading.capture('stress'))
                error = judge.rows(reading.receipts)[-1]
                self.assertEqual(('disk-error', 3, 1.0), (error['event'], error['step'], error['elapsed_s']))

    def test_stall_restores_qmp_after_throttle_failure(self):
        reading = SimpleNamespace(plugged={'UAS'}, qmp=1234, a=SimpleNamespace(leg_row=LEGS['98se-uas-stall']))
        for on in (True, False):
            with self.subTest(on=on):
                with (patch.object(q, '_plain_qmp', side_effect=RuntimeError('throttle')),
                      patch.object(q, 'qmp', q._plain_qmp)):
                    with self.assertRaisesRegex(RuntimeError, 'throttle'):
                        run_stress.Reading.stall(reading, 'UAS', on)
                    self.assertIs(q.qmp, q._plain_qmp)

    @unittest.skipUnless(shutil.which('cscript'), 'Windows scripting host required')
    def test_guest_worker_selftest(self):
        proc = subprocess.run(['cscript', '//nologo', str(HERE / 'guest' / 'SDRUN.VBS'), 'SELFTEST'],
                              capture_output=True, text=True, timeout=60)
        self.assertEqual(0, proc.returncode, proc.stdout + proc.stderr)
        self.assertIn('SDRUN SELFTEST passed', proc.stdout, proc.stdout + proc.stderr)
        for receipt in ('interrupted', 'InTeRrUpTeD'):
            self.assertIn(f'PULL RECEIPT {receipt}\nPULL INTERRUPTED UAS\n', proc.stdout)
        self.assertIn('PULL RECEIPT completed\nRESULT 9 FAIL forced detach did not interrupt I/O\n',
                      proc.stdout)

    def test_forced_removal_report_runs_in_isolated_python(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            evidence = [root / f'run-{index}' for index in range(3)]
            for run in evidence:
                run.mkdir()
                text(run, 'result.json', json.dumps(dict(leg='98se-load')))
            proc = subprocess.run([sys.executable, '-I', '-B', str(HERE / 'report_removal_dirty.py'),
                                   *map(str, evidence)], cwd=root, capture_output=True, text=True, timeout=30)
            self.assertEqual(0, proc.returncode, proc.stdout + proc.stderr)
            for run in evidence:
                self.assertIn(f'{run}: before attach=unavailable, before detach=unavailable', proc.stdout)

    def test_forced_removal_reports_zero_positive_and_unavailable_samples_on_failure(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / 'screens').mkdir()
            q.write_png(root / 'screens' / 'popup.png', frame('shake2-disk-write'))
            text(root, 'serial-install.log', (FIXTURES / 'serial-install.txt').read_text())
            text(root, 'result.json', json.dumps(dict(leg='98se-load', schema=1, checks={},
                 flakes=[], candidate_sha256=CANDIDATE, previous_sha256=None,
                 removal_dirty={'post_detach_disk_error': False})))
            # RC11 used E9 on stress-retry, with an empty COM1 log and non-E0
            # timed receipts. The host index addresses only the E0 lines.
            text(root, 'serial-stress-retry.log', '')
            text(root, 'helper-stress.timed.tsv', '')
            host = [
                dict(event='unplug-start', device='UAS', serial_index=7, elapsed_s=7.110, boot='stress'),
                dict(event='unplug-start', device='UAS', serial_index=7, elapsed_s=7.125),
                dict(event='unplug', device='UAS', serial_index=7, elapsed_s=7.200),
                dict(event='disk-error', step=8, elapsed_s=8, screenshot='screens/popup.png'),
            ]
            text(root, 'host-evidence.jsonl', ''.join(json.dumps({'boot': 'stress-retry'} | row) + '\n'
                                                    for row in host))
            for marker, expected in [('value=0', {'value': 0}), ('value=4096', {'value': 4096}),
                                     ('error=2', {'error': 2}), ('probe-error', {'error': 'probe or receipt failure'}),
                                     ('probe-missing', {'error': 'probe missing'}), (None, None)]:
                with self.subTest(marker=marker):
                    lines = ['E0 SD CONTROLLER MATCH rdcuxhci', 'E0 SD STEP 8 BEGIN uas-load',
                             'E0 SD DIRTY UAS before value=0', 'E0 SD ASK PLUG UAS',
                             'E0 SD UP LOAD F UAS', 'E0 SD RESULT 8 PASS post-load copy compared',
                             f'E0 SD DIRTY UAS detach {marker}' if marker else 'E0 SD COPYOK F 0s',
                             'E0 SD ASK UNPLUG UAS']
                    receipts = list(zip((0, 4.5, 5, 5.5, 6, 6.5, 7, 7.06), lines))
                    receipts.insert(1, (0.5, 'Non-marker receipt'))
                    (root / 'debugcon-stress-retry.log').write_bytes(
                        b''.join(wire(line.encode('ascii')) for _, line in receipts))
                    text(root, 'helper-stress-retry.timed.tsv',
                         ''.join(f'{at:.9f}\t{line}\n' for at, line in receipts))
                    outcome = judge.judge_leg(LEGS['98se-load'], root, CANDIDATE, None)
                    self.assertEqual('FAIL', outcome['verdict'])
                    dirty = outcome['removal_dirty']
                    self.assertEqual({'value': 0}, dirty['before_attach'])
                    self.assertEqual(expected, dirty['before_detach'])
                    self.assertEqual(0.125 if marker else None, dirty['receipt_to_detach_s'])
                    self.assertTrue(dirty['post_detach_disk_error'])
                    self.assertIn('VFAT Dirty Data', outcome['reason'])
                    if marker == 'value=4096':
                        output = io.StringIO()
                        with contextlib.redirect_stdout(output):
                            report_removal_dirty.report(root)
                        self.assertIn('receipt to device_del=0.125 s', output.getvalue())
                        self.assertIn('higher reading with verified post-detach popup', output.getvalue())
                        self.assertIn('lazy-write attribution inconclusive', output.getvalue())
                        self.assertNotIn('consistent with', output.getvalue())

            journal = root / 'host-evidence.jsonl'
            evidence = journal.read_text()
            popup = root / 'screens' / 'popup.png'
            popup.unlink()
            self.assertIsNone(judge.removal_dirty(root)['post_detach_disk_error'])
            q.write_png(popup, frame('shake2-disk-write'))
            for bad_host in (None, '{', evidence.replace('"serial_index": 7', '"serial_index": 8')):
                with self.subTest(host=bad_host is not None):
                    if bad_host is None:
                        journal.unlink()
                    else:
                        text(root, journal.name, bad_host)
                    dirty = judge.removal_dirty(root)
                    self.assertEqual({'value': 0}, dirty['before_attach'])
                    self.assertIsNone(dirty['post_detach_disk_error'])
                    output = io.StringIO()
                    with contextlib.redirect_stdout(output):
                        report_removal_dirty.report(root)
                    self.assertIn('post-detach Disk Write Error=unavailable', output.getvalue())

    def test_forced_removal_pass_includes_dirty_summary(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            leg = emit(root, dict(leg='98se-load'))
            result = json.loads((root / 'result.json').read_text())
            result['removal_dirty'] = {}
            text(root, 'result.json', json.dumps(result))
            lines = ['E0 SD CONTROLLER MATCH rdcuxhci']
            host = ''.join(row + '\n' for row in (root / 'host-evidence.jsonl').read_text().splitlines()
                           if json.loads(row).get('device') != 'UAS')
            for step, name, dev, speed in ((8, 'uas-load', 'UAS', 5000), (9, 'bot-load', 'LOADBOT', 480)):
                lines.append(f'E0 SD STEP {step} BEGIN {name}')
                if step == 8:
                    lines.append('E0 SD DIRTY UAS before value=0')
                lines += [f'E0 SD ASK PLUG {dev}', 'E0 SD CDM EXIT 0']
                if step == 8:
                    lines += ['E0 SD UAS BRIDGE MATCH rdcuasio.pdr', CLEAN_EJECT[0]]
                lines += timed_pass() + ['E0 SD COMPARE LOAD 3145728 2097152 OK']
                if step == 8:
                    lines += ['E0 SD PULL BEGIN UAS', 'E0 SD DIRTY UAS detach value=0']
                    at = len(lines)
                    lines += ['E0 SD ASK UNPLUG UAS', 'E0 SD PULL GONE UAS',
                              'E0 SD PULL INTERRUPTED UAS', 'E0 SD ASK PLUG UAS',
                              'E0 SD UAS BRIDGE MATCH rdcuasio.pdr', CLEAN_EJECT[0],
                              'E0 SD COMPARE REPLUG 3145728 2097152 OK']
                    asked = load_receipt_times(lines, 1800)[at]
                    pull_rows = [dict(event='unplug-start', device='UAS', serial_index=at, elapsed_s=asked + 0.1),
                                 dict(event='unplug', device='UAS', serial_index=at, elapsed_s=asked + 1),
                                 dict(event='disk-error', step=8, elapsed_s=asked + 2,
                                      screenshot='screens/popup.png'),
                                 dict(event='forced-replug', serial_index=at + 3, elapsed_s=asked + 3),
                                 dict(event='plug', device=dev, line='Device 0.0, Port 1.3, Speed 5000 Mb/s')]
                    q.write_png(root / 'screens' / 'popup.png', frame('shake2-disk-write'))
                    host += ''.join(json.dumps(dict(boot='stress', **row)) + '\n' for row in pull_rows)
                else:
                    lines += [f'E0 SD ASK UNPLUG {dev}', f'E0 SD GONE {dev} 0s']
                lines += [f'E0 SD RESULT {step} PASS sample', f'E0 SD STEP {step} END']
                port = judge.PORTS['xhci'][dev]
                for row in (
                    dict(event='plug', device=dev, line=f'Device 0.0, Port {port}, Speed {speed} Mb/s'),
                    dict(event='benchmark', step=step, report=dict(
                        finished=True, result=dict(values=[1] * 6, screenshot='receipt.png'))),
                ):
                    host += json.dumps(dict(boot='stress', **row)) + '\n'
            lines += ['E0 SD ALLDONE', 'E0 POWEROFF']
            text(root, 'serial-stress.log', '\n'.join(lines) + '\n')
            write_load_receipts(root, lines)
            text(root, 'host-evidence.jsonl', host)
            outcome = judge.judge_leg(leg, root, CANDIDATE, None)
            self.assertEqual('PASS', outcome['verdict'], outcome)
            self.assertEqual({'value': 0}, outcome['removal_dirty']['before_detach'])
            self.assertIn('required checks verified | VFAT Dirty Data', outcome['reason'])
            self.assertTrue(outcome['removal_dirty']['post_detach_disk_error'])
            write_load_receipts(root, lines, seconds=60)
            skewed = judge.judge_leg(leg, root, CANDIDATE, None)
            self.assertEqual('FAIL', skewed['verdict'], skewed)
            self.assertIs(skewed['checks']['uas-load'], False)
            self.assertIs(skewed['checks']['bot-load'], False)
            for bad in ('E0 SD COMPARE REPLUG 3145728 2097152 OK', 'E0 SD PULL INTERRUPTED UAS'):
                missing = [line for line in lines if line != bad]
                text(root, 'serial-stress.log', '\n'.join(missing) + '\n')
                write_load_receipts(root, missing)
                self.assertEqual('FAIL', judge.judge_leg(leg, root, CANDIDATE, None)['verdict'])
            stopped = lines[:lines.index('E0 SD PULL GONE UAS')]
            text(root, 'serial-stress.log', '\n'.join(stopped) + '\n')
            write_load_receipts(root, stopped)
            outcome = judge.judge_leg(leg, root, CANDIDATE, None)
            self.assertEqual('FAIL', outcome['verdict'])
            self.assertIn('forced removal or recovery did not complete', outcome['reason'])

    def test_duration_requires_all_passes_and_post_load_compare(self):
        compare = ['E0 SD COMPARE LOAD 3145728 2097152 OK']
        one = timed_pass(1, 900)
        two = timed_pass(2, 1800)
        times = [0, 200, 400, 800, 900, 901, 1100, 1400, 1700, 1800, 1810]
        self.assertTrue(judge.load_duration(one + two + compare, 30, times))
        self.assertTrue(judge.load_duration(one + two + compare, 30, [at * 0.9 for at in times]))
        self.assertFalse(judge.load_duration(one + two + compare, 30, list(range(11))))
        self.assertIsNone(judge.load_duration(one + two + compare, 30, None))
        self.assertFalse(judge.load_duration(one + two + compare, 31, times))
        self.assertFalse(judge.load_duration(one + compare, 30, times[:6]))
        self.assertFalse(judge.load_duration(one + two[:2] + two[3:] + compare, 30, times[:10]))
        self.assertFalse(judge.load_duration(one + two, 30, times[:10]))
        self.assertFalse(judge.load_duration(one + compare + two, 30, times))

    def test_guest_config_samples_only_the_forced_load(self):
        args = SimpleNamespace(sleg='xhci', load=True, guest='98se', leg='98se-load', variant=None,
                               leg_row=LEGS['98se-load'])
        self.assertEqual('sample-dirty-uas', guest_stage.sd_config(args)[5])
        self.assertIsNone(guest_stage.dirty_tool({}))
        args.leg, args.variant = '98se-load-clean', 'clean-load'
        self.assertEqual('safe-remove-uas', guest_stage.sd_config(args)[5])
        self.assertEqual('1800', guest_stage.sd_config(args)[-1])
        args.leg_row = dict(args.leg_row, load_minutes=45)
        self.assertEqual('2700', guest_stage.sd_config(args)[-1])

    def test_clean_uas_eject_gates_qemu_unplug(self):
        request = CLEAN_EJECT[-1]
        wrong_order = CLEAN_EJECT[:6] + CLEAN_EJECT[7:8] + CLEAN_EJECT[6:7]
        with tempfile.TemporaryDirectory() as directory:
            reading = runner(Path(directory), '98se-load-clean')
            reading.plugged = {'UAS'}
            watcher = SimpleNamespace(walk=None)
            with patch.object(reading, 'remove') as remove:
                for proof, sent, ask in (
                    (CLEAN_EJECT[:7], {'safe-remove': 'answered'}, request),
                    (wrong_order, {'safe-remove': 'answered'}, request),
                    (CLEAN_EJECT[:-1], {}, request),
                    (CLEAN_EJECT[:-1], {'safe-remove': 'answered'}, 'E0 SD ASK UNPLUG ALL'),
                ):
                    state = dict(step=8, clean_eject=proof.copy(), sent=sent)
                    with self.subTest(proof=proof, sent=sent, ask=ask):
                        with self.assertRaisesRegex(RuntimeError, 'detach withheld'):
                            reading.handle(ask, state, watcher, serial_index=42)
                remove.assert_not_called()
                state = dict(step=8, clean_eject=CLEAN_EJECT[:-1], sent={'safe-remove': 'answered'})
                reading.handle(request, state, watcher, serial_index=42)
                remove.assert_called_once_with('UAS', 42)

    def test_clean_load_judge_requires_the_eject_proof(self):
        leg_id = '98se-load-clean'
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            leg = emit(root, dict(leg=leg_id))
            serial = root / 'serial-stress.log'
            head = serial.read_text().split('E0 SD ALLDONE', 1)[0].splitlines()
            host = root / 'host-evidence.jsonl'
            initial = host.read_text()
            q.write_png(root / 'screens' / 'popup.png', frame('shake2-disk-write'))
            order = CLEAN_EJECT

            def replay(receipts, *, confirmed=True, detached=True, popup=False):
                lines = head + [
                    'E0 SD STEP 8 BEGIN uas-load', 'E0 SD ASK PLUG UAS',
                    'E0 SD UAS BRIDGE MATCH rdcuasio.pdr', 'E0 SD CDM EXIT 0',
                ] + timed_pass() + receipts + ['E0 SD GONE UAS 0s', 'E0 SD RESULT 8 PASS sample',
                                'E0 SD STEP 8 END', 'E0 SD ALLDONE', 'E0 POWEROFF']
                serial.write_text('\n'.join(lines) + '\n', encoding='ascii')
                write_load_receipts(root, lines)
                rows = [dict(event='benchmark', step=8, report=dict(
                    finished=True, result=dict(values=[1] * 6, screenshot='receipt.png')))]
                if confirmed:
                    rows.append(dict(event='dialog', step=8, name='safe-remove', key='ret',
                                     command='8-eject-UAS', screenshot='screens/receipt.png'))
                if detached:
                    e0 = [line for line in lines if line.startswith('E0 ')]
                    index = len(e0) - 1 - e0[::-1].index(CLEAN_EJECT[-1])
                    rows.append(dict(event='unplug', device='UAS', serial_index=index))
                if popup:
                    rows.append(dict(event='disk-error', step=8, screenshot='screens/popup.png'))
                host.write_text(initial + ''.join(json.dumps(dict(boot='stress', **row)) + '\n'
                                                 for row in rows), encoding='ascii')
                return judge.judge_leg(leg, root, CANDIDATE, None)['checks']['uas-load']

            self.assertIs(replay(order), True)
            without_wake = judge.judge_leg(leg, root, CANDIDATE, None)
            with host.open('a', encoding='ascii') as file:
                file.write(json.dumps(dict(event='screen-wake', boot='stress', step=8,
                                           command='8-eject-UAS', w=720, h=400, count=1)) + '\n')
            self.assertEqual(without_wake, judge.judge_leg(leg, root, CANDIDATE, None))
            self.assertIs(replay(order, popup=True), False)
            self.assertIsNone(replay(order, confirmed=False))
            self.assertIsNone(replay(order, detached=False))
            self.assertIsNone(replay(order[:-2] + order[-2:][::-1]))
            self.assertIsNone(replay(order[:-2] + ['E0 SD EJECT GONE UAS G', order[-1]]))

    def test_load_deadline_and_unrecovered_hang_fail(self):
        for leg_id in ('98se-load', '98se-load-clean', 'xp-load'):
            for hung, step, check in ((False, 8, 'uas-load'), (True, 9, 'bot-load')):
                with self.subTest(leg=leg_id, hung=hung), tempfile.TemporaryDirectory() as directory:
                    root = Path(directory)
                    leg = emit(root, dict(leg=leg_id))
                    reading = runner(root, leg_id)
                    reading.a.guest = leg['os']
                    reading.a.old = leg['os'] == '98se'
                    marker = f'E0 SD STEP {step} BEGIN {check}'
                    text(root, 'serial-stress.log', 'E0 SD CONTROLLER MATCH rdcuxhci\n' + marker + '\n')
                    proc = SimpleNamespace(poll=lambda: None)
                    with patch.object(reading, 'xp_stop', return_value=False):
                        if hung:
                            stream = SimpleNamespace(resume_at=lambda: None)
                            with (patch.object(reading, 'diagnose_stall', return_value=('UNKNOWN', 'silent')),
                                  patch.object(run_stress, 'STALL_RECOVERY_S', 0),
                                  self.assertRaisesRegex(RuntimeError, 'helper silent')):
                                reading.capture_stall('stress', dict(step=step, cycle=None), stream,
                                                      (monotonic() - 31, None), proc, monotonic())
                        else:
                            def advance(handle, **kwargs):
                                handle(monotonic(), 'E0 SD START')
                                handle(monotonic(), marker)

                            watcher = SimpleNamespace(scratch='unused.ppm')
                            with (patch.object(run_stress, 'Dispatch') as dispatch,
                                  patch.object(run_stress, 'Reader'),
                                  patch.object(reading, 'start', return_value=proc),
                                  patch.object(reading, 'watcher', return_value=watcher),
                                  patch.object(reading, 'disk_error', return_value=False),
                                  patch.object(reading, 'shot', return_value=None),
                                  patch.object(reading, 'load_tail'),
                                  patch.object(q, 'stop_qemu'),
                                  patch.object(run_stress, 'ShutdownEvents'),
                                  patch.object(run_stress, 'step_limit', return_value=-1)):
                                dispatch.return_value.advance.side_effect = advance
                                with self.assertRaisesRegex(RuntimeError, f'Stress step {step} timed out'):
                                    reading.capture('stress')
                    self.assertIn(dict(event='load-timeout', boot='stress', step=step),
                                  judge.rows(reading.receipts))
                    result = judge.judge_leg(leg, root, CANDIDATE, None)
                    self.assertEqual('FAIL', result['verdict'], result)
                    self.assertIs(result['checks'][check], False)
                    self.assertIn(f'{check} timed out', result['reason'])

    def test_forced_detach_acknowledges_text_mode_disk_error_with_escape(self):
        with tempfile.TemporaryDirectory() as directory:
            reading = runner(Path(directory), '98se-load')
            watcher = SimpleNamespace(scratch='unused.ppm')
            with (patch.object(q, 'grab', return_value=frame('shake2-disk-write')),
                  patch.object(run_stress.cdm_watch, 'ocr', return_value=[]),
                  patch.object(keyguard, 'arm_verified') as arm,
                  patch.object(q, 'send_chord') as send):
                self.assertTrue(reading.disk_error(watcher, 8))
                arm.assert_not_called()
                send.assert_not_called()
                self.assertFalse(reading.disk_error(watcher, 8, forced_detached=True))
            arm.assert_called_once_with(reading.qmp, 'Disk Write Error after forced UAS detach', 'esc',
                                        watcher.scratch, dialogs.disk_write_error)
            send.assert_called_once_with(reading.qmp, 'esc')

    def test_load_tail_keeps_driver_rows_on_the_teardown_clock(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            reading = runner(root, '98se-load')
            reading.load_origin, reading.load_boundary = 100, 80
            timeline = helper_stream.DebugTimeline(root, 'stress', reading.load_origin)
            timeline.write([(False, b'old driver line')], 140)
            timeline.write([(False, b'IOS write failure'), (True, b'E0 SD ASK UNPLUG UAS')], 179)
            timeline.write([(False, b'UAS status')], 183)
            with patch.object(run_stress.time, 'monotonic', return_value=184):
                reading.load_tail(timeline)
            self.assertEqual('79.000\tdriver\tIOS write failure\n83.000\tdriver\tUAS status\n',
                             (root / 'debugcon-stress.tail.tsv').read_text())
            row, = judge.rows(reading.receipts)
            self.assertEqual(('load-debug-tail', 84, 2, 0),
                             (row['event'], row['elapsed_s'], row['driver_lines'], row['helper_lines']))

    def test_load_tail_keeps_e9_context_when_driver_is_silent(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            reading = runner(root, '98se-load')
            reading.load_origin, reading.load_boundary = 100, 80
            timeline = helper_stream.DebugTimeline(root, 'stress', reading.load_origin)
            timeline.write([(True, b'E0 HB old'), (False, b'old driver line')], 140)
            timeline.write([(True, b'E0 SD ASK UNPLUG UAS')], 179)
            timeline.write([(True, b'E0 SD GONE UAS 0s')], 183)
            timeline.write([(True, b'E0 SD ASK UNPLUG LOADBOT')], 250)
            with patch.object(run_stress.time, 'monotonic', return_value=251):
                reading.load_tail(timeline)
            self.assertEqual('79.000\thelper\tE0 SD ASK UNPLUG UAS\n83.000\thelper\tE0 SD GONE UAS 0s\n',
                             (root / 'debugcon-stress.tail.tsv').read_text())
            row, = judge.rows(reading.receipts)
            self.assertEqual((0, 2), (row['driver_lines'], row['helper_lines']))

    def test_load_detach_and_popup_share_the_e9_clock(self):
        for leg in ('98se-load', '98se-load-clean'):
            with self.subTest(leg=leg), tempfile.TemporaryDirectory() as directory:
                reading = runner(Path(directory), leg)
                reading.spec = run_stress.devices('xhci')
                reading.plugged = {'UAS'}
                reading.load_origin, reading.load_boundary = 100, None
                with (patch.object(run_stress.time, 'monotonic', side_effect=[180, 181, 182, 183]),
                      patch.object(reading, 'hmp') as hmp, patch.object(q, 'hmp', return_value=''),
                      patch.object(q, 'grab', return_value=frame('shake2-disk-write')),
                      patch.object(run_stress.cdm_watch, 'ocr', return_value=[])):
                    reading.remove('UAS', 23)
                    self.assertTrue(reading.disk_error(SimpleNamespace(scratch='unused.ppm'), 8))
                hmp.assert_called_once_with('device_del uas')
                self.assertEqual(80, reading.load_boundary)
                self.assertEqual([('unplug-start', 80), ('unplug', 82), ('disk-error', 83)],
                                 [(row['event'], row['elapsed_s']) for row in judge.rows(reading.receipts)])

    def test_evidence(self):
        for case in CASES:
            with self.subTest(case=case['case']), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                verdict = judge.judge_leg(emit(root, case), str(root), CANDIDATE, None)
                self.assertEqual(case['verdict'], verdict['verdict'], verdict)
                if 'restartRc' in case:
                    self.assertIs(verdict['checks']['restart-controller-refused-cleanly'], False)

    def test_folder_candidate_engine_judge(self):
        path = HERE.parent / 'gate' / 'gate.py'
        spec = importlib.util.spec_from_file_location('stress_gate_engine', path)
        engine = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(engine)
        case = next(case for case in CASES if case['case'] == 'complete-ehci-no-uas')
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            folder, work = root / 'release', root / 'work'
            folder.mkdir()
            text(folder, 'SETUP.EXE', 'fixture only')
            candidate = engine.input_record(folder, folder_allowed=True)
            zip_sha = engine.stage_inputs(root, dict(candidate=candidate, previous=None))
            self.assertNotEqual(candidate['sha256'], zip_sha)
            evidence = root / 'evidence'
            reading = evidence / case['leg']
            reading.mkdir(parents=True)
            leg = emit(reading, case)
            result = run_stress.read_json(reading / 'result.json')
            result['steps'] = {}
            self.assertTrue((run_stress.package(root, work, result) / 'SETUP.EXE').is_file())
            self.assertEqual(candidate['sha256'], result['steps']['candidate_listing_sha256'])
            text(reading, 'result.json', json.dumps(result))
            text(evidence, 'gate-inputs.json', json.dumps(dict(
                schema=1, suite='stress', candidate={**candidate, 'zip_sha256': zip_sha},
                previous=None, round=None, legs=[leg])))
            engine.main(HERE, ['judge', '--out', str(root), '--evidence', str(evidence)])
            verdict = run_stress.read_json(root / 'verdict.json')
            judged = next(row for row in verdict['legs'] if row['id'] == leg['id'])
            self.assertEqual('PASS', judged['verdict'], judged)

    def test_mutations(self):
        source = Path(judge.__file__).read_text()
        mutations = (
            ("if any(value is False for value in checks.values()):", "if False:",
             "explicit-failed-check"),
            ("if any(f.split()[0] not in leg['allowed_flakes'] for f in flakes):", "if False:",
             "unknown-flake-with-complete-checks"),
            ("result.get('candidate_sha256') != candidate_sha256", "False", "wrong-candidate"),
            ("and dialog(root, records, 4, 'safe-remove', 'ret')", "", "missing-safe-remove-dialog"),
        )
        for old, new, name in mutations:
            with self.subTest(mutation=name), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                self.assertIn(old, source)
                text(root, 'mutant.py', source.replace(old, new, 1))
                spec = importlib.util.spec_from_file_location('mutant', root / 'mutant.py')
                mutant = importlib.util.module_from_spec(spec)
                spec.loader.exec_module(mutant)
                case = next(case for case in CASES if case['case'] == name)
                leg = emit(root, case)
                actual = mutant.judge_leg(leg, str(root), CANDIDATE, None)
                self.assertNotEqual(case['verdict'], actual['verdict'], actual)

    def test_dialog_rig_exits_are_unread_on_both_systems(self):
        for leg in ('98se-ehci', 'xp-ehci', 'xp-xhci'):
            for step, verb, rc in ((4, 'EJECT', 89), (6, 'RESTART', 90)):
                with self.subTest(leg=leg, step=step), tempfile.TemporaryDirectory() as directory:
                    root = Path(directory)
                    definition = emit(root, dict(leg=leg, fail=step))
                    log = root / 'serial-stress.log'
                    original = 2 if step == 6 and leg.endswith('ehci') else 0
                    serial = log.read_text().replace(f'E0 SD {verb} RC {original}', f'E0 SD {verb} RC {rc}')
                    log.write_text(serial, encoding='ascii')
                    decision = judge.judge_leg(definition, root, CANDIDATE, None)
                    self.assertEqual('INCOMPLETE', decision['verdict'], decision)
                    self.assertIn(f'rig exit {rc}', decision['reason'])
                    check = next(name for name in judge.STEPS[step] if name in decision['checks'])
                    self.assertIsNone(decision['checks'][check])

    def test_restart_stale_letter_and_rig_failures(self):
        current = 'FAIL stale letter F after safe removal of S1'
        legacy = 'RIG drive letter still present after safe removal: F'
        missing_id = 'RIG missing USB instance ID for S1'
        launcher = 'RIG eject launcher exit 90 for S1'
        for result, rc, done, detach, expected in (
            (current, '0', True, True, 'FAIL'),
            ('xp-unmap', '0', True, True, 'FAIL'),
            ('xp-unmap', '0', True, False, 'INCOMPLETE'),
            (legacy, '0', True, True, 'FAIL'),
            (legacy, None, True, True, 'FAIL'),  # Round 2 has no explicit exit line.
            (legacy, '0', True, False, 'INCOMPLETE'),
            (current, '0', True, False, 'INCOMPLETE'),
            (legacy, None, False, False, 'INCOMPLETE'),
            (legacy, '1', True, True, 'INCOMPLETE'),
            (legacy, '90', True, True, 'INCOMPLETE'),
            (missing_id, None, False, False, 'INCOMPLETE'),
            (launcher, '90', True, False, 'INCOMPLETE'),
        ):
            with self.subTest(result=result, rc=rc, done=done, detach=detach), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                xp = result == 'xp-unmap'
                leg = emit(root, dict(leg='xp-xhci' if xp else '98se-xhci'))
                if xp:
                    result = current
                log = root / 'serial-stress.log'
                lines = log.read_text().splitlines()
                begin = lines.index('E0 SD STEP 6 BEGIN restart-controller') + 1
                end = lines.index('E0 SD STEP 6 END')
                proof = ['E0 SD ASK ENSURE S1', 'E0 SD RESTART BEFORE S1 F']
                if result != missing_id:
                    proof.append('E0 SD ASK KEYS 6-eject-S1')
                if done:
                    proof.append('E0 SD KEYS DONE 6-eject-S1')
                if rc is not None:
                    proof.append(f'E0 SD EJECT RC S1 {rc}')
                if result in (current, legacy):
                    proof.append('E0 SD ASK UNPLUG S1')
                    if xp:
                        proof.append('E0 SD STORAGE MISS S1 unmap pnp=0 stable=60000 error=0')
                with (root / 'host-evidence.jsonl').open('a', encoding='ascii') as receipts:
                    receipts.write(json.dumps(dict(event='plug', boot='stress', device='S1')) + '\n')
                    if detach:
                        receipts.write(json.dumps(dict(event='unplug', boot='stress', device='S1')) + '\n')
                lines[begin:end] = proof + [f'E0 SD RESULT 6 {result}']
                log.write_text('\n'.join(lines) + '\n', encoding='ascii')
                decision = judge.judge_leg(leg, root, CANDIDATE, None)
                self.assertEqual(expected, decision['verdict'], decision)
                if expected == 'FAIL':
                    self.assertIs(decision['checks']['restart-controller'], False)
                    self.assertEqual('stale drive letter F after successful Safely Remove of S1', decision['reason'])
                else:
                    self.assertIsNone(decision['checks']['restart-controller'])

    def test_restart_failure_requires_safe_removal_of_every_disk(self):
        for scenario in ('surprise-unplug', 'explicit-eject', 'staged-eject', 'indexed-keys-only',
                         'remount-fails', 'xp-remount-fails', 'remount-without-eject', 'missing-eject', 'missing-detached',
                         'missing-receipt', 'later-legacy-receipt', 'later-indexed-receipt',
                         'earlier-receipt', 'two-rig-errors'):
            with self.subTest(scenario=scenario), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                xp = scenario == 'xp-remount-fails'
                leg = emit(root, dict(leg='xp-xhci' if xp else '98se-xhci'))
                log = root / 'serial-stress.log'
                lines = log.read_text().splitlines()
                begin = lines.index('E0 SD STEP 6 BEGIN restart-controller') + 1
                end = lines.index('E0 SD STEP 6 END')
                disks = tuple(zip(('S1', 'S2', 'S3', 'UAS'), 'HIFG'))
                prep = [f'E0 SD ASK ENSURE {dev}' for dev, _ in disks]
                prep += [f'E0 SD RESTART BEFORE {dev} {letter}' for dev, letter in disks]
                if scenario == 'surprise-unplug':
                    prep.append('E0 SD ASK UNPLUG ALL')
                else:
                    for dev, letter in disks:
                        if scenario not in ('missing-eject', 'remount-without-eject', 'two-rig-errors') or dev != 'UAS':
                            prep.append(f'E0 SD ASK KEYS 6-eject-{dev}')
                            prep.append(f'E0 SD KEYS DONE 6-eject-{dev}'
                                        if scenario in ('staged-eject', 'indexed-keys-only')
                                        else f'E0 SD EJECT RC {dev} 0')
                        prep.append(f'E0 SD ASK UNPLUG {dev}')
                        if scenario != 'missing-detached' or dev != 'UAS':
                            prep.append(f'E0 SD RESTART DETACHED {dev} {letter}')
                failure = 'RDCUTR32 /restart exit 1 (1 refused, 2 failed, 3 Windows must restart, 4 a step remains)'
                rc = 1
                if scenario in ('remount-fails', 'xp-remount-fails', 'remount-without-eject'):
                    rc, failure = 0, 'disks did not mount after restart: UAS'
                prep += ['E0 SD ASK KEYS 6', 'E0 SD KEYS DONE 6', f'E0 SD RESTART RC {rc}']
                if xp:
                    prep += ['E0 SD ASK PLUG UAS', 'E0 SD STORAGE MISS UAS stable pnp=0 stable=120000 error=258']
                lines[begin:end] = prep + [f'E0 SD RESULT 6 FAIL {failure}']
                if scenario == 'two-rig-errors':
                    lines[lines.index('E0 SD EJECT RC 0')] = 'E0 SD EJECT RC 89'
                if scenario in ('later-legacy-receipt', 'later-indexed-receipt'):
                    end = lines.index('E0 SD STEP 6 END') + 1
                    lines[end:end] = ['E0 SD STEP 8 BEGIN uas-load', 'E0 SD ASK PLUG UAS',
                                      'E0 SD ASK UNPLUG UAS', 'E0 SD STEP 8 END']
                log.write_text('QEMU output\n' + '\n'.join(lines) + '\n', encoding='ascii')

                with (root / 'host-evidence.jsonl').open('a', encoding='ascii') as receipts:
                    def record(event, dev, **fields):
                        receipts.write(json.dumps(dict(event=event, boot='stress', device=dev, **fields)) + '\n')

                    for dev, _ in disks[:-1]:
                        record('plug', dev)
                    for dev, _ in disks:
                        if scenario == 'missing-receipt' and dev == 'UAS':
                            continue
                        request = f'E0 SD ASK UNPLUG {dev}'
                        if scenario in ('surprise-unplug', 'staged-eject', 'later-legacy-receipt'):
                            if scenario == 'later-legacy-receipt' and dev == 'UAS':
                                record('plug', dev)
                            record('unplug', dev)
                        else:
                            index = lines.index(request, begin)
                            if scenario == 'earlier-receipt' and dev == 'S1':
                                index = lines.index(request)
                            if scenario == 'later-indexed-receipt' and dev == 'UAS':
                                index = lines.index(request, end)
                            record('unplug', dev, serial_index=sum(line.startswith('E0 ') for line in lines[:index]))
                decision = judge.judge_leg(leg, root, CANDIDATE, None)
                if scenario in ('explicit-eject', 'staged-eject', 'remount-fails', 'xp-remount-fails'):
                    self.assertEqual('FAIL', decision['verdict'], decision)
                    self.assertIs(decision['checks']['restart-controller'], False)
                else:
                    self.assertEqual('INCOMPLETE', decision['verdict'], decision)
                    self.assertIsNone(decision['checks']['restart-controller'])
                    self.assertIn('restart without Tree safe removal', decision['reason'])
                    if scenario == 'two-rig-errors':
                        self.assertIn('eject launcher returned rig exit 89', decision['reason'])

    def test_quick_save_without_raw_extension(self):
        lines = (FIXTURES / 'shake-tree-quick.txt').read_text().splitlines()
        self.assertTrue(judge.tree(lines, 'quick', True))
        self.assertFalse(judge.tree([line for line in lines if '.P0' not in line], 'quick', True))
        self.assertFalse(judge.tree([line.replace('.P0', '.P1') for line in lines], 'quick', True))
        self.assertFalse(judge.tree([line.replace('B301856A.*', 'OTHER.*') for line in lines], 'quick', True))

    def test_quick_save_requires_every_file_in_controller_manifest(self):
        lines = (FIXTURES / 'shake-tree-quick.txt').read_text().splitlines()
        lines.insert(-1, 'E0 TREE MANIFEST Controller 0 (HCD0): B301856A.D0, .T0 and .P0.')
        self.assertTrue(judge.tree(lines, 'quick', True))
        lines[-2] = lines[-2].replace('.T0 and', '.T0, .B0 and')
        self.assertFalse(judge.tree(lines, 'quick', True))
        lines.insert(-1, r'E0 TREE FILE 37 C:\USBTEST\Reports\one\B301856A.B0')
        self.assertTrue(judge.tree(lines, 'quick', True))
        lines.insert(-1, 'E0 TREE MANIFEST Controller 1 (HCD1): B301856A.D1, .T1 and .P1.')
        self.assertFalse(judge.tree(lines, 'quick', True))

    def test_quick_save_unparsed_controller_lines(self):
        lines = (FIXTURES / 'shake-tree-quick.txt').read_text().splitlines()
        for detail in ('not taken: its number has no file name.', 'nothing written.',
                       'B301856A.D0, .T0 and .P0; not moved: B301856A.B0 (in C:\\TEMP).'):
            with self.subTest(detail=detail):
                manifest = lines[:-1] + ['E0 TREE MANIFEST Controller 0 (HCD0): ' + detail, lines[-1]]
                self.assertTrue(judge.tree(manifest, 'quick', False))
                self.assertIsNone(judge.tree(manifest, 'quick', True))

    def test_xp_eject_matches_captured_dialog_without_ocr(self):
        captured = frame('xp-safe-frame')
        with patch.object(run_stress.cdm_watch, 'ocr') as ocr:
            for command in ('4', '6-eject-UAS'):
                self.assertEqual(('safe-remove', ''), dialogs.identify(q, captured, None, 'xp', command))
            self.assertIsNone(dialogs.identify(q, frame('restart-confirm-frame'), None, 'xp', '4'))
            self.assertEqual(('safe-remove', ''), dialogs.identify(
                q, frame('safe-remove-frame'), None, '98se', '6-eject-S2'))
            ocr.assert_not_called()

    def test_cdm_ocr_keys_require_live_active_caption(self):
        cdm = run_stress.cdm_watch
        screen = frame('safe-remove-frame')
        other = frame('restart-confirm-frame')
        y, left, _ = screens.titlebar(screen)
        title = dict(text='CrystalDiskMark 2.2', words=[dict(rect=(left + 2, y + 2, 80, 8))])
        body = dict(text=title['text'], words=[dict(rect=(left + 2, y + 50, 80, 8))])
        watcher = SimpleNamespace(scratch=None, keep=lambda *_: 'shot.png')
        with patch.object(q, 'grab', side_effect=[screen, other, screen]), patch.object(q, 'send_chord') as send:
            bench = cdm.CDM(q, 1, watcher, 0)
            self.assertFalse(bench.key(screen, 'close', '', 'alt-f4', [body], screens))
            self.assertFalse(bench.key(screen, 'close', '', 'alt-f4', [title], screens))
            send.assert_not_called()
            self.assertTrue(bench.key(screen, 'close', '', 'alt-f4', [title], screens))
            send.assert_called_once_with(1, 'alt-f4')

    def test_xp_stop_and_stale_eject_require_matching_screen_evidence(self):
        def paste(screen, name, left, top):
            ref = dialogs.dialog_template(name)
            for row in range(ref.h):
                target = ((top + row) * screen.w + left) * 3
                screen.rgb[target:target + ref.w * 3] = ref.rgb[row * ref.w * 3:(row + 1) * ref.w * 3]

        stop = q.Screen(640, 480, bytearray(b'\x00\x00\x80' * (640 * 480)))
        paste(stop, 'xp-stop-heading', 0, 12)
        self.assertIsNone(dialogs.xp_bugcheck(stop))
        stop = stop_frame()
        self.assertEqual('Windows XP bugcheck STOP 0x0000000A', dialogs.xp_bugcheck(stop))
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / 'screens').mkdir()
            q.write_png(root / 'screens/stress-w001-unconfirmed-fnh.png', stop)
            self.assertIsNone(judge.xp_stop(root, 'stress', []))
            q.write_png(root / 'screens/stress-w002-unconfirmed-fnh.png', stop)
            self.assertIn('0x0000000A', judge.xp_stop(root, 'stress', []))

        captured = frame('xp-safe-frame')
        pad = b'\x11' * 300
        stride = captured.w * 3
        padded = b''.join(pad + captured.rgb[row:row + stride] + pad
                          for row in range(0, len(captured.rgb), stride))
        screen = q.Screen(captured.w + 200, captured.h, bytearray(padded))
        band = run_stress.keyguard.xp_caption_band(screen)
        top, bottom, left, right = band
        paste(screen, 'xp-eject-done-title', left, top)
        paste(screen, 'xp-eject-changed-text', right - 343, bottom + 20)
        paste(screen, 'xp-eject-changed-ok', (left + right + 1) // 2 - 37, bottom + 62)
        self.assertTrue(dialogs.xp_eject_changed(screen))
        reading = run_stress.Reading.__new__(run_stress.Reading)
        reading.a = SimpleNamespace(sleg='xhci', guest='xp')
        reading.qmp = 1
        reading.evidence = lambda *_args, **_kw: None
        state = dict(keys='6-eject-S2', step=6, sent={})
        with (patch.object(q, 'grab', return_value=screen), patch.object(q, 'send_chord') as send,
              patch.object(run_stress.keyguard, 'arm_verified') as arm,
              patch.object(reading, 'read_dialog', wraps=lambda _state, _watcher, shot: (
                  dialogs.identify(q, shot, None, 'xp', state['keys']), 'screens/refusal.png'))):
            reading.press(state, SimpleNamespace(scratch=None))
            send.assert_not_called()
            state['sent']['safe-remove'] = 'answered'
            reading.press(state, SimpleNamespace(scratch=None))
            arm.assert_called_once()
            self.assertEqual((1, 'safe-remove-changed', 'ret'), arm.call_args.args[:3])
            self.assertTrue(arm.call_args.args[4](screen))
            send.assert_called_once_with(1, 'ret')
        # Erase the active caption. The same refusal body cannot arm a key.
        for y in range(top, bottom):
            screen.rgb[(y * screen.w + left) * 3:(y * screen.w + right + 1) * 3] = (
                b'\xc0\xc0\xc0' * (right - left + 1))
        self.assertFalse(dialogs.xp_eject_changed(screen))

    def test_ehci_restart_never_approves_a_confirmation(self):
        reading = run_stress.Reading.__new__(run_stress.Reading)
        reading.a = SimpleNamespace(sleg='ehci')
        with patch.object(q, 'grab') as grab:
            reading.press(dict(keys='6', step=6, sent={}), None)
        grab.assert_not_called()

    def test_ehci_install_routes(self):
        for system, controller, expected in [('98se', 'ehci', False), ('xp', 'ehci', True),
                                               ('xp', 'xhci', False)]:
            with self.subTest(system=system, controller=controller):
                batch = run_stress.guest_stage.install_batch(system == '98se', controller)
                self.assertEqual(expected, any('havedisk' in line for line in batch))
                base = ['E0 EXIT install 3', 'E0 USBREAD END']
                self.assertEqual(not expected, judge.install_ok(base, system, controller))
                self.assertTrue(judge.install_ok(base + ['E0 EXIT ehci-havedisk 0'], system, controller))
                self.assertFalse(judge.install_ok(['E0 EXIT install 1', *base], system, controller))

    def test_cdm_exit_releases_observer_and_requires_native_evidence(self):
        reading = run_stress.Reading.__new__(run_stress.Reading)
        state = dict(step=8, cdm=run_stress.cdm_watch.CDM(q, 9000, None, 0))
        state['cdm'].begin('F', 0)
        compare = 'E0 SD COMPARE LOAD 3145728 2097152 OK'
        exits = (FIXTURES / 'shake-cdm.txt').read_text().splitlines()
        with patch.object(reading, 'cd_drive'), patch.object(reading, 'evidence') as host:
            reading.handle(exits[1], state, None)
        self.assertIsNone(state['cdm'])
        host.assert_called_once()
        event = host.call_args.kwargs
        self.assertTrue(event['report']['fallback'])
        rows = [dict(event='benchmark', **event)]
        self.assertIsNone(judge.load(None, rows, [*exits, compare], 8, '98se'))
        native = ['E0 SD LOADRC 0', 'E0 SD UASLOAD END buf errors=0 verify=0 rate',
                  'E0 SD UASLOAD END nb errors=0 verify=0 rate']
        self.assertTrue(judge.load(None, rows, [*exits, *native, compare], 8, '98se'))
        self.assertIsNone(judge.load(None, rows, [*native, compare], 8, '98se'))
        event['report']['started'] = True
        self.assertIsNone(judge.load(None, rows, [*exits, *native, compare], 8, '98se'))

    def test_freeze_registers(self):
        self.assertTrue(judge.ring0_spin(registers(), '98se'))
        self.assertFalse(judge.ring0_spin(registers(1), '98se'))
        self.assertFalse(judge.ring0_spin(registers().replace('c000a881', '00400000', 1), '98se'))
        self.assertFalse(judge.ring0_spin(registers().replace('c000a881', 'c0050000', 1), '98se'))
        self.assertFalse(judge.ring0_spin(registers().split('--- sample 7')[0], '98se'))

    def test_shake2_disk_write_error_requires_the_modal_text(self):
        captured = frame('shake2-disk-write')
        self.assertTrue(dialogs.disk_write_error(captured))
        different = bytearray(captured.rgb)
        for y in range(208, 224):
            source, dest = (y * captured.w + 45) * 3, (y * captured.w + 342) * 3
            different[dest:dest + 27] = different[source:source + 27]
        alternate = q.Screen(captured.w, captured.h, bytes(different))
        self.assertTrue(dialogs.disk_write_error(alternate))
        self.assertEqual('U', dialogs.disk_write_letter(
            alternate, lambda crop: [{'text': 'Unable to write to disk in drive U:'}]))
        self.assertIsNone(dialogs.disk_write_letter(alternate, lambda crop: [{'text': 'drive ?'}]))
        other = bytearray(captured.rgb)
        at = (captured.w * 176 + 279) * 3
        other[at] ^= 0xff
        unmatched = q.Screen(captured.w, captured.h, bytes(other))
        self.assertFalse(dialogs.disk_write_error(unmatched))
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / 'screens').mkdir()
            text(root, 'host-evidence.jsonl', '')
            legacy = root / 'screens' / 'stress-retry-w013-message.png'
            q.write_png(legacy, captured)
            text(root, 'serial-stress-retry.log', 'E0 SD CONTROLLER MATCH rdcuxhci\n'
                 'E0 SD STEP 8 BEGIN uas-load\nE0 SD ASK PLUG UAS\nE0 SD UP LOAD F UAS\n')
            text(root, 'serial-install.log', (FIXTURES / 'serial-install.txt').read_text())
            leg = LEGS['98se-load']
            text(root, 'result.json', json.dumps(dict(leg=leg['id'], schema=1, checks={}, flakes=[],
                 candidate_sha256=CANDIDATE, previous_sha256=None, rig_error='no key sent')))
            outcome = judge.judge_leg(leg, root, CANDIDATE, None)
            self.assertEqual('FAIL', outcome['verdict'])
            self.assertEqual('Disk Write Error (known issue 0061 family)', outcome['reason'])
            self.assertIs(outcome['checks']['uas-load'], False)
            self.assertIsNone(outcome['checks']['bot-load'])
            watermark = dict(event='storage-ask', boot='stress-retry', step=8, serial_index=2, frame_index=13)
            text(root, 'host-evidence.jsonl', json.dumps(watermark) + '\n')
            self.assertEqual('INCOMPLETE', judge.judge_leg(leg, root, CANDIDATE, None)['verdict'])
            watermark['frame_index'] = 12
            text(root, 'host-evidence.jsonl', json.dumps(watermark) + '\n')
            self.assertEqual('FAIL', judge.judge_leg(leg, root, CANDIDATE, None)['verdict'])
            q.write_png(legacy, unmatched)
            outcome = judge.judge_leg(leg, root, CANDIDATE, None)
            self.assertEqual('INCOMPLETE', outcome['verdict'])
            self.assertIsNone(outcome['checks']['uas-load'])

    def test_shake2_xp_bot_failure_is_preserved(self):
        lines = (FIXTURES / 'shake2-xp-bot-load.txt').read_text().splitlines()
        leg = LEGS['xp-load']
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            emit(root, dict(leg='xp-load'))
            serial = ['E0 SD CONTROLLER MATCH rdcuxhci']
            timeout = {'rig_error': 'RuntimeError: Stress step 9 timed out', 'checks': {'bot-load': None}}
            result = json.loads((root / 'result.json').read_text())
            result.update(timeout)
            text(root, 'result.json', json.dumps(result))
            cut = lines[:next(i for i, line in enumerate(lines) if line.startswith('E0 SD LOADRC '))]
            for markers in (lines, cut):
                text(root, 'serial-stress.log', '\n'.join(serial + markers) + '\n')
                outcome = judge.judge_leg(leg, root, CANDIDATE, None)
                self.assertEqual('FAIL', outcome['verdict'])
                self.assertIs(outcome['checks']['bot-load'], False)
                self.assertEqual('bot-load: both file creates returned path not found (3)', outcome['reason'])

            one_failure = [line for line in cut if not line.startswith('E0 SD UASLOAD FAIL nb ')]
            text(root, 'serial-stress.log', '\n'.join(serial + one_failure) + '\n')
            outcome = judge.judge_leg(leg, root, CANDIDATE, None)
            self.assertEqual('FAIL', outcome['verdict'])
            self.assertIs(outcome['checks']['bot-load'], False)
            self.assertEqual('bot-load: original file create failed (buf error 3)', outcome['reason'])

            no_create_failure = [line for line in cut if not line.startswith('E0 SD UASLOAD FAIL ')]
            retry = ['E0 SD XPLOAD retry due_ms=2000 elapsed_ms=2000 error=3 cleanup_error=0']
            for markers in (serial + no_create_failure + retry, serial + cut[1:]):
                text(root, 'serial-stress.log', '\n'.join(markers) + '\n')
                outcome = judge.judge_leg(leg, root, CANDIDATE, None)
                self.assertEqual('INCOMPLETE', outcome['verdict'])
                self.assertIsNone(outcome['checks']['bot-load'])

    def test_xp_storage_waits_preserve_old_verdict_and_explain_timeout(self):
        saved = (FIXTURES / 'shake3-xp-storage-r1.txt').read_text().splitlines()
        unplug = 'E0 SD ASK UNPLUG UAS'
        plug = 'E0 SD ASK PLUG LOADBOT'
        up = 'E0 SD UP LOAD D LOADBOT'
        self.assertLess(saved.index(unplug), saved.index(plug))
        self.assertLess(saved.index(plug), saved.index(up))
        unmap = 'E0 SD UNMAPPED UAS drive=D elapsed=47'
        ready = 'E0 SD READY LOADBOT pnp=4360 stable=2016 drive=D'
        measured = saved.copy()
        measured.insert(measured.index(unplug) + 1, unmap)
        measured.insert(measured.index(up), ready)

        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            leg = LEGS['xp-load']
            emit(root, dict(leg='xp-load'))
            host = root / 'host-evidence.jsonl'
            with host.open('a', encoding='ascii') as evidence:
                receipt = dict(event='plug', device='LOADBOT', boot='stress',
                               line='Device 0.0, Port 5.2, Speed 480 Mb/s, ID: loadbot')
                evidence.write(json.dumps(receipt) + '\n')

            def replay(lines):
                lines = ['E0 SD CONTROLLER MATCH rdcuxhci'] + lines
                text(root, 'serial-stress.log', '\n'.join(lines) + '\n')
                write_load_receipts(root, lines)
                return judge.judge_leg(leg, root, CANDIDATE, None)

            old_outcome = replay(saved)
            self.assertEqual('FAIL', old_outcome['verdict'])
            self.assertEqual('bot-load: both file creates returned path not found (3)', old_outcome['reason'])
            self.assertEqual(old_outcome, replay(measured))

            passed = [line for line in measured if not line.startswith(
                ('E0 SD XPLOAD ', 'E0 SD UASLOAD FAIL ', 'E0 SD LOADRC ', 'E0 SD RESULT 9 '))]
            detach = passed.index('E0 SD ASK UNPLUG LOADBOT')
            passed[detach:detach] = timed_pass() + [
                'E0 SD COMPARE LOAD 3145728 2097152 OK', 'E0 SD RESULT 9 PASS post-load copy compared',
            ]
            passing_check = replay(passed)['checks']['bot-load']
            self.assertIs(passing_check, True)
            self.assertIs(replay([line for line in passed if line not in (ready, unmap)])['checks']['bot-load'],
                          True)

            for end, detail in ((plug, 'LOADBOT pnp pnp=119970 stable=30 error=258'),
                                (plug, 'LOADBOT watchdog elapsed=121000 error=258'),
                                (unplug, 'UAS pnp pnp=0 stable=120000 error=258')):
                with self.subTest(detail=detail):
                    error = f'E0 SD RIG STORAGE {detail}'
                    outcome = replay(saved[:saved.index(end) + 1] + [error, 'E0 POWEROFF'])
                    self.assertEqual('INCOMPLETE', outcome['verdict'])
                    self.assertIsNone(outcome['checks']['bot-load'])
                    self.assertIn(error[6:], outcome['reason'])

    def test_xp_storage_failures_and_rig_exits(self):
        cases = (FIXTURES / 'xp-storage-failures.txt').read_text().strip().split('\n\n')
        leg = LEGS['xp-xhci']
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            emit(root, dict(leg='xp-xhci'))
            for serial in cases:
                with self.subTest(serial=serial):
                    lines = serial.splitlines()
                    step = int(lines[0].split()[3])
                    check = judge.STEPS[step][0]
                    text(root, 'serial-stress.log', 'E0 SD CONTROLLER MATCH rdcuxhci\n' + serial + '\n')
                    outcome = judge.judge_leg(leg, root, CANDIDATE, None)
                    rig = next((line[6:] for line in lines if line.startswith('E0 SD RIG STORAGE ')), None)
                    self.assertEqual('INCOMPLETE' if rig else 'FAIL', outcome['verdict'], outcome)
                    self.assertIs(outcome['checks'][check], None if rig else False)
                    if rig:
                        self.assertIn(rig, outcome['reason'])

    def test_bot_timing_trace_is_scoped_to_measured_boots(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            for leg in ('98se-ehci', '98se-xhci', 'xp-ehci', 'xp-xhci'):
                with self.subTest(leg=leg):
                    guest, controller = leg.split('-')
                    args = SimpleNamespace(guest=guest, leg=leg, sleg=controller, old=guest == '98se',
                                           layout=None, qemu='qemu-system-x86_64.exe', port=9300,
                                           work=root, scratch=root, settings={}, uas_root=False, cdrom=None)
                    reading = run_stress.Reading(args, {})
                    reading.disk = str(root / 'disk.qcow2')
                    measured = reading.qemu_args('stress-repeat')
                    traces = [measured[i + 1] for i, arg in enumerate(measured) if arg == '-trace']
                    self.assertEqual(['usb_msd_cmd_submit', 'usb_msd_data_in', 'usb_msd_data_out',
                                      'usb_msd_send_status', 'usb_msd_cmd_complete'], traces)
                    self.assertEqual(1, measured.count('-msg'))
                    self.assertEqual('timestamp=on', measured[measured.index('-msg') + 1])
                    self.assertEqual(1, measured.count('-D'))
                    self.assertEqual(str(root / 'msd-trace-stress-repeat.log'),
                                     measured[measured.index('-D') + 1])
                    for option in ('-trace', '-msg', '-D'):
                        self.assertNotIn(option, reading.qemu_args('install'))

    def test_ich9_ehci_places_a_full_speed_keyboard_on_a_companion_port(self):
        root = Path('plan-only')
        args = SimpleNamespace(guest='98se', leg='98se-ehci', sleg='ehci', old=True,
                               layout=None, qemu='qemu', port=9300, work=root, scratch=root,
                               settings={}, uas_root=False, cdrom=None, ich9=True)
        reading = run_stress.Reading(args, {})
        reading.disk = 'disk.qcow2'
        command = reading.qemu_args('stress')
        self.assertIn('ich9-usb-ehci1,id=xh,addr=1d.7,multifunction=on', command)
        for i in range(3):
            self.assertIn(f'ich9-usb-uhci{i+1},masterbus=xh.0,firstport={2*i},addr=1d.{i},multifunction=on',
                          command)
        self.assertIn('bus=xh.0,port=3,usb_version=1', reading.spec['KBD'][0])
        self.assertIn('bus=xh.0,port=1.2', reading.spec['S1'][0])
        self.assertIn('usb_msd_cmd_complete', command)

    def test_xp_load_capture_is_scoped_to_its_measurement_boot(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            args = SimpleNamespace(guest='xp', leg='xp-load', sleg='xhci', old=False,
                                   layout=None, qemu='qemu-system-x86_64.exe', port=9300,
                                   work=root, scratch=root, settings={}, uas_root=False, cdrom=None)
            reading = run_stress.Reading(args, {})
            reading.disk = str(root / 'disk.qcow2')
            measured = reading.qemu_args('stress')
            self.assertEqual(2, measured.count('-serial'))
            traces = [measured[i + 1] for i, arg in enumerate(measured) if arg == '-trace']
            self.assertEqual(['usb_msd_cmd_*', 'usb_msd_send_status', 'usb_msd_reset',
                              'usb_msd_maxlun', 'usb_msd_fatal_error', 'usb_xhci_port_*',
                              'usb_hub_*', 'usb_xhci_run_noop'], traces)
            self.assertEqual(1, measured.count('-D'))
            self.assertEqual(str(root / 'xp-load-trace-stress.log'), measured[measured.index('-D') + 1])
            install = reading.qemu_args('install')
            self.assertNotIn('-trace', install)
            self.assertEqual(2, install.count('-serial'))
            self.assertIn('null', install)
            args.leg = 'xp-xhci'
            self.assertEqual(1, reading.qemu_args('stress').count('-serial'))
            line = 'E0 SD XPLOAD driver_hash RDCUXHCI.SYS sha256=' + CANDIDATE
            text(root, 'serial-stress.log', line + '\nE0 SD RESULT 9 FAIL\n')
            text(root, 'xp-load-trace-stress.log', 'trace')
            payload = {'nt-x86/rdcuxhci.sys': CANDIDATE, 'nt-x86/rdcuhlpr.sys': 'b' * 64}
            capture = run_stress.xp_load_capture(root, 'stress', payload)
            self.assertEqual([line], capture['serial'])
            self.assertEqual({'rdcuxhci.sys': CANDIDATE}, capture['system_driver_sha256'])
            self.assertEqual({'rdcuxhci.sys': True, 'rdcuhlpr.sys': None}, capture['matches_candidate'])
            self.assertEqual({'xp-load-trace-stress.log': {
                'bytes': 5, 'sha256': hashlib.sha256(b'trace').hexdigest()}}, capture['files'])
            self.assertFalse(capture['export_complete'])
            text(root, 'serial-stress.log', line.replace('RDCUXHCI.SYS', 'rdcuxhci.sys') + '\n')
            lower = run_stress.xp_load_capture(root, 'stress', {'nt-x86/RDCUXHCI.SYS': 'b' * 64})
            self.assertEqual({'rdcuxhci.sys': CANDIDATE}, lower['system_driver_sha256'])
            self.assertEqual({'rdcuxhci.sys': False}, lower['matches_candidate'])
            text(root, 'serial-stress.log', line + '\nE0 SD RESULT 9 FAIL\n')
            receipt = ('XPLOAD driver_hash rdcuhlpr.sys sha256=' + 'b' * 64).encode('ascii')
            body = receipt + b'\r\n'
            header = f'\r\n--- capture receipts size={len(body)} ---\r\n'.encode('ascii')
            name = 'xp-load-capture-stress.txt'
            (root / name).write_bytes(header + body + b'XPLOAD truncated')
            partial = run_stress.xp_load_capture(root, 'stress', payload)
            self.assertEqual([receipt.decode('ascii')], partial['receipts'])
            self.assertFalse(partial['export_complete'])
            exported = header + body + b'\r\n--- XPLOAD EXPORT END ---\r\n'
            (root / name).write_bytes(exported)
            capture = run_stress.xp_load_capture(root, 'stress', payload)
            self.assertTrue(capture['export_complete'])
            self.assertEqual({'rdcuxhci.sys': True, 'rdcuhlpr.sys': True}, capture['matches_candidate'])
            self.assertEqual({'bytes': len(exported), 'sha256': hashlib.sha256(exported).hexdigest()},
                             capture['files'][name])

    def test_shake2_xp_eject_requires_two_confirmed_dialogs_in_order(self):
        first, done = frame('xp-safe-frame'), frame('shake2-eject-done')
        self.assertEqual(('safe-remove-done', ''), dialogs.identify(q, done, None, 'xp', '4'))
        with patch.object(run_stress.cdm_watch, 'ocr', return_value=[]):
            self.assertIsNone(dialogs.identify(q, done, None, 'xp', '6'))
        reading = run_stress.Reading.__new__(run_stress.Reading)
        reading.a = SimpleNamespace(guest='xp', sleg='xhci')
        reading.qmp, reading.tag, reading.shots = 9000, 'stress', '.'
        state = dict(keys='4', step=4, sent={}, dialog_frames={})
        with (patch.object(q, 'grab', side_effect=[done, first, done, done]),
              patch.object(q, 'write_png'), patch.object(reading, 'evidence') as host,
              patch.object(run_stress.keyguard, 'arm_verified'), patch.object(q, 'send_chord') as send):
            for _ in range(4):
                reading.press(state, SimpleNamespace(scratch='unused.ppm'))
        self.assertEqual(2, send.call_count)
        self.assertEqual(['safe-remove', 'safe-remove-done'],
                         [row.kwargs['name'] for row in host.call_args_list if row.args == ('dialog',)])

    def test_dialog_templates(self):
        for name, step in (('safe-remove', '4'), ('restart-confirm', '6')):
            with self.subTest(dialog=name):
                captured = frame(name + '-frame')
                bar = screens.titlebar(captured)
                self.assertTrue(dialogs.template_matches(captured, bar, name))
                self.assertEqual(name, dialogs.match_key_dialog(captured, step))
                self.assertIsNone(dialogs.match_key_dialog(captured, '6' if step == '4' else '4'))
                width = captured.w + 17
                stride = captured.w * 3
                pixels = bytes(width * 3 * 11) + b''.join(
                    bytes(51) + captured.rgb[i:i + stride] for i in range(0, len(captured.rgb), stride))
                moved = q.Screen(width, captured.h + 11, pixels)
                self.assertEqual(name, dialogs.match_key_dialog(moved, step))
                changed = bytearray(captured.rgb)
                y, x, _ = bar
                pos = ((y + 25) * captured.w + x + 20) * 3
                changed[pos] ^= 127
                unrelated = q.Screen(captured.w, captured.h, bytes(changed))
                self.assertIsNone(dialogs.match_key_dialog(unrelated, step))

    def test_xp_restart_template_replays_rc13_and_excludes_changed_dialog(self):
        captured = frame('xp-restart-confirm-frame')
        title_only = [{'text': 'RDC USB Tree', 'words': [{'rect': (2, 5, 80, 10)}]}]
        changed = bytearray(captured.rgb)
        # The focus outline may move after Shift+Tab.
        changed[(331 * captured.w + 372) * 3] ^= 127
        shifted = q.Screen(captured.w, captured.h, bytes(changed))
        changed[(339 * captured.w + 400) * 3] ^= 127
        other = q.Screen(captured.w, captured.h, bytes(changed))
        # Move only the bottom edge. The heading and both button crops still match.
        stride = captured.w * 3
        edge = 361 * stride
        taller = q.Screen(captured.w, captured.h, captured.rgb[:edge] +
                          captured.rgb[edge - stride:edge] + captured.rgb[edge:-stride])
        with patch('cdm_watch.ocr', return_value=title_only):
            self.assertEqual(('restart-confirm', ''), dialogs.identify(q, captured, None, 'xp', '6'))
            self.assertEqual(('restart-confirm', ''), dialogs.identify(q, shifted, None, 'xp', '6'))
            self.assertIsNone(dialogs.identify(q, other, None, 'xp', '6'))
            self.assertIsNone(dialogs.identify(q, taller, None, 'xp', '6'))
            self.assertIsNone(dialogs.identify(q, captured, None, 'xp', '4'))

        reading = run_stress.Reading.__new__(run_stress.Reading)
        reading.a = SimpleNamespace(guest='xp', sleg='xhci')
        reading.qmp, reading.tag, reading.shots = 9000, 'stress', '.'
        state = dict(keys='6', step=6, sent={}, dialog_frames={})
        watcher = SimpleNamespace(scratch='unused.ppm')
        verified = []

        def arm(_port, name, key, _scratch, confirm):
            live = captured if key == 'shift-tab' else shifted
            self.assertTrue(confirm(live))
            self.assertFalse(confirm(other))
            verified.append((name, key))

        with (patch.object(q, 'grab', side_effect=[captured, shifted]),
              patch('cdm_watch.ocr', return_value=title_only),
              patch.object(q, 'write_png'), patch.object(reading, 'evidence'),
              patch.object(run_stress.keyguard, 'arm_verified', side_effect=arm),
              patch.object(q, 'send_chord') as send, patch.object(run_stress.time, 'sleep')):
            reading.press(state, watcher)
        self.assertEqual(verified, [('restart-confirm', 'shift-tab'), ('restart-confirm', 'ret')])
        self.assertEqual(send.call_args_list, [call(9000, 'shift-tab'), call(9000, 'ret')])

    def test_restart_regrabs_after_shift_tab(self):
        reading = run_stress.Reading.__new__(run_stress.Reading)
        reading.a = SimpleNamespace(old=True, guest='98se', sleg='xhci')
        reading.qmp, reading.tag, reading.shots = 9000, 'stress', '.'
        state = dict(keys='6', step=6, sent={}, dialog_frames={})
        restart, other = frame('restart-confirm-frame'), frame('safe-remove-frame')
        watcher = SimpleNamespace(scratch='unused.ppm')
        with (patch.object(q, 'grab', side_effect=[restart, other]),
              patch.object(dialogs, 'identify', side_effect=[('restart-confirm', ''), None]),
              patch.object(q, 'write_png'), patch.object(reading, 'evidence'),
              patch.object(run_stress.keyguard, 'arm_verified'),
              patch.object(q, 'send_chord') as send):
            reading.press(state, watcher)
        send.assert_called_once_with(9000, 'shift-tab')

    def test_98se_template_miss_keeps_evidence_without_ocr_or_key(self):
        captured = frame('safe-remove-frame')
        reading = run_stress.Reading.__new__(run_stress.Reading)
        reading.a = SimpleNamespace(guest='98se', sleg='xhci')
        reading.qmp, reading.tag = 9000, 'stress'
        state = dict(keys='4', step=4, sent={}, dialog_frames={})
        with tempfile.TemporaryDirectory() as directory:
            reading.shots = directory
            with (patch.object(q, 'grab', return_value=captured),
                  patch.object(dialogs, 'safe_remove_matches', return_value=False),
                  patch.object(run_stress.cdm_watch, 'ocr') as ocr,
                  patch.object(reading, 'evidence') as host,
                  patch.object(q, 'send_chord') as send):
                reading.press(state, SimpleNamespace(scratch='unused.ppm'))
            ocr.assert_not_called()
            send.assert_not_called()
            self.assertEqual({}, state['sent'])
            self.assertEqual([('dialog-unmatched',), ('keys-no-dialog',)],
                             [entry.args for entry in host.call_args_list])
            for entry in host.call_args_list:
                self.assertTrue((Path(directory) / Path(entry.kwargs['screenshot']).name).is_file())

    def test_match_is_saved_even_when_already_answered(self):
        captured = frame('restart-confirm-frame')
        for system in ('98se', 'xp'):
            with self.subTest(system=system), tempfile.TemporaryDirectory() as directory:
                reading = run_stress.Reading.__new__(run_stress.Reading)
                reading.a = SimpleNamespace(guest=system, sleg='xhci')
                reading.qmp, reading.tag, reading.shots = 9000, 'stress', directory
                state = dict(keys='6', step=6, sent={'restart-confirm': 'answered'}, dialog_frames={})
                with (patch.object(q, 'grab', return_value=captured),
                      patch.object(dialogs, 'identify', return_value=('restart-confirm', '')),
                      patch.object(reading, 'evidence') as host,
                      patch.object(q, 'send_chord') as send):
                    reading.press(state, SimpleNamespace(scratch='unused.ppm'))
                send.assert_not_called()
                self.assertEqual(('dialog-match',), host.call_args.args)
                self.assertEqual('restart-confirm', host.call_args.kwargs['name'])
                self.assertTrue((Path(directory) / Path(host.call_args.kwargs['screenshot']).name).is_file())

    def test_unmatched_dialogs_are_capped_per_step(self):
        reading = run_stress.Reading.__new__(run_stress.Reading)
        reading.a = SimpleNamespace(guest='98se', old=True, sleg='xhci')
        reading.qmp, reading.tag, reading.shots = 9000, 'stress', '.'
        state = {}
        watcher = SimpleNamespace(scratch='unused.ppm', walk=None)
        frames = [q.Screen(1, 1, bytes([i, 0, 0])) for i in range(24)]
        with (patch.object(reading, 'cd_drive'), patch.object(q, 'write_png') as save,
              patch.object(dialogs, 'identify', return_value=None) as identify,
              patch.object(reading, 'evidence') as host):
            reading.handle('E0 SD STEP 4 BEGIN safe-remove', state, watcher)
            reading.handle('E0 SD ASK KEYS 4', state, watcher)
            for screen in frames:
                reading.read_dialog(state, watcher, screen)
            reading.read_dialog(state, watcher, frames[0])
            self.assertEqual(20, save.call_count)
            identify.return_value = ('safe-remove', '')
            reading.read_dialog(state, watcher, frames[-1])
            self.assertEqual(21, save.call_count)
            reading.handle('E0 SD STEP 4 END', state, watcher)
            host.assert_called_with('dialog-unmatched-skipped', step=4, count=4)
            identify.return_value = None
            reading.handle('E0 SD STEP 6 BEGIN restart-controller', state, watcher)
            reading.handle('E0 SD ASK KEYS 6', state, watcher)
            reading.read_dialog(state, watcher, frames[0])
            self.assertEqual(22, save.call_count)
            self.assertEqual(1, sum(call.args == ('dialog-unmatched-skipped',) for call in host.call_args_list))

    def test_keys_wake_only_black_text_screens(self):
        reading = run_stress.Reading.__new__(run_stress.Reading)
        reading.a = SimpleNamespace(guest='98se', sleg='xhci')
        reading.qmp = 9000
        watcher = SimpleNamespace(scratch='unused.ppm')
        state = dict(keys='8-eject-UAS', step=8, sent={}, dialog_frames={},
                     unmatched_dialogs=run_stress.UNMATCHED_DIALOG_LIMIT)
        black = q.Screen(720, 400, bytes(720 * 400 * 3))
        blue = frame('shake2-disk-write')
        graphical = q.Screen(640, 480, bytes(640 * 480 * 3))
        self.assertTrue(screens.blue_message(blue))

        with (patch.object(q, 'grab', side_effect=[blue, graphical, black, graphical, black, black, black]) as grab,
              patch.object(q, 'hmp') as hmp, patch.object(run_stress.time, 'sleep') as sleep,
              patch.object(run_stress.time, 'monotonic') as now,
              patch.object(dialogs, 'identify', return_value=None) as identify,
              patch.object(reading, 'keep_keys_wait') as wait,
              patch.object(reading, 'evidence') as host,
              patch.object(keyguard, 'arm_verified') as arm, patch.object(q, 'send_chord') as send):
            for at, attempts, grabs in ((0, 0, 1), (0, 0, 2), (0, 1, 4), (19.9, 1, 5), (20, 2, 7)):
                now.return_value = at
                reading.press(state, watcher)
                self.assertEqual(attempts, hmp.call_count)
                self.assertEqual(grabs, grab.call_count)
        self.assertEqual([call(9000, 'mouse_move 5 5')] * 2, hmp.call_args_list)
        self.assertEqual([call(3)] * 2, sleep.call_args_list)
        self.assertEqual([graphical] * 2, [entry.args[1] for entry in identify.call_args_list])
        wait.assert_called_with(state, black, text_mode=True)
        self.assertEqual([call('screen-wake', step=8, command='8-eject-UAS', w=720, h=400, count=count)
                          for count in (1, 2)], host.call_args_list)
        arm.assert_not_called()
        send.assert_not_called()

    def test_keys_wait_throttles_unmatched_and_text_mode_screens(self):
        reading = run_stress.Reading.__new__(run_stress.Reading)
        reading.a = SimpleNamespace(guest='98se', sleg='xhci')
        reading.qmp, reading.tag = 9000, 'stress'
        watcher = SimpleNamespace(scratch='unused.ppm')
        state = dict(keys='8-eject-UAS', step=8, sent={}, dialog_frames={},
                     unmatched_dialogs=run_stress.UNMATCHED_DIALOG_LIMIT)
        graphical = q.Screen(640, 480, bytes(640 * 480 * 3))
        text_mode = q.Screen(720, 400, bytes(720 * 400 * 3 - 1) + b'\xff')
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            reading.shots = root / 'screens'
            reading.shots.mkdir()
            reading.receipts = root / 'host-evidence.jsonl'
            with (patch.object(q, 'grab', side_effect=[graphical, text_mode, text_mode, graphical, graphical, None]),
                  patch.object(dialogs, 'identify', return_value=None) as identify,
                  patch.object(run_stress.time, 'monotonic', side_effect=[0, 59, 60, 119, 120]),
                  patch.object(keyguard, 'arm_verified') as arm, patch.object(q, 'send_chord') as send):
                for _ in range(6):
                    reading.press(state, watcher)
            arm.assert_not_called()
            send.assert_not_called()
            self.assertEqual({}, state['sent'])
            self.assertEqual([graphical] * 3, [entry.args[1] for entry in identify.call_args_list])
            expected = []
            for index, screen in enumerate((graphical, text_mode, graphical), 1):
                shot = f'screens/keys-wait-8-stress-{index}.png'
                expected.append(dict(event='keys-no-dialog', boot='stress', step=8, command='8-eject-UAS',
                                     w=screen.w, h=screen.h, text_mode=screen is text_mode, screenshot=shot))
                saved = read_png((root / shot).read_bytes(), q.Screen)
                self.assertEqual(screen.digest(), saved.digest())
            self.assertEqual(expected, judge.rows(reading.receipts))
            self.assertEqual(3, len(list(reading.shots.glob('*.png'))))

    def test_treeleg_diagnostics_are_forwarded_to_host_evidence(self):
        reading = run_stress.Reading.__new__(run_stress.Reading)
        reading.tag = 'stress'
        marker = 'E0 TREE DIALOG RIG restart SetForegroundWindow returned FALSE for RDC USB Tree'
        with tempfile.TemporaryDirectory() as directory:
            reading.receipts = Path(directory) / 'host-evidence.jsonl'
            with patch.object(reading, 'cd_drive'):
                reading.handle(marker, dict(step=None), None)
            self.assertEqual([dict(event='tree-dialog-rig', boot='stress', step=6, line=marker)],
                             judge.rows(reading.receipts))
        source = (HERE / 'guest' / 'treeleg.c').read_text()
        self.assertIn(r'C:\\E0\\SDM.TXT', source)
        self.assertNotIn('SDD.TXT', source)

    def test_ocr_is_preflighted_before_guest_starts(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            text(root, 'site.json', json.dumps(dict(bases=directory, qemu_qhub2='unused.exe')))
            args = SimpleNamespace(leg='98se-xhci', stage=root, work=root / 'run', machine='remote-tcg',
                                   port=9000, dry_run=False)
            with (patch.object(run_stress, 'options', return_value=args),
                  patch.object(run_stress.cdm_watch, 'run_ocr',
                               side_effect=RuntimeError('OCR en-US missing')) as probe,
                  patch.object(run_stress.Reading, 'setup') as setup):
                self.assertEqual(4, run_stress.main())
                probe.assert_called_once_with('-Probe')
                setup.assert_not_called()
            report = run_stress.read_json(args.work / 'result.json')
            self.assertIn('OCR en-US missing', report['rig_error'])
            decision = judge.judge_leg(LEGS[args.leg], args.work, CANDIDATE, None)
            self.assertEqual('INCOMPLETE', decision['verdict'])
            self.assertIn('rig error:', decision['reason'])

    def test_restart_ensures_missing_disks_without_replugging_present_ones(self):
        reading = run_stress.Reading.__new__(run_stress.Reading)
        reading.plugged = {'UAS'}
        with patch.object(reading, 'cd_drive'), patch.object(reading, 'add') as add:
            reading.handle('E0 SD ASK ENSURE UAS', {}, None)
            reading.handle('E0 SD ASK ENSURE S2', {}, None)
        add.assert_called_once_with('S2')

    def test_unplug_receipt_records_the_request_index(self):
        reading = run_stress.Reading.__new__(run_stress.Reading)
        reading.plugged = {'S1'}
        reading.spec = run_stress.devices('xhci')
        reading.qmp = 9000
        with (patch.object(reading, 'cd_drive'), patch.object(reading, 'hmp'),
              patch.object(q, 'hmp', return_value=''),
              patch.object(reading, 'evidence') as evidence):
            reading.handle('E0 SD ASK UNPLUG S1', {}, None, serial_index=53)
        evidence.assert_called_once_with('unplug', device='S1', serial_index=53)

    def test_keyguard_cases(self):
        command = [sys.executable, '-B', '-I', str(HERE / 'keyguard_cases.py')]
        proc = subprocess.run(command, text=True, capture_output=True, timeout=90)
        self.assertEqual(0, proc.returncode, proc.stdout + proc.stderr)
        self.assertIn('KEYGUARD SELFTEST PASS (0 failures)', proc.stdout)
        print(proc.stdout.splitlines()[-1])

    def test_keyguard_refuses_missing_rechecks_and_win_r_over_a_dialog(self):
        guard = run_stress.keyguard
        with patch.object(guard, '_q', q), patch.object(guard, '_stop_page', None):
            for key, scratch, check, screen in (
                    ('ret', None, lambda _: True, object()),
                    ('ret', 'unused.ppm', None, object()),
                    ('ret', 'unused.ppm', lambda _: True, None),
                    ('meta_l-r', 'unused.ppm', lambda _: True, object())):
                with self.subTest(key=key, scratch=scratch, check=check, screen=screen):
                    send = Mock()
                    guard.arm_verified(9200, 'Run', key, scratch, check)
                    with patch.object(q, 'grab', return_value=screen), self.assertRaises(guard.Unconfirmed):
                        guard._guarded(send, 'send_chord')(9200, key)
                    send.assert_not_called()
            for target, key, check, reason in (
                    ('Run', 'ret', None, 'no live target check'),
                    ('Run', 'meta_l-r', lambda _: True, r'Win\+R requires a shell check'),
                    ('<shell>', 'ret', lambda _: True, r'shell check only authorizes Win\+R')):
                with self.subTest(target=target, key=key):
                    guard.arm_verified(9200, target, key, 'unused.ppm', check)
                    count = len(guard._log)
                    with self.assertRaisesRegex(guard.Unconfirmed, reason):
                        guard._guard(9200, key)
                    self.assertEqual(count + 1, len(guard._log))
                    self.assertEqual('REFUSED', guard._log[-1][-1])
            send = Mock()
            guard.arm_verified(9200, 'Run', 'ret', 'unused.ppm', lambda _: True)
            with patch.object(q, 'grab', side_effect=OSError('missing screen')), self.assertRaises(guard.Unconfirmed):
                guard._guarded(send, 'send_chord')(9200, 'ret')
            send.assert_not_called()

    def test_9x_wide_shell_still_checks_for_modal_dialog(self):
        guard = run_stress.keyguard
        screen = SimpleNamespace(w=1024)
        screens = SimpleNamespace(dialog98=Mock(return_value='insert-disk'),
                                  blue_message=Mock(return_value=False),
                                  fnh_navy=Mock(return_value=0), xp_logo=Mock(return_value=False))
        with patch.object(guard, '_screens', screens), patch.object(guard, 'text_mode', return_value=False):
            self.assertFalse(guard._shell_ready(screen, None))

    def test_missing_or_malformed_host_receipts_are_incomplete(self):
        for body in (None, '{bad json', '{"boot":"stress"}'):
            with self.subTest(body=body), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                emit(root, dict(leg='xp-ehci'))
                if body is None:
                    (root / 'host-evidence.jsonl').unlink()
                else:
                    with (root / 'host-evidence.jsonl').open('a', encoding='ascii') as file:
                        file.write(body + '\n')
                outcome = judge.judge_leg(LEGS['xp-ehci'], root, CANDIDATE, None)
                self.assertEqual('INCOMPLETE', outcome['verdict'])
                self.assertIn('host evidence', outcome['reason'])

    def test_helper_failure_marker_cannot_be_hidden_by_completion(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            emit(root, dict(leg='xp-ehci'))
            path = root / 'serial-stress.log'
            with path.open('a', encoding='ascii') as file:
                file.write('E0 SD HELPER worker exit 2\n')
            outcome = judge.judge_leg(LEGS['xp-ehci'], root, CANDIDATE, None)
            self.assertEqual('INCOMPLETE', outcome['verdict'])
            self.assertIn('worker exit 2', outcome['reason'])

    def test_dialog_observer_persistent_screen_error_is_rig(self):
        from guarded import UNCONFIRMED_LOOKS, Watcher
        watcher = Watcher(9100, 'qwerty', 'xp', '.', lambda _: None)
        with patch.object(q, 'grab', side_effect=OSError('screen unavailable')):
            for _ in range(UNCONFIRMED_LOOKS - 1):
                watcher.look()
            with self.assertRaises(run_stress.keyguard.Unconfirmed):
                watcher.look()

    def test_last_stop_look_records_screen_error_while_guest_is_live(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            reading = runner(root)
            with patch.object(q, 'grab', side_effect=OSError('screen unavailable')):
                reading.last_look(None, 'unused.ppm', Proc(), 'stress')
            event, = judge.rows(reading.receipts)
            self.assertEqual('stop-observer-error', event['event'])
            self.assertEqual('stress', event['boot'])
            self.assertIn('screen unavailable', event['error'])
            with (patch.object(reading, 'xp_stop', side_effect=OSError('screen unavailable')),
                  patch.object(reading, 'evidence', side_effect=OSError('disk full')),
                  self.assertRaisesRegex(RuntimeError, 'screen unavailable.*disk full')):
                reading.last_look(None, 'unused.ppm', Proc(), 'stress')

    def test_stock_hash_pins_reject_unknown_names_and_compare_current_base(self):
        legs = [{'bases': ['xp.qcow2']}, {'bases': ['98.qcow2']}]
        args = SimpleNamespace(base='xp.qcow2', cdrom=None,
                               settings={'base_sha256': {'XP.QCOW2': CANDIDATE, '98.qcow2': 'b' * 64}})
        probes = {'base_sha256': CANDIDATE}
        run_stress.verify_base_hashes(args, legs, probes)
        with self.assertRaisesRegex(ValueError, 'failed its site hash check'):
            run_stress.verify_base_hashes(args, legs, {'base_sha256': 'b' * 64})
        args.settings['base_sha256']['typo.qcow2'] = CANDIDATE
        with self.assertRaisesRegex(ValueError, 'Unknown stock base or ISO hash pin'):
            run_stress.verify_base_hashes(args, legs, probes)

    def test_shared_site_pins_use_basenames_from_both_suites(self):
        # The Shake5 remote site pins both 98 SE images and the setup CD.
        pins = {'w98se-nonusb.qcow2': 'a' * 64, 'win98-clean.qcow2': 'b' * 64,
                'win98se-4.10.2222.iso': 'c' * 64}
        args = SimpleNamespace(base='C:/remote-usage/bases/w98se-nonusb.qcow2',
                               cdrom='C:/remote-usage/bases/win98se-4.10.2222.iso',
                               settings={'isos': {'98se': 'win98se-4.10.2222.iso'},
                                         'base_sha256': pins})
        legs = json.loads((HERE / 'suite.json').read_text(encoding='ascii'))['legs']
        probes = {'base_sha256': 'a' * 64, 'cdrom_sha256': 'c' * 64}
        run_stress.verify_base_hashes(args, legs, probes)
        with self.assertRaisesRegex(ValueError, 'failed its site hash check'):
            run_stress.verify_base_hashes(args, legs, dict(probes, cdrom_sha256='d' * 64))
        pins['C:/remote-usage/bases/w98se-nonusb.qcow2'] = pins.pop('w98se-nonusb.qcow2')
        with self.assertRaisesRegex(ValueError, 'Unknown stock base or ISO hash pin'):
            run_stress.verify_base_hashes(args, legs, probes)

    def test_setup_requires_this_attempts_completion_and_helper_receipt(self):
        from setup_guest import HELPER_RECEIPT, SetupGuest
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            log = root / 'serial-setup.log'
            text(root, log.name, HELPER_RECEIPT + '\nE0 SETUP OK nt\n')
            runner = SetupGuest()
            runner.dir = runner.shots = directory
            runner.qmp, runner.layout = 9100, 'qwerty'
            runner.a = SimpleNamespace(guest='xp')
            runner.p, runner.result = {'family': 'nt'}, {'steps': {}}
            runner.start = lambda _: Proc()
            runner.wait_desktop = runner.shot = runner.note = Mock()
            runner.wait_off = Mock(return_value=True)

            def run_box(command):
                if command.startswith('D:'):
                    receipt = 'E0 SETUP FAIL nt\n'
                elif command.startswith('E:'):
                    receipt = HELPER_RECEIPT + '\nE0 SETUP OK nt\n'
                else:
                    return
                with log.open('a', encoding='ascii') as file:
                    file.write(receipt)

            runner.run_box = Mock(side_effect=run_box)
            with (patch('setup_guest.Watcher'), patch.object(q, 'stop_qemu'),
                  patch.object(run_stress.keyguard, 'recover_xp_setup')):
                runner.setup_boot()
            self.assertEqual(['D:', 'E:', 'sh'], [call.args[0][:2] for call in runner.run_box.call_args_list])

    def test_tree_report_with_missing_log_is_unread(self):
        lines = ['E0 TREE BEGIN capture', 'E0 TREE RETURN 0 300',
                 'E0 TREE END', 'E0 LOG-MISSING tree-report']
        self.assertIsNone(judge.tree(lines, 'capture', False))
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            leg = emit(root, dict(leg='xp-ehci'))
            log = root / 'serial-stress.log'
            good = log.read_text()
            start = good.index('E0 LOG-BEGIN tree-report')
            end = good.index('\n', good.index('E0 LOG-END tree-report', start)) + 1
            for report in ('', 'E0 LOG-MISSING tree-report C:\\E0\\HUBTREE.TXT\n'):
                incomplete = '\n'.join(line for line in (good[:start] + report + good[end:]).splitlines()
                                       if not line.startswith('E0 TREE FILE ') or 'HUBTREE.TXT' not in line)
                text(root, log.name, incomplete + '\n')
                outcome = judge.judge_leg(leg, root, CANDIDATE, None)
                self.assertEqual('INCOMPLETE', outcome['verdict'], outcome)
                self.assertIsNone(outcome['checks']['tree-report'])
            text(root, log.name, good[:end] + 'E0 LOG-MISSING tree-report C:\\E0\\HUBTREE.TXT\n' + good[end:])
            self.assertEqual('INCOMPLETE', judge.judge_leg(leg, root, CANDIDATE, None)['verdict'])

    def test_quick_save_timeout_requires_action_in_the_pending_invocation(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            leg = emit(root, dict(leg='98se-ehci', openStep=5))
            path = root / 'serial-stress.log'
            before = path.read_text().split('E0 TREE BEGIN quick\n')[0]
            host = root / 'host-evidence.jsonl'
            with host.open('a', encoding='ascii') as file:
                file.write(json.dumps(dict(event='tree-timeout', boot='stress', mode='quick',
                                           screenshot='screens/receipt.png')) + '\n')
            tl = 'E0 SD TL quick\n'
            begin = 'E0 TREE BEGIN quick\n'
            action = 'E0 TREE ACTION Quick save hotkey handler\n'
            for pending, acted in ((tl, False), (tl + begin, False),
                                   (tl + begin + action, True), (tl + begin + action + tl, False)):
                with self.subTest(pending=pending):
                    text(root, path.name, before + pending)
                    self.assertEqual('quick', judge.pending_tree((before + pending).splitlines()))
                    outcome = judge.judge_leg(leg, root, CANDIDATE, None)
                    self.assertEqual('FAIL' if acted else 'INCOMPLETE', outcome['verdict'], outcome)
                    self.assertIs(outcome['checks']['tree-quicksave'], False if acted else None)
                    if not acted:
                        self.assertIn('TREELEG helper/launch', outcome['reason'])

    def test_open_restart_explicit_eject_failure_fails(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            leg = LEGS['xp-xhci']
            emit(root, dict(leg=leg['id'], openStep=6))
            path = root / 'serial-stress.log'
            lines = path.read_text().replace('E0 SD RESULT 6 PASS sample',
                                             'E0 SD RESULT 6 FAIL safe removal did not complete for S1')
            text(root, path.name, lines)
            outcome = judge.judge_leg(leg, root, CANDIDATE, None)
            self.assertEqual('FAIL', outcome['verdict'])
            self.assertIs(outcome['checks']['restart-controller'], False)

    def test_wizard_cancellation_distinguishes_rig_errors(self):
        import guarded
        watcher = guarded.Watcher(9100, 'qwerty', 'xp', '.', lambda _: None, any_size_logo=True)
        with (patch.object(q, 'grab', side_effect=OSError('screen unavailable')),
              patch.object(guarded.screens, 'xp_fnh_no_driver', return_value=True),
              self.assertRaisesRegex(run_stress.keyguard.Unconfirmed, 'no-driver dialog')):
            watcher.cancel_xp_fnh_no_driver(object())
        with (patch.object(q, 'grab', return_value=object()),
              patch.object(guarded.screens, 'xp_logo_triangle', return_value=False),
              patch.object(guarded.screens, 'xp_fnh_no_driver', return_value=False),
              patch.object(guarded.screens, 'fnh_navy', return_value=20) as navy):
            with self.assertRaisesRegex(run_stress.keyguard.Unconfirmed, 'still open'):
                watcher.cancel_fnh(tries=0)
            navy.return_value = 0
            self.assertEqual('no wizard open (0 cancelled)', watcher.cancel_fnh(tries=0))

    def test_escape_insert_disk_requires_its_own_caption(self):
        import guarded
        watcher = guarded.Watcher(9100, 'qwerty', '9x', '.', lambda _: None)
        frame = q.Screen(1, 1, b'\0\0\0')
        with (patch.object(q, 'grab', return_value=frame), patch.object(q, 'send_chord') as send,
              patch.object(guarded.screens, 'dialog98', return_value='insert-disk'),
              patch.object(watcher, 'confirm', return_value='Insert Disk') as confirm,
              patch.object(watcher, 'keep'), patch.object(guarded.time, 'sleep')):
            self.assertTrue(watcher.escape98())
        confirm.assert_called_once_with('Insert Disk', '9x wizard: Escape')
        send.assert_called_once_with(9100, 'esc')

    def test_escape_captions(self):
        import guarded
        watcher = guarded.Watcher(9100, 'qwerty', '9x', '.', lambda _: None)
        for kind, caption, expect in (
                ('wizard', 'Add New Hardware Wizard', True),
                ('box', 'Insert Disk', True),
                ('box', 'System Settings Change', False),
                ('insert-disk', 'New Hardware Found', False)):
            frame = q.Screen(1, 1, b'\0\0\0')
            with (self.subTest(kind=kind, caption=caption), patch.object(q, 'grab', return_value=frame),
                  patch.object(q, 'send_chord') as send, patch.object(watcher, 'keep'),
                  patch.object(watcher, 'unconfirmed'), patch.object(run_stress.keyguard, '_armed', {}),
                  patch.object(guarded.screens, 'dialog98', return_value=kind),
                  patch.object(run_stress.keyguard, '_wait_window',
                               side_effect=lambda port, scratch, titles, *args: caption if caption in titles else None),
                  patch.object(guarded.time, 'sleep')):
                self.assertIs(watcher.escape98(), expect)
                self.assertEqual(int(expect), send.call_count)

    def test_failed_wizard_screen_reads_are_rig_evidence(self):
        import guarded
        for action in ('escape98', 'cancel_fnh'):
            watcher = guarded.Watcher(9100, 'qwerty', '9x', '.', lambda _: None)
            with (self.subTest(action=action), patch.object(q, 'grab', side_effect=OSError('screen unavailable')),
                  patch.object(q, 'send_chord') as send, patch.object(guarded.time, 'sleep'),
                  self.assertRaisesRegex(run_stress.keyguard.Unconfirmed, 'could not read the screen')):
                if action == 'escape98':
                    for _ in range(guarded.UNCONFIRMED_LOOKS):
                        watcher.escape98()
                else:
                    watcher.cancel_fnh(tries=1)
            send.assert_not_called()

    def test_uas_speed_retries(self):
        reading = run_stress.Reading.__new__(run_stress.Reading)
        reading.qmp = 9000
        reading.a = SimpleNamespace(sleg='xhci')
        reading.spec = run_stress.devices('xhci')
        reading.plugged = set()
        with (patch.object(reading, 'hmp') as hmp, patch.object(reading, 'evidence') as host,
              patch.object(run_stress.time, 'sleep'),
              patch.object(q, 'hmp', side_effect=['', 'Port 1.3, Speed 12 Mb/s, ID: uas',
                                                  'Port 1.3, Speed 5000 Mb/s, ID: uas'])):
            reading.add('UAS')
        self.assertEqual('qom-set /machine/peripheral/uas attached true', hmp.call_args.args[0])
        self.assertIn('Speed 5000', host.call_args.kwargs['line'])
        self.assertIn('UAS', reading.plugged)


STOP_TEXT = '*** STOP: 0x0000000A (0x0000000C,0x00000002,0x00000000,0x80505662)'
STOP_PARAMETERS = ['0x0000000C', '0x00000002', '0x00000000', '0x80505662']
STOP_Y = 306
INBOX_LINE = r'E0 SD CONTROLLER INBOX usbehci PCI\VEN_8086&DEV_24CD&SUBSYS_11001AF4&REV_10\3&13C0B0C5&0&20'


def no_ocr(_crop):
    raise AssertionError('OCR was not expected')


def stop_frame():
    """The shake3 xp-ehci stop page, cut from screens/stress-w012-unconfirmed-fnh.png."""
    return frame('xp-stop-w012')


def edited(screen, x0, y0, x1, y1, colour=(0, 0, 0x80)):
    pixels = bytearray(screen.rgb)
    for y in range(y0, y1):
        for x in range(x0, x1):
            pixels[(y * screen.w + x) * 3:(y * screen.w + x) * 3 + 3] = bytes(colour)
    return q.Screen(screen.w, screen.h, bytes(pixels))


def recoded(screen, source_col, target_col=19):
    """The stop page with one STOP line cell replaced by another cell's glyph."""
    pixels = bytearray(screen.rgb)
    for row in range(14):
        src = ((STOP_Y + row) * screen.w + source_col * 8) * 3
        dst = ((STOP_Y + row) * screen.w + target_col * 8) * 3
        pixels[dst:dst + 24] = pixels[src:src + 24]
    return q.Screen(screen.w, screen.h, bytes(pixels))


def pagedump(code=0xA, params=(0xC, 2, 0, 0x80505662), size=0x3000, required=None, kind=1):
    """A synthetic x86 dump: DUMP_HEADER32 with its type and required size."""
    head = bytearray(0x1000)
    head[:8] = b'PAGEDUMP'
    struct.pack_into('<5I', head, 0x28, code, *params)
    struct.pack_into('<I', head, 0xF88, kind)
    struct.pack_into('<Q', head, 0xFA0, size if required is None else required)
    return bytes(head) + bytes(max(0, size - 0x1000))


def collected(root, files):
    """Write dump files as the runner collects them and return their crash_dump record."""
    record = dict(files={}, paths=list(crashdump.DUMP_PATHS), seven_zip_exit=0)
    for name, data in files.items():
        path = root / 'crash-dump' / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        record['files'][name] = dict(source=name, size=len(data), sha256=hashlib.sha256(data).hexdigest(),
                                     header=crashdump.header(path))
    return record


def log(name, body):
    return [f'E0 LOG-BEGIN {name}', *body, f'E0 LOG-END {name}']


def reg(*pairs):
    return [f'    {name}\t{kind}\t{value}' for name, kind, value in pairs]


CRASH_BOOT = log('crash-control-boot', [
    '', '! REG.EXE VERSION 3.0', '', r'HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Control\CrashControl',
    *reg(('AutoReboot', 'REG_DWORD', '0x0'), ('CrashDumpEnabled', 'REG_DWORD', '0x1')),
    r' Directory of C:\ ', '', '01-Dec-26  12:06 PM     1,610,612,736 pagefile.sys',
    '               1 File(s)  1,610,612,736 bytes']) + [
    'E0 DUMP INVENTORY MEMORY.DMP absent', 'E0 DUMP INVENTORY Minidump absent']
VERIFY_BOOT = log('verifier-boot', ['Level: 000000BB', 'RaiseIrqls: 0', 'Verified drivers:', '',
                                    'Name: rdcuehci.sys, loads: 1, unloads: 0'])
VERIFY_INSTALL = log('verifier', reg(('VerifyDrivers', 'REG_SZ', 'rdcuehci.sys rdcuxhci.sys'),
                                     ('VerifyDriverLevel', 'REG_DWORD', '0xbb')))
INSTALLS = {'xp-ehci': ['ehci-havedisk 0'], 'xp-ehci-dump': ['ehci-havedisk 0', 'crash-control 0'],
            'xp-ehci-verifier': ['ehci-havedisk 0', 'crash-control 0', 'verifier 0'],
            'xp-ehci-inbox': ['crash-control 0']}


def dump_leg(root, lid, stop=None, lines=None, install=None, boot=None, verify=None, ram='1024'):
    """A complete stress transcript, with its receipts, for an XP EHCI leg."""
    emit(root, dict(leg='xp-ehci'))
    leg = LEGS[lid]
    serial = (root / 'serial-stress.log').read_text().splitlines()
    if boot is None:
        boot = (CRASH_BOOT if leg.get('crash_dump') else []) + (VERIFY_BOOT if leg.get('variant') == 'verifier' else [])
    if leg.get('variant') == 'inbox':
        serial[0] = INBOX_LINE
    serial = boot + serial
    text(root, 'serial-stress.log', '\n'.join(serial) + '\n')
    if lines:
        body = (root / 'serial-stress.log').read_text()
        for old, new in lines:
            body = body.replace(old, new)
        text(root, 'serial-stress.log', body)
    receipt = (FIXTURES / 'serial-install.txt').read_text()
    receipt += ''.join(f'E0 EXIT {line}\n' for line in (INSTALLS[lid] if install is None else install))
    if leg.get('variant') == 'verifier':
        receipt += '\n'.join(VERIFY_INSTALL if verify is None else verify) + '\n'
    text(root, 'serial-install.log', receipt)
    text(root, 'cmdline-stress.txt', f'qemu-system-x86_64.exe -name stress-{lid} -smp 1 -m {ram} -vga std')
    result = json.loads((root / 'result.json').read_text())
    result.update(leg=lid, checks=dict.fromkeys(leg['required_checks'], True))
    if stop is not None:
        rows = judge.rows(root / 'host-evidence.jsonl')
        names = []
        for index, screen in enumerate(stop['frames']):
            q.write_png(root / f'screens/xp-stop-{index}.png', screen)
            names.append(f'screens/xp-stop-{index}.png')
        if stop.get('event', True):
            row = dict(event='xp-stop', boot=stop.get('boot', 'stress'), step=4,
                       screenshots=stop.get('shown', names), captures=stop.get('captures', names),
                       message='Windows XP bugcheck STOP 0x0000000A', stop=stop.get('stop'))
            rows.append(row)
        if stop.get('done', True):
            q.write_png(root / 'screens/xp-stop-dump.png', stop_frame())
            rows.append(dict(event='xp-stop-dump', boot='stress', complete=True, screenshot='screens/xp-stop-dump.png'))
        text(root, 'host-evidence.jsonl', ''.join(json.dumps(row) + '\n' for row in rows))
        if 'dump' in stop:
            dump = stop['dump']
            result['steps'] = dict(crash_dump=dump if 'error' in dump else collected(root, dump))
        if stop.get('event', True):
            result['checks']['no-bugcheck'] = False
    text(root, 'result.json', json.dumps(result))
    return leg


def verdict(leg, root):
    outcome = judge.judge_leg(leg, root, CANDIDATE, None)
    return outcome['verdict'], outcome['reason']


def keyguard_png(name):
    return read_png(base64.b64decode((FIXTURES / 'keyguard' / (name + '.b64')).read_bytes()), q.Screen)


class Clock:
    """A monotonic clock that only sleeps move."""
    def __init__(self):
        self.t = 1000.0

    def now(self):
        return self.t

    def sleep(self, seconds):
        self.t += max(seconds, 0.01)


def scripted_reader(serial, clock):
    """Feed the real FIX3 dispatcher complete, timestamped guest receipts."""
    seen = 0

    def drain():
        nonlocal seen
        now = clock.now()
        lines = serial(clock) if callable(serial) else serial
        receipts = [(now, line) for line in lines[seen:]]
        seen = len(lines)
        return receipts, now

    return patch.object(run_stress, 'Reader', return_value=SimpleNamespace(
        start=lambda: None, close=lambda: None, drain=drain))


class Proc:
    def __init__(self, exit_at=None, clock=None):
        self.exit_at, self.clock = exit_at, clock

    def poll(self):
        return 0 if self.exit_at is not None and self.clock.t >= self.exit_at else None


def runner(root, lid='xp-ehci-dump', tag='stress'):
    """A Reading with only the state the stop observer and capture loop use."""
    reading = run_stress.Reading.__new__(run_stress.Reading)
    reading.root, reading.qmp, reading.tag = root, 9000, tag
    reading.dir, reading.shots, reading.medium = str(root), str(root / 'screens'), str(root / 'medium')
    reading.receipts = root / 'host-evidence.jsonl'
    leg = LEGS[lid]
    reading.a = SimpleNamespace(guest='xp', old=False, sleg='ehci', leg=lid, leg_row=leg,
                                crash_dump=leg.get('crash_dump'), variant=leg.get('variant'))
    reading.bugcheck = reading.blue = None
    reading.stop_index = 0
    reading.result = dict(flakes=[], steps={})
    reading.note = lambda *_: None
    reading.plugged = set()
    (root / 'screens').mkdir(parents=True, exist_ok=True)
    return reading


DESKTOP = q.Screen(1024, 768, bytes(1024 * 768 * 3))


class Screens:
    """Grab replies: a queue, then the last one again; an exception instance is raised."""
    def __init__(self, *frames):
        self.frames = list(frames)

    def __call__(self, _port, _path, *, deadline=None):
        item = self.frames.pop(0) if len(self.frames) > 1 else self.frames[0]
        if isinstance(item, Exception):
            raise item
        return item


class XpDumpTests(unittest.TestCase):
    def test_release_plan_requires_all_three_load_legs(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            candidate = root / "candidate"
            candidate.mkdir()
            (candidate / "SETUP.EXE").write_bytes(b"fixture")
            out = root / "plan"
            command = [sys.executable, "-B", "-I", str(HERE / "gate.py"), "plan",
                       "--candidate", str(candidate)]
            result = subprocess.run([*command, "--out", str(out)],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            plan = json.loads((out / "plan.json").read_text(encoding="utf-8"))
            self.assertIsNone(plan["previous"])
            self.assertEqual(plan["legs"], [leg for leg in LEGS.values() if not leg.get("explicit_only")])
            self.assertEqual([leg["id"] for leg in plan["legs"] if leg["required"]],
                             ["98se-xhci", "98se-ehci", "98se-load", "98se-load-clean", "xp-xhci", "xp-ehci", "xp-load"])
            pair = root / 'pair'
            result = subprocess.run([*command, '--out', str(pair), '--legs', '98se-load,98se-load-clean'],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            planned = json.loads((pair / 'plan.json').read_text())['legs']
            self.assertEqual(planned, [LEGS['98se-load'], LEGS['98se-load-clean']])
            self.assertEqual([leg['required'] for leg in planned], [True, True])

    def test_suite_declares_three_optional_xp_ehci_variants(self):
        for lid, variant in (('xp-ehci-dump', 'dump'), ('xp-ehci-verifier', 'verifier'),
                             ('xp-ehci-inbox', 'inbox')):
            leg = LEGS[lid]
            self.assertFalse(leg['required'])
            self.assertEqual([lid], leg['args'])
            self.assertEqual((variant, 'complete', 'local'), (leg['variant'], leg['crash_dump'], leg['machine']))
            self.assertEqual(['no-bugcheck', 'no-freeze', 'clean-shutdown'], leg['required_checks'][-3:])
            self.assertGreater(leg['max_minutes'], LEGS['xp-ehci']['max_minutes'])
        self.assertNotIn('tree-report', LEGS['xp-ehci-inbox']['required_checks'])
        self.assertNotIn('no-bugcheck', LEGS['xp-ehci']['required_checks'])

    def test_w012_stop_page_is_read_without_ocr(self):
        stop = stop_frame()
        self.assertEqual('Windows XP bugcheck STOP 0x0000000A', dialogs.xp_bugcheck(stop))
        self.assertTrue(dialogs.xp_dump_complete(stop))
        found = dialogs.xp_stop_parameters(stop, no_ocr)
        self.assertEqual(dict(cells=STOP_TEXT, code='0x0000000A', parameters=STOP_PARAMETERS), found)
        for name in ('xp-safe-frame', 'shake2-eject-done', 'safe-remove-frame', 'shake2-disk-write'):
            self.assertIsNone(dialogs.xp_bugcheck(frame(name)), name)
            self.assertFalse(dialogs.xp_dump_complete(frame(name)), name)
        # The heading and the STOP prefix must both match exactly.
        self.assertIsNone(dialogs.xp_bugcheck(edited(stop, 10, 14, 11, 15, (255, 255, 255))))
        self.assertIsNone(dialogs.xp_bugcheck(edited(stop, 0, 306, 96, 320)))
        # A dump still in progress is not complete.
        progress = edited(stop, 0, 362, 640, 378)
        self.assertEqual('Windows XP bugcheck STOP 0x0000000A', dialogs.xp_bugcheck(progress))
        self.assertFalse(dialogs.xp_dump_complete(progress))

    def test_second_real_stop_capture_reads_the_same_stop_line(self):
        # relgates-xpdump-r1 screens/xp-stop-0.png: the same STOP, dump still being written.
        progress, done = frame('xp-stop-r1-progress'), stop_frame()
        self.assertEqual('Windows XP bugcheck STOP 0x0000000A', dialogs.xp_bugcheck(progress))
        self.assertFalse(dialogs.xp_dump_complete(progress))
        self.assertEqual(dict(cells=STOP_TEXT, code='0x0000000A', parameters=STOP_PARAMETERS),
                         dialogs.xp_stop_parameters(progress, no_ocr))
        # The STOP line identity ignores the dump progress below it.
        self.assertIsNotNone(dialogs.xp_stop_identity(progress))
        self.assertEqual(dialogs.xp_stop_identity(progress), dialogs.xp_stop_identity(done))
        self.assertNotEqual(dialogs.xp_stop_identity(done), dialogs.xp_stop_identity(recoded(done, 31)))
        # A STOP line still being drawn has no identity.
        self.assertIsNone(dialogs.xp_stop_identity(edited(done, 84, 306, 640, 320)))
        self.assertTrue(dialogs.xp_blue_screen(progress))

    def test_digits_without_a_glyph_come_only_from_ocr(self):
        stop = stop_frame()
        # Column 64 holds the last digit of parameter 4; damage its glyph.
        unknown = edited(stop, 64 * 8, 306, 64 * 8 + 1, 307, (255, 255, 255))
        reads = []

        def ocr(text):
            def read(crop):
                reads.append((crop.w, crop.h))
                return [dict(text=text)]
            return read

        found = dialogs.xp_stop_parameters(unknown, ocr('STOP: OXOOOOOOOA. COXOOOOOOOC, OX00000002 , '
                                                         'OXOOOOOOOO, OXB0505667)'))
        self.assertEqual(STOP_PARAMETERS[:3] + ['0x80505667'], found['parameters'])
        self.assertEqual([39], found['ocr_digits'])
        self.assertEqual([(1920, 42)], reads)
        # A recognised digit that has its own glyph cannot fill the gap.
        found = dialogs.xp_stop_parameters(unknown, ocr('STOP: 0x0000000A (0x0000000C,0x00000002,'
                                                         '0x00000000,0x80505662)'))
        self.assertNotIn('parameters', found)
        self.assertEqual('?', found['cells'][64])
        self.assertIsNone(dialogs.parse_stop_text(found['cells'], 'unreadable'))
        # A non-digit in a digit cell is not this layout.
        letter = bytearray(stop.rgb)
        for row in range(14):
            src = ((306 + row) * stop.w + 3 * 8) * 3
            dst = ((306 + row) * stop.w + 13 * 8) * 3
            letter[dst:dst + 24] = letter[src:src + 24]
        self.assertEqual(dict(cells=None), dialogs.xp_stop_parameters(
            q.Screen(stop.w, stop.h, bytes(letter)), no_ocr))

    def test_driver_line_below_stop_is_recognised(self):
        stop = stop_frame()
        pixels = bytearray(stop.rgb)
        for col in range(3):
            for row in range(14):
                src = ((306 + row) * stop.w) * 3
                dst = ((320 + row) * stop.w + col * 8) * 3
                pixels[dst:dst + 24] = pixels[src:src + 24]
        named = q.Screen(stop.w, stop.h, bytes(pixels))
        found = dialogs.xp_stop_parameters(named, lambda crop: [dict(text='*** rdcuehci.sys - Address')])
        self.assertEqual('*** rdcuehci.sys - Address', found['module_text'])
        self.assertEqual(STOP_PARAMETERS, found['parameters'])

    # --- the runner's stop observer (P1-1, P1-2, P2-1)

    def test_runner_keeps_stop_frames_and_waits_for_the_dump(self):
        stop = stop_frame()
        progress = frame('xp-stop-r1-progress')
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            reading = runner(root)
            proc = SimpleNamespace(poll=lambda: None)
            with (patch.object(q, 'grab', side_effect=[progress, progress, progress, stop]),
                  patch.object(run_stress.time, 'sleep'), patch.object(q, 'send_chord') as send,
                  patch.object(run_stress.cdm_watch, 'ocr', side_effect=AssertionError('no OCR'))):
                self.assertTrue(reading.xp_stop(4, 'unused.ppm', proc))
            send.assert_not_called()
            rows = judge.rows(reading.receipts)
            self.assertEqual(['xp-stop', 'xp-stop-dump'], [row['event'] for row in rows])
            self.assertEqual(STOP_PARAMETERS, rows[0]['stop']['parameters'])
            self.assertEqual(('complete', True), (rows[1]['ended'], rows[1]['complete']))
            self.assertTrue(reading.bugcheck['dump_screen']['complete'])
            self.assertEqual('Windows XP bugcheck STOP 0x0000000A', judge.xp_stop(root, 'stress', rows))
            # The wait is bounded when the dump never completes.
            reading.receipts.unlink()
            with (patch.object(q, 'grab', return_value=progress), patch.object(run_stress, 'DUMP_LIMIT', 0),
                  patch.object(run_stress.time, 'sleep')):
                self.assertTrue(reading.xp_stop(4, 'unused.ppm', proc))
            bounded = judge.rows(reading.receipts)[1]
            self.assertEqual((False, None, 'deadline'), (bounded['complete'], bounded['screenshot'], bounded['ended']))
            # A desktop is not a stop page.
            reading.bugcheck = None
            with patch.object(q, 'grab', return_value=frame('xp-safe-frame')):
                self.assertFalse(reading.xp_stop(4, 'unused.ppm', proc))
            self.assertIsNone(reading.bugcheck)

    def test_runner_keeps_looking_when_stop_captures_differ(self):
        stop = stop_frame()
        # The STOP line is still being drawn: the code cells are blank.
        half = edited(stop, 84, 306, 640, 320)
        self.assertEqual('Windows XP bugcheck', dialogs.xp_bugcheck(half))
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            reading = runner(root)
            proc = SimpleNamespace(poll=lambda: None)
            with (patch.object(q, 'grab', side_effect=[stop, half, stop, stop, stop]),
                  patch.object(run_stress.time, 'sleep'), patch.object(q, 'send_chord') as send):
                self.assertTrue(reading.xp_stop(4, 'unused.ppm', proc))
            send.assert_not_called()
            rows = judge.rows(reading.receipts)
            self.assertEqual(['xp-stop', 'xp-stop-dump'], [row['event'] for row in rows])
            self.assertTrue(rows[0]['confirmed'])
            self.assertEqual(['screens/xp-stop-2.png', 'screens/xp-stop-3.png'], rows[0]['screenshots'])
            self.assertEqual([f'screens/xp-stop-{i}.png' for i in range(4)], rows[0]['captures'])
            self.assertEqual(STOP_PARAMETERS, rows[0]['stop']['parameters'])
            self.assertEqual('Windows XP bugcheck STOP 0x0000000A', judge.xp_stop(root, 'stress', rows))
            # Captures that never agree still keep the stop and wait for the dump.
            reading = runner(root)
            reading.receipts.unlink()
            frames = [stop, half] * 6 + [stop]
            with (patch.object(q, 'grab', side_effect=frames), patch.object(run_stress.time, 'sleep') as sleep):
                self.assertTrue(reading.xp_stop(4, 'unused.ppm', proc))
            self.assertEqual(run_stress.STOP_TRIES - 1, sleep.call_count)
            rows = judge.rows(reading.receipts)
            self.assertEqual(['xp-stop', 'xp-stop-dump'], [row['event'] for row in rows])
            self.assertFalse(rows[0]['confirmed'])
            self.assertFalse(reading.bugcheck['confirmed'])
            self.assertTrue(reading.bugcheck['dump_screen']['complete'])
            self.assertEqual(run_stress.STOP_TRIES, len(rows[0]['screenshots']))
            self.assertIsNone(judge.xp_stop(root, 'stress', rows))

    def test_a_failed_grab_or_miss_does_not_end_confirmation_or_the_dump_wait(self):
        stop, progress = stop_frame(), frame('xp-stop-r1-progress')
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            reading = runner(root)
            proc = SimpleNamespace(poll=lambda: None)
            grabs = [progress, q.QmpError('screendump failed'), progress, progress,
                     OSError('no screen'), DESKTOP, progress, stop]
            with patch.object(q, 'grab', side_effect=grabs), patch.object(run_stress.time, 'sleep'):
                self.assertTrue(reading.xp_stop(4, 'unused.ppm', proc))
            stop_row, dump_row = judge.rows(reading.receipts)
            # The failed read used slot 1, so slots 2 and 3 are the consecutive pair.
            self.assertEqual([*['screens/xp-stop-0.png'], None, 'screens/xp-stop-1.png', 'screens/xp-stop-2.png'],
                             stop_row['captures'])
            self.assertEqual(['screens/xp-stop-1.png', 'screens/xp-stop-2.png'], stop_row['screenshots'])
            self.assertTrue(stop_row['confirmed'])
            self.assertEqual('Windows XP bugcheck STOP 0x0000000A', judge.xp_stop(root, 'stress', [stop_row]))
            # A read error and a frame without the stop page are counted; the wait goes on to completion.
            self.assertEqual((True, 'complete', 1, 1), (dump_row['complete'], dump_row['ended'],
                                                        dump_row['read_errors'], dump_row['misses']))
            self.assertTrue(dialogs.xp_dump_complete(read_png((root / dump_row['screenshot']).read_bytes(), q.Screen)))
            # QEMU's exit ends the wait, keeping the last stop page seen.
            clock = Clock()
            with (patch.object(q, 'grab', side_effect=[progress, DESKTOP, progress]),
                  patch.object(run_stress.time, 'monotonic', clock.now),
                  patch.object(run_stress.time, 'sleep', clock.sleep)):
                record = reading.await_dump('unused.ppm', Proc(exit_at=clock.t + 12, clock=clock))
            self.assertEqual(('exit', False, 'screens/xp-stop-dump.png'),
                             (record['ended'], record['complete'], record['screenshot']))

    def test_failed_evidence_writes_still_keep_the_overlay_and_wait_for_the_dump(self):
        stop = stop_frame()
        real_write = q.write_png
        for failing in (0, 1):
            with self.subTest(failed_write=failing), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                reading = runner(root)
                reading.disk = str(root / 'disk.qcow2')
                calls = []

                def write(path, screen):
                    calls.append(path)
                    if len(calls) - 1 == failing:
                        raise OSError('disk full')
                    real_write(path, screen)

                with (patch.object(q, 'grab', return_value=stop), patch.object(q, 'write_png', side_effect=write),
                      patch.object(run_stress.time, 'sleep')):
                    self.assertTrue(reading.xp_stop(4, 'unused.ppm', SimpleNamespace(poll=lambda: None)))
                self.assertIsNotNone(reading.bugcheck)
                self.assertIn('disk full', ' '.join(reading.bugcheck['errors']))
                self.assertTrue(reading.bugcheck['dump_screen']['complete'])
                # The latch keeps the run folder; nothing is deleted.
                keep = root / 'keep'
                keep.mkdir()
                args = SimpleNamespace(scratch=keep, crash_dump='complete', seven_zip=None, kd=None, settings={})
                result = dict(steps={})
                run_stress.release(reading, args, root / 'run', result, str(keep))
                self.assertTrue(keep.is_dir())
                self.assertEqual(str(keep), result['steps']['kept_overlay']['folder'])

    def test_setup_boot_stop_is_observed_before_any_key(self):
        with tempfile.TemporaryDirectory() as directory:
            reading = runner(Path(directory), tag='setup')
            reading.p = dict(family='nt')
            clock = Clock()
            with (patch.object(reading, 'start', return_value=Proc()),
                  patch.object(reading, 'run_box') as send,
                  patch.object(q, 'grab', return_value=stop_frame()),
                  patch.object(q, 'stop_qemu') as halt,
                  patch.object(run_stress.time, 'monotonic', clock.now),
                  patch.object(run_stress.time, 'sleep', clock.sleep)):
                with self.assertRaisesRegex(RuntimeError, 'stop page during setup'):
                    reading.setup()
            send.assert_not_called()
            halt.assert_called_once()
            self.assertEqual(('setup', 'setup', True), (reading.bugcheck['boot'], reading.bugcheck['phase'],
                                                        reading.bugcheck['confirmed']))

    def test_install_boot_stop_is_observed_and_kept(self):
        stop = stop_frame()
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory) / 'run'
            reading = runner(root, tag='setup')
            (root / 'medium').mkdir()
            clock = Clock()

            def start(tag):
                reading.tag = tag
                return Proc()

            watcher = SimpleNamespace(scratch='unused.ppm', look=lambda: False, prefix='')
            with (patch.object(reading, 'start', side_effect=start), patch.object(reading, 'watcher',
                                                                                return_value=watcher),
                  patch.object(q, 'serial_lines', return_value=['E0 BOOT nt']),
                  patch.object(q, 'grab', return_value=stop), patch.object(q, 'stop_qemu') as halt,
                  patch.object(run_stress.time, 'monotonic', clock.now),
                  patch.object(run_stress.time, 'sleep', clock.sleep)):
                with self.assertRaisesRegex(RuntimeError, 'stop page during the install boot'):
                    reading.install()
            halt.assert_called_once()
            self.assertEqual(('install', 'install', True), (reading.bugcheck['boot'], reading.bugcheck['phase'],
                                                            reading.bugcheck['confirmed']))
            rows = judge.rows(reading.receipts)
            self.assertEqual(['install', 'install'], [row['boot'] for row in rows])
            # The judge reads that stop, but without the install receipt it is no product verdict.
            evidence = Path(directory) / 'evidence'
            evidence.mkdir()
            leg = dump_leg(evidence, 'xp-ehci-dump', install=[])
            for path in (root / 'screens').glob('xp-stop-*.png'):
                shutil.copyfile(path, evidence / 'screens' / path.name)
            rows = judge.rows(evidence / 'host-evidence.jsonl') + rows
            text(evidence, 'host-evidence.jsonl', ''.join(json.dumps(row) + '\n' for row in rows))
            state, reason = verdict(leg, evidence)
            self.assertEqual('INCOMPLETE', state)
            self.assertTrue(reason.startswith(judge.STOP_UNATTESTED + ': STOP 0x0000000A'), reason)
            self.assertIn('missing install receipt', reason)

    def capture(self, root, serial, at_timeout=None, exit_at=None, add=None):
        """Run the capture loop on a fake guest; return (result, reading)."""
        reading = runner(root)
        clock = Clock()
        screens = {'now': DESKTOP}

        def shot(_name):
            if at_timeout is not None:
                screens['now'] = at_timeout
            return screens['now']

        watcher = SimpleNamespace(scratch='unused.ppm', look=lambda: False, restart_requested=False, n=0)

        def grab(_port, _path):
            return screens['now']
        patches = [patch.object(reading, 'start', return_value=Proc(exit_at, clock)),
                   patch.object(reading, 'watcher', return_value=watcher),
                   patch.object(reading, 'shot', side_effect=shot), patch.object(reading, 'samples', return_value=''),
                   scripted_reader(serial, clock), patch.object(run_stress, 'ShutdownEvents'),
                   patch.object(q, 'grab', side_effect=grab),
                   patch.object(q, 'stop_qemu'), patch.object(run_stress.time, 'monotonic', clock.now),
                   patch.object(run_stress.time, 'sleep', clock.sleep)]
        if add is not None:
            patches.append(patch.object(reading, 'add', side_effect=add))
        for item in patches:
            item.start()
        try:
            return reading.capture('stress'), reading
        finally:
            for item in reversed(patches):
                item.stop()

    def test_stop_after_poweroff_is_observed_until_qemu_exits(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            reading = runner(root)
            clock = Clock()
            seen = Screens(DESKTOP, DESKTOP, stop_frame())
            with (patch.object(q, 'grab', side_effect=seen), patch.object(run_stress.time, 'monotonic', clock.now),
                  patch.object(run_stress.time, 'sleep', clock.sleep)):
                self.assertTrue(reading.shutdown(Proc(), 4))
            self.assertEqual('stress-shutdown', reading.bugcheck['phase'])
            self.assertTrue(reading.bugcheck['confirmed'])
            # A guest that does switch off is a clean shutdown, after the same looks.
            reading = runner(root / 'off')
            with (patch.object(q, 'grab', return_value=DESKTOP), patch.object(run_stress.time, 'monotonic', clock.now),
                  patch.object(run_stress.time, 'sleep', clock.sleep)):
                self.assertFalse(reading.shutdown(Proc(exit_at=clock.t + 20, clock=clock), 4))
            self.assertIsNone(reading.bugcheck)
            self.assertEqual([('shutdown', 'guest', 0)], [(row['event'], row['mode'], row['exit'])
                                                          for row in judge.rows(reading.receipts)])

    def test_poweroff_capture_with_a_stop_returns_the_stop(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / 'loop').mkdir()
            reading = runner(root / 'loop')
            clock = Clock()
            serial = ['E0 SD GO', 'E0 SD ALLDONE', 'E0 POWEROFF']
            watcher = SimpleNamespace(scratch='unused.ppm', look=lambda: False, restart_requested=False, n=0)
            with (patch.object(reading, 'start', return_value=Proc()),
                  patch.object(reading, 'watcher', return_value=watcher),
                  scripted_reader(serial, clock), patch.object(run_stress, 'ShutdownEvents'),
                  patch.object(q, 'grab', side_effect=Screens(DESKTOP, DESKTOP, stop_frame())),
                  patch.object(q, 'stop_qemu'), patch.object(run_stress.time, 'monotonic', clock.now),
                  patch.object(run_stress.time, 'sleep', clock.sleep)):
                self.assertFalse(reading.capture('stress'))
            self.assertEqual('stress-shutdown', reading.bugcheck['phase'])
            self.assertNotIn('shutdown', [row['event'] for row in judge.rows(reading.receipts)])

    def test_stop_on_the_terminal_timeout_or_heartbeat_frame(self):
        stop = stop_frame()
        hb = ['E0 SD START leg ehci steps 4 cycles 6', 'E0 SD STEP 4 BEGIN safe-remove']
        for name, heartbeat in (('step-timeout', True), ('freeze-0', False)):
            with self.subTest(frame=name), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)

                def serial(clock):
                    return hb + ['E0 SD HB'] * (int((clock.t - 1000) / 5) if heartbeat else 0)

                with patch.dict(run_stress.STEP_LIMITS, {4: 45}):
                    result, reading = self.capture(root, serial, at_timeout=stop)
                self.assertFalse(result)
                self.assertTrue(reading.bugcheck['confirmed'])
                self.assertEqual(4, reading.bugcheck['step'])
                self.assertTrue(reading.bugcheck['dump_screen']['complete'])
                self.assertNotIn('stall_forensics', reading.result)

    def test_teardown_looks_for_a_stop_after_a_rig_error(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            reading = runner(root)
            clock = Clock()
            serial = ['E0 SD GO', 'E0 SD STEP 1 BEGIN hotplug', 'E0 SD ASK PLUG S1']
            watcher = SimpleNamespace(scratch='unused.ppm', look=lambda: False, restart_requested=False, n=0)
            with (patch.object(reading, 'start', return_value=Proc()),
                  patch.object(reading, 'watcher', return_value=watcher),
                  patch.object(reading, 'add', side_effect=RuntimeError('S1 did not attach')),
                  scripted_reader(serial, clock), patch.object(run_stress, 'ShutdownEvents'),
                  patch.object(q, 'grab', return_value=stop_frame()), patch.object(q, 'stop_qemu') as halt,
                  patch.object(run_stress.time, 'monotonic', clock.now),
                  patch.object(run_stress.time, 'sleep', clock.sleep)):
                with self.assertRaisesRegex(RuntimeError, 'S1 did not attach'):
                    reading.capture('stress')
            halt.assert_called_once()
            self.assertEqual('stress-teardown', reading.bugcheck['phase'])
            self.assertTrue(reading.bugcheck['confirmed'])

    def test_plain_xp_ehci_stop_keeps_the_overlay_and_fails(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            reading = runner(root, 'xp-ehci')
            reading.disk = str(root / 'keep' / 'disk.qcow2')
            with patch.object(q, 'grab', return_value=stop_frame()), patch.object(run_stress.time, 'sleep'):
                self.assertTrue(reading.xp_stop(4, 'unused.ppm', SimpleNamespace(poll=lambda: None)))
            self.assertNotIn('dump_screen', reading.bugcheck)
            keep = root / 'keep'
            keep.mkdir()
            result = dict(steps={})
            args = SimpleNamespace(scratch=keep, crash_dump=None, seven_zip=None, kd=None, settings={})
            run_stress.release(reading, args, root / 'run', result, str(keep))
            self.assertTrue(keep.is_dir())
            self.assertNotIn('crash_dump', result['steps'])
            # Without a stop the disk alone stays, and without a disk the run folder goes.
            reading.bugcheck = None
            disk = keep / 'disk.qcow2'
            disk.write_bytes(b'disk')
            (keep / 'uas.qcow2').write_bytes(b'stick')
            (keep / 'package').mkdir()
            (keep / 'package' / 'SETUP.EXE').write_bytes(b'setup')
            run_stress.release(reading, args, root / 'run', result, str(keep))
            self.assertEqual([disk], list(keep.iterdir()))
            self.assertEqual([str(disk)], result['steps']['kept_disks'])
            # The disk of a first try stays although the retry's was never made, and a file in use stops nothing.
            reading.disk = str(keep / 'disk-retry.qcow2')
            (keep / 'uas.qcow2').write_bytes(b'stick')
            result = dict(steps={})
            with patch.object(Path, 'unlink', side_effect=PermissionError('in use')):
                run_stress.release(reading, args, root / 'run', result, str(keep))
            self.assertEqual([str(disk)], result['steps']['kept_disks'])
            self.assertEqual(['uas.qcow2: PermissionError'], result['steps']['not_deleted'])
            disk.unlink()
            run_stress.release(reading, args, root / 'run', result, str(keep))
            self.assertFalse(keep.exists())
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            leg = dump_leg(root, 'xp-ehci', dict(frames=[stop_frame(), stop_frame()], done=False))
            self.assertEqual(('FAIL', 'BUGCHECK: Windows XP bugcheck STOP 0x0000000A'), verdict(leg, root))

    # --- input path (P2-2)

    def guarded(self, grabs):
        """The keyguard on the real input path, with a recording sender."""
        sent = []
        saved = (keyguard._q, keyguard._screens, dict(keyguard.REFS), keyguard._stop_page)
        keyguard._q, keyguard._screens = q, screens
        keyguard.REFS.clear()
        keyguard.REFS.update(titlerefs.REFS)
        keyguard.REFS.update(keyguard.XP_SETUP_TITLE_REFS)
        keyguard.watch_stops(dialogs.xp_stop_or_blue)

        def restore():
            keyguard._q, keyguard._screens = saved[0], saved[1]
            keyguard.REFS.clear()
            keyguard.REFS.update(saved[2])
            keyguard.watch_stops(saved[3])

        self.addCleanup(restore)
        chord = keyguard._guarded(lambda port, key, *a, **k: sent.append(key), 'send_chord')
        typed = keyguard._guarded(lambda port, text, *a, **k: sent.append(text), 'send_text')
        return sent, [patch.object(q, 'send_chord', chord), patch.object(q, 'send_text', typed),
                      patch.object(q, 'grab', side_effect=grabs), patch.object(q, 'hmp', return_value='')]

    def test_a_stop_between_the_dialog_match_and_the_key_withholds_it(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            reading = runner(root)
            dialog, stop = frame('xp-safe-frame'), stop_frame()
            sent, patches = self.guarded(Screens(dialog, stop))
            state = dict(keys='4', step=4, sent={}, dialog_frames={})
            for item in patches + [patch.object(dialogs, 'identify', return_value=('safe-remove', ''))]:
                item.start()
                self.addCleanup(item.stop)
            with self.assertRaises(keyguard.StopSeen) as seen:
                reading.press(state, SimpleNamespace(scratch=str(root / 'w.ppm')))
            self.assertEqual([], sent)
            self.assertEqual('Windows XP bugcheck STOP 0x0000000A', dialogs.xp_bugcheck(seen.exception.screen))
            # The same dialog still on the screen at the send boundary lets the key through.
            q.grab.side_effect = Screens(dialog, dialog)
            reading.press(dict(keys='4', step=4, sent={}, dialog_frames={}), SimpleNamespace(scratch='w.ppm'))
            self.assertEqual(['ret'], sent)
            # A different active window at the boundary refuses it.
            sent.clear()
            q.grab.side_effect = Screens(dialog, DESKTOP)
            dialogs.identify.side_effect = [('safe-remove', ''), None]
            with self.assertRaisesRegex(keyguard.Unconfirmed, 'no longer holds the focus'):
                reading.press(dict(keys='4', step=4, sent={}, dialog_frames={}), SimpleNamespace(scratch='w.ppm'))
            self.assertEqual([], sent)

    def test_capture_feeds_a_withheld_key_stop_to_the_observer(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            dialog, stop = frame('xp-safe-frame'), stop_frame()
            # The stop look and the press both see the dialog; the send boundary sees the stop.
            sent, patches = self.guarded(Screens(dialog, dialog, stop))
            for item in patches + [patch.object(dialogs, 'identify', return_value=('safe-remove', ''))]:
                item.start()
                self.addCleanup(item.stop)
            reading = runner(root)
            clock = Clock()
            serial = ['E0 SD GO', 'E0 SD STEP 4 BEGIN safe-remove', 'E0 SD ASK KEYS 4']
            watcher = SimpleNamespace(scratch=str(root / 'w.ppm'), look=lambda: False, restart_requested=False, n=0)
            with (patch.object(reading, 'start', return_value=Proc()),
                  patch.object(reading, 'watcher', return_value=watcher),
                  scripted_reader(serial, clock), patch.object(run_stress, 'ShutdownEvents'), patch.object(q, 'stop_qemu'),
                  patch.object(run_stress.time, 'monotonic', clock.now),
                  patch.object(run_stress.time, 'sleep', clock.sleep)):
                self.assertFalse(reading.capture('stress'))
            self.assertEqual([], sent)
            self.assertTrue(reading.bugcheck['confirmed'])
            self.assertEqual('screens/xp-stop-0.png', reading.bugcheck['captures'][0])

    def test_run_box_input_stops_when_focus_or_screen_changes(self):
        run, desktop = keyguard_png('xp-run.png'), keyguard_png('xp-desktop.png')
        autocomplete = keyguard_png('xp-run-autocomplete.png')
        text_sent = 'Dev'
        for late_name in ('xp-desktop.png', 'xp-run-unavailable.png', 'xp-run-cannot-find-e.png', 'stop'):
            late = stop_frame() if late_name == 'stop' else keyguard_png(late_name)
            error = 'stop page' if late_name == 'stop' else 'no longer holds the focus'
            with self.subTest(late=late_name), tempfile.TemporaryDirectory() as directory:
                typed = []

                def grab(_port, _path):
                    if not typed:
                        return desktop if not grab.opened else run
                    return autocomplete if len(typed) == 1 else late
                grab.opened = False
                sent, patches = self.guarded(grab)

                def chord(port, key, *a, **k):
                    grab.opened = grab.opened or key == 'meta_l-r'
                    sent.append(key)
                chord_guarded = keyguard._guarded(chord, 'send_chord')
                text_guarded = keyguard._guarded(lambda port, c, *a, **k: typed.append(c), 'send_text')
                patches[0] = patch.object(q, 'send_chord', chord_guarded)
                patches[1] = patch.object(q, 'send_text', text_guarded)
                box = setup_guest.SetupGuest()
                box.qmp, box.dir, box.layout = 9000, directory, 'qwerty'
                box.a = SimpleNamespace(guest='xp')
                box.note, box.shot = (lambda text: None), (lambda name: None)
                with patches[0], patches[1], patches[2], patches[3], patch.object(setup_guest.time, 'sleep'), \
                        patch.object(keyguard.time, 'sleep'):
                    with self.assertRaisesRegex(keyguard.Unconfirmed, error):
                        box.run_box(text_sent)
                self.assertEqual(['meta_l-r'], sent)
                self.assertEqual(list('De'), typed)

    # --- judge (P2-3, P2-4, P2-5, P2-6)

    def test_judge_reads_an_unconfirmed_stop_as_incomplete_with_its_dump(self):
        stop = stop_frame()
        half = edited(stop, 84, 306, 640, 320)
        dump = {crashdump.PAGEFILE_DUMP: pagedump()}
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            leg = dump_leg(root, 'xp-ehci-dump', dict(frames=[stop, half, stop, half], dump=dump))
            outcome = judge.judge_leg(leg, root, CANDIDATE, None)
            self.assertEqual('INCOMPLETE', outcome['verdict'])
            self.assertEqual(judge.STOP_UNCONFIRMED + '; dump MEMORY-PAGEFILE.DMP', outcome['reason'])
            self.assertIsNone(outcome['checks']['no-bugcheck'])
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            # Even when a later check failed, the unread stop leaves the run incomplete.
            leg = dump_leg(root, 'xp-ehci-dump', dict(frames=[stop, half, stop, half], dump=dump),
                           lines=[('E0 SD CONTROLLER MATCH rdcuehci', 'E0 SD CONTROLLER NONE')])
            state, reason = verdict(leg, root)
            self.assertEqual('INCOMPLETE', state)
            self.assertTrue(reason.startswith(judge.STOP_UNCONFIRMED), reason)

    def test_judge_fails_a_confirmed_stop_with_its_parameters(self):
        stop = stop_frame()
        dump = {crashdump.PAGEFILE_DUMP: pagedump()}
        parsed = dict(code='0x0000000A', parameters=STOP_PARAMETERS)
        header = 'STOP 0x0000000A (0x0000000C, 0x00000002, 0x00000000, 0x80505662) from the MEMORY-PAGEFILE.DMP header'
        for lid in ('xp-ehci-dump', 'xp-ehci-verifier', 'xp-ehci-inbox'):
            with self.subTest(leg=lid), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                self.assertEqual('PASS', verdict(dump_leg(root, lid), root)[0])
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            leg = dump_leg(root, 'xp-ehci-dump', dict(frames=[stop, stop], stop=parsed, dump=dump))
            outcome = judge.judge_leg(leg, root, CANDIDATE, None)
            self.assertIs(outcome['checks']['no-bugcheck'], False)
            self.assertEqual(('FAIL', f'BUGCHECK: {header}; dump MEMORY-PAGEFILE.DMP'),
                             (outcome['verdict'], outcome['reason']))
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            disagree = dict(code='0x000000D1', parameters=STOP_PARAMETERS)
            leg = dump_leg(root, 'xp-ehci-dump', dict(frames=[stop, stop], stop=disagree, dump=dict(error='x')))
            self.assertEqual(('FAIL', 'BUGCHECK: Windows XP bugcheck STOP 0x0000000A; no crash dump retrieved'),
                             verdict(leg, root))

    def test_confirmed_stop_wins_over_a_stall_receipt(self):
        stop = stop_frame()
        for confirmed in (True, False):
            with self.subTest(confirmed=confirmed), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                leg = dump_leg(root, 'xp-ehci-dump', dict(frames=[stop, stop] if confirmed else [stop],
                                                         event=confirmed))
                receipt = dict(event='helper-stall-recovered', boot='stress', step=1,
                               cycle=2, classification='FREEZE', duration_s=118)
                with (root / 'host-evidence.jsonl').open('a', encoding='ascii') as log:
                    log.write(json.dumps(receipt) + '\n')
                state, reason = verdict(leg, root)
                self.assertEqual('FAIL' if confirmed else 'INCOMPLETE', state)
                self.assertTrue(reason.startswith('BUGCHECK:' if confirmed else judge.STOP_UNCONFIRMED), reason)

    def test_stop_claim_mutations(self):
        stop = stop_frame()
        parsed = dict(code='0x0000000A', parameters=STOP_PARAMETERS)
        names = ['screens/xp-stop-0.png', 'screens/xp-stop-1.png']
        cases = (
            ('confirmed', dict(frames=[stop, stop], stop=parsed), 'FAIL'),
            ('duplicate file', dict(frames=[stop], shown=[names[0], names[0]], captures=[names[0], names[0]]),
             'INCOMPLETE'),
            ('slots not consecutive', dict(frames=[stop, stop, stop], shown=[names[0], 'screens/xp-stop-2.png'],
                                           captures=[names[0], names[1], 'screens/xp-stop-2.png']), 'INCOMPLETE'),
            ('different non-0xA codes', dict(frames=[recoded(stop, 31), recoded(stop, 42)]), 'INCOMPLETE'),
            ('different unnamed codes', dict(frames=[edited(recoded(stop, source), 18 * 8, 306, 18 * 8 + 1, 307,
                                                            (255, 255, 255)) for source in (31, 42)]), 'INCOMPLETE'),
            ('STOP line still drawn', dict(frames=[edited(stop, 84, 306, 640, 320)] * 2), 'INCOMPLETE'),
            ('stop frames without the event', dict(frames=[stop, stop], event=False), 'INCOMPLETE'),
            ('single legacy frame', None, 'INCOMPLETE'),
        )
        for name, stop_case, expected in cases:
            with self.subTest(case=name), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                leg = dump_leg(root, 'xp-ehci-dump', stop_case)
                if stop_case is None:
                    q.write_png(root / 'screens' / 'stress-w008-unconfirmed-fnh.png', stop)
                state, reason = verdict(leg, root)
                self.assertEqual(expected, state, reason)
                if expected == 'INCOMPLETE':
                    self.assertTrue(reason.startswith(judge.STOP_UNCONFIRMED), reason)
        # Each recoded page names its own code.
        self.assertEqual(('Windows XP bugcheck STOP 0x0000000C', 'Windows XP bugcheck STOP 0x00000002'),
                         (dialogs.xp_bugcheck(recoded(stop, 31)), dialogs.xp_bugcheck(recoded(stop, 42))))
        # Two pages whose codes are still unnamed compare by their STOP line, not their message.
        blind = [edited(recoded(stop, source), 18 * 8, 306, 18 * 8 + 1, 307, (255, 255, 255)) for source in (31, 42)]
        self.assertEqual(dialogs.xp_bugcheck(blind[0]), dialogs.xp_bugcheck(blind[1]))
        self.assertNotEqual(dialogs.xp_stop_identity(blind[0]), dialogs.xp_stop_identity(blind[1]))
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            leg = dump_leg(root, 'xp-ehci-dump', dict(frames=[recoded(stop, 31)] * 2))
            self.assertEqual(('FAIL', 'BUGCHECK: Windows XP bugcheck STOP 0x0000000C'), verdict(leg, root))
        # The code is named only from glyphs: a digit without one leaves it unnamed.
        unknown = edited(stop, 19 * 8, 306, 19 * 8 + 1, 307, (255, 255, 255))
        self.assertEqual('Windows XP bugcheck', dialogs.xp_bugcheck(unknown))
        # A real second capture (r1, dump in progress) pairs with w012 across the dump progress.
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            leg = dump_leg(root, 'xp-ehci-dump', dict(frames=[frame('xp-stop-r1-progress'), stop]))
            self.assertEqual(('FAIL', 'BUGCHECK: Windows XP bugcheck STOP 0x0000000A'), verdict(leg, root))

    def test_stop_mutations_change_the_verdict(self):
        stop = stop_frame()
        source = Path(judge.__file__).read_text()
        mutations = (
            ("stop = xp_stop(root, tag, host)", "stop = None", [stop, stop], 'FAIL'),
            ("if ids[0] and ids[0] == ids[1]:", "if ids[0] or ids[1]:", [stop, edited(stop, 84, 306, 640, 320)],
             'INCOMPLETE'),
            ("stop_claim = xp and (any(row.get('event') == 'xp-stop' for row in host) or bool(stop_frames(root)))",
             "stop_claim = xp and any(row.get('event') == 'xp-stop' for row in host)", None, 'INCOMPLETE'),
        )
        for index, (old, new, frames, expected) in enumerate(mutations):
            with self.subTest(mutation=index), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                self.assertIn(old, source)
                text(root, 'mutant.py', source.replace(old, new, 1))
                spec = importlib.util.spec_from_file_location('mutant_stop', root / 'mutant.py')
                mutant = importlib.util.module_from_spec(spec)
                spec.loader.exec_module(mutant)
                if frames is None:
                    leg = dump_leg(root, 'xp-ehci-dump', dict(frames=[stop, stop], event=False))
                else:
                    leg = dump_leg(root, 'xp-ehci-dump', dict(frames=frames))
                self.assertEqual(expected, judge.judge_leg(leg, root, CANDIDATE, None)['verdict'])
                self.assertNotEqual(expected, mutant.judge_leg(leg, root, CANDIDATE, None)['verdict'])

    def test_legacy_shake3_frames_are_a_bugcheck(self):
        stop = stop_frame()
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / 'screens').mkdir()
            for name in ('stress-w008-unconfirmed-fnh.png', 'stress-w010-unconfirmed-fnh.png'):
                q.write_png(root / 'screens' / name, stop)
            self.assertEqual('Windows XP bugcheck STOP 0x0000000A', judge.xp_stop(root, 'stress', []))
            (root / 'screens/stress-w010-unconfirmed-fnh.png').unlink()
            self.assertIsNone(judge.xp_stop(root, 'stress', []))

    def test_dump_receipt_must_match_stop_boot_and_step(self):
        stop = stop_frame()
        for field, value in (('boot', 'install'), ('step', 99)):
            with self.subTest(field=field), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                leg = dump_leg(root, 'xp-ehci-dump', dict(frames=[stop, stop],
                               dump={crashdump.PAGEFILE_DUMP: pagedump()}))
                rows = judge.rows(root / 'host-evidence.jsonl')
                next(row for row in rows if row['event'] == 'xp-stop-dump')[field] = value
                text(root, 'host-evidence.jsonl', ''.join(json.dumps(row) + '\n' for row in rows))
                state, reason = verdict(leg, root)
                self.assertEqual('FAIL', state)
                self.assertIn('the stop page never showed the dump complete', reason)

    def test_dump_header_without_screen_code_is_unassociated(self):
        entry = dict(name=crashdump.PAGEFILE_DUMP, problem=None, header={'code': '0x0000000A'})
        report = dict(entries=[entry], inventory={'MEMORY.DMP': 'absent', 'Minidump': 'absent'})
        self.assertEqual((None, 'no screen STOP line was read for comparison'),
                         judge.current_dump(report, None, 'Windows XP bugcheck'))
        self.assertEqual((entry, None), judge.current_dump(report, None, 'Windows XP bugcheck STOP 0x0000000A'))
        self.assertEqual((None, 'the screen STOP line differs'),
                         judge.current_dump(report, None, 'Windows XP bugcheck STOP 0x0000007E'))
        entry['header'] = None
        self.assertIsNone(judge.current_dump(report, {'parameters': []}, 'Windows XP bugcheck STOP 0x0000000A')[0])

    def test_stop_claim_requires_its_own_boot_and_readable_frames(self):
        stop = stop_frame()
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            leg = dump_leg(root, 'xp-ehci-dump', dict(frames=[stop, stop], boot='install', done=False))
            claims = judge.rows(root / 'host-evidence.jsonl')
            self.assertIsNone(judge.xp_stop(root, 'stress', claims))
            (root / 'screens/xp-stop-1.png').write_bytes(judge.PNG + b'\0\0\0\rIHDR')
            self.assertEqual('INCOMPLETE', verdict(leg, root)[0])

    def test_cross_boot_stop_requires_its_own_attestation(self):
        stop = stop_frame()
        for stop_boot in ('install', 'stress'):
            with self.subTest(stop_boot=stop_boot), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                current = 'stress' if stop_boot == 'install' else 'stress-retry'
                leg = dump_leg(root, 'xp-ehci-dump', dict(frames=[stop, stop], boot=stop_boot, done=False,
                               dump={crashdump.PAGEFILE_DUMP: pagedump()}))
                log = root / 'serial-stress.log'
                own_lines = log.read_text()
                text(root, f'serial-{current}.log', own_lines)
                if stop_boot == 'stress':
                    text(root, log.name, '')
                    shutil.copyfile(root / 'cmdline-stress.txt', root / 'cmdline-stress-retry.txt')
                state, reason = verdict(leg, root)
                self.assertEqual('INCOMPLETE', state, reason)
                self.assertIn('candidate controller binding', reason)
                if stop_boot == 'install':
                    own_lines = (root / 'serial-install.log').read_text() + own_lines
                    shutil.copyfile(root / 'cmdline-stress.txt', root / 'cmdline-install.txt')
                text(root, f'serial-{stop_boot}.log', own_lines)
                if current != 'stress':
                    text(root, f'serial-{current}.log', '')
                state, reason = verdict(leg, root)
                self.assertEqual('FAIL', state, reason)
                self.assertNotIn('no pre-run dump inventory', reason)

    def test_dump_collection_rejects_parent_path(self):
        with tempfile.TemporaryDirectory() as directory:
            report = judge.dump_report(Path(directory), {'steps': {'crash_dump': {
                'files': {'../dump.dmp': {}}}}}, [], [])
            self.assertEqual('unsafe name', report['entries'][0]['problem'])

    def test_dump_header_overrides_ocr_digits_in_the_reason(self):
        stop = stop_frame()
        ocr_read = dict(code='0x0000000A', parameters=STOP_PARAMETERS[:3] + ['0x80505667'], ocr_digits=[39])
        dump = {crashdump.PAGEFILE_DUMP: pagedump()}
        screen_text = 'STOP 0x0000000A (0x0000000C, 0x00000002, 0x00000000, 0x80505667) [OCR digits: p4 #8]'
        header_text = ('STOP 0x0000000A (0x0000000C, 0x00000002, 0x00000000, 0x80505662) '
                       'from the MEMORY-PAGEFILE.DMP header')
        for stop_read, dumped, expected in (
                (ocr_read, dict(error='x'), 'BUGCHECK: ' + screen_text + '; no crash dump retrieved'),
                (ocr_read, dump, f'BUGCHECK: {header_text}; screen read {screen_text} differs'
                                 '; dump MEMORY-PAGEFILE.DMP'),
                (dict(code='0x0000000A', parameters=STOP_PARAMETERS, ocr_digits=[]), dump,
                 f'BUGCHECK: {header_text}; dump MEMORY-PAGEFILE.DMP'),
                (None, dump, f'BUGCHECK: {header_text}; dump MEMORY-PAGEFILE.DMP')):
            with self.subTest(expected=expected), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                leg = dump_leg(root, 'xp-ehci-dump', dict(frames=[stop, stop], stop=stop_read, dump=dumped))
                self.assertEqual(('FAIL', expected), verdict(leg, root))

    def test_stale_or_incomplete_dumps_are_not_the_current_stop(self):
        stop = stop_frame()
        parsed = dict(code='0x0000000A', parameters=STOP_PARAMETERS)
        screen = 'BUGCHECK: STOP 0x0000000A (0x0000000C, 0x00000002, 0x00000000, 0x80505662)'
        header = screen.replace('BUGCHECK: ', '') + ' from the MEMORY-PAGEFILE.DMP header'
        old = pagedump(0xD1, (0x10, 2, 0, 0xF0001234))
        cases = (
            # An old MEMORY.DMP beside a different, valid current paging file dump.
            ('old MEMORY.DMP', {crashdump.PAGEFILE_DUMP: pagedump(), 'MEMORY.DMP': old}, None,
             f'BUGCHECK: {header}; MEMORY.DMP header reads STOP 0x000000D1 (0x00000010, 0x00000002, 0x00000000, '
             '0xF0001234); dump MEMORY-PAGEFILE.DMP, MEMORY.DMP'),
            ('inventory found a dump', {crashdump.PAGEFILE_DUMP: pagedump()},
             [('E0 DUMP INVENTORY MEMORY.DMP absent', 'E0 DUMP INVENTORY MEMORY.DMP present')],
             f'{screen}; dump not associated: a dump file existed before the measured boot; MEMORY-PAGEFILE.DMP '
             'header reads STOP 0x0000000A (0x0000000C, 0x00000002, 0x00000000, 0x80505662); dump MEMORY-PAGEFILE.DMP'),
            ('no inventory', {crashdump.PAGEFILE_DUMP: pagedump()},
             [('E0 DUMP INVENTORY MEMORY.DMP absent\n', ''), ('E0 DUMP INVENTORY Minidump absent\n', '')],
             f'{screen}; dump not associated: no pre-run dump inventory; MEMORY-PAGEFILE.DMP header reads '
             'STOP 0x0000000A (0x0000000C, 0x00000002, 0x00000000, 0x80505662); dump MEMORY-PAGEFILE.DMP'),
            ('truncated', {crashdump.PAGEFILE_DUMP: pagedump(size=0x2000, required=0x40000000)}, None,
             f'BUGCHECK: {header}; dump MEMORY-PAGEFILE.DMP (incomplete: 8192 bytes of the 1073741824 '
             'the header requires)'),
            ('header only', {crashdump.PAGEFILE_DUMP: pagedump(required=0)}, None,
             f'BUGCHECK: {header}; dump MEMORY-PAGEFILE.DMP (header only: no dump size in the header)'),
        )
        for name, files, lines, expected in cases:
            with self.subTest(case=name), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                leg = dump_leg(root, 'xp-ehci-dump', dict(frames=[stop, stop], stop=parsed, dump=files), lines=lines)
                self.assertEqual(('FAIL', expected), verdict(leg, root))
        # A claimed file that is missing or altered is never read as the current stop.
        for name, damage, label in (('missing', lambda p: p.unlink(), 'file missing'),
                                    ('altered', lambda p: p.write_bytes(pagedump(0xD1, size=0x3000)),
                                     'SHA-256 differs from the recorded one')):
            with self.subTest(case=name), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                leg = dump_leg(root, 'xp-ehci-dump', dict(frames=[stop, stop], stop=parsed,
                                                          dump={crashdump.PAGEFILE_DUMP: pagedump()}))
                damage(root / 'crash-dump' / crashdump.PAGEFILE_DUMP)
                self.assertEqual(('FAIL', f'{screen}; dump not associated: {label}; dump MEMORY-PAGEFILE.DMP ({label})'),
                                 verdict(leg, root))
        # The paging file dump counts as whole only when the stop page said the dump completed.
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            leg = dump_leg(root, 'xp-ehci-dump', dict(frames=[stop, stop], stop=parsed, done=False,
                                                      dump={crashdump.PAGEFILE_DUMP: pagedump()}))
            self.assertEqual(('FAIL', f'BUGCHECK: {header}; dump MEMORY-PAGEFILE.DMP (the stop page never showed '
                                      'the dump complete)'), verdict(leg, root))

    def test_stop_without_attestation_is_incomplete(self):
        stop = stop_frame()
        parsed = dict(code='0x0000000A', parameters=STOP_PARAMETERS)
        claim = dict(frames=[stop, stop], stop=parsed, dump=dict(error='x'))
        for lid, kwargs, missing in (
                ('xp-ehci-inbox', dict(lines=[(INBOX_LINE, 'E0 SD CONTROLLER MISMATCH inbox usbehci')]),
                 'inbox usbehci binding'),
                ('xp-ehci-inbox', dict(lines=[(INBOX_LINE, INBOX_LINE + '\nE0 SD CONTROLLER MATCH rdcuehci')]),
                 'inbox usbehci binding'),
                ('xp-ehci-inbox', dict(install=['ehci-havedisk 0', 'crash-control 0']), 'inbox usbehci binding'),
                ('xp-ehci-dump', dict(install=['ehci-havedisk 0']), 'install receipt'),
                ('xp-ehci-dump', dict(lines=[('E0 SD CONTROLLER MATCH rdcuehci', 'E0 SD CONTROLLER NONE')]),
                 'candidate controller binding'),
                ('xp-ehci-verifier', dict(boot=CRASH_BOOT), 'measured-boot verifier query')):
            with self.subTest(leg=lid, missing=missing, kwargs=sorted(kwargs)), \
                    tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                leg = dump_leg(root, lid, claim, **kwargs)
                outcome = judge.judge_leg(leg, root, CANDIDATE, None)
                reason = outcome['reason']
                self.assertEqual('INCOMPLETE', outcome['verdict'], reason)
                self.assertNotIn(False, outcome['checks'].values())
                self.assertTrue(reason.startswith(judge.STOP_UNATTESTED + ': STOP 0x0000000A'), reason)
                self.assertIn(missing, reason)
        # With the inbox binding proven the stop fails, naming the bound driver without blame.
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            leg = dump_leg(root, 'xp-ehci-inbox', claim)
            state, reason = verdict(leg, root)
            self.assertEqual('FAIL', state)
            self.assertIn('(usbehci bound); no crash dump retrieved', reason)
            self.assertNotIn('not an RDC driver', reason)

    def test_dump_and_verifier_settings_must_be_attested(self):
        crash = [line for line in CRASH_BOOT]
        verify = [line for line in VERIFY_BOOT]
        cases = (
            ('xp-ehci-dump', dict(), 'PASS'),
            ('xp-ehci-dump', dict(boot=[]), 'measured-boot crash settings receipt'),
            ('xp-ehci-dump', dict(boot=[line.replace('0x1', '0x0') for line in crash]), 'CrashDumpEnabled=1'),
            ('xp-ehci-dump', dict(boot=[line.replace('AutoReboot\tREG_DWORD\t0x0', 'AutoReboot\tREG_DWORD\t0x1')
                                        for line in crash]), 'AutoReboot=0'),
            ('xp-ehci-dump', dict(boot=[line.replace('1,610,612,736 pagefile', '805,306,368 pagefile')
                                        for line in crash]), 'pagefile.sys of at least 1025 MiB'),
            ('xp-ehci-dump', dict(boot=[line.replace('Directory of C:', 'Directory of D:')
                                        for line in crash]), 'pagefile.sys of at least 1025 MiB'),
            ('xp-ehci-dump', dict(ram='2048'), 'pagefile.sys of at least 2049 MiB'),
            ('xp-ehci-verifier', dict(), 'PASS'),
            ('xp-ehci-verifier', dict(boot=crash), 'measured-boot verifier query'),
            ('xp-ehci-verifier', dict(boot=crash + [line.replace('000000BB', '00000000') for line in verify]),
             'effective Verifier level 0xbb'),
            ('xp-ehci-verifier', dict(boot=crash + [line.replace('rdcuehci', 'usbehci') for line in verify]),
             'rdcuehci.sys loaded under Verifier'),
            ('xp-ehci-verifier', dict(boot=crash + [line.replace('loads: 1', 'loads: 0') for line in verify]),
             'rdcuehci.sys loaded under Verifier'),
            ('xp-ehci-verifier', dict(verify=[line.replace('0xbb', '0x0') for line in VERIFY_INSTALL]),
             'VerifyDriverLevel 0xbb'),
            ('xp-ehci-verifier', dict(verify=[line.replace('rdcuxhci.sys', 'rdcuxhci.sys.old')
                                              for line in VERIFY_INSTALL]), 'VerifyDrivers'),
            ('xp-ehci-verifier', dict(verify=[]), 'VerifyDrivers'),
        )
        for lid, kwargs, expected in cases:
            with self.subTest(leg=lid, expected=expected), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                state, reason = verdict(dump_leg(root, lid, **kwargs), root)
                if expected == 'PASS':
                    self.assertEqual('PASS', state, reason)
                else:
                    self.assertEqual('INCOMPLETE', state)
                    self.assertIn(expected, reason)

    def test_unread_blue_page_keeps_the_overlay_without_a_verdict(self):
        # A navy text page without the known heading: no verified stop layout matches.
        unread = edited(stop_frame(), 0, 12, 640, 26)
        self.assertIsNone(dialogs.xp_bugcheck(unread))
        self.assertTrue(dialogs.xp_blue_screen(unread))
        self.assertFalse(dialogs.xp_blue_screen(frame('xp-safe-frame')))
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory) / 'run'
            reading = runner(root)
            # On a dump leg the page is still a stop: its dump is waited for (here it shows complete).
            with patch.object(q, 'grab', return_value=unread), patch.object(run_stress.time, 'sleep'):
                self.assertTrue(reading.xp_stop(5, 'unused.ppm', SimpleNamespace(poll=lambda: None)))
            self.assertIsNone(reading.bugcheck)
            self.assertEqual(5, reading.blue['step'])
            self.assertTrue(reading.blue['dump_screen']['complete'])
            keep = root / 'keep'
            keep.mkdir()
            reading.disk = str(keep / 'disk.qcow2')
            args = SimpleNamespace(scratch=keep, crash_dump='complete', seven_zip=None, kd=None, settings={})
            run_stress.release(reading, args, root / 'run', dict(steps={}), str(keep))
            self.assertTrue(keep.is_dir())
            blue = judge.rows(reading.receipts)
            evidence = Path(directory) / 'evidence'
            evidence.mkdir()
            leg = dump_leg(evidence, 'xp-ehci-dump')
            text(evidence, 'host-evidence.jsonl', ''.join(json.dumps(row) + '\n' for row in
                                                          judge.rows(evidence / 'host-evidence.jsonl') + blue))
            self.assertEqual(('INCOMPLETE', judge.BLUE_UNREAD), verdict(leg, evidence))

    def test_variant_batches_and_config(self):
        gs = run_stress.guest_stage
        dump, verify, inbox = (LEGS[lid] for lid in ('xp-ehci-dump', 'xp-ehci-verifier', 'xp-ehci-inbox'))
        plain = gs.install_batch(False, 'ehci', LEGS['xp-ehci'])
        self.assertEqual(plain, gs.install_batch(False, 'ehci'))
        self.assertFalse(any('CrashControl' in line or 'verifier' in line for line in plain))
        batch = gs.install_batch(False, 'ehci', dump)
        joined = '\n'.join(batch)
        for value in ('/v CrashDumpEnabled /t REG_DWORD /d "1"', '/v AutoReboot /t REG_DWORD /d "0"',
                      '/v Overwrite /t REG_DWORD /d "1"', r'/d "%%SystemRoot%%\Minidump"',
                      r'/v PagingFiles /t REG_MULTI_SZ /d "C:\pagefile.sys 1536 1536"',
                      r'if exist %SystemRoot%\MEMORY.DMP del /f /q %SystemRoot%\MEMORY.DMP'):
            self.assertIn(value, joined)
        self.assertLess(batch.index('echo E0 EXIT crash-control %CRASH_RC% >COM1'),
                        batch.index('echo E0 USBREAD END>COM1'))
        self.assertTrue(any('havedisk' in line for line in batch))
        self.assertFalse(any('verifier' in line for line in batch))
        batch = gs.install_batch(False, 'ehci', verify)
        # XP's standard set, 0xBB, decimal first.
        self.assertIn(r'verifier /flags 187 /driver rdcuehci.sys rdcuxhci.sys >C:\E0\VERIFY.OUT 2>&1', batch)
        self.assertIn(r'verifier /flags 0xbb /driver rdcuehci.sys rdcuxhci.sys >>C:\E0\VERIFY.OUT 2>&1', batch)
        self.assertFalse(any('/standard' in line or '2491' in line for line in batch))
        self.assertIn('echo E0 EXIT verifier %VERIFY_RC% >COM1', batch)
        batch = gs.install_batch(False, 'ehci', inbox)
        self.assertFalse(any('havedisk' in line for line in batch))
        self.assertIn('echo E0 EXIT crash-control %CRASH_RC% >COM1', batch)
        self.assertEqual(gs.install_batch(True, 'ehci'), gs.install_batch(True, 'ehci', dump))
        stress = gs.boot_receipts(verify)
        self.assertIn('echo E0 LOG-BEGIN crash-control-boot', stress)
        self.assertIn('echo E0 LOG-BEGIN verifier-boot', stress)
        self.assertIn('echo E0 DUMP INVENTORY MEMORY.DMP %DUMPS%', stress)
        self.assertIn('echo E0 DUMP INVENTORY Minidump %DUMPS%', stress)
        self.assertFalse(any('COM1' in line for line in stress))
        self.assertEqual([], gs.boot_receipts(LEGS['xp-ehci']))
        args = SimpleNamespace(load=False, sleg='ehci', leg='xp-ehci-inbox', guest='xp', variant='inbox')
        self.assertEqual(['ehci', '1,2,4', '6', 'xp', 'inbox'], gs.sd_config(args))
        args.variant = 'dump'
        self.assertEqual(['ehci', '1,2,4,5,6', '6', 'xp', 'candidate'], gs.sd_config(args))

    def test_stress_catalog_old_guests_match_placement_policy(self):
        policy_file = Path(q.__file__).with_name('placement.json')
        policy = json.loads(policy_file.read_text(encoding='ascii'))
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            text(root, 'site.json', json.dumps(dict(bases=directory, qemu_qhub2='qemu-system-x86_64.exe',
                                                   run_root=directory, tools={'7z': directory})))
            for leg in LEGS.values():
                with self.subTest(leg=leg['id']):
                    args = SimpleNamespace(stage=root, leg=leg['id'], machine=leg['machine'],
                                           port=9000, dry_run=True)
                    run_stress.configure(args, leg)
                    self.assertEqual(args.guest, leg['os'])
                    self.assertEqual(args.old, leg['os'] in ('98se', 'me'))
                    self.assertEqual(args.accel, 'tcg' if args.old else policy['accelerators'][leg['machine']])

    def test_unknown_placement_and_missing_policy_are_rig_errors(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            leg = 'xp-xhci'
            for placement, module, diagnostic in (
                ('unknown', q.__file__, "unknown placement 'unknown'"),
                ('local', str(root / 'qemuguest.py'), 'placement.json'),
            ):
                with self.subTest(placement=placement):
                    text(root, 'site.json', json.dumps(dict(placement=placement, placement_overrides=[leg])))
                    args = SimpleNamespace(stage=root, work=root / placement, leg=leg, machine=placement,
                                           port=9000, dry_run=False)
                    with (patch.object(run_stress, 'options', return_value=args),
                          patch.object(q, '__file__', module),
                          patch.object(run_stress, 'Reading') as reading):
                        self.assertEqual(run_stress.main(), 4)
                        reading.assert_not_called()
                    result = json.loads((args.work / 'result.json').read_text(encoding='ascii'))
                    self.assertTrue(result['rig_error'].startswith('ValueError:'), result)
                    self.assertIn(diagnostic, result['rig_error'])

    def test_dry_run_selects_accelerator_by_placement(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            for leg, placement, expected, switches in (
                ('xp-xhci', 'local', 'whpx', ['whpx', 'tcg']),
                ('xp-xhci', 'box2', 'whpx', ['whpx', 'tcg']),
                ('xp-xhci', 'remote-tcg', 'tcg', []),
                ('98se-xhci', 'box2', 'tcg', ['tcg']),
            ):
                with self.subTest(leg=leg, placement=placement), patch.dict(os.environ):
                    argv = ['run_stress.py', leg, '--stage', directory, '--work', str(root / 'run'),
                            '--machine', placement, '--port', '9000', '--dry-run']
                    site = dict(bases=directory, qemu_qhub2='qemu-system-x86_64.exe',
                                placement=placement, placement_overrides=[leg])
                    text(root, 'site.json', json.dumps(site))
                    with patch.object(sys, 'argv', argv), patch('builtins.print') as shown:
                        self.assertEqual(0, run_stress.main())
                    command = json.loads(shown.call_args.args[0])['qemu']
                    self.assertEqual(os.environ[run_stress.q.ACCEL_VAR], expected)
                    accelerators = [command[i + 1] for i, arg in enumerate(command) if arg == '-accel']
                    self.assertEqual(accelerators, switches)

    def test_dry_run_refuses_tcg_only_leg_in_whpx_site(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            leg = '98se-xhci'
            for placement, settings, diagnostic in (
                ('local', {'accel': 'whpx'}, "local requires tcg for 98se; site accel is 'whpx'"),
                ('box2', {'accel': 'whpx'}, "box2 requires tcg for 98se; site accel is 'whpx'"),
            ):
                with self.subTest(placement=placement), patch.dict(os.environ):
                    site = dict(bases=directory, qemu_qhub2='qemu-system-x86_64.exe',
                                placement=placement, placement_overrides=[leg], **settings)
                    text(root, 'site.json', json.dumps(site))
                    argv = ['run_stress.py', leg, '--stage', directory, '--work', str(root / 'run'),
                            '--machine', placement, '--port', '9000', '--dry-run']
                    with (patch.object(sys, 'argv', argv), patch('builtins.print') as shown,
                          patch.object(run_stress, 'Reading') as reading):
                        self.assertEqual(4, run_stress.main())
                        reading.assert_not_called()
                    self.assertIn(f'{leg}: {diagnostic}', shown.call_args.args[0])

    def test_dry_run_needs_run_root_and_shows_the_kept_overlay_root(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            site = dict(bases=directory, qemu_qhub2='qemu-system-x86_64.exe', run_root=str(root / 'vm'),
                        tools={'7z': str(root)})
            text(root, 'site.json', json.dumps(site))
            args = SimpleNamespace(leg='xp-ehci-dump', stage=root, work=root / 'run', machine='local',
                                   port=9000, dry_run=True, uas_root=False, sys=None, ehci_sys=None)
            with (patch.object(run_stress, 'options', return_value=args),
                  patch('builtins.print') as shown):
                self.assertEqual(0, run_stress.main())
            plan = json.loads(shown.call_args.args[0])
            self.assertEqual(str(root / 'vm' / 'stress-keep'), plan['keep_root'])
            self.assertEqual(('dump', 'complete'), (plan['variant'], plan['crash_dump']))
            self.assertTrue(any('CrashDumpEnabled' in line for line in plan['install']))
            # Every XP leg runs where a stopped overlay can be kept.
            args.leg = 'xp-ehci'
            with patch.object(run_stress, 'options', return_value=args), patch('builtins.print') as shown:
                self.assertEqual(0, run_stress.main())
            self.assertEqual(str(root / 'vm' / 'stress-keep'), json.loads(shown.call_args.args[0])['keep_root'])
            args.leg = 'xp-ehci-dump'
            del site['run_root']
            text(root, 'site.json', json.dumps(site))
            with patch.object(run_stress, 'options', return_value=args), patch('builtins.print'):
                self.assertEqual(4, run_stress.main())

    def test_retain_records_the_overlay_a_failed_retrieval_and_the_minidump(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            reading = SimpleNamespace(qimg='qemu-img', disk=str(root / 'disk.qcow2'))
            args = SimpleNamespace(seven_zip='7z', scratch=root, crash_dump='complete', kd=None, settings={})
            result = dict(steps={})
            with (patch.object(run_stress.crashdump, 'retrieve', side_effect=RuntimeError('7-Zip exited 2')),
                  patch('builtins.print')):
                run_stress.retain(reading, args, root / 'run', result)
            self.assertEqual(dict(folder=str(root), disk=reading.disk), result['steps']['kept_overlay'])
            self.assertEqual('RuntimeError: 7-Zip exited 2', result['steps']['crash_dump']['error'])
            # A retrieved paging file dump without a debugger says no minidump was derived.
            record = dict(files={crashdump.PAGEFILE_DUMP: dict(size=1)})
            with patch.object(run_stress.crashdump, 'retrieve', return_value=record), patch('builtins.print'):
                run_stress.retain(reading, args, root / 'run', result)
            self.assertIn('no kernel debugger', result['steps']['crash_dump']['minidump_error'])
            args.kd = 'kd.exe'
            mini = dict(size=2, sha256='e' * 64)
            with (patch.object(run_stress.crashdump, 'retrieve', return_value=dict(files={crashdump.PAGEFILE_DUMP: {}})),
                  patch.object(run_stress.crashdump, 'minidump', return_value=mini) as derive, patch('builtins.print')):
                run_stress.retain(reading, args, root / 'run', result)
            self.assertEqual(mini, result['steps']['crash_dump']['files'][crashdump.MINIDUMP])
            self.assertEqual(('kd.exe', root / 'run' / 'crash-dump' / crashdump.PAGEFILE_DUMP),
                             derive.call_args.args[:2])

    def test_minidump_is_derived_and_checked_with_the_debugger(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            full, out = root / crashdump.PAGEFILE_DUMP, root / crashdump.MINIDUMP
            full.write_bytes(pagedump(size=0x8000))
            calls = []

            def kd(command, **_):
                calls.append(command)
                if '.dump /m' in command[-1]:
                    out.write_bytes(kd.mini)
                    return SimpleNamespace(returncode=0, stdout='Dump successfully written')
                return SimpleNamespace(returncode=0, stdout=kd.opened)
            kd.mini, kd.opened = pagedump(size=0x2000, kind=crashdump.TRIAGE), 'Mini Kernel Dump File: Only registers'
            with patch.object(crashdump.subprocess, 'run', side_effect=kd):
                record = crashdump.minidump('kd.exe', full, out, 'srv*sym')
            self.assertEqual(f'.dump /m "{out}"; q', calls[0][-1])
            self.assertEqual(['kd.exe', '-z', str(full), '-y', 'srv*sym'], calls[0][:5])
            self.assertEqual(crashdump.TRIAGE, record['header']['dump_type'])
            self.assertEqual(hashlib.sha256(kd.mini).hexdigest(), record['sha256'])
            self.assertEqual((True, 'mini'), crashdump.usable(record['header'], record['size']))
            # A conversion that is no minidump of this stop, or that kd cannot open, is an error.
            for mini, opened, error in ((pagedump(size=0x2000), kd.opened, 'does not match'),
                                        (pagedump(0xD1, size=0x2000, kind=crashdump.TRIAGE), kd.opened,
                                         'does not match'),
                                        (kd.mini, 'Dump file is corrupt', 'did not open')):
                kd.mini, kd.opened = mini, opened
                with self.subTest(error=error), patch.object(crashdump.subprocess, 'run', side_effect=kd):
                    with self.assertRaisesRegex(RuntimeError, error):
                        crashdump.minidump('kd.exe', full, out)

    def test_dump_header(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory, 'x.dmp')
            path.write_bytes(b'PAGEDUMP' + bytes(0x20) + struct.pack('<5I', 0xA, 0xC, 2, 0, 0x80505662)
                             + bytes(0x40))
            self.assertEqual(dict(signature='PAGEDUMP', code='0x0000000A', parameters=STOP_PARAMETERS),
                             crashdump.header(path))
            self.assertEqual((False, 'header only: dump type and size not checked for this header'),
                             crashdump.usable(crashdump.header(path), 0x60))
            path.write_bytes(pagedump(size=0x5000))
            info = crashdump.header(path)
            self.assertEqual((1, 0x5000), (info['dump_type'], info['required_bytes']))
            self.assertEqual((True, 'complete'), crashdump.usable(info, 0x5000))
            self.assertEqual((False, 'incomplete: 4096 bytes of the 20480 the header requires'),
                             crashdump.usable(info, 0x1000))
            path.write_bytes(b'PAGEDU64' + bytes(0x30) + struct.pack('<II4Q', 0xD1, 0, 1, 2, 3, 0xFFFFF80000001234))
            self.assertEqual('0x000000D1', crashdump.header(path)['code'])
            self.assertEqual('0xFFFFF80000001234', crashdump.header(path)['parameters'][3])
            path.write_bytes(bytes(4096))
            self.assertIsNone(crashdump.header(path))

    def test_dump_files_are_copied_from_a_backed_overlay(self):
        qemu_img = shutil.which('qemu-img')
        seven = crashdump.seven_zip({})
        if not qemu_img or not seven:
            self.skipTest('qemu-img and 7-Zip are needed for the image round trip')
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            source = root / 'source'
            (source / 'WINDOWS' / 'Minidump').mkdir(parents=True)
            dump = pagedump(size=0x3000)
            (source / 'WINDOWS' / 'MEMORY.DMP').write_bytes(dump)
            (source / 'WINDOWS' / 'Minidump' / 'Mini1201-01.dmp').write_bytes(dump[:4096])
            (source / 'pagefile.sys').write_bytes(dump + bytes(20000))
            (source / 'OTHER.TXT').write_bytes(b'not a dump')
            base, overlay = root / 'base.qcow2', root / 'overlay.qcow2'
            q.make_fat_image(qemu_img, source, str(base))
            q.new_overlay(qemu_img, str(base), 'qcow2', str(overlay))
            scratch = root / 'scratch'
            scratch.mkdir()
            record = crashdump.retrieve(qemu_img, seven, overlay, scratch, root / 'evidence')
            files = record['files']
            self.assertEqual({'MEMORY.DMP', 'Minidump/Mini1201-01.dmp', 'MEMORY-PAGEFILE.DMP'}, set(files))
            for name, data in (('MEMORY.DMP', dump), ('Minidump/Mini1201-01.dmp', dump[:4096]),
                               ('MEMORY-PAGEFILE.DMP', dump + bytes(20000))):
                self.assertEqual(hashlib.sha256(data).hexdigest(), files[name]['sha256'])
                self.assertEqual(data, (root / 'evidence' / name).read_bytes())
                self.assertIsNone(crashdump.verify(root / 'evidence' / name, files[name]))
            self.assertEqual(STOP_PARAMETERS, files['MEMORY-PAGEFILE.DMP']['header']['parameters'])
            self.assertEqual([], [p.name for p in scratch.iterdir()])

    def test_paging_file_dump_from_an_xp_ntfs_overlay(self):
        """XP's NTFS layout (MBR, LBA 63, 4 KiB clusters) and an overlay that holds only the dump."""
        qemu_img = shutil.which('qemu-img')
        seven = crashdump.seven_zip({})
        if not qemu_img or not seven:
            self.skipTest('qemu-img and 7-Zip are needed for the NTFS round trip')
        import gzip
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            for name in ('base', 'overlay'):
                data = base64.b64decode((FIXTURES / 'dumps' / f'xp-ntfs-{name}.qcow2.gz.b64').read_bytes())
                (root / f'{name}.qcow2').write_bytes(gzip.decompress(data))
            # The base alone has a zero paging file: nothing to keep.
            scratch = root / 'scratch'
            scratch.mkdir()
            record = crashdump.retrieve(qemu_img, seven, root / 'base.qcow2', scratch, root / 'none')
            self.assertEqual(({}, 'no dump header'), (record['files'], record.get('pagefile')))
            record = crashdump.retrieve(qemu_img, seven, root / 'overlay.qcow2', scratch, root / 'evidence')
            self.assertEqual([crashdump.PAGEFILE_DUMP], list(record['files']))
            found = record['files'][crashdump.PAGEFILE_DUMP]
            # The first page is relgates-xpdump-r1's real dump header: STOP 0xA, a complete dump of
            # 1073233920 bytes, of which this 64 KiB paging file holds only the start.
            self.assertEqual(('PAGEDUMP', '0x0000000A', STOP_PARAMETERS, 1, 1073233920),
                             (found['header']['signature'], found['header']['code'], found['header']['parameters'],
                              found['header']['dump_type'], found['header']['required_bytes']))
            self.assertEqual((65536, False), (found['size'], found['usable']))
            self.assertTrue(found['kind'].startswith('incomplete: 65536 bytes'))
            self.assertIsNone(crashdump.verify(root / 'evidence' / crashdump.PAGEFILE_DUMP, found))
            self.assertEqual([], [p.name for p in scratch.iterdir()])


VERIFIER_HEADING = 'IO SYSTEM VERIFICATION ERROR in rdcuehci.sys (WDM DRIVER ERROR 240)'
VERIFIER_PLACE = '[rdcuehci.sys+c5d7 at BADC65D7]'
VERIFIER_MESSAGE = ('DRIVER VERIFIER: IO SYSTEM VERIFICATION ERROR in rdcuehci.sys (WDM DRIVER ERROR 240) '
                    'at rdcuehci.sys+c5d7')
VERIFIER_FIELDS = dict(driver='rdcuehci.sys', error='240', module='rdcuehci.sys', offset='c5d7', address='BADC65D7')


def verifier_frame():
    """relgates-xpdump-v1 xp-ehci-verifier screens/clock-stopped.png (SHA-256 59ead00e...): dump at 39%."""
    return frame('xp-verifier-240')


def verifier_done(screen):
    """The Verifier page with "Physical memory dump complete." drawn on the line after the progress."""
    cell = dialogs.dump_done_cell()
    pixels = bytearray(screen.rgb)
    for row in range(14):
        dst = ((70 + row) * screen.w) * 3
        pixels[dst:dst + cell.w * 3] = cell.rgb[row * cell.w * 3:(row + 1) * cell.w * 3]
    return q.Screen(screen.w, screen.h, bytes(pixels))


def unknown_cell(screen, col, y):
    """One text cell replaced by a glyph no table holds (a bare vertical stroke, like '1')."""
    pixels = bytearray(edited(screen, col * 8, y, col * 8 + 8, y + 14).rgb)
    for row in range(y + 2, y + 10):
        at = (row * screen.w + col * 8 + 3) * 3
        pixels[at:at + 3] = b'\xff\xff\xff'
    return q.Screen(screen.w, screen.h, bytes(pixels))


class VerifierPageTests(unittest.TestCase):
    """Driver Verifier's I/O stop page, from the real relgates-xpdump-v1 capture."""

    def test_the_real_page_is_read_by_glyph(self):
        page = verifier_frame()
        self.assertEqual(VERIFIER_MESSAGE, dialogs.xp_bugcheck(page))
        self.assertEqual((VERIFIER_HEADING, VERIFIER_PLACE), dialogs.verifier_lines(page))
        self.assertEqual(dict(layout='verifier', cells=[VERIFIER_HEADING, VERIFIER_PLACE], **VERIFIER_FIELDS),
                         dialogs.xp_stop_parameters(page, no_ocr))
        self.assertTrue(dialogs.xp_blue_screen(page))
        self.assertTrue(dialogs.xp_stop_or_blue(page))
        # The dump is still being written; the completion line ends it.
        self.assertFalse(dialogs.xp_dump_complete(page))
        self.assertTrue(dialogs.xp_dump_complete(verifier_done(page)))
        # The standard page and desktops are not this layout.
        self.assertIsNone(dialogs.verifier_lines(stop_frame()))
        for name in ('xp-safe-frame', 'shake2-eject-done', 'xp-stop-r1-progress'):
            self.assertFalse(dialogs.verifier_heading(frame(name)), name)
        self.assertFalse(dialogs.xp_stop_or_blue(frame('xp-safe-frame')))

    def test_heading_identity_and_drawing(self):
        page = verifier_frame()
        ident = dialogs.xp_stop_identity(page)
        self.assertTrue(ident.startswith(f'verifier {VERIFIER_HEADING} | {VERIFIER_PLACE} #'), ident)
        # The dump progress may change between captures; the identity does not.
        self.assertEqual(ident, dialogs.xp_stop_identity(edited(page, 34 * 8, 56, 36 * 8, 70)))
        self.assertEqual(ident, dialogs.xp_stop_identity(verifier_done(page)))
        # Another offset is another stop.
        other = bytearray(page.rgb)
        for row in range(14):
            src, dst = ((14 + row) * page.w + 15 * 8) * 3, ((14 + row) * page.w + 16 * 8) * 3
            other[dst:dst + 24] = other[src:src + 24]
        other = q.Screen(page.w, page.h, bytes(other))
        self.assertEqual('[rdcuehci.sys+c557 at BADC65D7]', dialogs.verifier_lines(other)[1])
        self.assertNotEqual(ident, dialogs.xp_stop_identity(other))
        self.assertEqual(VERIFIER_MESSAGE.replace('c5d7', 'c557'), dialogs.xp_bugcheck(other))
        # An address line still being drawn has no identity, and the page names no error yet.
        half = edited(page, 12 * 8, 14, 640, 28)
        self.assertIsNone(dialogs.xp_stop_identity(half))
        self.assertEqual(dialogs.VERIFIER, dialogs.xp_bugcheck(half))
        # The heading must match exactly; without it only the navy page remains.
        damaged = edited(page, 9, 4, 10, 5, (255, 255, 255))
        self.assertIsNone(dialogs.xp_bugcheck(damaged))
        self.assertIsNone(dialogs.xp_stop_identity(damaged))
        self.assertTrue(dialogs.xp_blue_screen(damaged))
        self.assertTrue(dialogs.xp_stop_or_blue(damaged))

    def test_cells_without_a_glyph_come_only_from_ocr(self):
        page = verifier_frame()
        # '2' of the error number, replaced by a stroke no glyph table holds.
        unknown = unknown_cell(page, VERIFIER_HEADING.index('240'), 0)
        self.assertEqual(dialogs.VERIFIER, dialogs.xp_bugcheck(unknown))
        self.assertIsNotNone(dialogs.xp_stop_identity(unknown))
        reads = []

        def ocr(text):
            def read(crop):
                reads.append((crop.w, crop.h))
                return [dict(text=text)]
            return read

        found = dialogs.xp_stop_parameters(unknown, ocr('IO SYSTEM VERIFICATION ERROR in rdcuehci.sys '
                                                         '(WDM DRIVER ERROR 140) [rdcuehci.sys+c5d7 at BADC65D7]'))
        self.assertEqual(('140', {'error': [1]}), (found['error'], found['ocr_chars']))
        self.assertEqual([(1920, 42), (1920, 42)], reads)
        self.assertEqual('IO SYSTEM VERIFICATION ERROR in rdcuehci.sys (WDM DRIVER ERROR ?40)', found['cells'][0])
        # A recognised character that has its own glyph cannot fill the gap.
        found = dialogs.xp_stop_parameters(unknown, ocr('ERROR in rdcuehci.sys (WDM DRIVER ERROR 240) '
                                                         '[rdcuehci.sys+c5d7 at BADC65D7]'))
        self.assertNotIn('error', found)
        self.assertNotIn('ocr_chars', found)

    def test_runner_confirms_the_page_and_waits_for_its_dump(self):
        page = verifier_frame()
        progress = edited(page, 34 * 8, 56, 36 * 8, 70)
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            reading = runner(root, 'xp-ehci-verifier')
            proc = SimpleNamespace(poll=lambda: None)
            with (patch.object(q, 'grab', side_effect=[progress, progress, page, verifier_done(page)]),
                  patch.object(run_stress.time, 'sleep'), patch.object(q, 'send_chord') as send,
                  patch.object(run_stress.cdm_watch, 'ocr', side_effect=AssertionError('no OCR'))):
                self.assertTrue(reading.xp_stop(4, 'unused.ppm', proc))
            send.assert_not_called()
            stop_row, dump_row = judge.rows(reading.receipts)
            self.assertEqual(('xp-stop', True, VERIFIER_MESSAGE), (stop_row['event'], stop_row['confirmed'],
                                                                   stop_row['message']))
            self.assertEqual(dict(layout='verifier', cells=[VERIFIER_HEADING, VERIFIER_PLACE], **VERIFIER_FIELDS),
                             stop_row['stop'])
            self.assertEqual(('complete', True, 'stop'), (dump_row['ended'], dump_row['complete'], dump_row['page']))
            self.assertEqual(VERIFIER_MESSAGE, judge.xp_stop(root, 'stress', [stop_row]))
            # The progress figure changes during the dump; that is no new stop and no reason to stop waiting.
            clock = Clock()
            with (patch.object(q, 'grab', side_effect=[page, progress, page, progress]),
                  patch.object(run_stress.time, 'monotonic', clock.now),
                  patch.object(run_stress.time, 'sleep', clock.sleep)):
                record = reading.await_dump('unused.ppm', Proc(exit_at=clock.t + 18, clock=clock))
            self.assertEqual(('exit', False, 0), (record['ended'], record['complete'], record['misses']))

    def test_the_key_guard_withholds_keys_on_the_page_and_any_navy_page(self):
        sent = []
        saved = keyguard._q, keyguard._stop_page
        self.addCleanup(lambda: (setattr(keyguard, '_q', saved[0]), keyguard.watch_stops(saved[1])))
        keyguard._q = q
        # The runner's predicate.
        keyguard.watch_stops(dialogs.xp_stop_or_blue)
        chord = keyguard._guarded(lambda port, key, *a, **k: sent.append(key), 'send_chord')
        for screen in (verifier_frame(), edited(verifier_frame(), 0, 0, 640, 28), edited(stop_frame(), 0, 12, 640, 26)):
            keyguard.arm_verified(9000, 'Safely Remove Hardware', 'ret', 'unused.ppm', lambda now: True)
            with patch.object(q, 'grab', return_value=screen), self.assertRaises(keyguard.StopSeen):
                chord(9000, 'ret')
        self.assertEqual([], sent)
        keyguard.arm_verified(9000, 'Safely Remove Hardware', 'ret', 'unused.ppm', lambda now: True)
        with patch.object(q, 'grab', return_value=frame('xp-safe-frame')):
            chord(9000, 'ret')
        self.assertEqual(['ret'], sent)
        source = Path(run_stress.__file__).read_text()
        self.assertIn("keyguard.watch_stops(dialogs.xp_stop_or_blue if args.guest == 'xp' else None)", source)
        # The runner's own look before a dialog key refuses a navy page as well.
        with tempfile.TemporaryDirectory() as directory:
            reading = runner(Path(directory))
            with (patch.object(q, 'grab', return_value=edited(verifier_frame(), 0, 0, 640, 28)),
                  self.assertRaises(keyguard.StopSeen)):
                reading.press(dict(keys='4', step=4, sent={}, dialog_frames={}), SimpleNamespace(scratch='w.ppm'))

    def test_unread_navy_page_waits_for_its_dump_or_lets_the_guest_go_on(self):
        unread = edited(verifier_frame(), 0, 0, 640, 28)
        self.assertIsNone(dialogs.xp_bugcheck(unread))
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            reading = runner(root)
            with (patch.object(q, 'grab', side_effect=[unread, verifier_done(unread)]),
                  patch.object(run_stress.time, 'sleep')):
                self.assertTrue(reading.xp_stop(5, 'unused.ppm', SimpleNamespace(poll=lambda: None), first=unread))
            self.assertIsNone(reading.bugcheck)
            waited = reading.blue['dump_screen']
            self.assertEqual(('complete', True, 'blue', 'screens/xp-blue-dump.png'),
                             (waited['ended'], waited['complete'], waited['page'], waited['screenshot']))
            rows = judge.rows(reading.receipts)
            self.assertEqual(['xp-blue-unread', 'xp-stop-dump'], [row['event'] for row in rows])
            self.assertTrue(judge.frame_matches(root, rows[1]['screenshot'], dialogs.xp_dump_complete))
            # The wait is made once per boot.
            self.assertFalse(reading.xp_stop(5, 'unused.ppm', SimpleNamespace(poll=lambda: None), first=unread))
            # A navy page that gives way to the desktop was no stop: the boot goes on.
            reading = runner(root / 'again')
            with (patch.object(q, 'grab', side_effect=[unread, DESKTOP, DESKTOP, DESKTOP]),
                  patch.object(run_stress.time, 'sleep')):
                self.assertFalse(reading.xp_stop(5, 'unused.ppm', SimpleNamespace(poll=lambda: None), first=unread))
            self.assertEqual(('left', 3), (reading.blue['dump_screen']['ended'], reading.blue['dump_screen']['misses']))
            # Without a crash dump leg nothing is waited for.
            reading = runner(root / 'plain', 'xp-ehci')
            with patch.object(q, 'grab', side_effect=AssertionError('no wait')):
                self.assertFalse(reading.xp_stop(5, 'unused.ppm', SimpleNamespace(poll=lambda: None), first=unread))
            self.assertNotIn('dump_screen', reading.blue)

    def test_a_navy_page_can_finish_drawing_during_dump_wait(self):
        page = verifier_done(verifier_frame())
        unread = edited(page, 0, 0, 640, 28)
        with tempfile.TemporaryDirectory() as directory:
            reading = runner(Path(directory), 'xp-ehci-verifier')
            with (patch.object(q, 'grab', side_effect=Screens(page)),
                  patch.object(run_stress.time, 'sleep')):
                self.assertTrue(reading.xp_stop(5, 'unused.ppm', Proc(), first=unread))
            self.assertTrue(reading.bugcheck['confirmed'])
            self.assertTrue(reading.bugcheck['dump_screen']['complete'])

    def verifier_leg(self, root, frames, stop=VERIFIER_FIELDS, dump=None, **options):
        parsed = None if stop is None else dict(layout='verifier', cells=[VERIFIER_HEADING, VERIFIER_PLACE], **stop)
        case = dict(frames=frames, stop=parsed, done=False)
        if dump is not None:
            case['dump'] = dump
        leg = dump_leg(root, 'xp-ehci-verifier', case, **options)
        if dump is not None:
            q.write_png(root / 'screens/xp-stop-dump.png', verifier_done(verifier_frame()))
            rows = judge.rows(root / 'host-evidence.jsonl')
            rows.append(dict(event='xp-stop-dump', boot='stress', step=4, complete=True,
                             screenshot='screens/xp-stop-dump.png'))
            text(root, 'host-evidence.jsonl', ''.join(json.dumps(row) + '\n' for row in rows))
        return leg

    def test_judge_fails_an_attested_verifier_page(self):
        page = verifier_frame()
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            leg = self.verifier_leg(root, [page, page])
            outcome = judge.judge_leg(leg, root, CANDIDATE, None)
            self.assertEqual(('FAIL', VERIFIER_MESSAGE), (outcome['verdict'], outcome['reason']))
            self.assertIs(False, outcome['checks']['no-bugcheck'])
        # The paging file dump belongs to the page when its header is 0xC9 with the WDM error number.
        dump = {crashdump.PAGEFILE_DUMP: pagedump(0xC9, (0x240, 0xBADC65D7, 0x8A1B2C3D, 0))}
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            leg = self.verifier_leg(root, [page, page], dump=dump)
            self.assertEqual(('FAIL', VERIFIER_MESSAGE + '; STOP 0x000000C9 (0x00000240, 0xBADC65D7, 0x8A1B2C3D, '
                                                         '0x00000000) from the MEMORY-PAGEFILE.DMP header; dump '
                                                         'MEMORY-PAGEFILE.DMP'), verdict(leg, root))
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            leg = self.verifier_leg(root, [page, page], dump={crashdump.PAGEFILE_DUMP: pagedump()})
            state, reason = verdict(leg, root)
            self.assertEqual('FAIL', state)
            self.assertTrue(reason.startswith(VERIFIER_MESSAGE + '; dump not associated: the header is not STOP '
                                                                 '0x000000C9'), reason)
            self.assertIn('MEMORY-PAGEFILE.DMP header reads STOP 0x0000000A', reason)

    def test_judge_needs_attestation_and_a_confirmed_pair(self):
        page = verifier_frame()
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            leg = self.verifier_leg(root, [page, page], install=['ehci-havedisk 0', 'crash-control 0'])
            state, reason = verdict(leg, root)
            self.assertEqual('INCOMPLETE', state)
            self.assertTrue(reason.startswith(f'{judge.STOP_UNATTESTED}: {VERIFIER_MESSAGE}; missing '), reason)
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            leg = self.verifier_leg(root, [page, edited(page, 12 * 8, 14, 640, 28)])
            state, reason = verdict(leg, root)
            self.assertEqual('INCOMPLETE', state)
            self.assertTrue(reason.startswith(f'{judge.STOP_UNCONFIRMED}: {VERIFIER_MESSAGE} (screens/xp-stop-0.png)'),
                            reason)
        # Kept frames without any stop event (the v1 rig): named, never a product verdict.
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            leg = self.verifier_leg(root, [page], stop=None)
            rows = [row for row in judge.rows(root / 'host-evidence.jsonl') if row['event'] != 'xp-stop']
            text(root, 'host-evidence.jsonl', ''.join(json.dumps(row) + '\n' for row in rows))
            state, reason = verdict(leg, root)
            self.assertEqual(('INCOMPLETE', f'{judge.STOP_UNCONFIRMED}: {VERIFIER_MESSAGE} (screens/xp-stop-0.png)'),
                             (state, reason))

    def test_judge_marks_ocr_characters_and_checks_them_against_the_frame(self):
        unknown = unknown_cell(verifier_frame(), VERIFIER_HEADING.index('240'), 0)
        cells = list(dialogs.verifier_lines(unknown))
        read = dict(VERIFIER_FIELDS, error='140')
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            leg = self.verifier_leg(root, [unknown, unknown], stop=dict(read, ocr_chars={'error': [1]}))
            rows = judge.rows(root / 'host-evidence.jsonl')
            claim = next(row for row in rows if row['event'] == 'xp-stop')
            claim['stop']['cells'] = cells
            text(root, 'host-evidence.jsonl', ''.join(json.dumps(row) + '\n' for row in rows))
            message = VERIFIER_MESSAGE.replace('240', '140') + ' [OCR characters: error #1]'
            self.assertEqual(('FAIL', message), verdict(leg, root))
            # A runner record whose glyph cells are not its frame's, or whose OCR marks are not the gaps,
            # leaves only what the judge read itself.
            for change in (dict(cells=[VERIFIER_HEADING, VERIFIER_PLACE]), dict(ocr_chars={'error': [2]}),
                           dict(error='240', ocr_chars={})):
                claim['stop'] = dict(claim['stop'], cells=cells, ocr_chars={'error': [1]}, error='140')
                claim['stop'].update(change)
                text(root, 'host-evidence.jsonl', ''.join(json.dumps(row) + '\n' for row in rows))
                self.assertEqual(('FAIL', dialogs.VERIFIER), verdict(leg, root), change)

    def test_kd_is_pinned_by_its_hash(self):
        with tempfile.TemporaryDirectory() as directory:
            kd = Path(directory) / 'kd.exe'
            kd.write_bytes(b'kd')
            digest = hashlib.sha256(b'kd').hexdigest()
            self.assertEqual(str(kd), crashdump.debugger(dict(tools=dict(kd=str(kd), kd_sha256=digest.upper()))))
            self.assertEqual(str(kd), crashdump.debugger(dict(tools=dict(kd=directory))))
            with self.assertRaisesRegex(ValueError, 'site hash'):
                crashdump.debugger(dict(tools=dict(kd=str(kd), kd_sha256='0' * 64)))


if __name__ == '__main__':
    unittest.main(verbosity=2)
