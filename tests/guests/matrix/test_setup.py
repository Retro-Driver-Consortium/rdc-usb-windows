"""Host checks for the 9x setup reboot and poller handoff."""

from base64 import b64decode
import os
from pathlib import Path
import sys
import unittest
from unittest.mock import Mock, call, patch

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'power'))
import run_matrix as matrix
from run_power import Power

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
            patch.object(screens, 'fixed_match', side_effect=lambda s, kind:
                         s.desktop and kind == 'desktop-98se'),
            patch.object(screens, 'modal98', side_effect=lambda s: s.kind if s.kind != 'other' else None),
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
        screen = Mock(kind=kind, desktop=desktop, w=640, h=480, rgb=b'')
        background = (192, 199, 200) if gray else (0, 0, 0)
        screen.px.return_value = background
        screen.digest.return_value = kind
        return screen

    def test_setup_continuation_preserves_overlay_and_uses_separate_logs(self):
        self.rig.cur_leg, self.rig.cold_hub = None, False
        self.rig.disk, self.rig.medium = 'disk.qcow2', 'medium'
        self.rig.vnc, self.rig.capture_port, self.rig.uac1 = 100, 1238, None
        for guest, tag in (('98se', 'setup'), ('98se', 'setup-r1'),
                           ('98se', 'o0'), ('xp', 'setup')):
            with self.subTest(guest=guest, tag=tag):
                self.rig.a = Mock(guest=guest, cdrom=None)
                self.rig.p = matrix.run_e0.PROFILES[guest]
                args = self.rig.qemu_args(tag)
                self.assertIn('tcp:127.0.0.1:1238,server=on,wait=off', args)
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
                watcher = screens.ModalWatcher(self.rig.qmp, self.rig.layout, '9x',
                                          self.rig.shots, self.rig.note)
                watcher.restart_key = key
                screen = self.screen('restart')
                with patch.object(q, 'send_chord') as send_chord:
                    watcher.look9x(screen)
                    self.assertFalse(watcher.restart_requested)
                    watcher.look9x(screen)
                send_chord.assert_called_once_with(self.rig.qmp, key, self.rig.layout)
                self.assertIs(watcher.restart_requested, requested)

    def test_interrupted_run_reselects_text_on_retry(self):
        run, decoy = self.screen('run'), self.screen('decoy')
        self.rig.run_box = matrix.Matrix.run_box.__get__(self.rig)
        desktop = self.screen(desktop=True)
        frames = [desktop, run, run, run, decoy, desktop] + [run] * 5
        with patch.object(q, 'grab', side_effect=frames), \
                patch.object(q, 'send_chord') as keys, patch.object(q, 'send_text') as typed, \
                patch.object(screens, 'window_match', side_effect=lambda frame, kind:
                             (0, 0) if frame is run and kind == 'run' else None):
            self.rig.run_box('AB')
            self.assertEqual([c.args[1] for c in keys.call_args_list],
                             ['meta_l-r', 'home', 'shift-end'])
            typed.assert_called_once_with(1234, 'A', 'qwerty')
            keys.reset_mock()
            typed.reset_mock()
            self.rig.run_box('AB')
            self.assertEqual([c.args[1] for c in keys.call_args_list],
                             ['meta_l-r', 'home', 'shift-end', 'ret'])
            self.assertEqual([c.args[1] for c in typed.call_args_list], ['A', 'B'])

    def test_setup_screen_dismisses_only_a_recognized_stale_run(self):
        run = self.screen('run')
        watcher = self.rig.setup_watcher()
        with patch.object(q, 'grab', side_effect=[run, self.screen(), self.screen()]), \
                patch.object(screens, 'window_match', side_effect=lambda frame, kind:
                             (0, 0) if frame is run and kind == 'run' else None), \
                patch.object(q, 'send_chord') as keys:
            self.assertEqual(self.rig.setup_screen(watcher), 'run')
            self.assertEqual(self.rig.setup_screen(watcher), 'other')
        keys.assert_called_once_with(1234, 'esc', 'qwerty')

    def test_nt_setup_retries_withheld_command_and_reports_withheld_shutdown(self):
        self.rig.p = {'family': 'nt'}
        self.rig.wait_desktop = Mock()
        self.rig.setup_watch_class = Mock()
        self.rig.setup_watch_class.return_value.cancel_fnh.return_value = 'no dialog'
        self.rig.run_box.side_effect = [False, True, False]
        with patch.object(q, 'serial_lines', return_value=['E0 SETUP OK']) as serial:
            with self.assertRaisesRegex(RuntimeError, 'shut down command withheld'):
                self.rig.setup_boot()
        self.assertEqual(self.rig.run_box.call_args_list, [
            call(r'D:\E0SETUP.CMD D'), call(r'E:\E0SETUP.CMD E'),
            call('shutdown -s -f -t 0')])
        self.assertGreaterEqual(serial.call_count, 2)  # the OK already there is not this attempt's
        self.rig.wait_off.assert_not_called()

    def test_nt_setup_wait_is_not_ended_by_a_fail_line_from_an_earlier_attempt(self):
        self.rig.p = {'family': 'nt'}
        self.rig.wait_desktop = Mock()
        self.rig.setup_watch_class = Mock()
        self.rig.setup_watch_class.return_value.cancel_fnh.return_value = 'no dialog'
        self.rig.run_box.side_effect = [True, False]
        start = self.now

        def lines(*args):
            # an old FAIL is in the log; this attempt's OK arrives 40 seconds later
            return ['E0 SETUP FAIL old'] + (['E0 SETUP OK'] if self.now - start >= 40 else [])
        with patch.object(q, 'serial_lines', side_effect=lines):
            with self.assertRaisesRegex(RuntimeError, 'shut down command withheld'):
                self.rig.setup_boot()
        # one set-up attempt sufficed: the delayed OK was waited for, not discarded
        self.assertEqual(self.rig.run_box.call_args_list, [call(r'D:\E0SETUP.CMD D'), call('shutdown -s -f -t 0')])

    def test_nt_setup_counts_a_command_that_ran_though_a_later_look_was_withheld(self):
        self.rig.p = {'family': 'nt'}
        self.rig.wait_desktop = Mock()
        self.rig.setup_watch_class = Mock()
        self.rig.setup_watch_class.return_value.cancel_fnh.return_value = 'no dialog'
        self.rig.run_box.side_effect = [False, False]
        said = iter([[], ['E0 SETUP OK']])
        last = ['E0 SETUP OK']
        with patch.object(q, 'serial_lines', side_effect=lambda *a: next(said, last)):
            with self.assertRaisesRegex(RuntimeError, 'shut down command withheld'):
                self.rig.setup_boot()
        # one set-up attempt (withheld afterwards, but the set-up spoke), then the shut down command
        self.assertEqual(self.rig.run_box.call_args_list, [call(r'D:\E0SETUP.CMD D'), call('shutdown -s -f -t 0')])

    def test_winx_setup_waits_for_the_set_up_after_a_withheld_look_and_retries_exit(self):
        self.rig.a = Mock(guest='8164')
        self.rig.p = {'family': 'nt'}
        self.rig.setup_watcher = Mock()
        self.rig.open_shell_menu = Mock(return_value=True)
        self.rig.setup_input = Mock(return_value=True)
        self.rig.answer_consent = Mock(return_value=True)
        # the line is typed but the last look at the console is withheld; then three `exit` tries fail
        self.rig.submit_admin_console = Mock(side_effect=[False, False, False, False])
        spoke = iter([[], [], ['E0 SETUP OK']])
        with patch.object(q, 'serial_lines', side_effect=lambda *a: next(spoke, ['E0 SETUP OK'])),                 patch.object(screens, 'SHELL_MENU_TEMPLATES', {'8164': 'winx-menu-8164'}),                 patch.object(screens, 'desktop_kind', return_value='desktop-81'),                 patch.object(q, 'send_chord') as keys:
            self.assertIs(self.rig.elevated_box(r'D:\E0SETUP.CMD D', 'winx'), True)
        texts = [c.args[0] for c in self.rig.submit_admin_console.call_args_list]
        self.assertEqual(texts, [r'D:\E0SETUP.CMD D', 'exit', 'exit', 'exit'])
        # a part-typed `exit` is cleared with Escape before each next try
        self.assertEqual([c.args[1] for c in keys.call_args_list], ['esc'] * 3)
        self.assertEqual(self.rig.open_shell_menu.call_count, 1)  # no second attempt over the open console

    def test_vista_start_menu_input_looks_again_while_the_balloon_covers_it(self):
        watcher = Mock()
        watcher.capture.side_effect = ['balloon', 'balloon', 'menu']
        self.rig.send_input = Mock()
        with patch.object(screens, 'input_match', side_effect=lambda shot, kind: shot == 'menu'):
            self.assertTrue(self.rig.window_input(watcher, 'start-search-vista', 'a', text=True))
        self.rig.send_input.assert_called_once()
        watcher.unrecognised.assert_not_called()
        # any other kind is looked at once, as before
        watcher = Mock()
        watcher.capture.side_effect = ['balloon', 'menu']
        self.rig.send_input.reset_mock()
        with patch.object(screens, 'input_match', side_effect=lambda shot, kind: shot == 'menu'):
            self.assertFalse(self.rig.window_input(watcher, 'run', 'ret'))
        self.rig.send_input.assert_not_called()
        watcher.unrecognised.assert_called_once_with('balloon')

    def test_shell_menu_waits_out_a_busy_ring_on_vista_but_not_elsewhere(self):
        watcher = Mock()
        watcher.n = 0
        self.rig.send_input = Mock()
        self.rig.dismiss_shell = Mock(return_value=False)
        frames = iter(['ring', 'ring', 'plain'])
        watcher.capture.side_effect = lambda: next(frames)
        with patch.object(screens, 'fixed_match', side_effect=lambda shot, kind: shot == 'plain'):
            self.assertTrue(self.rig.open_shell_menu(watcher, 'desktop-vista', 'start-search-vista', 'meta_l'))
        self.rig.send_input.assert_called_once_with('meta_l')
        # a desktop that is not one of those is looked at once
        watcher = Mock()
        watcher.n = 0
        watcher.capture.side_effect = ['ring', 'plain']
        self.rig.send_input.reset_mock()
        with patch.object(screens, 'fixed_match', side_effect=lambda shot, kind: shot == 'plain'):
            self.assertFalse(self.rig.open_shell_menu(watcher, 'desktop-764', 'start-search-7', 'meta_l'))
        self.rig.send_input.assert_not_called()

    def test_nt_setup_closes_an_error_box_between_attempts(self):
        self.rig.p = {'family': 'nt'}
        self.rig.wait_desktop = Mock()
        self.rig.setup_watch_class = Mock()
        self.rig.setup_watch_class.return_value.cancel_fnh.return_value = 'no dialog'
        self.rig.run_box.side_effect = [False, False, False, False, False]
        with patch.object(q, 'serial_lines', return_value=[]), patch.object(q, 'send_chord') as keys:
            with self.assertRaisesRegex(RuntimeError, 'did not say OK'):
                self.rig.setup_boot()
        # one Escape after each of the four withheld attempts (two letters, two layouts)
        self.assertEqual([c.args[1] for c in keys.call_args_list], ['esc'] * 4)
        keys.reset_mock()
        self.rig.clear_error_box('9x')
        keys.assert_not_called()

    def test_9x_setup_retries_withheld_shutdown_without_waiting_for_poweroff(self):
        self.rig.setup_poller = Mock(return_value=True)
        self.rig.run_box.side_effect = [False, True]
        self.assertTrue(self.rig.setup_start('setup', 900))
        self.assertEqual(self.rig.run_box.call_args_list, [call('EXIT'), call('EXIT')])
        self.rig.wait_off.assert_called_once_with(self.proc, 150)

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


class CorepinSetup(unittest.TestCase):
    fixtures = Path(__file__).resolve().parents[1] / 'rigcore' / 'corpus'

    def frame(self, name, rig=6):
        return q.read_rig_png(self.fixtures / ('rig%d-%s.png' % (rig, name)))

    def rig(self, guest, rig_class=matrix.Matrix):
        rig = object.__new__(rig_class)
        rig.a = Mock(guest=guest)
        rig.p = matrix.run_e0.PROFILES[guest]
        rig.qmp, rig.layout, rig.dir, rig.shots = 1234, rig.p['layout'], 'WORK', 'SHOTS'
        rig.note, rig.send_input = Mock(), Mock()
        return rig

    def open_setup(self, rig, frames):
        watcher = rig.setup_watcher()
        watcher.capture = Mock(side_effect=frames)
        watcher.keep = Mock(return_value='screen.png')
        with patch.object(matrix.time, 'sleep'):
            opened = rig.open_setup_run(watcher)
        return opened

    def changed(self, frame, x, y):
        pixels = bytearray(frame.rgb)
        pixels[(y * frame.w + x) * 3] ^= 1
        return q.Screen(frame.w, frame.h, bytes(pixels))

    def test_xp_wait_finds_clear_desktop_and_setup_can_take_persistent_balloon(self):
        for guest, x, y in (('xp', 800, 700), ('xp64', 1000, 730)):
            with self.subTest(guest=guest):
                balloon = self.frame(guest + '-balloon')
                clear = self.frame('xp-kbd' if guest == 'xp' else 'xp64-clear')
                kind = screens.desktop_kind(guest)
                match = lambda screen: screens.run_desktop_match(screen, kind)
                self.assertTrue(match(clear))
                def setup_ready(screen):
                    return match(screen) or screens.setup_run_variant(screen, kind, allow_balloon=False)

                self.assertEqual(screens.settled_desktop(
                    Mock(side_effect=[balloon, clear]), setup_ready, tries=1, sleep=Mock()), (clear, True))
                pause = Mock()
                self.assertEqual(screens.settled_desktop(
                    Mock(return_value=balloon), setup_ready, sleep=pause), (balloon, False))
                self.assertEqual(pause.call_args_list, [call(5)] * 12)
                rig = self.rig(guest)
                self.assertTrue(self.open_setup(rig, [balloon]))
                self.assertTrue(self.open_setup(rig, [clear]))
                self.assertEqual(rig.send_input.call_args_list,
                                 [call('meta_l-r', console=False)] * 2)
                self.assertFalse(match(balloon))
                rig.send_input.reset_mock()
                self.assertFalse(self.open_setup(rig, [self.changed(balloon, x, y)]))
                rig.send_input.assert_not_called()

    def test_xp_plain_template_matches_a_clear_setup_archive(self):
        self.assertTrue(screens.run_desktop_match(self.frame('xp-setup-clear'), 'desktop-xp'))

    def test_xp_setup_rejects_the_found_new_hardware_wizard(self):
        rig = self.rig('xp')
        self.assertFalse(self.open_setup(rig, [self.frame('xp-wizard')]))
        rig.send_input.assert_not_called()

    def test_xp_clear_desktop_with_usb_tray_is_also_accepted_during_setup(self):
        clear = self.frame('xp-clear')
        self.assertTrue(screens.run_desktop_match(clear, 'desktop-xp'))
        self.assertTrue(screens.setup_run_variant(clear, 'desktop-xp', allow_balloon=False))
        rig = self.rig('xp')
        self.assertTrue(self.open_setup(rig, [clear]))
        rig.send_input.assert_called_once_with('meta_l-r', console=False)

    def test_keyboard_run_opens_on_the_captured_xp_usb_desktops(self):
        captures = {'xp': ('b2-w010', 'b2-w042', 'b2-w068', 'b3-w017'),
                    'xp64': ('b2-w007',)}
        for guest, names in captures.items():
            rig = self.rig(guest)
            for name in names:
                with self.subTest(guest=guest, capture=name):
                    frame = self.frame(guest + '-' + name, rig=8)
                    watcher = Mock()
                    watcher.capture.return_value = frame
                    self.assertTrue(rig.open_run(watcher))
                    rig.send_input.assert_called_once_with('meta_l-r', console=False)
                    rig.send_input.reset_mock()

    def test_keyboard_run_opens_on_the_captured_xp_qxl_desktop(self):
        capture = self.fixtures / 'uasfast3-xp-qxl-desktop.png.b64'
        frame = q.decode_rig_png(b64decode(capture.read_bytes()))
        rig = self.rig('xp')
        watcher = Mock()
        watcher.capture.return_value = frame
        self.assertTrue(rig.open_run(watcher, console=True))
        rig.send_input.assert_called_once_with('meta_l-r', console=True)

        rig.send_input.reset_mock()
        watcher.capture.return_value = self.changed(frame, 400, 300)
        self.assertFalse(rig.open_run(watcher, console=True))
        rig.send_input.assert_not_called()

    def test_xp64_usb_desktop_accepts_one_relocated_pointer(self):
        kind = 'desktop-xp64'
        original = self.frame('xp64-b2-w007', rig=8)
        wallpaper = screens.tolerant_reference(kind)
        for left, top in ((277, 120), (1215, 764)):
            with self.subTest(hotspot=(left, top)):
                moved = bytearray(wallpaper.rgb)
                doubled = bytearray(original.rgb)
                for dx, dy, factor in screens.XP_ARROW_PIXELS:
                    x, y = left + dx, top + dy
                    start = (y * wallpaper.w + x) * 3
                    colour = (b'\xff' * 3 if factor is None else
                              bytes((channel * factor + 127) // 255 for channel in wallpaper.px(x, y)))
                    moved[start:start + 3] = doubled[start:start + 3] = colour
                self.assertTrue(screens.run_desktop_match(q.Screen(1280, 800, bytes(moved)), kind))
                self.assertFalse(screens.run_desktop_match(q.Screen(1280, 800, bytes(doubled)), kind))

    def test_keyboard_run_refuses_xp_usb_desktops_with_windows_or_changed_pixels(self):
        captures = (('xp', 'b2-w010', 512, 384, 903, 751),
                    ('xp64', 'b2-w007', 640, 400, 1159, 783))
        for guest, name, x, y, keyboard_x, keyboard_y in captures:
            kind = screens.desktop_kind(guest)
            frame = self.frame(guest + '-' + name, rig=8)
            rig = self.rig(guest)
            pixels = bytearray(frame.rgb)
            for row in range(frame.h - 220, frame.h - 40):
                start = (row * frame.w + 14) * 3
                colour = (0, 60, 200) if row < frame.h - 198 else (236, 233, 216)
                pixels[start:start + 380 * 3] = bytes(colour) * 380
            rejected = {
                'altered pointer': self.changed(frame, x, y),
                'wallpaper by pointer': self.changed(frame, x - 1, y),
                'keyboard indicator': self.changed(frame, keyboard_x, keyboard_y),
                'taskbar': self.changed(frame, 200, frame.h - 10),
                'Run window area': q.Screen(frame.w, frame.h, bytes(pixels)),
                'balloon': self.frame(guest + '-balloon'),
            }
            if guest == 'xp':
                rejected['wizard'] = self.frame('xp-wizard')
            else:
                rejected.update({name: self.frame('xp64-' + name, rig=8)
                                 for name in ('b2-w037', 'b2-w047')})
            for label, altered in rejected.items():
                with self.subTest(guest=guest, case=label):
                    self.assertFalse(screens.run_desktop_match(altered, kind))
                    watcher = Mock()
                    watcher.capture.return_value = altered
                    watcher.nt6_modal.return_value = False
                    self.assertFalse(rig.open_run(watcher))
                    rig.send_input.assert_not_called()

    def test_2000_defers_restart_then_opens_run_over_active_explorer(self):
        rig = self.rig('2000')
        prompt, explorer = self.frame('2000-restart'), self.frame('2000-explorer')
        self.assertFalse(screens.setup_run_variant(prompt, 'desktop-2000'))
        self.assertFalse(screens.run_desktop_match(explorer, 'desktop-2000'))
        self.assertTrue(self.open_setup(rig, [prompt, prompt, explorer]))
        self.assertEqual(rig.send_input.call_args_list, [call('alt-n'), call('meta_l-r', console=False)])

    def test_2000_withholds_keys_on_a_changed_prompt_and_run_on_a_persistent_prompt(self):
        rig = self.rig('2000')
        prompt = self.frame('2000-restart')
        decoy = self.changed(prompt, 440, 350)
        wizard = self.frame('2000-wizard')
        self.assertFalse(self.open_setup(rig, [wizard]))
        self.assertFalse(self.open_setup(rig, [decoy]))
        self.assertFalse(self.open_setup(rig, [prompt, decoy]))
        self.assertFalse(self.open_setup(rig, [prompt, wizard]))
        rig.send_input.assert_not_called()
        self.assertFalse(self.open_setup(rig, [prompt] * 6))
        rig.send_input.assert_called_once_with('alt-n')

    def test_2000_d_not_accessible_waits_and_reads_a_clear_desktop_before_run(self):
        rig = self.rig('2000')
        prompt = q.read_rig_png(self.fixtures / 'rig7-2000-d-not-accessible.png')
        desktop = q.read_rig_png(self.fixtures / '2000-desktop.png')
        watcher = rig.setup_watcher()
        steps = Mock()
        watcher.capture = steps.capture
        watcher.capture.side_effect = [prompt, desktop]
        watcher.keep = Mock(return_value='screen.png')
        rig.send_input = steps.key
        with patch.object(matrix.time, 'sleep', steps.wait):
            self.assertTrue(rig.open_setup_run(watcher))
        self.assertEqual(steps.mock_calls, [
            call.capture(), call.key('ret'), call.wait(3), call.capture(),
            call.key('meta_l-r', console=False)])

    def test_2000_d_not_accessible_requires_exact_setup_match(self):
        rig = self.rig('2000')
        prompt = q.read_rig_png(self.fixtures / 'rig7-2000-d-not-accessible.png')
        watcher = rig.setup_watcher()
        watcher.capture = Mock(return_value=prompt)
        watcher.keep = Mock(return_value='screen.png')
        self.assertFalse(rig.open_run(watcher))
        self.assertFalse(rig.open_run(watcher, setup=True, console=True))
        self.assertFalse(self.open_setup(rig, [self.changed(prompt, 355, 285)]))
        self.assertFalse(self.open_setup(rig, [self.changed(prompt, 365, 347)]))
        self.assertFalse(self.open_setup(rig, [self.changed(prompt, 150, 200)]))
        rig.send_input.assert_not_called()
        self.assertFalse(self.open_setup(rig, [prompt, self.frame('2000-wizard')]))
        rig.send_input.assert_called_once_with('ret')

    def test_2000_d_not_accessible_caps_dismissals_across_run_attempts(self):
        rig = self.rig('2000')
        prompt = q.read_rig_png(self.fixtures / 'rig7-2000-d-not-accessible.png')
        self.assertFalse(self.open_setup(rig, [prompt] * 4))
        self.assertFalse(self.open_setup(rig, [prompt]))
        self.assertEqual(rig.send_input.call_args_list, [call('ret')] * 3)
        with patch.object(q, 'grab', return_value=prompt), patch.object(q, 'send_chord') as chord:
            rig.clear_error_box(rig.p['family'])
            chord.assert_not_called()

    def uasfast3_frame(self, name):
        path = self.fixtures / ('uasfast3-2000-' + name + '.png.b64')
        return q.decode_rig_png(b64decode(path.read_bytes()))

    def vvfat_restart(self):
        return self.uasfast3_frame('restart-over-explorer')

    def r22_frame(self, name):
        return self.uasfast3_frame('r22-' + name)

    def test_2000_matrix_leg_keeps_its_watcher_factory(self):
        rig = self.rig('2000')
        rig.max_boots = 1
        rig.start = Mock(return_value=Mock(**{'poll.return_value': 0}))
        rig.ended = Mock(return_value=True)
        with patch.object(q, 'stop_qemu'):
            self.assertTrue(matrix.run_e0.Reading.leg(rig, rig.make_watcher))
        self.assertIs(type(rig.watcher), matrix.Watch)
        self.assertIsNone(rig.watcher.answer_windows_2000_restart)

    def power_2000_rig(self):
        rig = self.rig('2000', Power)
        rig.plan = []
        rig.start = Mock(return_value=Mock(**{'poll.return_value': 0}))
        rig._stall_proc = rig.start.return_value
        rig._stall_dumps = 0
        rig.ended = Mock(return_value=True)
        return rig

    def test_2000_r22_boot_watch_defers_restart_after_cancelling_fnh(self):
        rig = self.power_2000_rig()
        rig.start.return_value.poll.side_effect = [None, None, 0, 0]
        rig.install_seen = Mock(return_value=False)
        wizard = self.r22_frame('b1-w006')
        prompt = self.r22_frame('b1-w008')
        with patch.object(q, 'serial_lines', return_value=['E0 BOOT nt', 'E0 WANT quiet']), \
                patch.object(q, 'stop_qemu'), patch.object(q, 'send_chord') as chord, \
                patch.object(matrix.Watch, 'capture', side_effect=[wizard, prompt, prompt, self.r22_frame('b2-w009')]), \
                patch.object(matrix.Watch, 'keep', return_value='screen.png') as keep, \
                patch.object(matrix.time, 'sleep'):
            self.assertTrue(rig.leg())
        chord.assert_called_once_with(rig.qmp, 'esc', rig.layout)
        rig.send_input.assert_called_once_with('alt-n')
        self.assertEqual(keep.call_args_list, [call(wizard, 'fnh-cancel'), call(prompt, 'restart-deferred')])

    def test_2000_r22_boot_watch_requires_a_confirmed_restart_and_caps_retries(self):
        rig = self.power_2000_rig()
        with patch.object(q, 'stop_qemu'):
            self.assertTrue(rig.leg())
        w = rig.watcher
        first, later = self.r22_frame('b1-w007'), self.r22_frame('b1-w008')
        for changed in (self.changed(later, 548, 436), self.changed(later, 927, 750),
                        self.changed(later, 400, 300), self.vvfat_restart(), None):
            w.capture = Mock(return_value=changed)
            w.keep = Mock(return_value='screen.png')
            w.lookxp(first)
            rig.send_input.assert_not_called()
        w.capture.return_value = later
        for _ in range(rig.RESTART_2000_LIMIT + 1):
            w.lookxp(first)
        self.assertEqual(rig.send_input.call_args_list, [call('alt-n')] * rig.RESTART_2000_LIMIT)

    def test_2000_r22_fnh_pages_then_desktop(self):
        rig = self.power_2000_rig()
        with patch.object(q, 'stop_qemu'):
            self.assertTrue(rig.leg())
        w = rig.watcher
        w.keep = Mock(return_value='screen.png')
        busy = self.r22_frame('b2-w004')
        with patch.object(q, 'send_chord') as chord, patch.object(matrix.time, 'sleep'):
            w.lookxp(busy)
            w.keep.assert_not_called()
            self.assertFalse(screens.run_desktop_match(busy, 'desktop-2000'))
            for number in range(5, 9):
                page = self.r22_frame('b2-w%03d' % number)
                w.lookxp(page)
                w.keep.assert_called_with(page, 'w2k-fnh-page')
            self.assertEqual(chord.call_args_list, [call(rig.qmp, 'ret', rig.layout)] * 4)
            w.keep.reset_mock()
            for name in ('b2-w009', 'b2-w010', 'b2-w021'):
                desktop = self.r22_frame(name)
                w.lookxp(desktop)
                w.keep.assert_not_called()
                w.capture = Mock(return_value=desktop)
                self.assertTrue(rig.open_run(w, console=True))
                rig.send_input.assert_called_once_with('meta_l-r', console=True)
                rig.send_input.reset_mock()
            unknown = self.changed(desktop, 400, 300)
            w.lookxp(unknown)
            w.keep.assert_called_with(unknown, 'modal-not-recognised')
            w.capture.return_value = unknown
            self.assertFalse(rig.open_run(w, console=True))
            rig.send_input.assert_not_called()
            self.assertEqual(chord.call_count, 4)

    def test_2000_r22_desktop_template_keeps_pixels_outside_tray_and_clock(self):
        desktop = self.r22_frame('b2-w009')
        kind = 'desktop-2000-r22'
        self.assertTrue(screens.fixed_match(self.changed(self.changed(desktop, 940, 750), 980, 755), kind))
        for x, y in ((2, 2), (400, 300), (50, 750), (927, 750), (954, 755), (1011, 755), (940, 766)):
            with self.subTest(pixel=(x, y)):
                self.assertFalse(screens.fixed_match(self.changed(desktop, x, y), kind))

    def test_2000_r22_no_typing_when_win_r_leaves_the_desktop_visible(self):
        rig = self.rig('2000')
        watcher = Mock()
        before, after = self.r22_frame('b2-w009'), self.r22_frame('b2-w010')
        watcher.capture.side_effect = [before, after]
        self.assertTrue(rig.open_run(watcher, console=True))
        self.assertFalse(rig.window_input(watcher, 'run', 'ret', console=True))
        rig.send_input.assert_called_once_with('meta_l-r', console=True)
        watcher.keep.assert_called_once_with(after, 'run-not-open')

    def test_2000_power_1024_retries_d_in_the_same_setup_attempt(self):
        rig = self.rig('2000')
        error = self.uasfast3_frame('d-not-accessible')
        desktop = self.uasfast3_frame('clear')
        run = self.uasfast3_frame('run')
        self.assertTrue(screens.run_desktop_match(desktop, 'desktop-2000'))
        self.assertFalse(screens.run_desktop_match(error, 'desktop-2000'))
        self.assertFalse(screens.input_match(desktop, 'run'))
        self.assertTrue(screens.input_match(run, 'run'))
        command = r'D:\E0SETUP.CMD D'
        with patch.object(q, 'grab', side_effect=[error, desktop] + [run] * (3 + len(command))), \
                patch.object(q, 'write_png'), patch.object(matrix.time, 'sleep'):
            self.assertTrue(rig.run_box(command))
        self.assertEqual(rig.send_input.call_args_list, [
            call('ret'), call('meta_l-r', console=False),
            call('home', text=False, console=False), call('shift-end', text=False, console=False),
            *(call(c, text=True, console=False) for c in command),
            call('ret', text=False, console=False)])

    def test_2000_power_1024_clean_desktop_after_unanswered_win_r(self):
        rig = self.rig('2000')
        rig.layout = 'qwerty'
        desktop = self.uasfast3_frame('clear')
        with patch.object(q, 'grab', return_value=desktop), patch.object(q, 'write_png'), \
                patch.object(matrix.time, 'sleep'):
            self.assertFalse(rig.run_box(r'D:\E0SETUP.CMD D'))
        rig.send_input.assert_called_once_with('meta_l-r', console=False)
        rig.note.assert_called_with('Run input withheld: Windows 2000 desktop still visible after Win+R')

    def test_2000_power_1024_only_dismisses_the_captured_drive_errors(self):
        rig = self.rig('2000')
        d_error = self.uasfast3_frame('d-not-accessible')
        e_error = self.uasfast3_frame('e-run-error')
        desktop = self.uasfast3_frame('clear')
        run = self.uasfast3_frame('run')
        for shot in (d_error, e_error):
            self.assertTrue(rig.setup_2000_media_error(shot))
            self.assertFalse(rig.setup_2000_media_error(self.changed(shot, 495, 370)))
            self.assertFalse(self.open_setup(rig, [self.changed(shot, 495, 370)]))
        rig.send_input.assert_not_called()
        self.assertTrue(self.open_setup(rig, [e_error, run, desktop]))
        self.assertEqual(rig.send_input.call_args_list,
                         [call('ret'), call('esc', console=False), call('meta_l-r', console=False)])

    def test_2000_power_1024_error_after_closing_explorer(self):
        rig = self.rig('2000')
        restart = self.vvfat_restart()
        explorer = q.read_rig_png(self.fixtures / 'uasfast3-2000-vvfat.png')
        error = self.uasfast3_frame('d-not-accessible')
        desktop = self.uasfast3_frame('clear')
        self.assertTrue(self.open_setup(rig, [restart, restart, explorer, error, desktop]))
        self.assertEqual(rig.send_input.call_args_list,
                         [call('alt-n'), call('alt-f4'), call('ret'), call('meta_l-r', console=False)])

    def test_2000_setup_defers_1024_vvfat_restart_and_closes_explorer(self):
        rig = self.rig('2000')
        prompt = self.vvfat_restart()
        explorer = q.read_rig_png(self.fixtures / 'uasfast3-2000-vvfat.png')
        desktop = q.read_rig_png(self.fixtures / '2000-desktop.png')
        self.assertFalse(screens.setup_run_variant(prompt, 'desktop-2000'))
        self.assertTrue(self.open_setup(rig, [prompt, prompt, explorer, desktop]))
        self.assertEqual(rig.send_input.call_args_list,
                         [call('alt-n'), call('alt-f4'), call('meta_l-r', console=False)])

    def test_2000_1024_vvfat_restart_gate_requires_setup_and_two_matching_captures(self):
        rig = self.rig('2000')
        prompt = self.vvfat_restart()
        watcher = rig.setup_watcher()
        watcher.capture = Mock(return_value=prompt)
        watcher.keep = Mock(return_value='screen.png')
        self.assertFalse(rig.open_run(watcher))
        self.assertFalse(rig.open_run(watcher, setup=True, console=True))
        for x, y in ((230, 334), (300, 362), (554, 436), (170, 272), (900, 500)):
            with self.subTest(pixel=(x, y)):
                altered = self.changed(prompt, x, y)
                self.assertFalse(self.open_setup(rig, [altered]))
                self.assertFalse(self.open_setup(rig, [prompt, altered]))
        rig.send_input.assert_not_called()

    def test_2000_1024_vvfat_restart_checks_the_screen_before_and_after_closing_explorer(self):
        prompt = self.vvfat_restart()
        explorer = q.read_rig_png(self.fixtures / 'uasfast3-2000-vvfat.png')
        for after_no, expected in (
                ([prompt] * 4, [call('alt-n')]),
                ([self.changed(explorer, 188, 195)] * 4, [call('alt-n')]),
                ([explorer] * 5, [call('alt-n'), call('alt-f4')])):
            with self.subTest(keys=expected, frame_count=len(after_no)):
                rig = self.rig('2000')
                self.assertFalse(self.open_setup(rig, [prompt, prompt] + after_no))
                self.assertEqual(rig.send_input.call_args_list, expected)

    def test_2000_setup_accepts_the_1024_vvfat_explorer(self):
        rig = self.rig('2000')
        explorer = q.read_rig_png(self.fixtures / 'uasfast3-2000-vvfat.png')
        watcher = rig.setup_watcher()
        watcher.capture = Mock(return_value=explorer)
        watcher.keep = Mock(return_value='screen.png')
        self.assertFalse(rig.open_run(watcher))
        self.assertFalse(rig.open_run(watcher, setup=True, console=True))

        for x, y in ((141, 122), (188, 195), (170, 272), (900, 500)):
            with self.subTest(pixel=(x, y)):
                self.assertFalse(self.open_setup(rig, [self.changed(explorer, x, y)]))
        rig.send_input.assert_not_called()

        self.assertTrue(self.open_setup(rig, [self.changed(explorer, 350, 250)]))
        rig.send_input.assert_called_once_with('meta_l-r', console=False)
        rig.send_input.reset_mock()
        with patch.object(q, 'grab', return_value=explorer), patch.object(q, 'write_png'), \
                patch.object(matrix.time, 'sleep'):
            self.assertFalse(rig.run_box(r'D:\E0SETUP.CMD D'))
        rig.send_input.assert_called_once_with('meta_l-r', console=False)

    def test_2000_explorer_must_be_active_and_run_dialog_must_open_before_typing(self):
        rig = self.rig('2000')
        explorer = self.frame('2000-explorer')
        self.assertFalse(self.open_setup(rig, [self.changed(explorer, 200, 123)]))
        rig.send_input.assert_not_called()
        with patch.object(q, 'grab', return_value=explorer), patch.object(q, 'write_png'), \
                patch.object(matrix.time, 'sleep'):
            self.assertFalse(rig.run_box(r'D:\E0SETUP.CMD D'))
        rig.send_input.assert_called_once_with('meta_l-r', console=False)

    def test_98se_setup_readiness_and_run_accept_the_extra_icon_in_its_box(self):
        rig = self.rig('98se')
        watcher = Mock()
        desktop = self.frame('98se-icon')
        self.assertTrue(screens.run_desktop_match(desktop, 'desktop-98se'))
        self.assertTrue(screens.run_desktop_match(desktop, 'desktop-98se', console=True))
        with patch.object(q, 'grab', return_value=desktop):
            self.assertEqual(rig.setup_screen(watcher), 'desktop')
            watcher.look9x.assert_not_called()
            self.assertFalse(screens.setup_run_variant(desktop, 'desktop-98se-sl'))
        self.assertTrue(self.open_setup(rig, [desktop]))
        rig.send_input.assert_called_once_with('meta_l-r', console=False)
        rig.send_input.reset_mock()
        changed_icon = self.changed(desktop, 530, 75)
        with patch.object(q, 'grab', return_value=changed_icon):
            self.assertEqual(rig.setup_screen(watcher), 'desktop')
        self.assertTrue(self.open_setup(rig, [changed_icon]))
        self.assertTrue(screens.run_desktop_match(changed_icon, 'desktop-98se', console=True))
        rig.send_input.assert_called_once_with('meta_l-r', console=False)
        rig.send_input.reset_mock()
        for screen, expected in ((self.frame('98se-wizard'), 'wizard'),
                                 (self.changed(desktop, 507, 75), 'other'),
                                 (self.changed(desktop, 400, 300), 'other')):
            with patch.object(q, 'grab', return_value=screen):
                self.assertEqual(rig.setup_screen(watcher), expected)
            self.assertFalse(self.open_setup(rig, [screen]))
        rig.send_input.assert_not_called()


    def test_rig9_ordinary_desktops_open_run(self):
        names = ('98se-b2-w008', '98se-b4-w006', '98se-focus-tray', '98se-recycle-selected',
                 '98se-rtl-setup', '98se-blue', '2000-focus', 'xp-b2-w009', 'xp-b2-w038')
        frames = [(name.split('-')[0], name, self.frame(name, rig=9)) for name in names]
        frames.append(('xp64', 'xp64-b2-w007', self.frame('xp64-b2-w007', rig=8)))
        for guest, name, frame in frames:
            with self.subTest(frame=name):
                rig = self.rig(guest)
                self.assertTrue(self.open_setup(rig, [frame]))
                watcher = Mock()
                watcher.capture.return_value = frame
                self.assertTrue(rig.open_run(watcher, console=True))
                self.assertEqual(rig.send_input.call_args_list, [
                    call('meta_l-r', console=False), call('meta_l-r', console=True)])

    def test_rig10_2000_wider_tray_opens_run(self):
        rig = self.rig('2000')
        for name in ('2000-b2-w024', '2000-b2-w040'):
            with self.subTest(frame=name):
                frame = self.frame(name, rig=10)
                watcher = Mock()
                watcher.capture.return_value = frame
                self.assertTrue(rig.open_run(watcher, console=True))
                rig.send_input.assert_called_once_with('meta_l-r', console=True)
                rig.send_input.reset_mock()
                watcher.capture.return_value = self.changed(frame, 702, 585)
                self.assertFalse(rig.open_run(watcher, console=True))
                rig.send_input.assert_not_called()

    def test_rig10_2000_restart_is_dismissed_only_by_the_ps2_gate(self):
        rig = self.rig('2000')
        prompt = self.frame('2000-b4-w007', rig=10)
        desktop = self.frame('2000-b2-w040', rig=10)
        watcher = Mock()
        watcher.nt6_modal.return_value = False
        watcher.capture.return_value = prompt
        self.assertFalse(rig.open_run(watcher, console=True))
        rig.send_input.assert_not_called()
        with patch.object(matrix.time, 'sleep'):
            watcher.capture.side_effect = [prompt, self.changed(prompt, 448, 351)]
            self.assertFalse(rig.open_run(watcher))
            rig.send_input.assert_not_called()
            for _ in range(3):
                watcher.capture.side_effect = [prompt, prompt, desktop]
                self.assertTrue(rig.open_run(watcher))
            watcher.capture.side_effect = [prompt]
            self.assertFalse(rig.open_run(watcher))
        self.assertEqual(rig.send_input.call_args_list,
                         [call('alt-n'), call('meta_l-r', console=False)] * 3)

    def test_rig10_2000_keyboard_keeps_win_r_on_usb_after_deferring_restart(self):
        rig = self.rig('2000')
        prompt = self.frame('2000-b4-w007', rig=10)
        desktop = self.frame('2000-b2-w040', rig=10)
        rig.watcher = Mock()
        rig.watcher.capture.side_effect = [prompt, prompt, desktop, desktop]
        rig.tokens, rig.serial = {}, 'SERIAL'
        rig.shot, rig.submit_kbd_run = Mock(), Mock(return_value=True)
        with patch.object(matrix.time, 'sleep'), patch.object(q, 'serial_lines',
                side_effect=lambda _: ['E0 KBD ' + rig.tokens['kbd']]):
            rig.type_kbd('kbd', 'E')
        self.assertEqual(rig.send_input.call_args_list, [call('alt-n'), call('meta_l-r', console=True)])
        rig.submit_kbd_run.assert_called_once_with(r'E:\E0KBD.CMD ' + rig.tokens['kbd'], 'kbd', 1)

    def test_rig10_xp64_wrong_volume_still_withholds_run(self):
        rig = self.rig('xp64')
        frame = self.frame('xp64-b2-w035', rig=10)
        watcher = Mock()
        watcher.capture.return_value = frame
        watcher.nt6_modal.return_value = False
        for console in (False, True):
            self.assertFalse(rig.open_run(watcher, console=console))
        rig.send_input.assert_not_called()

    def test_rig9_windows_2000_accepts_one_moved_pointer(self):
        frame = self.frame('2000-focus', rig=9)
        background = bytes(frame.px(390, 299)) * 17
        moved = bytearray(frame.rgb)
        doubled = bytearray(frame.rgb)
        for y in range(25):
            old = ((299 + y) * frame.w + 400) * 3
            new = ((220 + y) * frame.w + 510) * 3
            patch = frame.rgb[old:old + 51]
            moved[old:old + 51] = background
            moved[new:new + 51] = doubled[new:new + 51] = patch
        self.assertTrue(screens.run_desktop_match(q.Screen(800, 600, bytes(moved)), 'desktop-2000'))
        self.assertFalse(screens.run_desktop_match(q.Screen(800, 600, bytes(doubled)), 'desktop-2000'))

    def test_rig9_luna_tray_accepts_changes_at_both_ends(self):
        for guest, name, round_number, left in (
                ('xp', 'xp-b2-w009', 9, 932), ('xp64', 'xp64-b2-w007', 8, 1188)):
            with self.subTest(guest=guest):
                frame = self.frame(name, rig=round_number)
                kind = screens.desktop_kind(guest)
                y = frame.h - 14
                self.assertTrue(screens.run_desktop_match(self.changed(frame, left, y), kind))
                self.assertTrue(screens.run_desktop_match(self.changed(frame, frame.w - 1, y), kind))
                self.assertFalse(screens.run_desktop_match(self.changed(frame, left - 1, y), kind))

    def test_rig9_half_repaint_and_wrong_volume_withhold_run(self):
        for guest, name in (('98se', '98se-half-repaint'), ('xp64', 'xp64-wrong-volume')):
            with self.subTest(frame=name):
                frame = self.frame(name, rig=9)
                rig = self.rig(guest)
                self.assertFalse(self.open_setup(rig, [frame]))
                watcher = Mock()
                watcher.capture.return_value = frame
                self.assertFalse(rig.open_run(watcher, console=True))
                rig.send_input.assert_not_called()

    def test_rig9_refuses_dialog_taskbar_button_and_missing_icon(self):
        cases = (
            ('98se', '98se-focus-tray', 9, 455),
            ('98se', '98se-b2-w008', 9, 455),
            ('2000', '2000-focus', 9, 576),
            ('xp', 'xp-b2-w009', 9, 743),
            ('xp64', 'xp64-b2-w007', 8, 775),
        )
        for guest, name, round_number, bar_y in cases:
            frame = self.frame(name, rig=round_number)

            def overlay(*rectangles):
                pixels = bytearray(frame.rgb)
                for x, y, width, height, colour in rectangles:
                    for row in range(y, y + height):
                        start = (row * frame.w + x) * 3
                        pixels[start:start + width * 3] = bytes(colour) * width
                return q.Screen(frame.w, frame.h, bytes(pixels))

            altered = {
                'small dialog': overlay((300, 120, 64, 42, (192, 192, 192)),
                                        (302, 122, 60, 12, (0, 0, 128)),
                                        (322, 145, 20, 10, (232, 232, 232))),
                'taskbar button': overlay((180, bar_y, 104, 20, (232, 232, 232)),
                                          (181, bar_y + 1, 102, 18, (152, 152, 152)),
                                          (188, bar_y + 8, 62, 2, (0, 0, 0))),
                'missing icon graphic': overlay((21, 2, 32, 32, frame.px(54, 30))),
                'missing icon label': overlay((3, 39, 69, 13, frame.px(74, 45))),
            }
            if name == '98se-b2-w008':
                altered['dialog over nusb icon'] = overlay((510, 64, 60, 42, (192, 192, 192)),
                                                          (512, 66, 56, 12, (0, 0, 128)))
            for label, screen in altered.items():
                with self.subTest(guest=guest, case=label):
                    rig = self.rig(guest)
                    self.assertFalse(self.open_setup(rig, [screen]))
                    watcher = Mock()
                    watcher.capture.return_value = screen
                    self.assertFalse(rig.open_run(watcher, console=True))
                    rig.send_input.assert_not_called()

    def test_rig9_matrix_setup_waits_for_a_repaint(self):
        rig = self.rig('98se')
        repaint = self.frame('98se-half-repaint', rig=9)
        ready = self.frame('98se-focus-tray', rig=9)
        watcher = Mock()
        with patch.object(q, 'grab', side_effect=[repaint, ready]), patch.object(matrix.time, 'sleep') as wait:
            self.assertEqual(rig.setup_screen(watcher), 'desktop')
        wait.assert_called_once_with(2)
        watcher.look9x.assert_not_called()
        with patch.object(q, 'grab', return_value=repaint), patch.object(matrix.time, 'sleep'):
            self.assertEqual(rig.setup_screen(watcher), 'other')
        rig.send_input.assert_not_called()

    def test_rig9_e0_setup_and_shutdown_wait_for_a_repaint(self):
        rig = self.rig('98se')
        repaint = self.frame('98se-half-repaint', rig=9)
        ready = self.frame('98se-focus-tray', rig=9)
        rig.start, rig.shot, rig.wait_off = Mock(), Mock(), Mock(return_value=True)
        rig.setup_watch_class = Mock()
        watcher = rig.setup_watch_class.return_value
        watcher.escape98.return_value = False
        watcher.capture.side_effect = [repaint, ready, repaint, ready]
        now = 0
        commands = []

        def sleep(seconds):
            nonlocal now
            now += seconds

        def run(command):
            commands.append((command, watcher.capture.call_count))
            return True

        rig.run_box = run
        with patch.object(q, 'serial_lines', side_effect=lambda *a:
                          ['E0 SETUP OK 9x'] if commands else []), \
                patch.object(q, 'settled', return_value=True), patch.object(q, 'stop_qemu'), \
                patch.object(matrix.time, 'time', side_effect=lambda: now), \
                patch.object(matrix.time, 'monotonic', side_effect=lambda: now), \
                patch.object(matrix.time, 'sleep', side_effect=sleep):
            matrix.run_e0.Reading.setup_boot(rig)
        self.assertEqual(commands, [(r'D:\E0SETUP.BAT D', 2),
                                    ('rundll32.exe shell32.dll,SHExitWindowsEx 5', 4)])


if __name__ == '__main__':
    unittest.main()
