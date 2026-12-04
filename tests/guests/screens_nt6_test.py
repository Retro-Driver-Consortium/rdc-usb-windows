"""Host checks of the Vista and 8.1 screen readers on the captured screens; no guest.

  python screens_nt6_test.py
"""
import os
import sys
import unittest
from unittest.mock import patch

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, 'stress'))
import qemuguest as q  # noqa: E402
import screens as sc  # noqa: E402
from pngread import read_png  # noqa: E402


def load(name):
    with open(os.path.join(HERE, 'screen-templates', name), 'rb') as f:
        return read_png(f.read(), q.Screen)


def altered(s, x, y, w, h, value=(200, 0, 0)):
    rgb = bytearray(s.rgb)
    for row in range(y, y + h):
        for col in range(x, x + w):
            rgb[(row * s.w + col) * 3:(row * s.w + col) * 3 + 3] = bytes(value)
    return q.Screen(s.w, s.h, bytes(rgb))


class Nt6ScreenTests(unittest.TestCase):
    def watcher(self):
        self.messages = []
        shots = os.path.join(os.environ.get('TEMP', HERE), 'nt6shots')
        os.makedirs(shots, exist_ok=True)
        watch = sc.ModalWatcher(1234, 'qwerty', 'nt6', shots, self.messages.append)
        watch.keep = lambda s, what: what + '.png'  # no file is written
        return watch

    def test_vista_found_new_hardware_is_cancelled_with_escape(self):
        s = load('fnh-vista-800.png')
        self.assertEqual(sc.window_match(s, 'nt6-fnh'), (165, 80))
        watch = self.watcher()
        with patch.object(q, 'send_chord') as chord, patch('time.sleep'), \
                patch.object(watch, 'capture', return_value=s):
            watch.looknt6(s)
        chord.assert_called_once_with(1234, 'esc', 'qwerty')
        self.assertTrue(any('nt6-fnh: esc' in m for m in self.messages), self.messages)

    def test_vista_dialog_that_keeps_showing_after_two_escapes_is_clicked_closed(self):
        s = load('fnh-vista-800.png')
        watch = self.watcher()
        with patch.object(q, 'send_chord') as chord, patch.object(q, 'hmp') as hmp, patch('time.sleep'),                 patch.object(watch, 'capture', return_value=s):
            watch.looknt6(s)
            watch.looknt6(s)
            hmp.assert_not_called()
            watch.looknt6(s)
        self.assertEqual(chord.call_count, 2)
        self.assertEqual([c.args[1] for c in hmp.call_args_list], ['mouse_button 1', 'mouse_button 0'])
        self.assertTrue(any('Escape did not close it' in m for m in self.messages), self.messages)
        self.assertEqual(watch.fnh_escapes, 0)

    def test_escape_count_restarts_when_the_box_is_gone_and_a_changed_row_is_not_clicked(self):
        s = load('fnh-vista-800.png')
        gone = load('desktop-vista-clear-800.png')
        watch = self.watcher()
        with patch.object(q, 'send_chord') as chord, patch.object(q, 'hmp') as hmp, patch('time.sleep'),                 patch.object(watch, 'capture', return_value=s):
            watch.looknt6(s)
            watch.looknt6(s)
            watch.looknt6(gone)  # the box closed: a later box starts again at Escape
            watch.looknt6(s)
        self.assertEqual(chord.call_count, 3)
        hmp.assert_not_called()
        # a row that is not the hovered row is never clicked
        odd = altered(s, 165 + 40, 80 + 200, 100, 20)
        watch = self.watcher()
        watch.fnh_escapes = 2
        with patch.object(q, 'send_chord') as chord, patch.object(q, 'hmp') as hmp, patch('time.sleep'),                 patch.object(watch, 'capture', return_value=odd):
            watch.looknt6(odd)
        hmp.assert_not_called()

    def test_vista_dialog_without_focus_is_closed_by_a_click_at_the_pointer(self):
        s = load('fnh-vista-idle-800.png')
        self.assertIsNone(sc.window_match(s, 'nt6-fnh'))
        self.assertEqual(sc.window_match(s, 'nt6-fnh-idle'), (165, 80))
        watch = self.watcher()
        with patch.object(q, 'send_chord') as chord, patch.object(q, 'hmp') as hmp, patch('time.sleep'), \
                patch.object(watch, 'capture', return_value=s):
            watch.looknt6(s)
        chord.assert_not_called()
        self.assertEqual([c.args[1] for c in hmp.call_args_list], ['mouse_button 1', 'mouse_button 0'])
        self.assertTrue(any('nt6-fnh-idle: Ask me again later' in m for m in self.messages), self.messages)

    def test_vista_activation_page_is_closed_by_a_click_and_the_restart_box_by_escape(self):
        act = load('activation-vista-800.png')
        self.assertEqual(sc.window_match(act, 'nt6-activation'), (85, 28))
        watch = self.watcher()
        with patch.object(q, 'send_chord') as chord, patch.object(q, 'hmp') as hmp, patch('time.sleep'),                 patch.object(watch, 'capture', return_value=act):
            watch.looknt6(act)
        chord.assert_not_called()
        self.assertEqual([c.args[1] for c in hmp.call_args_list], ['mouse_button 1', 'mouse_button 0'])
        res = load('restart-vista-800.png')
        self.assertEqual(sc.window_match(res, 'nt6-restart'), (210, 172))
        self.assertIsNone(sc.window_match(res, 'nt6-activation'))
        watch = self.watcher()
        with patch.object(q, 'send_chord') as chord, patch.object(q, 'hmp') as hmp, patch('time.sleep'),                 patch.object(watch, 'capture', return_value=res):
            watch.looknt6(res)
        hmp.assert_not_called()
        self.assertEqual(chord.call_args.args[1], 'esc')

    def test_vista_run_box_with_its_path_list_open_is_still_the_run_box(self):
        s = load('run-vista-dropdown-800.png')
        self.assertEqual(sc.window_match(s, 'run'), (16, 360))
        self.assertIsNone(sc.window_match(altered(s, 16 + 20, 360 + 5, 30, 8), 'run'))

    def test_81_desktop_with_a_colour_step_of_wallpaper_dither_matches_but_a_window_does_not(self):
        s = load('desktop-81-dither-1024.png')
        self.assertFalse(sc.fixed_match(s, 'desktop-81-clear'))
        self.assertTrue(sc.fixed_match(s, 'desktop-81'))
        self.assertFalse(sc.fixed_match(altered(s, 300, 200, 200, 100), 'desktop-81'))

    def test_vista_desktop_with_wallpaper_dither_and_a_lit_start_orb_matches_but_a_window_does_not(self):
        s = load('desktop-vista-dither-800.png')
        self.assertFalse(sc.fixed_match(s, 'desktop-vista-clear'))
        self.assertTrue(sc.fixed_match(s, 'desktop-vista'))
        self.assertFalse(sc.fixed_match(altered(s, 300, 200, 100, 60), 'desktop-vista'))
        self.assertFalse(sc.fixed_match(altered(s, 100, 575, 200, 15), 'desktop-vista'))

    def test_81_desktop_with_the_pointer_resting_in_the_wallpaper_matches_but_a_window_does_not(self):
        s = load('desktop-81-pointer-1024.png')
        self.assertTrue(sc.fixed_match(s, 'desktop-81'))
        self.assertFalse(sc.fixed_match(altered(s, 300, 200, 200, 100), 'desktop-81'))

    def test_7_and_10_x64_reference_desktops_ignore_the_tray_and_the_balloon_but_refuse_a_window(self):
        for name, kind in (('desktop-764-ref-800.png', 'desktop-764'), ('desktop-1064pc-ref-1024.png', 'desktop-1064pc')):
            s = load(name)
            self.assertTrue(sc.fixed_match(s, kind), kind)
            self.assertFalse(sc.fixed_match(altered(s, s.w // 4, s.h // 4, 200, 120), kind), kind)
        s = load('desktop-1064pc-ref-1024.png')
        self.assertTrue(sc.fixed_match(altered(s, 800, 735, 60, 20), 'desktop-1064pc'))
        # the Test Mode and build watermark above the tray (test signing is on in the matrix guest)
        self.assertTrue(sc.fixed_match(altered(s, 834, 681, 185, 45), 'desktop-1064pc'))

    def test_vista_scan_and_fix_box_for_a_pulled_stick_is_closed_by_escape(self):
        s = load('scanfix-vista-800.png')
        self.assertEqual(sc.window_match(s, 'nt6-scanfix'), (170, 124))
        self.assertIsNone(sc.window_match(s, 'nt6-restart'))
        watch = self.watcher()
        with patch.object(q, 'send_chord') as chord, patch.object(q, 'hmp') as hmp, patch('time.sleep'),                 patch.object(watch, 'capture', return_value=s):
            watch.looknt6(s)
        hmp.assert_not_called()
        self.assertEqual(chord.call_args.args[1], 'esc')

    def test_81_run_box_with_its_path_list_open_is_still_the_run_box(self):
        s = load('run-81-dropdown-1024.png')
        self.assertIsNotNone(sc.window_match(s, 'run'))
        self.assertIsNone(sc.window_match(altered(s, 10 + 15, 512 + 100, 35, 20), 'run'))

    def test_vista_dark_desktop_with_the_pointer_moved_matches_but_a_window_does_not(self):
        s = load('desktop-vista-dark-pointer-800.png')
        self.assertTrue(sc.fixed_match(s, 'desktop-vista'))
        self.assertFalse(sc.fixed_match(altered(s, 300, 200, 100, 60), 'desktop-vista'))
        self.assertFalse(sc.fixed_match(load('scanfix-vista-800.png'), 'desktop-vista'))

    def test_81_desktop_with_the_balloon_and_the_pointer_moved_matches_but_a_window_does_not(self):
        s = load('desktop-81-toast-pointer-1024.png')
        self.assertTrue(sc.fixed_match(s, 'desktop-81'))
        self.assertFalse(sc.fixed_match(altered(s, 300, 200, 200, 100), 'desktop-81'))

    def test_idle_dialog_off_the_pointer_is_not_clicked(self):
        s = load('fnh-vista-idle-800.png')
        shifted = q.Screen(s.w, s.h, s.rgb)
        watch = self.watcher()
        shifted.w = s.w  # same pixels; the pointer rests on the screen centre, so change the size instead
        small = q.Screen(s.w + 1200, s.h, b''.join(s.rgb[r * s.w * 3:(r + 1) * s.w * 3] + bytes(1200 * 3)
                                                    for r in range(s.h)))
        with patch.object(q, 'hmp') as hmp, patch('time.sleep'), patch.object(watch, 'capture', return_value=small):
            watch.looknt6(small)
        hmp.assert_not_called()

    def test_81_icon_pixels_may_differ_by_a_colour_step(self):
        s = load('toast-81-1024.png')
        rgb = bytearray(s.rgb)
        i = (740 * s.w + 100) * 3
        rgb[i] = (rgb[i] + 1) & 255
        self.assertTrue(sc.fixed_match(q.Screen(s.w, s.h, bytes(rgb)), 'desktop-81'))

    def test_vista_dialog_is_found_wherever_it_stands_over_any_wallpaper(self):
        dark = load('fnh-vista-dark-800.png')  # 15 rows lower, a black wallpaper, no focus
        self.assertEqual(sc.window_match(dark, 'nt6-fnh-idle'), (165, 95))
        self.assertIsNone(sc.window_match(dark, 'nt6-fnh'))
        watch = self.watcher()
        with patch.object(q, 'hmp') as hmp, patch('time.sleep'), patch.object(watch, 'capture', return_value=dark):
            watch.looknt6(dark)
        self.assertEqual([c.args[1] for c in hmp.call_args_list], ['mouse_button 1', 'mouse_button 0'])

    def test_vista_dialog_with_a_changed_cancel_button_is_not_matched(self):
        s = altered(load('fnh-vista-800.png'), 385 + 165, 313 + 80, 58, 28)
        self.assertIsNone(sc.window_match(s, 'nt6-fnh'))
        watch = self.watcher()
        with patch.object(q, 'send_chord') as chord:
            watch.looknt6(s)
        chord.assert_not_called()
        self.assertTrue(any('modal not recognised (modal-not-recognised.png)' in m for m in self.messages),
                        self.messages)

    def test_81_desktop_under_the_action_center_balloon_matches(self):
        s = load('toast-81-1024.png')
        self.assertTrue(sc.fixed_match(s, 'desktop-81'))
        self.assertTrue(sc.input_match(s, 'desktop-81'))
        watch = self.watcher()
        with patch.object(q, 'send_chord') as chord:
            watch.looknt6(s)
        chord.assert_not_called()
        self.assertTrue(any('Action Center balloon' in m for m in self.messages), self.messages)
        self.assertFalse(any('modal not recognised' in m for m in self.messages))

    def test_setup_boots_found_new_hardware_loop_closes_vistas_box(self):
        s = load('fnh-vista-idle-800.png')
        watch = self.watcher()
        frames = [s, s, load('desktop-81-clear-1024.png')]  # look, second look, then no dialog
        with patch.object(q, 'hmp') as hmp, patch('time.sleep'), patch.object(watch, 'capture', side_effect=frames):
            text = watch.cancel_fnh()
        self.assertEqual(text, 'Found New Hardware Escape attempts: 1')
        self.assertEqual([c.args[1] for c in hmp.call_args_list], ['mouse_button 1', 'mouse_button 0'])

    def test_desktop_gate_waits_for_a_closing_window_but_not_for_ever(self):
        window = altered(load('desktop-81-clear-1024.png'), 80, 80, 600, 340)
        clear = load('desktop-81-clear-1024.png')
        match = lambda shot: sc.fixed_match(shot, 'desktop-81')
        naps = []
        frames = iter([window, window, clear])
        screen, ok = sc.settled_desktop(lambda: next(frames), match, tries=5, pause=5, sleep=naps.append)
        self.assertTrue(ok)
        self.assertEqual(naps, [5, 5])
        naps = []
        screen, ok = sc.settled_desktop(lambda: window, match, tries=3, pause=5, sleep=naps.append)
        self.assertFalse(ok)
        self.assertEqual(naps, [5, 5, 5])
        self.assertIs(sc.settled_desktop(lambda: None, match, tries=2, pause=1, sleep=naps.append)[0], None)

    def test_81_clear_desktop_matches_and_the_balloon_box_holds_only_those_two(self):
        clear = load('desktop-81-clear-1024.png')
        self.assertTrue(sc.fixed_match(clear, 'desktop-81'))
        for name in ('toast-81-1024.png', 'desktop-81-clear-1024.png'):
            s = altered(load(name), 600, 680, 250, 30)  # a window of any other content inside the balloon's box
            self.assertFalse(sc.fixed_match(s, 'desktop-81'), name)

    def test_idle_dialog_with_another_row_under_the_pointer_is_not_clicked(self):
        s = altered(load('fnh-vista-idle-800.png'), 165 + 40, 80 + 190, 300, 40)
        self.assertIsNone(sc.window_match(s, 'nt6-fnh-idle'))

    def test_vista_key_goes_out_before_the_screenshot_is_written(self):
        s = load('fnh-vista-800.png')
        order = []
        watch = self.watcher()
        watch.keep = lambda shot, what: order.append('keep') or what + '.png'
        with patch.object(q, 'send_chord', side_effect=lambda *a: order.append('key')), patch('time.sleep'), \
                patch.object(watch, 'capture', return_value=s):
            watch.looknt6(s)
        self.assertEqual(order, ['key', 'keep'])

    def test_vista_desktop_under_the_defender_balloon_matches_nothing_else_does(self):
        s = load('desktop-vista-balloon-800.png')
        self.assertTrue(sc.fixed_match(s, 'desktop-vista'))
        dark = load('desktop-vista-dark-800.png')  # black wallpaper, balloon up, watermark at the lower right
        self.assertTrue(sc.fixed_match(dark, 'desktop-vista'))
        self.assertFalse(sc.fixed_match(altered(dark, 300, 200, 100, 40), 'desktop-vista'))
        clear = load('desktop-vista-clear-800.png')
        self.assertTrue(sc.fixed_match(clear, 'desktop-vista'))
        self.assertFalse(sc.fixed_match(altered(clear, 320, 520, 200, 20), 'desktop-vista'))  # not balloon, not clear
        for x, y, w, h in ((300, 100, 200, 100), (300, 500, 300, 40), (0, 575, 400, 20)):
            self.assertFalse(sc.fixed_match(altered(s, x, y, w, h), 'desktop-vista'), (x, y, w, h))

    def test_81_window_above_the_balloon_still_withholds_input(self):
        s = altered(load('toast-81-1024.png'), 300, 200, 400, 200)
        self.assertFalse(sc.fixed_match(s, 'desktop-81'))
        watch = self.watcher()
        watch.looknt6(s)
        self.assertTrue(any('modal not recognised (modal-not-recognised.png)' in m for m in self.messages),
                        self.messages)

    def test_81_window_in_the_band_below_the_old_cut_is_refused(self):
        # The balloon's box is the only gap: a window across the band's left part or its right edge is not it.
        for x, y, w, h in ((0, 660, 575, 70), (905, 660, 119, 70), (0, 700, 400, 30)):
            s = altered(load('toast-81-1024.png'), x, y, w, h)
            self.assertFalse(sc.fixed_match(s, 'desktop-81'), (x, y, w, h))

    def test_vista_dialog_for_another_device_or_body_text_is_not_matched(self):
        s = altered(load('fnh-vista-800.png'), 165 + 40, 80 + 45, 380, 30)  # heading text changed
        self.assertIsNone(sc.window_match(s, 'nt6-fnh'))

    def test_vista_escape_is_sent_only_after_a_second_look_matches(self):
        good, bad = load('fnh-vista-800.png'), altered(load('fnh-vista-800.png'), 385 + 165, 313 + 80, 58, 28)
        watch = self.watcher()
        frames = [bad]  # the first capture was matched on the stale frame; the one before the key differs
        with patch.object(q, 'send_chord') as chord, patch('time.sleep'), \
                patch.object(watch, 'capture', side_effect=frames):
            watch.looknt6(good)
        chord.assert_not_called()
        self.assertTrue(any('modal not recognised' in m for m in self.messages), self.messages)

    def test_81_taskbar_change_left_of_the_tray_is_not_the_balloon_desktop(self):
        s = altered(load('toast-81-1024.png'), 300, 740, 50, 20)
        self.assertFalse(sc.fixed_match(s, 'desktop-81'))


if __name__ == '__main__':
    unittest.main(verbosity=2)
