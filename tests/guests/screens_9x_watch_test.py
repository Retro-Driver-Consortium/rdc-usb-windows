"""Replay retained 9x black-screen and keyboard-gate captures."""

import hashlib
import json
import re
from pathlib import Path
import unittest
from unittest.mock import Mock, call, mock_open, patch

import qemuguest as q
from matrix import run_matrix as matrix
from run_e0 import Reading, screens


TEMPLATES = Path(__file__).resolve().parent / 'screen-templates'
CORPUS = TEMPLATES.parent / 'rigcore' / 'corpus'


def frame(name):
    return q.read_rig_png(TEMPLATES / (name + '.png'))


def replay(name):
    return q.read_rig_png(CORPUS / (name + '.png'))


WAKE_EVENTS = [
    call(1234, 'input-send-event', {'events': [{'type': 'rel', 'data': {'axis': 'x', 'value': dx}}]})
    for dx in (1, -1)
]


class BlackScreen(unittest.TestCase):
    def test_black_deadline_and_no_input(self):
        black = frame('ctrl-me2-last')
        for watcher_type in (screens.Watcher, screens.ModalWatcher):
            with self.subTest(watcher=watcher_type):
                clock = Mock(return_value=0)
                watcher = watcher_type(1234, 'qwerty', '9x', 'SHOTS', Mock(), clock=clock)
                watcher.watch_black = True
                watcher.look9x = Mock()
                confirmed = frame('ctrl-me2-last')
                with patch.object(q, 'grab', side_effect=[black, black, black, confirmed, black]), \
                        patch.object(q, 'send_chord') as key, patch.object(q, 'qmp') as pointer, \
                        patch.object(screens.time, 'sleep') as sleep, \
                        patch.object(watcher, 'keep', return_value='black.png') as keep:
                    watcher.look()
                    clock.return_value = 299
                    watcher.look()
                    keep.assert_not_called()
                    pointer.assert_not_called()
                    clock.return_value = 300
                    for _ in range(2):
                        with self.assertRaisesRegex(screens.GuestFault, '^GUEST-BLACK-SCREEN black for 300 s'):
                            watcher.look()
                keep.assert_called_once_with(confirmed, 'black-screen')
                self.assertIs(keep.call_args.args[0], confirmed)
                self.assertEqual(pointer.call_args_list, WAKE_EVENTS)
                sleep.assert_called_once_with(2)
                key.assert_not_called()

    def test_visible_or_missing_capture_restarts_the_clock(self):
        black = frame('ctrl-me2-last')
        visible = frame('desktop-98se-poller-tray')
        for interruption in (visible, OSError('capture unavailable')):
            with self.subTest(interruption=type(interruption)):
                clock = Mock(return_value=0)
                watcher = screens.ModalWatcher(1234, 'qwerty', '9x', 'SHOTS', Mock(), clock=clock)
                watcher.watch_black = True
                watcher.look9x = Mock()
                with patch.object(q, 'grab', side_effect=[black, interruption, black, black, black, black]), \
                        patch.object(q, 'qmp'), patch.object(screens.time, 'sleep'), \
                        patch.object(watcher, 'keep', return_value='black.png'):
                    for now in (0, 299, 300, 599):
                        clock.return_value = now
                        watcher.look()
                    clock.return_value = 600
                    with self.assertRaises(screens.GuestFault):
                        watcher.look()

    def test_wake_probe_visible_capture_restarts_the_clock(self):
        black = frame('ctrl-me2-last')
        visible = frame('desktop-98se-poller-tray')
        clock = Mock(return_value=0)
        watcher = screens.ModalWatcher(1234, 'qwerty', '9x', 'SHOTS', Mock(), clock=clock)
        watcher.watch_black = True
        watcher.look9x = Mock()
        with patch.object(q, 'grab', side_effect=[black, black, visible, black, black]), \
                patch.object(q, 'qmp') as pointer, patch.object(q, 'send_chord') as key, \
                patch.object(screens.time, 'sleep') as sleep, patch.object(watcher, 'keep') as keep:
            watcher.look()
            clock.return_value = 300
            watcher.look()
            self.assertIsNone(watcher.black_since)
            self.assertEqual(watcher.look9x.call_args_list, [call(black), call(black)])
            for now in (301, 600):
                clock.return_value = now
                watcher.look()
        self.assertEqual(watcher.black_since, 301)
        self.assertIsNone(watcher.guest_fault)
        self.assertEqual(pointer.call_args_list, WAKE_EVENTS)
        sleep.assert_called_once_with(2)
        key.assert_not_called()
        keep.assert_not_called()

    def test_fresh_watcher_ignores_black_captures(self):
        black = frame('ctrl-me2-last')
        clock = Mock()
        watcher = screens.Watcher(1234, 'qwerty', '9x', 'SHOTS', Mock(), clock=clock)
        watcher.look9x = Mock()
        with patch.object(q, 'grab', return_value=black), patch.object(q, 'qmp') as pointer:
            for now in (0, 300, 600):
                clock.return_value = now
                watcher.look()
        self.assertIsNone(watcher.black_since)
        pointer.assert_not_called()

    def test_requested_restart_suspends_the_check(self):
        black = frame('ctrl-me2-last')
        visible = frame('desktop-98se-poller-tray')
        clock = Mock()
        watcher = screens.Watcher(1234, 'qwerty', '9x', 'SHOTS', Mock(), clock=clock)
        watcher.look9x = Mock()
        with patch.object(q, 'grab', return_value=black) as grab, patch.object(q, 'qmp') as pointer:
            watcher.watch_black = True
            clock.return_value = 600
            watcher.look()
            watcher.restart_requested = True
            clock.return_value = 900
            watcher.look()
            clock.return_value = 1200
            watcher.look()
            watcher.restart_requested = False
            grab.return_value = visible
            for now in (1200, 1500, 1800):
                clock.return_value = now
                watcher.look()
            self.assertIsNone(watcher.black_since)
        pointer.assert_not_called()

    def test_e0_poweroff_at_the_deadline_takes_priority(self):
        black = frame('ctrl-me2-last')
        for poweroff in (False, True):
            with self.subTest(poweroff=poweroff):
                now = 0

                def sleep(seconds):
                    nonlocal now
                    now += seconds
                    self.assertLessEqual(now, 632)

                def serial_lines(_):
                    lines = ['E0 BOOT'] if now >= 330 else []
                    if poweroff and now >= 630:
                        lines.append('E0 POWEROFF')
                    return lines

                rig = object.__new__(Reading)
                rig.p, rig.dir, rig.max_boots = {'family': '9x'}, 'WORK', 1
                proc = Mock(poll=Mock(return_value=None))
                rig.start = Mock(return_value=proc)
                rig.copy_dirs_9x = Mock(return_value=[])
                rig.install_seen = Mock(return_value=True)
                rig.ended = Mock(return_value=poweroff)
                rig.note, rig.on_line, rig.wait_off, rig.shot = (Mock() for _ in range(4))
                watcher = screens.ModalWatcher(1234, 'qwerty', '9x', 'SHOTS', Mock(), clock=lambda: now)
                watcher.look9x = Mock()
                with patch.object(q, 'serial_lines', side_effect=serial_lines), \
                        patch.object(q, 'grab', return_value=black), \
                        patch.object(q, 'stop_qemu') as stop, patch.object(q, 'qmp') as pointer, \
                        patch.object(screens.time, 'time', side_effect=lambda: now), \
                        patch.object(screens.time, 'sleep', side_effect=sleep), \
                        patch.object(watcher, 'keep', return_value='black.png') as keep:
                    rig.qmp = watcher.port
                    if poweroff:
                        self.assertTrue(rig.leg(lambda _: watcher))
                        rig.wait_off.assert_called_once_with(proc)
                        keep.assert_not_called()
                    else:
                        with self.assertRaisesRegex(screens.GuestFault, 'GUEST-BLACK-SCREEN'):
                            rig.leg(lambda _: watcher)
                        rig.wait_off.assert_not_called()
                        keep.assert_called_once_with(black, 'black-screen')
                self.assertEqual(now, 630 if poweroff else 632)
                self.assertEqual(pointer.call_args_list, [] if poweroff else WAKE_EVENTS)
                stop.assert_called_once_with(proc, rig.qmp)

    def test_matrix_again_poweroff_at_the_deadline_takes_priority(self):
        black = frame('ctrl-me2-last')
        for poweroff in (False, True):
            with self.subTest(poweroff=poweroff):
                now = 0

                def sleep(seconds):
                    nonlocal now
                    now += seconds
                    self.assertLessEqual(now, 632)

                def serial_lines(_):
                    lines = ['E0 BOOT'] if now >= 330 else []
                    if poweroff and now >= 630:
                        lines.append('E0 POWEROFF')
                    return lines

                proc = Mock(poll=Mock(return_value=None))
                rig = Mock(dir='WORK', p={'family': '9x'}, qmp=1234)
                rig.start.return_value = proc
                rig.ended.return_value = poweroff
                watcher = screens.ModalWatcher(rig.qmp, 'qwerty', '9x', 'SHOTS', Mock(), clock=lambda: now)
                watcher.look9x = Mock()
                rig.make_watcher.return_value = watcher
                with patch.object(matrix, 'Matrix', return_value=rig), \
                        patch.object(matrix.os.path, 'isdir', return_value=True), \
                        patch.object(matrix.os, 'walk', return_value=[]), \
                        patch.object(matrix.os, 'listdir', return_value=[]), \
                        patch.object(matrix.Watch, 'menu', create=True), \
                        patch.object(matrix, 'verdict', return_value=0) as verdict, \
                        patch.object(q, 'serial_lines', side_effect=serial_lines), \
                        patch.object(q, 'grab', return_value=black), \
                        patch.object(q, 'stop_qemu') as stop, patch.object(q, 'qmp') as pointer, \
                        patch.object(matrix.time, 'time', side_effect=lambda: now), \
                        patch.object(matrix.time, 'sleep', side_effect=sleep), \
                        patch.object(watcher, 'keep', return_value='black.png') as keep:
                    self.assertEqual(matrix.again(Mock(deadline=800)), 0 if poweroff else 1)
                if poweroff:
                    rig.wait_off.assert_called_once_with(proc)
                    verdict.assert_called_once_with(rig, True, False)
                    keep.assert_not_called()
                else:
                    rig.wait_off.assert_not_called()
                    verdict.assert_not_called()
                    keep.assert_called_once_with(black, 'black-screen')
                    self.assertTrue(rig.note.call_args.args[0].startswith('GUEST-BLACK-SCREEN'))
                self.assertEqual(now, 630 if poweroff else 632)
                self.assertEqual(pointer.call_args_list, [] if poweroff else WAKE_EVENTS)
                stop.assert_called_once_with(proc, rig.qmp)
                rig.finish.assert_called_once_with()


class SourcePrompt(unittest.TestCase):
    def setUp(self):
        corpus = TEMPLATES.parent / 'rigcore' / 'corpus'
        self.insert = q.read_rig_png(corpus / 'rig11-98se-w007-insert-disk.png')
        self.source = q.read_rig_png(corpus / 'rig11-98se-w012-source.png')
        self.retry = q.read_rig_png(corpus / 'rig11-98se-w030-source.png')
        self.rejected = q.read_rig_png(corpus / 'rig12-98se-w008-source-again.png')
        self.dos = q.read_rig_png(corpus / 'rig11-98se-w080-dos.png')

    def test_window_find_uses_active_title_and_body_but_ignores_path_text(self):
        self.assertEqual(screens.modal98(self.insert), 'insert-disk')
        for shot in (self.source, self.retry):
            self.assertEqual(screens.modal98(shot), 'usbd-copy')
        rgb = bytearray(self.source.rgb)
        rgb[(205 * self.source.w + 114) * 3] ^= 255
        self.assertEqual(screens.modal98(q.Screen(self.source.w, self.source.h, rgb)), 'usbd-copy')
        rgb[(72 * self.source.w + 160) * 3] ^= 255
        self.assertIsNone(screens.modal98(q.Screen(self.source.w, self.source.h, rgb)))

        rgb = bytearray(len(self.source.rgb))
        stride = self.source.w * 3
        for y in range(33, 235):
            start = y * stride + 33 * 3
            moved = start + 55 * stride + 46 * 3
            rgb[moved:moved + 443 * 3] = self.source.rgb[start:start + 443 * 3]
        self.assertEqual(screens.window_match(q.Screen(self.source.w, self.source.h, rgb),
                                              '9x-usbd-copy'), (81, 91))

    def usbd_watcher(self, media=None, dirs=(r'C:\SYS', r'C:\CABS')):
        watcher = screens.ModalWatcher(1234, 'qwerty', '9x', 'SHOTS', Mock())
        watcher.keep = Mock(return_value='source.png')
        watcher.copy_dirs = list(dirs)
        watcher.setup_media_dir = media
        return watcher

    def test_narrow_copying_files_uses_usbd_verdict(self):
        narrow = frame('copying-files-usbd-98se')
        self.assertIsNone(screens.window_match(narrow, '9x-usbd-copy'))
        self.assertIsNotNone(screens.window_match(narrow, '9x-copying-files'))
        self.assertEqual(screens.modal98(narrow), 'usbd-copy')
        for watcher_type in (screens.Watcher, screens.ModalWatcher):
            with self.subTest(watcher=watcher_type):
                w = watcher_type(1234, 'qwerty', '9x', 'SHOTS', Mock())
                w.keep = Mock(return_value='source.png')
                w.copy_dirs = [r'C:\SYS']
                rig = object.__new__(Reading)
                rig.track_usbd(w)
                with patch.object(w, 'capture', return_value=narrow), \
                        patch.object(q, 'send_chord') as key, patch.object(q, 'send_text'), \
                        patch.object(screens.time, 'sleep'):
                    for _ in range(5):
                        w.look9x(narrow)
                record = rig.usbd_record([])
                self.assertEqual(record['usbd_prompt'], 'skipped')
                self.assertEqual(record['usbd_copy_events'],
                                 ['seen', r'typed C:\SYS', r'prompt still visible after C:\SYS', 'skipped'])
                self.assertEqual(key.call_args_list.count(call(1234, 'alt-s', 'qwerty')), 1)
                self.assertTrue(any(c.args[0].startswith('USBD-SKIP: usbd.sys ')
                                    for c in w.log.call_args_list))
                self.assertEqual(w.copy_skips, ['COPY-SKIP: usbd.sys (source.png)'])

    def test_narrow_retry_keeps_the_usbd_file_and_records_the_path_error(self):
        narrow = frame('copying-files-usbd-98se')
        retry = replay('98se-narrow-usbd-retry')
        trouble = replay('98se-copy-trouble-retry')
        x, y = screens.window_match(trouble, '9x-copy')
        nx, ny = screens.window_match(narrow, '9x-copying-files')
        # Transfer the alternate error instructions into the narrow usbd.sys
        # dialog without changing its filename, title or source field.
        rgb = bytearray(narrow.rgb)
        for row in range(62):
            start = ((ny + 76 + row) * narrow.w + nx + 60) * 3
            donor = ((y + 73 + row) * trouble.w + x + 55) * 3
            rgb[start:start + 223 * 3] = trouble.rgb[donor:donor + 223 * 3]
        alternate = q.Screen(narrow.w, narrow.h, bytes(rgb))
        # Change a pixel just past "Setup" on the first instruction line.
        offset = ((ny + 80) * narrow.w + nx + 89) * 3
        rgb[offset] ^= 1
        changed = q.Screen(narrow.w, narrow.h, bytes(rgb))
        self.assertNotEqual(changed.digest(), alternate.digest())

        self.assertFalse(screens.usbd_copy_retry(narrow))
        for shot in (retry, alternate, changed):
            self.assertEqual(screens.copy_prompt_fingerprint(shot, 'copy-files'),
                             screens.copy_prompt_fingerprint(narrow, 'copy-files'))
            self.assertIsNone(screens.window_match(shot, '9x-usbd-copy'))
            self.assertEqual(screens.modal98(shot), 'usbd-copy')
            self.assertTrue(screens.usbd_copy_retry(shot))

        for watcher_type in (screens.Watcher, screens.ModalWatcher):
            for shot in (retry, alternate):
                with self.subTest(watcher=watcher_type, retry=shot.digest()):
                    w = watcher_type(1234, 'qwerty', '9x', 'SHOTS', Mock())
                    w.keep = Mock(return_value='source.png')
                    w.watch_usbd = True
                    w.copy_dirs = [r'C:\SYS']
                    with patch.object(w, 'capture', return_value=narrow), \
                            patch.object(q, 'send_chord') as key, patch.object(q, 'send_text'), \
                            patch.object(screens.time, 'sleep'):
                        w.look9x(narrow)
                        w.look9x(narrow)
                        w.look9x(shot)
                        w.look9x(shot)
                        w.look9x(narrow)
                    self.assertEqual(w.usbd_copy_events,
                                     ['seen', r'typed C:\SYS', r'rejected C:\SYS', 'skipped', 'seen'])
                    self.assertEqual(key.call_args_list.count(call(1234, 'alt-s', 'qwerty')), 1)

    def test_insert_disk_before_and_after_usbd_preserves_verdict_events(self):
        w = self.usbd_watcher(media=r'E:\WIN98', dirs=(r'E:\WIN98',))
        with patch.object(w, 'capture', return_value=self.source), \
                patch.object(q, 'send_chord') as key, patch.object(q, 'send_text') as typed, \
                patch.object(screens.time, 'sleep'):
            w.look9x(self.insert)
            w.look9x(self.insert)
            self.assertEqual(w.usbd_copy_events, [])
            w.look9x(self.source)
            w.look9x(self.source)
            w.look9x(self.insert)
            w.look9x(self.insert)
            self.assertEqual(w.usbd_pending_path, r'E:\WIN98')
            self.assertEqual(w.usbd_copy_events, ['seen', r'typed E:\WIN98'])
            w.look9x(self.rejected)
        self.assertEqual(w.usbd_copy_events,
                         ['seen', r'typed E:\WIN98', r'rejected E:\WIN98', 'skipped'])
        self.assertEqual(''.join(c.args[1] for c in typed.call_args_list), r'E:\WIN98')
        self.assertEqual(key.call_args_list.count(call(1234, 'ret', 'qwerty')), 2)

    def test_retry_form_of_the_prompt_is_recognised(self):
        self.assertEqual(screens.modal98(self.rejected), 'usbd-copy')

    def test_media_then_each_folder_then_skip_file_once_then_no_input(self):
        watcher = self.usbd_watcher(media=r'E:\PKG')
        calls = Mock()
        with patch.object(watcher, 'capture', return_value=self.retry), \
                patch.object(q, 'send_chord', calls.key), patch.object(q, 'send_text', calls.text), \
                patch.object(screens.time, 'sleep'):
            watcher.look9x(self.source)
            self.assertEqual(watcher.usbd_prompt, 'seen')
            watcher.look9x(self.source)
            for _ in range(6):
                watcher.look9x(self.rejected)
        expected = []
        for path in (r'E:\PKG', r'C:\SYS', r'C:\CABS'):
            expected.extend([call.key(1234, 'home'), call.key(1234, 'shift-end')])
            expected.extend(call.text(1234, ch, 'qwerty') for ch in path)
            expected.append(call.key(1234, 'ret'))
        expected.append(call.key(1234, 'alt-s', 'qwerty'))
        self.assertEqual(calls.mock_calls, expected)
        self.assertEqual(watcher.usbd_prompt, 'skipped')
        self.assertEqual(watcher.usbd_copy_events,
                         ['seen', r'typed E:\PKG', r'rejected E:\PKG', r'typed C:\SYS',
                          r'rejected C:\SYS', r'typed C:\CABS', r'rejected C:\CABS', 'skipped'])
        self.assertEqual(watcher.copy_typed, 0)
        self.assertIsNone(screens.modal98(self.dos))
        self.assertFalse(screens.ready_wizard98(self.dos))
        self.assertFalse(screens.input_match(self.dos, 'run'))
        for console in (False, True):
            self.assertFalse(screens.run_desktop_match(self.dos, 'desktop-98se', console=console))

    def test_submission_is_confirmed_only_by_a_recognised_follow_on_screen(self):
        for watcher_type in (screens.Watcher, screens.ModalWatcher):
            with self.subTest(watcher=watcher_type):
                watcher = watcher_type(1234, 'qwerty', '9x', 'SHOTS', Mock())
                watcher.keep = Mock(return_value='source.png')
                watcher.watch_usbd = True
                watcher.copy_dirs = [r'C:\SYS']
                watcher.setup_media_dir = r'E:\PKG'
                with patch.object(watcher, 'capture', return_value=self.source), \
                        patch.object(q, 'send_chord'), patch.object(q, 'send_text'), \
                        patch.object(screens.time, 'sleep'):
                    watcher.look9x(self.source)
                    watcher.look9x(self.source)
                    self.assertEqual(watcher.usbd_prompt, 'typed')
                    watcher.look9x(self.dos)
                    self.assertEqual(watcher.usbd_prompt, 'typed')
                    desktop = frame('desktop-98se-poller-tray')
                    watcher.usbd_unmatched = screens.USBD_UNMATCHED_LIMIT - 1
                    with patch.object(watcher, 'unrecognised') as unmatched, \
                            patch.object(screens, 'dialog98') as setup_fallback:
                        for _ in range(screens.USBD_UNMATCHED_LIMIT + 1):
                            watcher.look9x(desktop)
                    unmatched.assert_not_called()
                    setup_fallback.assert_not_called()
                    self.assertEqual(watcher.usbd_unmatched, 0)
                    self.assertEqual(watcher.usbd_copy_attempts, 0)
                    self.assertEqual(watcher.usbd_prompt, 'answered')
                    watcher.look9x(self.source)
                    self.assertEqual(watcher.usbd_prompt, 'seen')
                    watcher.look9x(self.source)
                self.assertEqual(watcher.usbd_copy_events,
                                 ['seen', r'typed E:\PKG', r'accepted E:\PKG', 'seen', r'typed E:\PKG'])

    def test_escape_recognises_desktop_after_skip_and_next_prompt_restarts(self):
        desktop = frame('desktop-98se-poller-tray')
        for watcher_type in (screens.Watcher, screens.ModalWatcher):
            with self.subTest(watcher=watcher_type):
                watcher = watcher_type(1234, 'qwerty', '9x', 'SHOTS', Mock())
                watcher.keep = Mock(return_value='source.png')
                watcher.watch_usbd = True
                watcher.setup_media_dir = r'E:\PKG'
                watcher.copy_dirs = [r'E:\PKG']
                with patch.object(watcher, 'capture', return_value=self.source) as capture, \
                        patch.object(q, 'grab', return_value=desktop), \
                        patch.object(q, 'send_chord') as key, patch.object(q, 'send_text'), \
                        patch.object(watcher, 'unrecognised') as unmatched, \
                        patch.object(screens, 'dialog98') as setup_fallback, \
                        patch.object(screens.time, 'sleep'):
                    watcher.look9x(self.source)
                    watcher.look9x(self.source)
                    watcher.look9x(self.rejected)
                    watcher.look9x(self.rejected)
                    self.assertEqual(watcher.usbd_prompt, 'skipped')
                    self.assertEqual(key.call_args_list.count(call(1234, 'alt-s', 'qwerty')), 1)
                    key.reset_mock()
                    capture.return_value = desktop
                    self.assertFalse(watcher.escape98())
                    self.assertEqual(watcher.usbd_copy_attempts, 0)
                    self.assertEqual(watcher.usbd_prompt, 'skipped')
                    key.assert_not_called()
                    unmatched.assert_not_called()
                    setup_fallback.assert_not_called()
                    capture.return_value = self.source
                    watcher.look9x(self.source)
                    key.assert_not_called()
                    watcher.look9x(self.source)
                self.assertEqual(watcher.usbd_copy_events,
                                 ['seen', r'typed E:\PKG', r'rejected E:\PKG', 'skipped',
                                  'seen', r'typed E:\PKG'])

    def test_new_prompt_directly_after_skipping_the_retry_form(self):
        for watcher_type in (screens.Watcher, screens.ModalWatcher):
            with self.subTest(watcher=watcher_type):
                watcher = watcher_type(1234, 'qwerty', '9x', 'SHOTS', Mock())
                watcher.keep = Mock(return_value='source.png')
                watcher.watch_usbd = True
                watcher.copy_dirs = [r'C:\SYS']
                with patch.object(watcher, 'capture', return_value=self.source), \
                        patch.object(q, 'send_chord') as key, patch.object(q, 'send_text') as typed, \
                        patch.object(screens.time, 'sleep'):
                    watcher.look9x(self.source)
                    watcher.look9x(self.source)
                    watcher.look9x(self.rejected)
                    self.assertEqual(watcher.usbd_prompt, 'skipped')
                    key.reset_mock()
                    typed.reset_mock()
                    watcher.look9x(self.rejected)
                    self.assertEqual(watcher.usbd_prompt, 'skipped')
                    watcher.look9x(self.retry)
                    self.assertEqual(watcher.usbd_prompt, 'seen')
                    key.assert_not_called()
                    typed.assert_not_called()
                    watcher.look9x(self.retry)
                self.assertEqual(key.call_args_list,
                                 [call(1234, 'home'), call(1234, 'shift-end'), call(1234, 'ret')])
                self.assertEqual(''.join(c.args[1] for c in typed.call_args_list), r'C:\SYS')
                self.assertEqual(watcher.usbd_copy_events,
                                 ['seen', r'typed C:\SYS', r'rejected C:\SYS', 'skipped',
                                  'seen', r'typed C:\SYS'])

    def test_escape_observes_recognised_setup_progress(self):
        corpus = TEMPLATES.parent / 'rigcore' / 'corpus'
        for kind in ('wizard', 'restart'):
            follow_on = q.read_rig_png(corpus / ('98se-' + kind + '.png'))
            self.assertEqual(screens.modal98(follow_on), kind)
            for watcher_type in (screens.Watcher, screens.ModalWatcher):
                with self.subTest(kind=kind, watcher=watcher_type):
                    watcher = watcher_type(1234, 'qwerty', '9x', 'SHOTS', Mock())
                    watcher.keep = Mock(return_value='source.png')
                    watcher.watch_usbd = True
                    watcher.copy_dirs = [r'C:\SYS']
                    with patch.object(watcher, 'capture', return_value=self.source) as capture, \
                            patch.object(q, 'grab', return_value=follow_on), \
                            patch.object(q, 'send_chord'), patch.object(q, 'send_text'), \
                            patch.object(screens.time, 'sleep'):
                        watcher.look9x(self.source)
                        watcher.look9x(self.source)
                        capture.return_value = follow_on
                        watcher.escape98()
                    self.assertIsNone(watcher.usbd_pending_path)
                    self.assertEqual(watcher.usbd_prompt, 'answered')
                    self.assertEqual(watcher.usbd_copy_attempts, 0)
                    self.assertEqual(watcher.usbd_copy_events,
                                     ['seen', r'typed C:\SYS', r'accepted C:\SYS'])

    def test_failed_skip_is_not_recorded_as_sent(self):
        watcher = self.usbd_watcher(dirs=(r'C:\SYS',))
        with patch.object(watcher, 'capture', return_value=self.source), \
                patch.object(q, 'send_chord') as key, patch.object(q, 'send_text'), \
                patch.object(screens.time, 'sleep'):
            watcher.look9x(self.source)
            watcher.look9x(self.source)
            key.side_effect = q.QmpError('monitor closed')
            with self.assertRaises(q.QmpError):
                watcher.look9x(self.rejected)
        self.assertEqual(watcher.usbd_prompt, 'seen')
        self.assertEqual(watcher.usbd_copy_events, ['seen', r'typed C:\SYS', r'rejected C:\SYS'])

    def test_unrecognised_frames_after_the_prompt_fail_fast(self):
        watcher = self.usbd_watcher(dirs=())
        with patch.object(watcher, 'capture', return_value=self.retry), \
                patch.object(q, 'send_chord'), patch.object(q, 'send_text'), \
                patch.object(screens.time, 'sleep'):
            watcher.look9x(self.source)
            watcher.look9x(self.source)
            with self.assertRaises(screens.GuestFault) as raised:
                for _ in range(screens.USBD_UNMATCHED_LIMIT):
                    watcher.look9x(self.dos)
        self.assertIn('USBD-PROMPT-STUCK', str(raised.exception))
        fresh = self.usbd_watcher()
        for _ in range(screens.USBD_UNMATCHED_LIMIT + 5):
            fresh.look9x(self.dos)

    def test_typing_stops_when_the_dialog_disappears(self):
        watcher = screens.ModalWatcher(1234, 'qwerty', '9x', 'SHOTS', Mock())
        watcher.keep = Mock(return_value='source.png')
        watcher.copy_dirs = [r'C:\SYS']
        with patch.object(watcher, 'capture', side_effect=[self.retry, self.dos]), \
                patch.object(q, 'send_chord') as key, patch.object(q, 'send_text') as type_text, \
                patch.object(screens.time, 'sleep'):
            watcher.look9x(self.source)
            watcher.look9x(self.source)
        self.assertEqual(key.call_args_list, [call(1234, 'home')])
        type_text.assert_not_called()
        self.assertEqual(watcher.usbd_prompt, 'seen')
        self.assertEqual(watcher.usbd_copy_events, ['seen'])
        self.assertEqual(watcher.usbd_copy_attempts, 0)
        with patch.object(watcher, 'capture', return_value=self.retry), \
                patch.object(q, 'send_chord') as key, patch.object(q, 'send_text') as type_text, \
                patch.object(screens.time, 'sleep'):
            watcher.look9x(self.source)
            watcher.look9x(self.source)
        self.assertEqual(key.call_args_list, [call(1234, 'home'), call(1234, 'shift-end'), call(1234, 'ret')])
        self.assertEqual(''.join(c.args[1] for c in type_text.call_args_list), r'C:\SYS')
        self.assertEqual(watcher.usbd_copy_events, ['seen', r'typed C:\SYS'])


    def test_recognised_usbd_prompt_cannot_repeat_forever(self):
        watcher = self.usbd_watcher(dirs=(r'C:\SYS',))
        with patch.object(watcher, 'capture', return_value=self.rejected), \
                patch.object(q, 'send_chord') as key, patch.object(q, 'send_text'), \
                patch.object(screens.time, 'sleep'):
            with self.assertRaisesRegex(screens.GuestFault, 'USBD-PROMPT-STUCK: usbd.sys'):
                for _ in range(screens.COPY_PROMPT_LIMIT):
                    watcher.look9x(self.rejected)
        self.assertEqual(key.call_args_list.count(call(1234, 'alt-s', 'qwerty')), 1)
        self.assertEqual(watcher.usbd_copy_events,
                         ['seen', r'typed C:\SYS', r'rejected C:\SYS', 'skipped'])


class CopyingFiles(unittest.TestCase):
    def setUp(self):
        self.source = frame('copying-files-98se')
        self.watcher = screens.ModalWatcher(1234, 'qwerty', '9x', 'SHOTS', Mock())
        self.watcher.keep = Mock(return_value='copy.png')
        self.watcher.setup_media_dir = r'E:\WIN98'
        self.watcher.copy_dirs = [r'E:\WIN98', r'C:\SYS']

    def paint(self, x, y, width, height):
        rgb = bytearray(self.source.rgb)
        for yy in range(y, y + height):
            start = (yy * self.source.w + x) * 3
            rgb[start:start + width * 3] = bytes(self.source.px(x, y)) * width
        return q.Screen(self.source.w, self.source.h, rgb)

    def test_layout_ignores_filename_and_path_but_requires_the_source_field(self):
        self.assertEqual(screens.modal98(self.source), 'copy-files')
        other_file = self.paint(86, 34, 76, 12)
        other_path = self.paint(65, 171, 65, 12)
        for shot in (other_file, other_path):
            self.assertNotEqual(shot.rgb, self.source.rgb)
            self.assertEqual(screens.modal98(shot), 'copy-files')
        missing_field = self.paint(55, 164, 220, 20)
        self.assertIsNone(screens.modal98(missing_field))

        stride = self.source.w * 3
        moved = bytearray(640 * 480 * 3)
        for y in range(self.source.h):
            start = ((y + 80) * 640 + 130) * 3
            moved[start:start + stride] = self.source.rgb[y * stride:(y + 1) * stride]
        self.assertEqual(screens.modal98(q.Screen(640, 480, moved)), 'copy-files')

    def test_other_dialogs_do_not_match_copying_files_layout(self):
        corpus = TEMPLATES.parent / 'rigcore' / 'corpus'
        for shot, kind in (
                (q.read_rig_png(corpus / 'rig11-98se-w007-insert-disk.png'), 'insert-disk'),
                (frame('insert-copy-98se'), 'insert-disk-copy'),
                (frame('windows-protection-error'), None),
                (q.read_rig_png(corpus / '98se-wizard.png'), 'wizard')):
            with self.subTest(kind=kind):
                self.assertEqual(screens.modal98(shot), kind)
                self.assertIsNone(screens.window_match(shot, '9x-copying-files'))

    def test_editing_path_preserves_media_attempt(self):
        w = self.watcher
        edited = self.paint(65, 171, 65, 12)
        self.assertNotEqual(edited.rgb, self.source.rgb)
        with patch.object(w, 'capture', return_value=self.source) as capture, \
                patch.object(q, 'send_chord'), patch.object(q, 'send_text') as typed, \
                patch.object(screens.time, 'sleep'):
            for shot in (self.source, edited):
                capture.return_value = shot
                w.look9x(shot)
                w.look9x(shot)
        self.assertEqual(''.join(c.args[1] for c in typed.call_args_list), r'E:\WIN98C:\SYS')

    def test_plain_insert_disk_preserves_source_attempt_without_spending_copy_looks(self):
        w = self.watcher
        insert = q.read_rig_png(TEMPLATES.parent / 'rigcore' / 'corpus' /
                                'rig11-98se-w007-insert-disk.png')
        self.assertEqual(screens.modal98(insert), 'insert-disk')
        with patch.object(screens, 'COPY_PROMPT_LIMIT', 4), \
                patch.object(w, 'capture', return_value=self.source), \
                patch.object(q, 'send_chord') as key, patch.object(q, 'send_text') as typed, \
                patch.object(screens.time, 'sleep'):
            w.look9x(self.source)
            w.look9x(self.source)
            w.look9x(insert)
            w.look9x(insert)
            w.look9x(self.source)
        key.assert_called_with(1234, 'ret', 'qwerty')
        self.assertEqual(''.join(c.args[1] for c in typed.call_args_list), r'E:\WIN98')
        self.assertEqual(w.copy_looks, 3)
        self.assertEqual(w.copy_typed, 1)
        self.assertEqual(w.usbd_copy_events, [])

    def test_different_editable_form_gets_its_own_paths(self):
        w = self.watcher
        insert = frame('insert-copy-98se')
        with patch.object(w, 'capture', return_value=self.source) as capture, \
                patch.object(q, 'send_chord'), patch.object(q, 'send_text') as typed, \
                patch.object(screens.time, 'sleep'):
            w.look9x(self.source)
            w.look9x(self.source)
            capture.return_value = insert
            w.look9x(insert)
            w.look9x(insert)
        self.assertEqual(''.join(c.args[1] for c in typed.call_args_list), r'E:\WIN98' * 2)
        self.assertEqual(w.copy_looks, 2)

    def test_media_first_then_fallback_and_skip_with_stuck_file_name(self):
        w = self.watcher
        with patch.object(w, 'capture', return_value=self.source), \
                patch.object(q, 'send_chord') as key, patch.object(q, 'send_text') as typed, \
                patch.object(screens.time, 'sleep'):
            w.look9x(self.source)
            key.assert_not_called()
            w.look9x(self.source)
            self.assertEqual(''.join(c.args[1] for c in typed.call_args_list), r'E:\WIN98')
            self.assertIn(r'9x copy-files: typed E:\WIN98', w.log.call_args.args[0])
            typed.reset_mock()
            with self.assertRaisesRegex(screens.GuestFault, 'COPY-PROMPT-STUCK: hidclass.sys'):
                for _ in range(screens.COPY_PROMPT_LIMIT - 2):
                    w.look9x(self.source)
        self.assertEqual(''.join(c.args[1] for c in typed.call_args_list), r'C:\SYS')
        self.assertEqual(key.call_args_list.count(call(1234, 'alt-s', 'qwerty')), 1)
        self.assertEqual(w.usbd_copy_events, [])
        skip = 'COPY-SKIP: hidclass.sys (copy.png)'
        self.assertEqual([c.args[0] for c in w.log.call_args_list
                          if c.args[0].startswith('COPY-SKIP:')], [skip])

    def test_smoke_ks_source_is_a_skippable_setup_file(self):
        source = replay('smokerig-r2-ks-source')
        self.assertEqual(screens.modal98(source), 'copy-files')
        template, fingerprint = screens.copy_prompt_fingerprint(source, 'copy-files')
        self.assertEqual(template, '9x-copying-files')
        self.assertEqual(fingerprint, '83a64d243fbb810ed50e5c3eb835c4a3fdba46cba8932df865b661ce81e8c436')
        self.assertEqual(screens.COPY_PROMPT_FILES[fingerprint], 'ks.sys')
        w = self.watcher
        w.copy_dirs = [r'C:\SYS']
        with patch.object(w, 'capture', return_value=source), \
                patch.object(q, 'send_chord') as key, patch.object(q, 'send_text') as typed, \
                patch.object(screens.time, 'sleep'):
            for _ in range(8):
                w.look9x(source)
        self.assertEqual(''.join(c.args[1] for c in typed.call_args_list), r'E:\WIN98C:\SYS')
        self.assertEqual(key.call_args_list.count(call(1234, 'alt-s', 'qwerty')), 1)
        self.assertEqual(w.copy_skips, ['COPY-SKIP: ks.sys (copy.png)'])

    def test_legacy_copy_without_a_titlebar_is_other(self):
        with patch.object(screens, 'dialog98', return_value='copy-files'), \
                patch.object(screens, 'copy_titlebar', return_value=None):
            self.assertEqual(screens.legacy_dialog98(self.source), 'other')

    def test_copy_paths_without_a_prompt_use_the_base_folders(self):
        w = self.watcher
        w.copy_dirs = []
        self.assertEqual(w.copy_paths('copy-files'), [r'C:\WINDOWS\OPTIONS\CABS'])
        w.copy_dirs = [r'C:\SYS', r'C:\SYS']
        self.assertEqual(w.copy_paths('insert-disk-copy'), [r'C:\SYS'])

    def test_legacy_copy_progress_clears_history_without_sending_keys(self):
        progress = replay('smokerig-r2-copy-progress')
        prompt = replay('smokerig-r2-ks-source')
        self.assertEqual(screens.dialog98(progress), 'copy-files')
        self.assertEqual(screens.legacy_dialog98(progress), 'other')
        self.assertEqual(screens.legacy_dialog98(prompt), 'copy-files')
        w = screens.Watcher(1234, 'qwerty', '9x', 'SHOTS', Mock())
        w.keep = Mock(return_value='copy.png')
        w.copy_dirs = [r'C:\SYS']
        with patch.object(q, 'send_chord') as key, patch.object(q, 'send_text') as typed, \
                patch.object(screens.time, 'sleep'):
            for _ in range(6):
                w.look9x(progress)
            key.assert_not_called()
            typed.assert_not_called()
            for _ in range(2):
                w.look9x(prompt)
            self.assertEqual(w.copy_typed, 1)
            for _ in range(6):
                w.look9x(progress)
            typed.assert_called_once_with(1234, r'C:\SYS', 'qwerty')
            self.assertEqual(key.call_args_list,
                             [call(1234, value) for value in ('home', 'shift-end', 'ret')])
        self.assertEqual((w.copy_prompt, w.copy_looks, w.copy_typed), (None, 0, 0))
        self.assertEqual(w.copy_path_submissions, {'ks.sys': 1})

    def test_fe_vendor_copy_prompt_does_not_authorize_skip(self):
        shot = replay('98fe-wkwltest-source')
        self.assertEqual(screens.legacy_dialog98(shot), 'copy-files')
        w = screens.Watcher(1234, 'qwerty', '9x', 'SHOTS', Mock())
        w.keep = Mock(return_value='copy.png')
        w.copy_dirs = [r'C:\SYS']
        with patch.object(q, 'send_chord') as key, patch.object(q, 'send_text') as typed, \
                patch.object(screens.time, 'sleep'):
            for _ in range(3):
                w.look9x(shot)
            with self.assertRaisesRegex(screens.GuestFault, 'COPY-PROMPT-SKIP-REFUSED'):
                w.look9x(shot)
        typed.assert_called_once_with(1234, r'C:\SYS', 'qwerty')
        self.assertNotIn(call(1234, 'alt-s', 'qwerty'), key.call_args_list)

    def test_modal_watcher_skip_is_written_to_result_json(self):
        w = self.watcher
        with patch.object(w, 'capture', return_value=self.source), \
                patch.object(q, 'send_chord'), patch.object(q, 'send_text'), \
                patch.object(screens.time, 'sleep'):
            for _ in range(6):
                w.look9x(self.source)

        rig = object.__new__(Reading)
        other = screens.Watcher(1234, 'qwerty', '9x', 'SHOTS', Mock())
        other.record_copy_skip('hidclass.sys', 'copy.png')
        rig.track_usbd(w)
        rig.track_usbd(w)
        rig.track_usbd(other)
        rig.a = Mock(guest='98se', base='base', package='package')
        rig.p, rig.dir, rig.medium, rig.stick = {'name': '98 SE'}, 'RUN', 'MEDIUM', 'STICK'
        rig.qemu, rig.qimg, rig.layout, rig.t0 = 'QEMU', 'QIMG', 'qwerty', 0
        rig.boots = rig.gate_misses = rig.not_plugged = []
        rig.tokens = rig.mouse = rig.kbd_withheld = {}
        rig.logs = Mock(return_value={})
        rig.all_lines = Mock(return_value=[])
        rig.note = Mock()
        rig.qemu_args = Mock(return_value=[])
        rig.audio_record = Mock(return_value={})
        result_file = mock_open()
        with patch('run_e0.open', result_file, create=True), patch('run_e0.os.makedirs'), \
                patch.object(q, 'sha256_file', return_value='hash'), \
                patch.object(q, 'fat_read_file', return_value=None), \
                patch.object(q, 'qemu_version', return_value='version'):
            rig.finish()
        result_file.assert_called_once_with(str(Path('RUN', 'result.json')), 'w')
        writes = result_file.return_value.write.call_args_list
        record = json.loads(''.join(c.args[0] for c in writes))
        self.assertEqual(record['copy_skips'], ['COPY-SKIP: hidclass.sys (copy.png)'] * 2)

    def test_refuses_skip_for_fingerprinted_vendor_and_unreadable_file(self):
        for shot, filename in ((frame('copying-files-e1g60i32-me'), 'e1g60i32.sys'),
                               (self.paint(86, 34, 76, 12), 'file unknown')):
            with self.subTest(filename=filename):
                w = screens.ModalWatcher(1234, 'qwerty', '9x', 'SHOTS', Mock())
                w.keep = Mock(return_value='copy.png')
                w.copy_dirs = [r'C:\SYS']
                with patch.object(w, 'capture', return_value=shot), \
                        patch.object(q, 'send_chord') as key, patch.object(q, 'send_text') as typed, \
                        patch.object(screens.time, 'sleep'):
                    w.look9x(shot)
                    w.look9x(shot)
                    w.look9x(shot)
                    with self.assertRaisesRegex(screens.GuestFault, 'COPY-PROMPT-SKIP-REFUSED: ' + filename):
                        w.look9x(shot)
                self.assertEqual(''.join(c.args[1] for c in typed.call_args_list), r'C:\SYS')
                self.assertNotIn(call(1234, 'alt-s', 'qwerty'), key.call_args_list)
                self.assertEqual(w.copy_skips, [])

    def test_legacy_second_copy_prompt_restarts_the_deduplicated_sequence(self):
        w = screens.Watcher(1234, 'qwerty', '9x', 'SHOTS', Mock())
        w.keep = Mock(return_value='copy.png')
        w.copy_dirs = [r'C:\SYS', r'C:\SYS', r'C:\CABS']
        vendor = frame('copying-files-e1g60i32-me')
        with patch.object(q, 'send_chord') as key, patch.object(q, 'send_text') as typed, \
                patch.object(screens.time, 'sleep'):
            for _ in range(6):
                w.look9x(self.source)
            for _ in range(5):
                w.look9x(vendor)
            with self.assertRaisesRegex(
                    screens.GuestFault, re.escape(r'e1g60i32.sys after offering C:\SYS, C:\CABS')):
                w.look9x(vendor)
        self.assertEqual(typed.call_args_list,
                         [call(1234, r'C:\SYS', 'qwerty'), call(1234, r'C:\CABS', 'qwerty')] * 2)
        self.assertEqual(key.call_args_list.count(call(1234, 'alt-s', 'qwerty')), 1)
        self.assertEqual(w.copy_path_submissions, {'hidclass.sys': 2, 'e1g60i32.sys': 2})

    def test_package_prompt_backstop_counts_only_offered_folders(self):
        w = self.watcher
        w.copy_dirs = [r'C:\SYS']
        _, fingerprint = screens.copy_prompt_fingerprint(self.source, 'copy-files')
        w.copy_path_submissions['hidclass.sys'] = 19
        with patch.object(screens, 'copy_prompt_fingerprint', return_value=('9x-copy', fingerprint)), \
                patch.object(w, 'submit_ordinary_copy_path', return_value=True) as submit:
            w.observe_copy_prompt(self.source, 'copy-files')
            w.copy_file(self.source, 'copy-files')
            submit.assert_called_once_with(self.source, 'copy-files', r'C:\SYS')
            w.clear_copy_prompt()
            w.observe_copy_prompt(self.source, 'copy-files')
            with self.assertRaisesRegex(screens.GuestFault, '20 path submissions'):
                w.copy_file(self.source, 'copy-files')

    def test_unfingerprintable_prompts_have_separate_message_keys(self):
        w = screens.Watcher(1234, 'qwerty', '9x', 'SHOTS', Mock())
        w.keep = Mock(return_value='copy.png')
        w.copy_dirs = [r'C:\SYS']
        message = self.paint(86, 34, 76, 12)
        path = self.paint(65, 171, 65, 12)
        with patch.object(screens, 'window_match', return_value=None), \
                patch.object(q, 'send_chord'), patch.object(q, 'send_text') as typed, \
                patch.object(screens.time, 'sleep'):
            w.look9x(self.source)
            w.look9x(self.source)
            first_key = w.copy_prompt
            w.look9x(path)
            self.assertEqual(w.copy_prompt, first_key)
            w.copy_path_submissions[first_key[1]] = 20
            w.look9x(message)
            w.look9x(message)
            second_key = w.copy_prompt
            self.assertNotEqual(second_key, first_key)
            w.look9x(self.source)
            with self.assertRaisesRegex(screens.GuestFault, '20 path submissions'):
                w.look9x(self.source)
        self.assertEqual(w.copy_path_submissions, {first_key[1]: 20, second_key[1]: 1})
        self.assertEqual(typed.call_args_list, [call(1234, r'C:\SYS', 'qwerty')] * 2)

    def test_unfingerprintable_retry_keeps_folder_sequence_and_submission_total(self):
        initial = replay('smokerig-r2-package-source')
        retry = replay('smokerig-r2-path-error')
        w = screens.Watcher(1234, 'qwerty', '9x', 'SHOTS', Mock())
        w.setup_media_dir = r'E:\WIN98'
        w.copy_dirs = [r'C:\SYS', r'C:\CABS']
        with patch.object(screens, 'window_match', return_value=None), \
                patch.object(w, 'submit_ordinary_copy_path', return_value=True) as submit:
            for shot in (initial, retry):
                self.assertEqual(screens.dialog98(shot), 'copy-files')
                w.observe_copy_prompt(shot, 'copy-files')
                w.copy_file(shot, 'copy-files')
            self.assertEqual(submit.call_args_list,
                             [call(initial, 'copy-files', r'C:\SYS'),
                              call(retry, 'copy-files', r'C:\CABS')])
            key = w.copy_prompt[1]
            self.assertIsNotNone(key[1])
            self.assertEqual(w.copy_path_submissions, {key: 2})
            for _ in range(28):
                w.clear_copy_prompt()
                w.observe_copy_prompt(initial, 'copy-files')
                w.copy_file(initial, 'copy-files')
            w.clear_copy_prompt()
            w.observe_copy_prompt(retry, 'copy-files')
            with self.assertRaisesRegex(screens.GuestFault, 'file unknown.*30 path submissions'):
                w.copy_file(retry, 'copy-files')
            self.assertEqual(w.copy_path_submissions, {key: 30})

    def test_message_identity_includes_pixels_left_of_the_title_run(self):
        shot = replay('smokerig-r2-package-source')
        y, left, right = screens.titlebar(shot)
        rgb = bytearray(shot.rgb)
        offset = ((y + 34) * shot.w + left + 90) * 3
        rgb[offset] ^= 1
        changed = q.Screen(shot.w, shot.h, rgb)
        w = screens.Watcher(1234, 'qwerty', '9x', 'SHOTS', Mock())
        with patch.object(screens, 'titlebar', return_value=(y, left + 150, right)), \
                patch.object(screens, 'window_match', return_value=None), \
                patch.object(w, 'submit_ordinary_copy_path', return_value=True):
            keys = []
            for frame in (shot, changed):
                w.observe_copy_prompt(frame, 'copy-files')
                keys.append(w.copy_prompt[1])
                w.copy_file(frame, 'copy-files')
        self.assertNotEqual(*keys)
        self.assertEqual(w.copy_path_submissions, dict.fromkeys(keys, 1))

    def test_titleless_copy_message_identity_uses_a_stable_crop(self):
        a = q.Screen(96, 64, bytes(96 * 64 * 3))
        rgb = bytearray(a.rgb)
        rgb[(35 * a.w + 35) * 3] = 255
        b = q.Screen(a.w, a.h, rgb)
        self.assertIsNone(screens.titlebar(a))
        self.assertIsNone(screens.titlebar(b))
        self.assertIsNotNone(screens.copy_message_digest(a))
        self.assertNotEqual(screens.copy_message_digest(a), screens.copy_message_digest(b))

    def test_copy_digest_clips_title_and_message_to_the_frame(self):
        shot = q.Screen(4, 32, bytes(range(256)) + bytes(range(128)))
        # The title spans rows 0-16 and the message starts at row 29.
        expected = b''.join(shot.rgb[row * 12 + 6:(row + 1) * 12]
                            for row in (*range(17), *range(29, 32)))
        with patch.object(screens, 'copy_titlebar', return_value=(-1, 2, 5)):
            self.assertEqual(screens.copy_message_digest(shot), hashlib.sha256(expected).hexdigest())

    def test_escape_does_not_count_or_mislabel_copy_prompts(self):
        w = self.watcher
        with patch.object(w, 'capture', return_value=self.source) as capture, \
                patch.object(q, 'send_chord'), patch.object(q, 'send_text'), \
                patch.object(screens.time, 'sleep'):
            w.look9x(self.source)
            for _ in range(screens.COPY_PROMPT_LIMIT):
                self.assertFalse(w.escape98())
            self.assertEqual(w.copy_looks, 1)
            self.assertIsNone(getattr(w, 'unmatched', None))
            w.look9x(self.source)
            self.assertEqual(w.copy_looks, 2)
            capture.return_value = q.Screen(96, 64, bytes(96 * 64 * 3))
            self.assertFalse(w.escape98())
        unmatched = [c.args[0] for c in w.log.call_args_list if 'modal not recognised' in c.args[0]]
        self.assertEqual(len(unmatched), 1)

    def test_legacy_narrow_insert_refuses_unfingerprinted_file(self):
        crop = frame('insert-copy-98se')
        # The legacy classifier also checks the left window highlight.
        stride = crop.w * 3
        padded = b''.join(b'\xff\xff\xff' + crop.rgb[i:i + stride]
                          for i in range(0, len(crop.rgb), stride))
        shot = q.Screen(crop.w + 1, crop.h, padded)
        x, y = screens.window_match(shot, '9x-insert-copy')
        rgb = bytearray(shot.rgb)
        rgb[((y + 35) * shot.w + x + 60) * 3] ^= 1
        shot = q.Screen(shot.w, shot.h, rgb)
        kind = 'insert-disk-copy'
        self.assertEqual(screens.dialog98(shot, recognize_insert_disk=True), kind)
        template, fingerprint = screens.copy_prompt_fingerprint(shot, kind)
        self.assertEqual(template, '9x-insert-copy')
        self.assertIsNotNone(fingerprint)
        self.assertNotIn(fingerprint, screens.COPY_PROMPT_FILES)

        w = screens.Watcher(1234, 'qwerty', '9x', 'SHOTS', Mock())
        w.keep = Mock(return_value='copy.png')
        w.setup_media_dir = r'E:\WIN98'
        w.copy_dirs = [r'E:\WIN98', r'C:\SYS', r'C:\SYS']
        with patch.object(q, 'send_chord') as key, patch.object(q, 'send_text') as typed, \
                patch.object(screens.time, 'sleep'):
            for _ in range(5):
                w.look9x(shot)
            with self.assertRaisesRegex(screens.GuestFault, 'COPY-PROMPT-SKIP-REFUSED: file unknown'):
                w.look9x(shot)
        self.assertEqual(typed.call_args_list,
                         [call(1234, r'E:\WIN98', 'qwerty'), call(1234, r'C:\SYS', 'qwerty')])
        self.assertNotIn(call(1234, 'alt-s', 'qwerty'), key.call_args_list)

    def test_unrecognised_follow_on_restarts_the_folder_sequence(self):
        w = self.watcher
        w.copy_dirs *= 10
        source = frame('copying-files-e1g60i32-me')
        unknown = q.Screen(96, 64, bytes(96 * 64 * 3))
        with patch.object(w, 'capture', return_value=source), \
                patch.object(q, 'send_chord') as key, patch.object(q, 'send_text') as typed, \
                patch.object(screens.time, 'sleep'):
            for gap in (screens.COPY_PROMPT_LIMIT, 1, 1, 1):
                w.look9x(source)
                w.look9x(source)
                for _ in range(gap):
                    w.look9x(unknown)
                self.assertEqual(w.copy_looks, 0)
        self.assertEqual(''.join(c.args[1] for c in typed.call_args_list), r'E:\WIN98' * 4)
        self.assertNotIn(call(1234, 'alt-s', 'qwerty'), key.call_args_list)

    def test_transient_redraw_cannot_restart_same_unknown_file_forever(self):
        w = self.watcher
        source = self.paint(86, 34, 76, 12)
        self.assertEqual(screens.modal98(source), 'copy-files')
        _, fingerprint = screens.copy_prompt_fingerprint(source, 'copy-files')
        self.assertIsNotNone(fingerprint)
        self.assertNotIn(fingerprint, screens.COPY_PROMPT_FILES)
        unknown = q.Screen(96, 64, bytes(96 * 64 * 3))
        self.assertIsNone(screens.modal98(unknown))
        w.copy_dirs *= 10
        limit = 30
        with patch.object(w, 'capture', return_value=source), \
                patch.object(q, 'send_chord') as key, patch.object(q, 'send_text') as typed, \
                patch.object(screens.time, 'sleep'):
            for _ in range(limit):
                w.look9x(source)
                w.look9x(source)
                w.look9x(unknown)
            w.look9x(source)
            with self.assertRaisesRegex(screens.GuestFault,
                                        r'COPY-PROMPT-STUCK: .*file unknown.*30 path submissions'):
                w.look9x(source)
        self.assertEqual(''.join(c.args[1] for c in typed.call_args_list), r'E:\WIN98' * limit)
        self.assertNotIn(call(1234, 'alt-s', 'qwerty'), key.call_args_list)

    def test_desktop_between_same_file_prompts_restarts_folder_sequence(self):
        w = self.watcher
        desktop = frame('desktop-98se-poller-tray')
        self.assertIsNone(screens.modal98(desktop))
        self.assertTrue(screens.run_desktop_match(desktop, 'desktop-98se', console=True))
        with patch.object(w, 'capture', return_value=self.source), \
                patch.object(q, 'send_chord'), patch.object(q, 'send_text') as typed, \
                patch.object(screens.time, 'sleep'):
            for _ in range(4):
                w.look9x(self.source)
                w.look9x(self.source)
                w.look9x(desktop)
                self.assertEqual(w.copy_looks, 0)
        self.assertEqual(''.join(c.args[1] for c in typed.call_args_list), r'E:\WIN98' * 4)
        self.assertEqual(w.copy_path_submissions, {'hidclass.sys': 4})


class DesktopGate(unittest.TestCase):
    def test_rejects_box_confined_to_the_widened_nusb_tray_strip(self):
        for name in ('idle-desktop', 'rescan-desktop'):
            with self.subTest(name=name):
                shot = replay('smokerig-r2-' + name)
                self.assertTrue(screens.run_desktop_match(shot, 'desktop-98se', console=True))
                rgb = bytearray(shot.rgb)
                for row in range(460, 474):
                    start = (row * shot.w + 537) * 3
                    rgb[start:start + 14 * 3] = bytes((255, 255, 192)) * 14
                self.assertFalse(screens.run_desktop_match(q.Screen(shot.w, shot.h, rgb),
                                                           'desktop-98se', console=True))

    def test_withheld_captures_now_send_usb_console_win_r(self):
        rig = object.__new__(Reading)
        rig.a = Mock(guest='98se')
        rig.qmp, rig.layout, rig.note = 1234, 'qwerty', Mock()
        for state in ('tray', 'rescan', 'focused', 'im4'):
            with self.subTest(state=state):
                screen = frame('desktop-98se-poller-' + state)
                watcher = Mock(capture=Mock(return_value=screen))
                self.assertFalse(screens.fixed_match(screen, 'desktop-98se'))
                self.assertFalse(screens.fixed_match(screen, 'desktop-98se-poller'))
                self.assertFalse(screens.run_desktop_match(screen, 'desktop-98se'))
                with patch.object(q, 'console_chord') as usb, patch.object(q, 'send_chord') as ps2:
                    self.assertTrue(rig.open_run(watcher, console=True))
                usb.assert_called_once_with(1234, 'e0vga', 'meta_l-r', 'qwerty')
                ps2.assert_not_called()

    def test_smoke_r2_desktop_gate(self):
        rig = object.__new__(Reading)
        rig.a = Mock(guest='98se')
        rig.qmp, rig.layout, rig.note = 1234, 'qwerty', Mock()
        for name in ('enable-desktop', 'rescan-desktop', 'idle-desktop'):
            with self.subTest(name=name):
                shot = replay('smokerig-r2-' + name)
                watcher = Mock(capture=Mock(return_value=shot))
                with patch.object(q, 'console_chord') as usb:
                    self.assertTrue(rig.open_run(watcher, console=True))
                usb.assert_called_once_with(1234, 'e0vga', 'meta_l-r', 'qwerty')

        for name in ('ks-source', 'copy-progress', 'hardware-status', 'wizard', 'console'):
            with self.subTest(name=name):
                shot = replay('smokerig-r2-' + name)
                self.assertFalse(screens.run_desktop_match(shot, 'desktop-98se', console=True))

        shot = replay('smokerig-r2-enable-desktop')
        rgb = bytearray(shot.rgb)
        offset = (230 * shot.w + 314) * 3
        rgb[offset:offset + 3] = b'\xff' * 3
        self.assertFalse(screens.run_desktop_match(q.Screen(shot.w, shot.h, rgb),
                                                   'desktop-98se', console=True))

    def test_gate_accepts_only_the_cursor_overlay_and_clock(self):
        screen = frame('desktop-98se-poller-rescan')
        for x, y, colour in (
                (20, 40, (255, 255, 255)),     # invert the cursor tip
                (30, 40, (0, 0, 0)),         # add a pixel in the transparent part
                (152, 455, (0, 0, 0)),       # outside the poller button
                (575, 462, (128, 0, 0))):     # tray, outside the clock
            with self.subTest(x=x, y=y):
                rgb = bytearray(screen.rgb)
                offset = (y * screen.w + x) * 3
                rgb[offset:offset + 3] = bytes(colour)
                changed = q.Screen(screen.w, screen.h, rgb)
                self.assertFalse(screens.run_desktop_match(changed, 'desktop-98se', console=True))
        self.assertFalse(screens.run_desktop_match(frame('nonfatal-exception-98se'),
                                                   'desktop-98se', console=True))


class XpWizardPointer(unittest.TestCase):
    """xp-r5: after the controller was removed the USB mouse is the active one and moves nothing."""

    def test_unread_page_switches_to_the_ps2_mouse_and_back(self):
        shot = replay('uw0170-xp-fnh-pointer')
        self.assertIsNotNone(screens.window_match(shot, 'xp-fnh'))
        self.assertIsNone(screens.window_match(shot, 'xp-fnh-internet'))
        watcher = screens.ModalWatcher(1234, 'qwerty', 'xp', 'SHOTS', Mock())
        watcher.fnh = True
        mice = 'Mouse #2: QEMU PS/2 Mouse\r\n* Mouse #4: QEMU HID Mouse\r\n'
        with patch.object(q, 'hmp', side_effect=lambda port, line, **k: mice if line == 'info mice' else '') as hmp, \
                patch.object(q, 'qmp') as qmp, patch.object(q, 'send_chord') as key, \
                patch.object(screens.time, 'sleep'), patch.object(watcher, 'keep', return_value='x.png'):
            watcher.lookxp(shot)
        self.assertEqual([c.args[1] for c in hmp.call_args_list], ['info mice', 'mouse_set 2', 'mouse_set 4'])
        self.assertEqual(qmp.call_count, 10)
        key.assert_not_called()


if __name__ == '__main__':
    unittest.main()
