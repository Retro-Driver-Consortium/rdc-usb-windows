"""Host-only checks of the Tree's restart keys and limited-run verdicts."""
import contextlib
import io
import json
from pathlib import Path
import shutil
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import uuid
import unittest
from unittest.mock import Mock, patch

import run_tree as r


class Restart(unittest.TestCase):
    def fixture(self):
        lines = []
        mouse = {}
        for name, code in (('rst-lim', 0), ('rst-lim-no', 1)):
            lines.append('E0 EXIT %s %d' % (name, code))
            for check in ('kbd-' + name, 'stick-' + name + '-read', 'stick-' + name + '-write'):
                lines.append('E0 CHECK %s PASS fixture' % check)
            mouse['mouse-' + name] = dict(usb_mouse_active=True, pixels_changed=20)
        return lines, mouse

    def test_keys(self):
        obj = object.__new__(r.Tree)
        for watch in ('nt6', 'nt5', '9x'):
            obj.p = dict(watch=watch)
            self.assertEqual(obj.restart_keys(), ['tab' if watch == 'nt6' else 'shift-tab', 'ret'])

    def test_sp3_logon_retries_a_cold_restart(self):
        obj = object.__new__(r.Tree)
        obj.a = SimpleNamespace(w2k_sp3_logon=True)
        obj.boots, obj.qmp, obj.layout = [], 48720, 'dvorak'
        restart, login = Mock(), Mock()
        restart.poll.return_value = 0
        login.wait.side_effect = r.subprocess.TimeoutExpired('qemu', 30)
        procs = iter((restart, login))

        def boot(tag):
            obj.boots.append(tag)
            return next(procs)

        with patch.object(r.rm.Matrix, 'start', side_effect=boot), \
                patch.object(obj, 'wait_desktop', return_value=True), patch.object(obj, 'shot'), \
                patch.object(obj, 'note'), patch.object(r.q, 'send_chord') as chord:
            self.assertIs(obj.start('setup'), login)
            self.assertEqual(obj.boots, ['setup'])
            self.assertEqual([call.args for call in chord.call_args_list],
                             [(48720, 'ret', 'dvorak'), (48720, 'ret', 'dvorak')])

    def test_signing_stops_when_the_inherited_run_check_refuses_input(self):
        obj = object.__new__(r.Tree)
        obj.ctl = {'default': True}
        with patch.object(r.rm.Matrix, 'run_box', return_value=False) as run_box, \
                patch.object(obj, 'signing_key') as signing:
            with self.assertRaisesRegex(RuntimeError, 'could not open System Properties'):
                obj.signing_ignore()
            run_box.assert_called_once_with('sysdm.cpl')
            signing.assert_not_called()

    def test_consent(self):
        obj = object.__new__(r.Tree)
        for accept in ('alt-c', 'alt-y'):
            obj.p = dict(elevated=accept)
            for name in ('rst-lim', 'rst-lim-no'):
                with patch.object(r.time, 'sleep'), patch.object(obj, 'keys') as keys, patch.object(obj, 'shot') as shot:
                    obj.consent(name)
                    keys.assert_called_once_with(name, ['alt-n' if name.endswith('-no') else accept])
                    self.assertEqual([x.args[0] for x in shot.call_args_list],
                                     ['uac-' + name + '-before', 'uac-' + name + '-after'])

    def test_boxes_consent_order(self):
        obj = object.__new__(r.Tree)
        obj.p = dict(watch='nt6')
        obj.desk = [0] * 400
        with patch.object(obj, 'said', side_effect=[False, False, True, False, False, True]), \
                patch.object(obj, 'alive', return_value=True), \
                patch.object(obj, 'points', return_value=[1] * 400), \
                patch.object(obj, 'still', return_value=True), \
                patch.object(obj, 'keys') as keys, patch.object(obj, 'consent') as consent, \
                patch.object(obj, 'shot') as shot, patch.object(obj, 'note'), patch.object(r.time, 'sleep'):
            obj.boxes('rst-lim', 'confirm')
            self.assertEqual([x.args for x in keys.call_args_list],
                             [('rst-lim', ['tab', 'ret']), ('rst-lim', ['ret'])])
            consent.assert_called_once_with('rst-lim')
            self.assertEqual(shot.call_count, 2)

    def test_verdicts(self):
        lines, mouse = self.fixture()
        for profile in ('vista', '7'):
            self.assertTrue(all(ok for _, ok in r.limited_checks(profile, lines, mouse)))
            for i in range(len(lines)):
                with self.subTest(profile=profile, missing=i):
                    self.assertTrue(any(not ok for _, ok in r.limited_checks(profile, lines[:i] + lines[i+1:], mouse)))
                altered = lines.copy()
                altered[i] = altered[i].replace(' PASS ', ' FAIL ') if 'CHECK' in altered[i] else altered[i][:-1] + '9'
                self.assertTrue(any(not ok for _, ok in r.limited_checks(profile, altered, mouse)))
            for key in mouse:
                bad = dict(mouse)
                bad[key] = dict(usb_mouse_active=False, pixels_changed=20)
                self.assertTrue(any(not ok for _, ok in r.limited_checks(profile, lines, bad)))
                bad[key] = dict(usb_mouse_active=True, pixels_changed=0)
                self.assertTrue(any(not ok for _, ok in r.limited_checks(profile, lines, bad)))
            self.assertTrue(any(not ok for _, ok in r.limited_checks(profile, lines, {})))
        self.assertEqual(r.limited_checks('xp', [], {}), [])

    def test_check_exit(self):
        lines, mouse = self.fixture()
        p = Path(__file__).parent / ('selftest-' + uuid.uuid4().hex)
        p.mkdir()
        d = str(p)
        try:
            (p / 'files').mkdir()
            args = type('Args', (), dict(dir=d, core='unused'))()
            for profile, readings, want in (('vista', lines, 0), ('7', [], 1), ('xp', [], 0)):
                (p / 'result.json').write_text(json.dumps(dict(profile=profile, lines=readings, mouse=mouse)))
                with patch.object(r, 'counter_fields', return_value=[]), contextlib.redirect_stdout(io.StringIO()):
                    self.assertEqual(r.check(args), want)
                self.assertEqual('FAIL' in (p / 'check.txt').read_text(), want == 1)

        finally:
            shutil.rmtree(p)

    def test_guest_contract(self):
        guest = Path(__file__).parent / 'guest'
        leg = (guest / 'TLEG.CMD').read_text()
        self.assertLess(leg.index('call :tree snapshot2'), leg.index('call :limited'))
        self.assertLess(leg.index('call :limited'), leg.index('regedit /s'))
        for name in ('rst-lim', 'rst-lim-no'):
            self.assertIn('call :limrun ' + name, leg)
            self.assertIn('call :ver ' + name, leg)
        task = (guest / 'TLIM.VBS').read_text()
        for text in ('InteractiveToken', 'LeastPrivilege', '/create /tn TRLIM', '/run /tn TRLIM',
                     '/delete /tn TRLIM', 'S-1-16-8192', 'echo %ERRORLEVEL%', 'For i = 1 To 240'):
            self.assertIn(text, task)


class TrkeyRun(unittest.TestCase):
    args = ['run_tree.py', 'one', '--mode', 'trkey', '--guest', 'me',
            '--base', 'base', '--package', 'pkg', '--e0cm', 'helper',
            '--work', 'work', '--port', '5900']

    # The prefix ending at ZZRIG in the 9x capture is also what a complete
    # export looks like after both keys are removed.
    marked_hive = ('REGEDIT4\r\n\r\n'
                  '[HKEY_CURRENT_USER\\Software\\RDC]\r\n"RigMark"="1"\r\n\r\n'
                  '[HKEY_CURRENT_USER\\Software\\RDC\\ZZRIG]\r\n"RigMark"="1"\r\n\r\n')
    new_key = ('[HKEY_CURRENT_USER\\Software\\RDC\\RDCUTR32]\r\n'
               '"View"=dword:00000002\r\n"Splitter"=dword:000000c8\r\n'
               '"Window"=hex:0a,00,00,00,14,00,00,00,80,02,00,00,e0,01,00,00\r\n'
               '"QuickSaveKey"=dword:0003007a\r\n\r\n')

    def test_export_requires_its_own_single_completion_marker_and_matching_size(self):
        complete = (self.marked_hive + self.new_key).encode('ascii')
        partial = self.marked_hive.encode('ascii')
        mark = 'E0 EXPORT RDC1 %d' % len(complete)
        self.assertIn('rdc1', r.trkey_exports({'RDC1.REG': complete}, [mark]))
        for data, marks in (
            (complete, []),
            (complete, [mark, mark]),
            (complete, [mark.replace('RDC1', 'RDC2')]),
            (partial, [mark]),
            (complete[:-2], ['E0 EXPORT RDC1 %d' % (len(complete) - 2)]),
        ):
            with self.subTest(data=data, marks=marks):
                self.assertEqual(r.trkey_exports({'RDC1.REG': data}, marks), {})
        self.assertEqual(r.trkey_exports({}, [mark]), {})

    def test_unicode_export_is_read_back_with_its_original_byte_count(self):
        text = self.marked_hive.replace('REGEDIT4', 'Windows Registry Editor Version 5.00')
        data = b'\xff\xfe' + text.encode('utf-16-le')
        marks = ['E0 EXPORT RDC2 %d' % len(data)]
        self.assertIsNotNone(r.ctlopt.rdc_keys(r.trkey_exports({'RDC2.REG': data}, marks), 'rdc2'))
        self.assertEqual(r.trkey_exports({'RDC2.REG': data[:-1]}, ['E0 EXPORT RDC2 %d' % (len(data) - 1)]), {})

    def test_live_verdict_uses_out_disk_then_replays_only_saved_files(self):
        data = self.marked_hive.encode('ascii')
        lines = ['E0 EXPORT RDC2 %d' % len(data), 'E0 END']
        with TemporaryDirectory(dir=Path(__file__).parent) as d, contextlib.redirect_stdout(io.StringIO()):
            path = Path(d)
            (path / 'result.json').write_text(json.dumps({'lines': lines}))
            (path / 'tree-fixture.txt').write_text('genuine')
            (path / 'logs').mkdir()
            (path / 'logs' / 'rdc2.txt').write_text(self.marked_hive)
            with patch.object(r, 'fat_root', return_value={'RDC2.REG': data}) as fat:
                r.trkey_check(d, 'qemu-img')
                fat.assert_called_once_with('qemu-img', str(path / 'out.qcow2'), d)
            saved = path / 'exports' / 'RDC2.REG'
            self.assertEqual(saved.read_bytes(), data)
            for run in (True, False):
                with self.subTest(has_export=run):
                    if not run:
                        saved.unlink()
                    r.trkey_check(d)
                    line = next(line for line in (path / 'trkey.txt').read_text().splitlines()
                                if line.startswith('uninstall-keys'))
                    self.assertEqual(line.split()[1], 'PASS' if run else 'FAIL')

    def test_guest_completion_requires_passing_verdict(self):
        runner = Mock(dir='saved', qimg='qemu-img')
        runner.leg.return_value = True
        with patch.object(r.sys, 'argv', self.args), patch.object(r, 'Tree', return_value=runner), \
                patch.object(r, 'trkey_check', return_value=1) as check:
            self.assertEqual(r.main(), 1)
            check.assert_called_once_with('saved', 'qemu-img')

    def test_prepare_only_does_not_start_guest(self):
        runner = Mock()
        with patch.object(r.sys, 'argv', self.args + ['--prepare-only']), \
                patch.object(r, 'Tree', return_value=runner):
            self.assertEqual(r.main(), 0)
        runner.prepare.assert_called_once()
        runner.setup_boot.assert_not_called()
        runner.leg.assert_not_called()


if __name__ == '__main__':
    unittest.main()
