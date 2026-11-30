"""Host checks for the PCI hotplug rig. No QEMU or guest required."""

import json
from pathlib import Path
import re
from types import SimpleNamespace
import sys
import unittest
from unittest.mock import Mock, call, patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
import run_pcihp as rig


class Tests(unittest.TestCase):
    def reading(self):
        return rig.Reading(SimpleNamespace(work=Path('run'), port=55555, layout='dvorak'))

    def test_only_install_cold_plugs_controller(self):
        install = rig.qemu_args(Path('run'), 55555, 'install')
        hotplug = rig.qemu_args(Path('run'), 55555, 'hotplug')
        self.assertEqual(install[:-2], [arg.replace('serial-hotplug', 'serial-install')
                                        for arg in hotplug])
        self.assertEqual(install[-2], '-device')
        self.assertIn('id=hcx,bus=hpport,addr=0x0', install[-1])
        self.assertIn('tcp:127.0.0.1:55555,server=on,wait=off', hotplug)
        self.assertIn('ICH9-LPC.acpi-pci-hotplug-with-bridge-support=on', hotplug)
        self.assertIn('piix3-ide,id=pide,addr=0x1e.0', hotplug)
        self.assertIn('if=none,id=hd,format=qcow2,file=' + str(Path('run/guest.qcow2')), hotplug)
        self.assertIn('if=none,id=md,format=raw,snapshot=on,file=fat:16:' +
                      str(Path('run/medium')), hotplug)
        self.assertIn('ide-hd,drive=hd,bus=pide.0,unit=0,bootindex=0', hotplug)
        self.assertIn('ide-hd,drive=md,bus=pide.0,unit=1', hotplug)
        self.assertIn('display', rig.KEYBOARD)
        self.assertEqual(rig.KEYBOARD['bus'], 'hcx.0')

    def test_medium_command_searches_guest_drive_letters(self):
        for mode in ('install', 'read'):
            self.assertEqual(rig.medium_command(mode),
                             r'cmd /c for %d in (d e f g) do @if exist %d:\PCIHP.CMD '
                             r'call %d:\PCIHP.CMD ' + mode)

    def test_state_markers_match_probe_format(self):
        source = (rig.HERE / 'guest' / 'pcihp.c').read_text(encoding='ascii')
        match = re.search(r'printf\("(PCIHP STATE [^"]+)\\n",', source)
        self.assertIsNotNone(match)
        self.assertEqual(match[1] % (0, 0, 0, 0, 0), rig.EMPTY)
        self.assertEqual(match[1] % (1, 1, 1, 1, 1), rig.STARTED)

    def test_cli_defaults_to_a_240_second_boot_wait(self):
        argv = ['run_pcihp.py', '--base', 'base.qcow2', '--package', 'pkg',
                '--probe', 'PCIPROBE.EXE', '--work', 'run', '--qemu', 'qemu.exe',
                '--port', '48970', '--preflight']
        with patch.object(sys, 'argv', argv), patch.object(rig, 'preflight') as preflight:
            self.assertEqual(rig.main(), 0)
        self.assertEqual(preflight.call_args.args[0].boot_wait, 240)

    def test_pnputil_marker_redirects_before_the_exit_code(self):
        batch = (rig.HERE / 'guest' / 'PCIHP.CMD').read_text(encoding='ascii')
        self.assertIn('>COM1 echo PCIHP PNPUTIL %RC%', batch.splitlines())

    @patch.object(rig.q.socket, 'create_connection')
    @patch.object(rig.q, 'read_ppm')
    @patch.object(rig.q, 'write_png')
    @patch.object(rig.time, 'sleep')
    def test_desktop_serializes_screendumps_and_keeps_a_png(self, sleep, write_png,
                                                          read_ppm, connect):
        r = self.reading()
        r.a.boot_wait, r.a.boot_max = 0, 900
        r.serial = Path('serial-install.log')
        r.wait = Mock(side_effect=lambda why, limit, condition: self.assertTrue(condition()))
        screen = rig.q.Screen(1, 1, b'\x00\x00\x00')
        read_ppm.return_value = screen
        stream = connect.return_value.makefile.return_value
        stream.readline.side_effect = [b'{"QMP": {}}', b'{"return": {}}', b'{"return": {}}'] * 3

        r.desktop()

        self.assertEqual(r.wait.call_args.args[:2], ('a settled Windows screen', 900))
        sleep.assert_called_once_with(8)
        commands = [json.loads(args[0]) for args, _ in stream.write.call_args_list]
        dump = {'execute': 'screendump', 'arguments': {'filename': str(r.work / 'screen.ppm')}}
        self.assertEqual(commands, [{'execute': 'qmp_capabilities'}, dump] * 3)
        write_png.assert_called_once_with(str(r.shots / 'desktop-serial-install.png'), screen)

    @patch.object(rig.q, 'send_chord')
    def test_read_command_retries_until_acknowledgement_or_deadline(self, chord):
        for ack_at in (180, None):
            with self.subTest(ack_at=ack_at):
                now = 0
                attempts = []

                def tick(seconds):
                    nonlocal now
                    now += seconds

                r = self.reading()
                r.proc = Mock()
                r.proc.poll.return_value = None
                r.lines = lambda: ['PCIHP READY'] if now == ack_at else []
                r.run_box = Mock(side_effect=lambda text: attempts.append(now))
                r.note = Mock()
                chord.reset_mock()

                with patch.object(rig.time, 'monotonic', lambda: now), \
                     patch.object(rig.time, 'sleep', tick):
                    if ack_at is None:
                        with self.assertRaisesRegex(RuntimeError, 'timed out waiting for PCIHP READY'):
                            r.launch_guest('read', 'PCIHP READY')
                    else:
                        r.launch_guest('read', 'PCIHP READY')

                self.assertEqual(now, 200 if ack_at is None else ack_at)
                self.assertEqual(attempts, [0, 56, 112, 168])
                self.assertEqual(r.run_box.call_args_list, [call(rig.medium_command('read'))] * 4)
                self.assertEqual(chord.call_args_list, [call(r.port, 'esc', r.a.layout)] * 4)

    @patch.object(rig.screens, 'Watcher')
    def test_install_stops_on_pnputil_refusal(self, watcher):
        r = self.reading()
        r.boot, r.desktop, r.launch_guest, r.wait_off = Mock(), Mock(), Mock(), Mock()
        r.lines = Mock(side_effect=[['PCIHP INSTALLING'],
                                    ['PCIHP INSTALLING', 'PCIHP PNPUTIL 5']])

        def poll(why, limit, condition):
            self.assertFalse(condition())
            condition()

        r.wait = Mock(side_effect=poll)
        with self.assertRaisesRegex(RuntimeError, 'PCIHP PNPUTIL 5'):
            r.install()
        r.boot.assert_called_once_with('install')
        r.desktop.assert_called_once_with()
        r.launch_guest.assert_called_once_with('install', 'PCIHP INSTALLING', elevated=True)
        watcher.return_value.look.assert_called_once_with()
        r.wait_off.assert_not_called()

    @patch.object(rig.Path, 'mkdir')
    @patch.object(rig.Path, 'write_text')
    def test_run_verifies_cold_image_and_shuts_down_after_two_cycles(self, write, _mkdir):
        r = self.reading()
        steps = Mock()
        for method in ('install', 'boot', 'desktop', 'launch_guest', 'marker', 'done',
                       'cycle', 'run_box', 'wait_off'):
            setattr(r, method, getattr(steps, method))
        r.pci_present = Mock(return_value=False)
        self.assertEqual(r.run(), 0)
        self.assertEqual(steps.mock_calls, [
            call.install(), call.boot('hotplug'), call.desktop(),
            call.launch_guest('read', 'PCIHP READY'),
            call.marker('PCIHP IMAGE VERIFIED', limit=10),
            call.done('Installed driver bytes match the package after cold boot'),
            call.marker(rig.EMPTY),
            call.done('Windows booted without the controller, its root hub or driver image'),
            call.cycle(1), call.cycle(2),
            call.run_box(r'cmd /c type nul >"%TEMP%\PCIHP.OFF"'),
            call.marker('PCIHP POWEROFF', limit=45), call.wait_off(),
            call.done('Windows shut down')])
        self.assertIn('"passed": true', write.call_args.args[0])

    def test_nested_pci_tree_and_empty_bridge(self):
        tree = [{'devices': [{'qdev_id': 'hpport', 'pci_bridge': {
            'devices': [{'qdev_id': 'hcx'}]}}]}]
        self.assertTrue(rig.pci_has_device(tree, 'hcx'))
        tree[0]['devices'][0]['pci_bridge'] = {'bus': {'number': 1}}
        self.assertFalse(rig.pci_has_device(tree, 'hcx'))

    @patch.object(rig.time, 'sleep')
    @patch.object(rig.secrets, 'token_hex', return_value='abcdef012345')
    @patch.object(rig.q, 'qmp')
    def test_cycle_uses_fresh_guest_evidence_and_removes_controller(self, qmp, *_):
        r = self.reading()
        r.lines = Mock(side_effect=[['old'], ['old', rig.STARTED],
                                    ['old'], ['old', rig.STARTED, 'PCIHP KEY abcdef012345'],
                                    ['old', rig.STARTED, 'PCIHP KEY abcdef012345']])
        r.wait = Mock()
        r.marker = Mock()
        r.run_box = Mock()
        r.done = Mock()
        r.cycle(2)
        self.assertEqual(qmp.call_args_list, [
            call(r.port, 'device_add', rig.XHCI), call(r.port, 'device_add', rig.KEYBOARD),
            call(r.port, 'device_del', {'id': 'hcx'})])
        self.assertEqual(r.marker.call_args_list, [
            call(rig.STARTED, 1), call('PCIHP KEY abcdef012345', 2, limit=30),
            call(rig.EMPTY, 3)])
        self.assertEqual(r.run_box.call_count, 1)
        self.assertTrue(r.run_box.call_args.kwargs['usb'])

    @patch.object(rig.q, 'qmp', side_effect=rig.q.QmpError('device_add refused'))
    def test_failed_add_stops_cycle(self, qmp):
        r = self.reading()
        r.lines = Mock(return_value=[])
        with self.assertRaisesRegex(rig.q.QmpError, 'device_add refused'):
            r.cycle(1)
        qmp.assert_called_once_with(r.port, 'device_add', rig.XHCI)

    def test_marker_cannot_pass_from_prior_cycle_or_with_image_still_loaded(self):
        r = self.reading()
        r.lines = Mock(return_value=[rig.EMPTY, 'PCIHP STATE 0 0 0 0 1'])
        with patch.object(r, 'wait') as wait:
            r.marker(rig.EMPTY, 1)
            check = wait.call_args.args[2]
            self.assertFalse(check())
            r.lines.return_value.append(rig.EMPTY)
            self.assertTrue(check())

    @patch.object(rig.q, 'console_chord')
    @patch.object(rig.q, 'console_text')
    @patch.object(rig.q, 'send_chord')
    @patch.object(rig.q, 'send_text')
    @patch.object(rig.time, 'sleep')
    def test_usb_keys_never_go_via_ps2(self, _sleep, send_text, send_chord,
                                      console_text, console_chord):
        r = self.reading()
        r.run_box('token', usb=True)
        console_text.assert_called_once_with(r.port, 'hpvga', 'token', 'dvorak')
        self.assertEqual(console_chord.call_count, 3)
        send_chord.assert_not_called()
        send_text.assert_not_called()


if __name__ == '__main__':
    unittest.main()
