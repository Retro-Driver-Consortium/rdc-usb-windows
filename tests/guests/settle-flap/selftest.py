"""Synthetic evidence for the installer settle and journal readings."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from types import SimpleNamespace
from unittest.mock import Mock, patch

import run_settle as rig
import settle_eval as ev

KBD = r'USB\VID_0627&PID_0001\QEMU-1'
HID = r'HID\VID_0627&PID_0001\7&30EC2B94&0&0000'
WAIT = '[settle waiting after 2100 ms: disappeared on %s]\n' % KBD
LAST = '[settle unsteady after 60000 ms: appeared on %s]\n' % KBD
HUB = r'USB\RDCUXHCI_ROOT_HUB\0000'
PENDING = ('[17:42:34.015] Windows is still installing something after a minute, usually a Found New\n'
           '[17:42:34.015]   Hardware window\n'
           '[17:42:34.015] waiting for an answer. Finish it (click Next until Finish), then run\n')
LABEL = 'Last device seen changing or unreadable:'
SHOW = '%s HID Keyboard Device\n  (%s)\n' % (LABEL, HID)
LOG_SHOW = '[10:00:00.000] %s HID Keyboard Device\n[10:00:00.001]   (%s)\n' % (LABEL, HID)
STALE = ('Windows changed the devices while Setup waited, so the plan shown is out\n'
         '[10:00:00.000] of date. Nothing was changed: run Setup again\n')


def sample(guest, leg, stale=False):
    control = leg == 'c'
    log = '[settled after 3000 ms]\n' if control else WAIT + LAST + LOG_SHOW
    if not control:
        log += (ev.REFUSED if leg == 'a' else ev.OVERRIDE) + '\n'
    if stale:
        log += STALE
    record = {'guest': guest, 'leg': leg, 'ended': True, 'prime_exit': 3,
              'setup_completed': True, 'bind_exit': 0 if guest == '98se' else None,
              'exit': 4 if leg == 'a' or stale else 0, 'run_at': 8, 'first_at': 69,
              'first': 'settled' if control else 'unsteady',
              'flaps': [] if control else [[t, 'add' if t % 4 else 'del']
                                           for t in range(8 if guest == '98se' else 0, 69, 2)]}
    return record, {'install-log': log, 'install-screen': 'plan\n' + ('' if control else SHOW),
                    'warm-hid': HID, 'bind-hub': HUB if guest == '98se' else ''}


def journal_argv(guest, work, package, e0cm):
    return ['run_settle.py', '--guest', guest, '--leg', 'b', '--base', 'base.qcow2',
            '--work', str(work), '--package', str(package), '--e0cm', str(e0cm),
            '--qemu', 'unused', '--port', '46060']


class Settle(unittest.TestCase):
    def test_all_six_legs(self):
        for guest in ('xp', '98se'):
            for leg in 'abc':
                with self.subTest(guest=guest, leg=leg):
                    result = ev.evaluate(*sample(guest, leg))
                    self.assertTrue(result['pass'], result['errors'])
                    self.assertNotIn('pending_retry', result)
                    self.assertNotIn('setup_retry', result)

    def test_guard_leg_settles_under_a_fast_loop(self):
        # Leg d: a connect about every 0.3 s through the first settle, which
        # settles because the core's guard holds the port.
        for guest in ('xp', '98se'):
            record, logs = sample(guest, 'c')
            record['leg'] = 'd'
            record['flaps'] = [[8 + i * 0.15, 'del' if i % 2 == 0 else 'add'] for i in range(40)]
            record['first_at'] = 15
            result = ev.evaluate(record, logs)
            self.assertTrue(result['pass'], result['errors'])
            self.assertIn('0.3 s reconnect loop', result['outcome'])
            # The loop must run during the measured run, not before it.
            early = dict(record, flaps=[[t - 20, op] for t, op in record['flaps']])
            self.assertFalse(ev.evaluate(early, logs)['pass'])
            # And to the marker.
            short = dict(record, first_at=40)
            self.assertFalse(ev.evaluate(short, logs)['pass'])
            record['flaps'] = []
            self.assertFalse(ev.evaluate(record, logs)['pass'])
            record['flaps'] = [[8 + i * 0.15, 'del' if i % 2 == 0 else 'add'] for i in range(40)]
            logs['install-log'] = LAST + ev.REFUSED
            record['first'] = 'unsteady'
            record['exit'] = 4
            self.assertFalse(ev.evaluate(record, logs)['pass'])

    def test_stale_plan_after_override(self):
        record, logs = sample('98se', 'b', stale=True)
        result = ev.evaluate(record, logs)
        self.assertTrue(result['pass'], result['errors'])
        self.assertIn('stopped at the plan check', result['outcome'])
        record['exit'] = 0
        self.assertFalse(ev.evaluate(record, logs)['pass'])

    def test_exit_four_without_plan_stop(self):
        record, logs = sample('xp', 'b')
        record['exit'] = 4
        self.assertFalse(ev.evaluate(record, logs)['pass'])

    def test_missing_override(self):
        record, logs = sample('xp', 'b', stale=True)
        logs['install-log'] = logs['install-log'].replace(ev.OVERRIDE, '')
        self.assertFalse(ev.evaluate(record, logs)['pass'])

    def test_missing_screen_or_wait_reason(self):
        for key, content in [('install-screen', SHOW.replace('30EC2B94', '30EC2B95')),
                             ('install-log', LAST + SHOW + ev.REFUSED),
                             ('install-log', WAIT + LAST.replace(KBD, 'other') + SHOW + ev.REFUSED)]:
            with self.subTest(key=key, content=content):
                record, logs = sample('xp', 'a')
                logs[key] = content
                self.assertFalse(ev.evaluate(record, logs)['pass'])

    def test_one_line_device(self):
        for device in (KBD, r'Key (USB\VID_0627&PID_0001\1)'):
            with self.subTest(device=device):
                record, logs = sample('xp', 'a')
                show = '%s %s\n' % (LABEL, device)
                self.assertLessEqual(len(show.rstrip()), 79)
                logs['install-screen'] = show
                logs['install-log'] = logs['install-log'].replace(LOG_SHOW, '[10:00:00.000] ' + show)
                result = ev.evaluate(record, logs)
                self.assertTrue(result['pass'], result['errors'])

    def test_device_does_not_match_across_unrelated_line(self):
        record, logs = sample('xp', 'a')
        logs['install-log'] = logs['install-log'].replace(
            LOG_SHOW, LOG_SHOW.replace('\n[', '\n[10:00:00.001] another message\n['))
        result = ev.evaluate(record, logs)
        self.assertIn('console and log do not name the same keyboard instance', result['errors'])

    def test_interrupted_flap(self):
        for events in (slice(15, None), slice(None, 15), slice(None, None, 2)):
            record, logs = sample('xp', 'a')
            record['flaps'] = record['flaps'][events]
            self.assertFalse(ev.evaluate(record, logs)['pass'])

    def test_cycles_after_marker_do_not_count(self):
        for leg in 'ab':
            # Enough transitions overall, but only 11 complete cycles during
            # the run and before the marker. Timing alone would pass.
            record, logs = sample('xp', leg)
            record['first_at'] = 53
            logs['install-log'] = logs['install-log'].replace('60000 ms', '45000 ms')
            result = ev.evaluate(record, logs)
            self.assertIn('fewer than 12 completed flap cycles during the measured run', result['errors'])

    def test_recovered_flap_can_cover_settle(self):
        record, logs = sample('xp', 'a')
        record['flaps'] = [[t if t < 20 else t + 1.5, op] for t, op in record['flaps']]
        record['first_at'] += 1.5
        record['flap_failures'] = 1
        result = ev.evaluate(record, logs)
        self.assertTrue(result['pass'], result['errors'])

    def test_98_flap_must_start_at_the_live_installer_marker(self):
        for shift in (-2, 3):
            with self.subTest(shift=shift):
                record, logs = sample('98se', 'a')
                record['flaps'] = [[t + shift, op] for t, op in record['flaps']]
                result = ev.evaluate(record, logs)
                self.assertIn('QMP cadence did not span the run through the first-settle marker',
                              result['errors'])

    def test_control_needs_first_settle(self):
        record, logs = sample('98se', 'c')
        logs['install-log'] = LAST + logs['install-log']
        self.assertFalse(ev.evaluate(record, logs)['pass'])

    def test_xp_pending_install_is_not_unsteady_even_with_flaps(self):
        record, logs = sample('xp', 'b')
        record.update(first=None, exit=4)
        logs['install-log'] = WAIT + PENDING
        result = ev.evaluate(record, logs)
        self.assertFalse(result['pass'])
        self.assertEqual(result['errors'], ['Windows still reported a pending install at first settle'])
        self.assertFalse(ev.pending_first(LAST + PENDING))

    def test_retry_only_for_pending_first_on_xp_flap(self):
        reading = rig.Reading.__new__(rig.Reading)
        reading.a = SimpleNamespace(guest='xp', leg='b')
        reading.first = None
        reading.all_lines = Mock(return_value=['E0 EXIT measured 4'])
        reading.logs = Mock(return_value={'install-log': WAIT + PENDING})
        self.assertTrue(reading.retry_pending())
        reading.a.leg = 'c'
        self.assertFalse(reading.retry_pending())
        reading.a.leg = 'b'
        reading.logs.return_value['install-log'] += LAST
        self.assertFalse(reading.retry_pending())

    def test_pending_retry_selects_only_the_second_attempt(self):
        reading = rig.Reading.__new__(rig.Reading)
        reading.boots = ['setup', 'prime']
        reading.retries = {}
        reading.flap, reading.run_at, reading.first_at, reading.first = object(), 8, None, None

        def boot(tag):
            reading.boots.append(tag)
            return True

        reading.boot = Mock(side_effect=boot)
        reading.all_lines = Mock(side_effect=[['E0 END', 'E0 EXIT measured 4'],
                                             ['E0 END', 'E0 EXIT measured 0']])
        reading.retry_pending = Mock(return_value=True)
        reading.save = Mock()
        reading.note = Mock()
        with tempfile.TemporaryDirectory() as folder:
            reading.dir = folder
            reading.measure()
            reading.save.assert_called_once_with(None, Path(folder) / 'first-measured')
            self.assertTrue((Path(folder) / 'first-measured').is_dir())
        self.assertEqual([call.args[0] for call in reading.boot.call_args_list],
                         ['measured', 'measured-retry'])
        self.assertEqual(reading.boots, ['setup', 'prime', 'measured-retry'])
        self.assertIsNone(reading.flap)
        self.assertEqual(reading.retries, {'pending_retry': {'first_folder': 'first-measured',
                                                            'first_exit': 4}})
        self.check_retry_record('xp', 'b', reading.retries, 'retried after pending install',
                                'first exit 4 in first-measured/')

    def check_retry_record(self, guest, leg, retries, description, details):
        record, logs = sample(guest, leg)
        with tempfile.TemporaryDirectory() as folder:
            folder = Path(folder)
            reading = rig.Reading(SimpleNamespace(guest=guest, leg=leg, layout=None,
                                                  work=folder, port=49000, qemu='unused',
                                                  base='base', package='package'))
            reading.dir = str(folder)
            reading.setup_completed = True
            reading.retries = retries
            reading.first, reading.run_at, reading.first_at = (
                record['first'], record['run_at'], record['first_at'])
            reading.flap = SimpleNamespace(events=record['flaps'], failures=0, error=None)
            reading.all_lines = Mock(return_value=['E0 EXIT prime 3', 'E0 EXIT bind 0',
                                                   'E0 EXIT measured 0', 'E0 END'])
            reading.logs = Mock(return_value=logs)
            with patch.object(rig.q, 'qemu_version', return_value='synthetic'):
                reading.save(None)
            stdout = StringIO()
            with redirect_stdout(stdout):
                self.assertEqual(ev.check(folder), 0, stdout.getvalue())
            for name in ('result.json', 'check.json'):
                saved = json.loads((folder / name).read_text(encoding='ascii'))
                for key, value in retries.items():
                    self.assertEqual(saved[key], value)
            self.assertIn(description, stdout.getvalue())
            self.assertIn(details, stdout.getvalue())

            reading.all_lines.return_value.remove('E0 END')
            with patch.object(rig.q, 'qemu_version', return_value='synthetic'):
                reading.save('retry failed')
            stdout = StringIO()
            with redirect_stdout(stdout):
                self.assertEqual(ev.check(folder), 1)
            self.assertIn('reading failed', stdout.getvalue())
            self.assertIn(description, stdout.getvalue())

    def test_bind_checks_hub_capture_after_controller_restart(self):
        reading = rig.Reading.__new__(rig.Reading)
        reading.dir = ''
        reading.boots = ['prime']
        reading.bind_restarted = True

        def boot(tag):
            reading.boots.append(tag)
            return True

        reading.boot = Mock(side_effect=boot)
        reading.all_lines = Mock(side_effect=[['E0 EXIT bind 0'],
                                             ['E0 EXIT bind 0', 'E0 LOG-END bind-hub']])
        reading.note = Mock()
        with patch.object(rig.q, 'serial_lines', return_value=['E0 POWEROFF']):
            reading.bind_controller()
        self.assertEqual([call.args[0] for call in reading.boot.call_args_list],
                         ['bind', 'bind-retry'])
        self.assertEqual(reading.boots, ['prime', 'bind-retry'])

    def test_guest_relay_checks_log_after_exit_and_reads_complete_lines(self):
        script = (rig.HERE / 'guest' / 'SFWATCH.VBS').read_text(encoding='ascii')
        self.assertLess(script.index('finished = ReadFile'), script.index('lines = Split'))
        self.assertLess(script.index('lines = Split'), script.index('If finished Then Exit Do'))
        self.assertIn('For i = 0 To UBound(lines) - 1', script)
        self.assertIn('WScript.Sleep 200', script)

    def test_98_flap_waits_for_installer_output(self):
        for leg, separate, starts in [('a', True, True), ('b', True, True),
                                      ('c', True, False), ('a', False, False)]:
            with self.subTest(leg=leg, separate=separate), tempfile.TemporaryDirectory() as folder:
                reading = rig.Reading(SimpleNamespace(guest='98se', leg=leg, layout=None,
                                                      work=folder, port=49000, qemu='unused',
                                                      base='base', package='package', timeout=1500))
                reading.dir = reading.medium = folder
                proc = Mock()
                proc.poll.return_value = None
                reading.start = Mock(return_value=proc)
                reading.wait_off = Mock(return_value=True)
                reading.shot = reading.copy_dirs_9x = Mock()
                reading.note = Mock()
                launch = ['E0 BOOT', 'E0 WANT flap', 'E0 LAUNCHED measured']
                run = launch + ['E0 RUN measured']
                end = run + ['E0 FIRST settled', 'E0 POWEROFF']
                flap = Mock(error=None)

                def serial():
                    yield launch
                    self.assertTrue(reading.launched)
                    self.assertIsNone(reading.run_at)
                    flap.start.assert_not_called()
                    if separate:
                        yield run
                        self.assertEqual(flap.start.called, starts)
                    yield end

                with patch.object(rig, 'Wizard98'), patch.object(rig, 'Flap', return_value=flap), \
                        patch.object(rig.time, 'sleep'), patch.object(rig.q, 'stop_qemu'), \
                        patch.object(rig.q, 'serial_lines', side_effect=serial()):
                    self.assertTrue(reading.boot('measured'))
                self.assertEqual(flap.start.called, starts)
                self.assertEqual(flap.done.set.called, starts)
                self.assertEqual(reading.first, 'settled')

    def test_98_timeout_identifies_launcher_progress(self):
        reading = rig.Reading.__new__(rig.Reading)
        reading.a = SimpleNamespace(guest='98se')
        reading.boot = Mock(return_value=False)
        reading.all_lines = Mock(return_value=['E0 EXIT warm 0'])
        for launched, run_at, detail in [
                (False, None, 'before the measured installer launched'),
                (True, None, 'before the measured installer wrote its log'),
                (True, 2, 'before evidence capture')]:
            with self.subTest(detail=detail):
                reading.launched, reading.run_at = launched, run_at
                with self.assertRaisesRegex(RuntimeError, detail):
                    reading.measure()

    @unittest.skipUnless(os.environ.get('SETTLE_TEST_E0CM'), 'set SETTLE_TEST_E0CM to the built helper')
    def test_native_relay_captures_exit_and_complete_first_marker(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            installer = root / 'fake installer.py'
            installer.write_text(
                'from pathlib import Path\n'
                'import sys\n'
                'Path(sys.argv[-1]).write_text(sys.argv[1].replace("|", "\\n"), encoding="ascii")\n'
                'print("installer output")\n'
                'raise SystemExit(4)\n', encoding='ascii')
            cases = [
                ('==== rdcuinst test ====\n[settle unsteady after 60000 ms]\n', 'unsteady'),
                ('==== rdcuinst test ====\n[settled after 3000 ms]\n', 'settled'),
                ('==== rdcuinst test ====\n[settled after 3000 ms]', None),
                ('==== rdcuinst test ====\n[01:02:03.004] [settled after 3000 ms\n', None),
                ('', None),
            ]
            for index, (log, outcome) in enumerate(cases):
                with self.subTest(log=log):
                    # The relay can read the log before the installer writes it.
                    stem = root / ('capture files %d' % index)
                    probe = subprocess.run([os.environ['SETTLE_TEST_E0CM'], 'settle-run', str(stem),
                                            sys.executable, '-B', str(installer),
                                            log.replace('\n', '|')],
                                           capture_output=True, text=True, timeout=10)
                    self.assertEqual(probe.returncode, 0, probe.stderr)
                    self.assertEqual(probe.stdout.splitlines(), ['E0 LAUNCHED measured']
                                     + (['E0 RUN measured'] if log else [])
                                     + (['E0 FIRST ' + outcome] if outcome else [])
                                     + ['E0 EXIT measured 4'])
                    self.assertEqual(stem.with_suffix('.TXT').read_text(encoding='ascii'),
                                     'installer output\n')

    def test_measured_relay_error_cannot_pass_or_retry(self):
        reading = rig.Reading.__new__(rig.Reading)
        reading.boot = Mock(return_value=True)
        reading.all_lines = Mock(return_value=['E0 RELAY FAILED', 'E0 END'])
        with self.assertRaisesRegex(RuntimeError, 'first-settle relay failed'):
            reading.measure()
        reading.boot.assert_called_once_with('measured')

    def test_measured_watcher_exception_is_kept_at_shutdown(self):
        with tempfile.TemporaryDirectory() as folder:
            reading = rig.Reading(SimpleNamespace(guest='xp', leg='b', layout=None,
                                                  work=folder, port=49000, qemu='unused',
                                                  base='base', package='package', timeout=900))
            reading.dir = reading.medium = folder
            reading.setup_completed = True
            proc = Mock()
            proc.poll.return_value = None
            reading.start = Mock(return_value=proc)
            reading.wait_off = Mock(return_value=True)
            reading.shot = Mock()
            reading.all_lines = Mock(return_value=['E0 EXIT prime 3', 'E0 EXIT measured 0', 'E0 END'])
            reading.logs = Mock(return_value={})
            watcher = Mock()
            watcher.look.side_effect = OSError('screen unavailable')
            expected = 'measured watcher: OSError: screen unavailable'
            with patch.object(rig.e0.screens, 'Watcher', return_value=watcher), \
                    patch.object(rig.time, 'monotonic', side_effect=[0, 6, 6, 7]), \
                    patch.object(rig.time, 'sleep'), patch.object(rig.q, 'stop_qemu'), \
                    patch.object(rig.q, 'serial_lines', side_effect=[['E0 BOOT'],
                                                                    ['E0 BOOT', 'E0 POWEROFF']]), \
                    patch.object(rig.q, 'qemu_version', return_value='synthetic'):
                reading.measure()
                reading.save(None)
            record = json.loads((Path(folder) / 'result.json').read_text(encoding='ascii'))
            self.assertEqual(record['measured_look_error'], expected)
            self.assertIsNone(record['error'])
            self.assertIn(expected, ev.evaluate(record, {})['evidence'])
            reading.start.assert_called_once_with('measured')

    def test_xp_control_keeps_later_installer_failure(self):
        record, logs = sample('xp', 'c')
        record['exit'] = 2
        logs['install-log'] += 'rdcuflpn: journal reuse: invalid record Selection; registry status 0\n'
        logs['install-log'] += 'rdcuflpn: failed.\n'
        result = ev.evaluate(record, logs)
        self.assertFalse(result['pass'])
        self.assertEqual(result['errors'], ['control did not finish successfully'])

    def test_98_needs_hub_then_hid(self):
        record, logs = sample('98se', 'a')
        for key, missing, error in [('bind-hub', r'PCI\VEN_1B36', 'root hub'),
                                    ('warm-hid', KBD, 'keyboard')]:
            with self.subTest(key=key):
                bad_logs = dict(logs, **{key: missing})
                result = ev.evaluate(record, bad_logs)
                self.assertFalse(result['pass'])
                self.assertTrue(any(error in message for message in result['errors']))

    def test_98_setup_failure_does_not_report_prime_failure(self):
        record, logs = sample('98se', 'c')
        record.update(setup_completed=False, prime_exit=None, error=rig.SETUP_OFF_ERROR)
        result = ev.evaluate(record, logs)
        self.assertFalse(result['pass'])
        self.assertEqual(result['errors'], [rig.SETUP_OFF_ERROR])

    def test_98_setup_shutdown_retries_with_separate_evidence(self):
        reading = rig.Reading.__new__(rig.Reading)
        reading.a = SimpleNamespace(guest='98se')
        reading.boots = []
        reading.retries = {}
        reading.new_disk = Mock()
        reading.note = Mock()
        with tempfile.TemporaryDirectory() as folder:
            reading.dir = folder
            reading.shots = str(Path(folder) / 'screens')
            with patch.object(rig.e0.Reading, 'setup_boot',
                              side_effect=[RuntimeError(rig.SETUP_OFF_ERROR), None]) as setup:
                reading.setup_boot()
            self.assertEqual(setup.call_count, 2)
            self.assertTrue((Path(folder) / 'setup-1' / 'screens').is_dir())
            self.assertTrue((Path(folder) / 'setup-2' / 'screens').is_dir())
            self.assertEqual(reading.dir, folder)
        reading.new_disk.assert_called_once_with('disk-setup-retry.qcow2')
        self.assertEqual(reading.retries, {'setup_retry': {'first_folder': 'setup-1',
                                                          'first_error': rig.SETUP_OFF_ERROR,
                                                          'retry_folder': 'setup-2'}})
        self.check_retry_record('98se', 'c', reading.retries, 'retried setup after shutdown timeout',
                                'setup-1/ to setup-2/')

    def test_98_controller_and_hid_wizards_choose_separate_sources(self):
        screens = rig.e0.screens
        screen = Mock()
        copy_dirs = [r'C:\RDCUSB']
        screen.digest.return_value = 'wizard'
        for tag, walk in [('bind', 'controller'), ('measured', 'hid')]:
            with self.subTest(tag=tag):
                watcher = rig.Wizard98(49000, 'qwerty', '', Mock(), tag, copy_dirs)
                if tag == 'measured':
                    watcher.walk = 'hid'  # armed by E0 WANT warm
                with patch.object(screens, 'dialog98', return_value='wizard'), \
                        patch.object(screens, 'titlebar'), \
                        patch.object(rig.rig98_plan, 'first_page', return_value='other'), \
                        patch.object(watcher, 'keep'), patch.object(rig.time, 'sleep'), \
                        patch.object(rig.q, 'send_text') as text, \
                        patch.object(rig.q, 'send_chord') as chord:
                    watcher.look9x(screen)
                    chord.assert_not_called()
                    watcher.look9x(screen)
                    self.assertIsNone(watcher.walk)
                    keys = [call.args[1] for call in chord.call_args_list]
                    if walk == 'controller':
                        text.assert_called_once_with(49000, r'C:\RDCUSB', 'qwerty')
                        self.assertIn('alt-t', keys)
                    else:
                        text.assert_not_called()
                        self.assertIn('alt-c', keys)

    def test_98_controller_copy_can_find_cd_before_poller_starts(self):
        package = r'C:\RDCUSB'
        watcher = rig.Wizard98(49000, 'qwerty', '', Mock(), 'bind', [package])
        self.assertEqual(watcher.copy_dirs, [package, r'E:\WIN98'])
        self.assertEqual(watcher.setup_media_dir, r'E:\WIN98')
        watcher.copy_typed = 2
        watcher.set_cd_drive('E')
        self.assertEqual(watcher.copy_typed, 2)
        watcher.set_cd_drive('F')
        self.assertEqual(watcher.copy_dirs, [package, r'F:\WIN98'])
        self.assertEqual(watcher.copy_typed, 1)

    def test_guest_command_variants(self):
        for guest, suffix in [('xp', 'CMD'), ('98se', 'BAT')]:
            for leg in 'abc':
                files = rig.scripts(guest, leg)
                self.assertIn('E0LEG.' + suffix, files)
                batch = files['E0LEG.' + suffix]
                self.assertIn('if not errorlevel 1 goto warmok', batch)
                self.assertIn('if errorlevel 1 echo E0 RELAY FAILED>COM1', batch)
                self.assertIn('if "%%XN%%"=="%s" goto warmfail' % ('x' * (5 if guest == 'xp' else 66)), batch)
                self.assertIn('goto warmfind', batch)
                self.assertIn(r'if exist %XC%:\SFMEAS.ON goto measured', batch)
                self.assertIn('echo E0 EXIT warm 1 >COM1', batch)
                if guest == '98se':
                    self.assertIn(r'%XC%:\E0CM.EXE find "' + rig.HUB +
                                  r'" >C:\E0\HUB.TXT', batch)
                    self.assertLess(batch.index('echo E0 EXIT bind 0 >COM1'),
                                    batch.index('echo E0 WANT warm>COM1'))
                    self.assertGreater(rig.BOOT_TIMEOUT['98se'], 900)
                    self.assertNotIn('SFRUN.BAT', files)
                    run, = [cmd for cmd in batch if 'settle-run' in cmd]
                    self.assertTrue(run.startswith(r'%XC%:\E0CM.EXE settle-run C:\E0\TEST '))
                    self.assertTrue(run.endswith('>COM1'))
                    self.assertLess(len(run.replace('%XC%', 'D')), 127)
                    self.assertLess(batch.index(r'call %XC%:\E0SEND.BAT warm-hid C:\E0\HID.TXT'),
                                    batch.index(run))
                    self.assertNotIn('echo E0 WANT flap>COM1', batch)
                    self.assertNotIn('echo E0 RUN measured>COM1', batch)
                else:
                    prime, = [cmd for cmd in batch if 'PRIME.LOG >' in cmd]
                    self.assertIn('/nodrv:rdcuflpn', prime)
                    self.assertLess(batch.index('echo E0 WANT warm>COM1'),
                                    batch.index('echo E0 RUN measured>COM1'))
                    self.assertIn(r'cscript //nologo %XC%:\SFWATCH.VBS %XC%:\SFRUN.CMD %XC%>COM1', batch)
                    self.assertIn(r'if exist C:\E0\TEST.RC del C:\E0\TEST.RC', batch)
                    run = '\n'.join(files['SFRUN.CMD'])
                    self.assertIn(r'echo E0 EXIT measured 4 >C:\E0\TEST.RC', run)
                self.assertEqual('/allowunsteady' in run, leg == 'b')
                self.assertEqual('/nostorage' in run, guest == '98se')
                self.assertEqual('/nodrv:rdcuflpn' in run, guest == 'xp')

    def test_journal_arguments_require_both_inputs_on_xp(self):
        prime = ['--prime-package', 'prime']
        floppy = ['--floppy', 'WFJREAD.IMG']
        for guest, extra in [('xp', prime), ('xp', floppy),
                             ('98se', ['--cdrom', 'win98.iso'] + prime + floppy)]:
            with self.subTest(guest=guest, extra=extra):
                argv = journal_argv(guest, 'work', 'pkg', 'E0CM.EXE') + extra
                error = StringIO()
                with patch.object(sys, 'argv', argv), patch.object(rig, 'Reading') as reading, \
                        redirect_stderr(error), self.assertRaises(SystemExit) as stopped:
                    rig.main()
                self.assertEqual(stopped.exception.code, 2)
                self.assertIn('--prime-package and --floppy must be supplied together for XP',
                              error.getvalue())
                reading.assert_not_called()

    def test_journal_swaps_packages_and_mounts_floppy(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            prime, package = root / 'prime', root / 'pkg'
            floppy, e0cm = root / 'WFJREAD.IMG', root / 'E0CM.EXE'
            floppy.touch()
            e0cm.touch()
            for source, payload in [(prime, b'earlier installer'), (package, b'measured installer')]:
                source.mkdir()
                (source / 'RDCUINST.EXE').write_bytes(payload)
            (prime / 'prime-only.txt').touch()

            work = root / 'work'
            argv = journal_argv('xp', work, package, e0cm)
            argv += ['--prime-package', str(prime), '--floppy', str(floppy)]

            def check_prime(reading, tag):
                self.assertEqual(tag, 'prime')
                self.assertEqual((Path(reading.medium) / 'PKG/RDCUINST.EXE').read_bytes(),
                                 b'earlier installer')
                return True

            def check_measured(reading):
                staged = Path(reading.medium) / 'PKG'
                self.assertEqual((staged / 'RDCUINST.EXE').read_bytes(), b'measured installer')
                self.assertFalse((staged / 'prime-only.txt').exists())
                for tag in ('setup', 'prime', 'measured'):
                    args = reading.qemu_args(tag)
                    drives = [value for flag, value in zip(args, args[1:]) if flag == '-drive']
                    self.assertIn('if=floppy,format=raw,readonly=on,file=' + str(floppy), drives)

            with patch.object(sys, 'argv', argv), \
                    patch.object(rig.q, 'image_format', return_value='qcow2'), \
                    patch.object(rig.q, 'new_overlay'), patch.object(rig.Reading, 'setup_boot'), \
                    patch.object(rig.Reading, 'boot', autospec=True, side_effect=check_prime) as boot, \
                    patch.object(rig.Reading, 'measure', autospec=True,
                                 side_effect=check_measured) as measure, \
                    patch.object(rig.Reading, 'all_lines',
                                 return_value=['E0 EXIT prime 0', 'E0 EXIT measured 0']), \
                    patch.object(rig.Reading, 'save') as save, patch.object(rig.Reading, 'logs'), \
                    patch.object(ev, 'check', return_value=0), \
                    patch.object(rig, 'journal_failures', return_value=[]):
                self.assertEqual(rig.main(), 0)
            boot.assert_called_once()
            measure.assert_called_once()
            save.assert_called_once_with(None)
            verdict = json.loads((work / 'xp/journal-check.json').read_text('ascii'))
            self.assertEqual(verdict, {'pass': True, 'failures': []})

    def test_journal_command_variants(self):
        for leg in 'abc':
            files = rig.scripts('xp', leg, journal=True)
            batch = files['E0LEG.CMD']
            prime, = [cmd for cmd in batch if 'PRIME.LOG >' in cmd]
            measured = '\n'.join(files['SFRUN.CMD'])
            for commands in (prime, measured):
                self.assertIn('/drv:rdcuflpn', commands)
                self.assertNotIn('/nodrv:rdcuflpn', commands)
            self.assertNotIn('/allowunsteady', prime)
            self.assertEqual('/allowunsteady' in measured, leg == 'b')
            journal = r'call A:\WFJREAD.CMD >C:\E0\WFJREG.TXT 2>&1'
            self.assertEqual(batch.count(journal), 2)
            for phase in ('prime', 'install'):
                send = rf'call %XC%:\E0SEND.BAT {phase}-journal C:\E0\WFJREG.TXT'
                self.assertEqual(batch[batch.index(send) - 1], journal)
            self.assertFalse(any('WFJREAD' in cmd for cmd in rig.scripts('xp', leg)['E0LEG.CMD']))

    def test_journal_verdicts(self):
        def selection(token, digest='a'):
            return ('    Selection    REG_SZ    2 C %08x %s C:\\RDCUSB\\CLASS\\rdcuflpn.inf\n'
                    % (token, digest * 64))

        unanchored = 'WFJ InstallDir absent\nWFJ Intent absent\n'
        anchored = ('    InstallDir    REG_SZ    C:\\RDCUSB\n'
                    'WFJ InstallDir present\nWFJ Intent absent\n')
        recovery = 'rdcuflpn: journal begin: recovered InstallDir for Selection:'
        prime = selection(1) + unanchored
        logs = {'prime-journal': prime, 'install-journal': prime}
        self.assertEqual(rig.journal_failures('a', logs), [])
        logs['install-journal'] = selection(2) + anchored
        self.assertTrue(rig.journal_failures('a', logs))
        self.assertTrue(rig.journal_failures('b', logs))
        logs['install-log'] = recovery
        for leg in 'bc':
            self.assertEqual(rig.journal_failures(leg, logs), [])
        for changed in (selection(1) + anchored, selection(2, 'b') + anchored,
                        selection(2) + anchored.replace('RDCUSB', 'OTHER'),
                        selection(2) + anchored.replace('Intent absent', 'Intent present')):
            self.assertTrue(rig.journal_failures('c', dict(logs, **{'install-journal': changed})))
        del logs['prime-journal']
        self.assertTrue(rig.journal_failures('c', logs))

    def test_exit_marker(self):
        self.assertEqual(rig.exit_code(['E0 EXIT measured 4'], 'measured'), 4)
        self.assertIsNone(rig.exit_code(['E0 EXIT measured 0', 'E0 EXIT measured 4'], 'measured'))
        self.assertIsNone(rig.exit_code(['E0 EXIT prime 3'], 'measured'))

    def test_qmp_cycle_and_stop(self):
        flap = rig.Flap(49000)

        def after_wait(_seconds):
            if flap.events[-1][1] == 'add':
                flap.done.set()

        with patch.object(rig.q, 'qmp', side_effect=[None, [], None]) as qmp, \
                patch.object(flap.done, 'wait', side_effect=after_wait):
            flap.run()
        self.assertIsNone(flap.error)
        self.assertEqual(flap.failures, 0)
        self.assertEqual([event[1] for event in flap.events], ['del', 'add'])
        self.assertEqual([call.args[1] for call in qmp.call_args_list],
                         ['device_del', 'qom-list', 'device_add'])
        self.assertEqual(qmp.call_args.args[2]['bus'], 'xh.0')

    def test_qmp_retries_delete_and_recovers_timed_out_add(self):
        flap = rig.Flap(49000)
        present = [{'name': rig.KBD['id']}]

        def after_wait(_seconds):
            if len(flap.events) == 2:
                flap.done.set()

        with patch.object(rig.q, 'qmp', side_effect=[TimeoutError(), present, None, [],
                                                   TimeoutError(), present]) as qmp, \
                patch.object(flap.done, 'wait', side_effect=after_wait):
            flap.run()
        self.assertIsNone(flap.error)
        self.assertEqual(flap.failures, 2)
        self.assertEqual([event[1] for event in flap.events], ['del', 'add'])
        self.assertEqual([call.args[1] for call in qmp.call_args_list],
                         ['device_del', 'qom-list', 'device_del', 'qom-list', 'device_add', 'qom-list'])

    def test_qmp_stops_after_consecutive_failures(self):
        flap = rig.Flap(49000)
        with patch.object(rig.q, 'qmp', side_effect=rig.q.QmpError('unavailable')) as qmp, \
                patch.object(flap.done, 'wait'):
            flap.run()
        self.assertEqual(qmp.call_count, rig.FLAP_ATTEMPTS)
        self.assertEqual(flap.failures, rig.FLAP_ATTEMPTS)
        self.assertIn('unavailable', flap.error)
        self.assertFalse(flap.events)


if __name__ == '__main__':
    unittest.main()
