"""Host checks for the 9x setup reboot and poller handoff."""

import os
import sys
import unittest
from unittest.mock import Mock, call, patch

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import run_matrix as matrix

screens = matrix.run_e0.screens
q = matrix.q


class Setup(unittest.TestCase):
    def setUp(self):
        self.now = 0
        self.proc = Mock()
        self.proc.poll.return_value = None
        self.rig = object.__new__(matrix.Matrix)
        self.rig.a = Mock(guest='98se', cdrom=None)
        self.rig.p, self.rig.dir, self.rig.qmp = {'family': '9x'}, 'WORK', 1234
        self.rig.layout, self.rig.shots = 'qwerty', 'SHOTS'
        self.rig.start = Mock(return_value=self.proc)
        self.rig.note, self.rig.shot, self.rig.run_box = Mock(), Mock(), Mock()
        self.rig.setup_exit = Mock(return_value='EXIT')
        self.rig.wait_off = Mock(side_effect=self.power_off)
        patches = (
            patch.object(matrix.time, 'monotonic', side_effect=lambda: self.now),
            patch.object(matrix.time, 'sleep', side_effect=self.sleep),
            patch.object(screens, 'blue_message', return_value=False),
            patch.object(screens, 'dialog98', side_effect=lambda s, **opts: s.kind),
            patch.object(q, 'write_png'),
            patch.object(q, 'stop_qemu'),
        )
        for item in patches:
            item.start()
            self.addCleanup(item.stop)

    def sleep(self, seconds):
        self.now += seconds

    def power_off(self, proc, timeout):
        proc.poll.return_value = 0
        return True

    def screen(self, kind='other', desktop=False, gray=False):
        screen = Mock(kind=kind, w=640, h=480)
        background = (192, 199, 200) if gray or desktop else (0, 0, 0)
        screen.px.side_effect = lambda x, y: (255, 255, 255) if desktop and y == 453 else background
        screen.digest.return_value = kind
        return screen

    def test_setup_continuation_preserves_overlay_and_uses_separate_logs(self):
        self.rig.cur_leg, self.rig.cold_hub = None, False
        self.rig.disk, self.rig.medium = 'disk.qcow2', 'medium'
        self.rig.vnc, self.rig.uac1 = 100, None
        for guest, tag in (('98se', 'setup'), ('98se', 'setup-r1'),
                           ('98se', 'o0'), ('xp', 'setup')):
            with self.subTest(guest=guest, tag=tag):
                self.rig.a = Mock(guest=guest, cdrom=None)
                self.rig.p = matrix.run_e0.PROFILES[guest]
                args = self.rig.qemu_args(tag)
                self.assertEqual(args[args.index('-action') + 1], 'reboot=shutdown')
                self.assertIn('if=none,id=hd0,format=qcow2,file=disk.qcow2', args)
                self.assertIn('if=none,id=md0,format=raw,snapshot=on,file=fat:16:medium', args)
                self.assertEqual(args[args.index('-serial') + 1],
                                 'file:' + os.path.join('WORK', 'serial-%s.log' % tag))

    def test_setup_answers_restart_and_waits_for_desktop_and_fresh_ack(self):
        resumed = Mock()
        resumed.poll.return_value = None
        restart_at = None
        cold_at = None
        dismissed = []
        commands = []
        last_kind = None

        def start(tag):
            nonlocal cold_at
            if tag == 'setup':
                return self.proc
            self.assertEqual(tag, 'setup-r1')
            q.stop_qemu.assert_called_once_with(self.proc, self.rig.qmp)
            cold_at = self.now
            return resumed

        def capture(*args):
            nonlocal last_kind
            if cold_at is None and restart_at is not None:
                self.proc.poll.return_value = 0
                raise ConnectionRefusedError('exiting after reboot')
            if self.now < 16:
                last_kind = 'wizard'
            elif cold_at is None:
                last_kind = 'restart'
            elif self.now < cold_at + 120:
                last_kind = 'other'
                return self.screen()
            elif len(dismissed) < min(len(commands) + 1, 2):
                last_kind = 'insert-disk'
            else:
                last_kind = 'other'
                return self.screen(desktop=True)
            return self.screen(last_kind)

        def key(port, chord, *args):
            nonlocal restart_at
            if last_kind == 'restart':
                self.assertEqual(chord, 'ret')
                restart_at = self.now
                raise q.QmpError('monitor closed while sending Enter')
            elif last_kind == 'insert-disk':
                self.assertEqual(chord, 'ret')
                dismissed.append(self.now)

        def run(command):
            if command != 'EXIT':
                commands.append(self.now)

        def serial(path, prefix):
            # A stale OK must not skip the install. The second attempt takes
            # more than the old 90-second serial timeout to acknowledge.
            lines = ['E0 SETUP OK 9x']
            leg = 'setup' if cold_at is None else 'setup-r1'
            self.assertEqual(path, os.path.join('WORK', 'serial-%s.log' % leg))
            if cold_at is not None and len(commands) == 2 and self.now >= commands[1] + 104:
                lines.append('E0 SETUP OK 9x')
            return lines

        self.rig.start.side_effect = start
        self.rig.run_box.side_effect = run
        with patch.object(q, 'grab', side_effect=capture), \
                patch.object(q, 'send_chord', side_effect=key), \
                patch.object(q, 'serial_lines', side_effect=serial):
            self.rig.setup_boot()
        self.assertEqual(self.rig.start.call_args_list, [call('setup'), call('setup-r1')])
        self.assertIsNotNone(restart_at)
        self.assertEqual(len(dismissed), 2)
        self.assertGreaterEqual(commands[0], dismissed[0] + 40)
        self.assertGreaterEqual(commands[1], dismissed[1] + 40)
        self.assertGreaterEqual(self.now, commands[1] + 104)
        self.rig.run_box.assert_has_calls([
            call(r'D:\E0SETUP.BAT D'), call(r'E:\E0SETUP.BAT E'), call('EXIT')])
        self.rig.setup_exit.assert_called_once()
        self.rig.wait_off.assert_called_once_with(resumed, 150)
        self.assertEqual(q.stop_qemu.call_args_list,
                         [call(self.proc, self.rig.qmp), call(resumed, self.rig.qmp)])

    def test_watcher_marks_only_affirmative_restart_answer(self):
        for key, requested in (('ret', True), ('alt-n', False)):
            with self.subTest(key=key):
                watcher = screens.Watcher(self.rig.qmp, self.rig.layout, '9x',
                                          self.rig.shots, self.rig.note)
                watcher.restart_key = key
                screen = self.screen('restart')
                with patch.object(q, 'send_chord') as send_chord:
                    watcher.look9x(screen)
                    self.assertFalse(watcher.restart_requested)
                    watcher.look9x(screen)
                send_chord.assert_called_once_with(self.rig.qmp, key, self.rig.layout)
                self.assertIs(watcher.restart_requested, requested)

    def test_setup_rejects_unexpected_or_failed_exits(self):
        for key, code in ((None, 0), ('alt-n', 0), ('ret', 1)):
            with self.subTest(key=key, code=code):
                self.rig.start.reset_mock()
                self.rig.setup_restart_key = key
                self.proc.poll.return_value = None if key else code

                def exit_qemu(port, chord, layout):
                    self.assertEqual(chord, key)
                    self.proc.poll.return_value = code

                with patch.object(q, 'grab', return_value=self.screen('restart')), \
                        patch.object(q, 'send_chord', side_effect=exit_qemu), \
                        patch.object(q, 'serial_lines', return_value=[]):
                    with self.assertRaisesRegex(RuntimeError, 'QEMU ended during.*exit %d' % code):
                        self.rig.setup_boot()
                self.rig.start.assert_called_once_with('setup')
        self.rig.run_box.assert_not_called()

    def test_setup_limits_repeated_wizard_restarts(self):
        procs = [Mock() for _ in range(3)]
        for proc in procs:
            proc.poll.return_value = None
        self.rig.start.side_effect = procs
        remaining = iter(procs)

        def reboot(*args):
            next(remaining).poll.return_value = 0

        with patch.object(q, 'grab', return_value=self.screen('restart')), \
                patch.object(q, 'send_chord', side_effect=reboot) as key, \
                patch.object(q, 'serial_lines', return_value=[]):
            with self.assertRaisesRegex(RuntimeError, 'exceeded two wizard restarts'):
                self.rig.setup_boot()
        self.assertEqual(self.rig.start.call_args_list, [call('setup'), call('setup-r1'), call('setup-r2')])
        self.assertEqual(key.call_args_list, [call(self.rig.qmp, 'ret', self.rig.layout)] * 3)
        self.assertEqual(q.stop_qemu.call_args_list, [call(proc, self.rig.qmp) for proc in procs])
        self.rig.run_box.assert_not_called()

    def test_setup_desktop_deadline_spans_cold_starts(self):
        resumed = Mock()
        resumed.poll.return_value = None
        self.rig.start.side_effect = [self.proc, resumed]

        def capture(*args):
            if self.rig.start.call_count == 1 and self.now >= 800:
                return self.screen('restart')
            return self.screen()

        def reboot(*args):
            self.proc.poll.return_value = 0

        with patch.object(q, 'grab', side_effect=capture), \
                patch.object(q, 'send_chord', side_effect=reboot), \
                patch.object(q, 'serial_lines', return_value=[]):
            with self.assertRaisesRegex(RuntimeError, 'desktop did not become ready'):
                self.rig.setup_boot()
        self.assertEqual(self.rig.start.call_args_list, [call('setup'), call('setup-r1')])
        self.assertGreaterEqual(self.now, 900)
        self.assertLess(self.now, 910)
        self.rig.run_box.assert_not_called()

    def test_setup_deadline_at_wizard_restart_prevents_continuation(self):
        # The second look accepts the restart just before the 900 s deadline.
        def capture(*args):
            return self.screen('restart' if self.now >= 888 else 'other')

        def reboot(*args):
            self.proc.poll.return_value = 0

        with patch.object(q, 'grab', side_effect=capture), \
                patch.object(q, 'send_chord', side_effect=reboot) as key, \
                patch.object(q, 'serial_lines', return_value=[]):
            with self.assertRaisesRegex(RuntimeError, '9x setup deadline expired at the wizard restart'):
                self.rig.setup_boot()
        key.assert_called_once_with(self.rig.qmp, 'ret', self.rig.layout)
        self.rig.start.assert_called_once_with('setup')
        q.stop_qemu.assert_called_once_with(self.proc, self.rig.qmp)
        self.rig.run_box.assert_not_called()

    def test_setup_timeout_keeps_last_screen_and_serial_line(self):
        with patch.object(q, 'grab', return_value=self.screen(desktop=True)), \
                patch.object(q, 'serial_lines', return_value=['E0 SETUP FAIL 9x copy']):
            with self.assertRaisesRegex(RuntimeError, 'E0SETUP did not say OK on COM1; '
                                        'last screen: desktop; last COM1 line: E0 SETUP FAIL 9x copy'):
                self.rig.setup_boot()
        self.assertEqual(self.rig.run_box.call_count, 4)
        self.rig.shot.assert_any_call('setup-timeout')
        self.rig.setup_exit.assert_not_called()
        q.stop_qemu.assert_called_once_with(self.proc, self.rig.qmp)

    def test_setup_timeout_never_types_into_a_boot_screen(self):
        for gray in (False, True):
            with self.subTest(gray=gray):
                self.now = 0
                with patch.object(q, 'grab', return_value=self.screen(gray=gray)), \
                        patch.object(q, 'serial_lines', return_value=[]):
                    with self.assertRaisesRegex(RuntimeError, r'desktop did not become ready; '
                                                r'last screen: other; last COM1 line: \(none\)'):
                        self.rig.setup_boot()
        self.rig.run_box.assert_not_called()
        self.rig.setup_exit.assert_not_called()


if __name__ == '__main__':
    unittest.main()
