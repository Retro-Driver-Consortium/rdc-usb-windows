"""Host-only checks for the serial console and live XDomain evidence."""
from contextlib import contextmanager, redirect_stdout
import io
import json
from pathlib import Path
import re
import socket
import tempfile
import threading
from types import SimpleNamespace
import unittest
from unittest.mock import Mock, patch

import far_linux as far
import live_pair as live
import near_leg as near
import run_xd
import xd_eval as judge

# X28.3v2 rediscover-v2 baseline capture, with property data omitted.
FIXTURES = Path(__file__).with_name('fixtures')
BASELINE_DEBUG = (FIXTURES / 'x28-baseline-debugcon.txt').read_text(encoding='ascii')
BASELINE_TRACE = (FIXTURES / 'x28-baseline-trace.txt').read_text(encoding='ascii')
REMOTE_UUID = 'df12f446-1093-33be-ffff-ffffffffffff'


@contextmanager
def serial_server(reply):
    errors = []
    with socket.socket() as listener:
        listener.bind(('127.0.0.1', 0))
        listener.listen()
        listener.settimeout(2)

        def serve():
            try:
                conn, _ = listener.accept()
                with conn:
                    conn.settimeout(2)
                    reply(conn)
            except Exception as exc:
                errors.append(exc)

        thread = threading.Thread(target=serve)
        thread.start()
        try:
            with far.connect(listener.getsockname()[1]) as conn:
                yield far.SerialShell(conn)
        finally:
            thread.join(3)
        if thread.is_alive():
            raise AssertionError('serial test server did not finish')
        if errors:
            raise errors[0]


def command_line(conn):
    with conn.makefile('rb', buffering=0) as stream:
        command = bytearray()
        while (byte := stream.read(1)) not in (b'\r', b''):
            command.extend(byte)
        return bytes(command)


class SerialTest(unittest.TestCase):
    def test_login_and_fragmented_prompt_with_status(self):
        def reply(conn):
            self.assertEqual(command_line(conn), b'')
            conn.sendall(b'Alpine\r\nlocalhost login: ')
            self.assertEqual(command_line(conn), b'root')
            conn.sendall(b'root\r\nlocalhost:~# ')
            setup = command_line(conn)
            self.assertIn(b'stty -echo', setup)
            token = re.search(rb'XD-[0-9a-f]+', setup)[0]
            conn.sendall(setup + b'\r\n' + token + b' 0\r\n')
            command = command_line(conn)
            self.assertIn(b'echo first; echo second', command)
            token = re.search(rb'XD-[0-9a-f]+', command)[0]
            for chunk in (b'first\r\nsecond\r\n', token[:7], token[7:] + b' 7\r\n'):
                conn.sendall(chunk)

        with serial_server(reply) as shell:
            shell.login(2)
            self.assertEqual(shell.run(['echo first', 'echo second'], 2), (7, 'first\nsecond\n'))

    def test_timeout_with_socket_still_open(self):
        def reply(conn):
            command_line(conn)
            conn.sendall(b'unfinished reply\r\n')
            conn.recv(1)

        with serial_server(reply) as shell:
            with self.assertRaises(TimeoutError):
                shell.run(['dmesg'], 0.1)


class LivePairTest(unittest.TestCase):
    def test_snapshot_reader_preserves_partial_record(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'debug.log'
            path.write_bytes(b'cm.ms=00002710\r\ncm.icm.xd.nopeer.ask=')
            text, offset = near.read_text(path)
            self.assertEqual(list(near.debug_records(text)), [(10000, 'cm.ms=00002710')])
            with path.open('ab') as stream:
                stream.write(b'00000001\r\n')
            self.assertEqual(near.read_text(path, offset)[0], 'cm.icm.xd.nopeer.ask=00000001\r\n')

    def test_malformed_guest_stamp_invalidates_previous_timestamp(self):
        lines = ('cm.ms=0000000a\ncm.start=00000001\n'
                 'cm.ms=b\ncm.xdp.connected=00000001\n'
                 'cm.ms=0000000c\ncm.net.up=00000001\n')
        records = list(near.debug_records(lines))
        self.assertEqual([stamp for stamp, _ in records], [10, 10, None, None, 12, 12])

    def test_readiness_reads_incrementally_and_does_not_repeat_unanswered_probe(self):
        a = SimpleNamespace(port=47390, layout='qwerty')
        pair = live.Pair(a, Path('unused'), Mock())
        xp = Mock()
        xp.poll.return_value = None
        steps = Mock()
        steps.read_text.side_effect = [('preamble\n', 9), ('cm.start=00000001\n', 27)]
        steps.probe.side_effect = TimeoutError
        with (patch.object(near, 'provision', steps.provision),
              patch.object(near, 'read_text', steps.read_text),
              patch.object(near, 'probe', steps.probe),
              patch.object(live.time, 'sleep')):
            with self.assertRaises(TimeoutError):
                pair.ready(xp)
        self.assertEqual([call[0] for call in steps.mock_calls],
                         ['provision', 'read_text', 'read_text', 'probe'])
        steps.provision.assert_called_once_with(xp, a.port + 3, pair.folder, a.layout)
        self.assertEqual([call.args[1] for call in steps.read_text.call_args_list], [0, 9])
        steps.probe.assert_called_once_with(a.port + 3, pair.folder, a.layout, 'ready')

    def test_ping_log_identifies_attempt_and_alpine_status(self):
        a = SimpleNamespace(port=47390, layout='qwerty')
        shell = Mock()
        shell.run.side_effect = [(2, 'no thunderbolt-net interface'),
                                 (0, 'interface renamed1\nsecond ping')]
        with (tempfile.TemporaryDirectory() as tmp,
              patch.object(near, 'probe', return_value=True) as probe,
              patch.object(live.time, 'sleep')):
            pair = live.Pair(a, Path(tmp), shell)
            self.assertTrue(pair.traffic(60))
            self.assertEqual((pair.folder / 'ping.log').read_text(),
                             'Attempt 1, Alpine status 2\nno thunderbolt-net interface\n'
                             'Attempt 2, Alpine status 0\ninterface renamed1\nsecond ping\n')
            probe.assert_called_once_with(a.port + 3, pair.folder, a.layout, 'ping')
        self.assertEqual(shell.run.call_count, 2)
        self.assertEqual(shell.run.call_args_list[0], shell.run.call_args_list[1])
        command = shell.run.call_args.args[0][0]
        self.assertTrue(command.startswith('( ifname=;'))
        self.assertIn('readlink "$path/device/driver"', command)
        self.assertIn('ping -I "$ifname"', command)
        self.assertNotIn('thunderbolt0', command)

    def test_module_failure_retains_stderr_and_inventory(self):
        shell = Mock()
        shell.run.side_effect = [(0, 'on\n'), (1, 'module not found\n'), (0, 'lo only\n')]
        with tempfile.TemporaryDirectory() as tmp:
            pair = live.Pair(SimpleNamespace(port=47390, layout='qwerty'), Path(tmp), shell)
            with self.assertRaisesRegex(RuntimeError, 'thunderbolt_net did not load'):
                pair.load_far_network()
            self.assertEqual((pair.folder / 'far-modprobe.log').read_text(),
                             'Alpine modprobe status 1\nmodule not found\n')
            self.assertEqual((pair.folder / 'far-startup.log').read_text(),
                             'Alpine inventory status 0\nlo only\n')

    def test_com_marker_treats_action_as_literal(self):
        with (patch.object(near, 'read_text', side_effect=[
                  ('', 0), ('XD readx 0\nXD read. 1\n', 22)]),
              patch.object(near, 'run_guest')):
            self.assertFalse(near.probe(47393, Path('unused'), 'qwerty', 'read.'))

    def test_cable_waits_for_near_readback(self):
        a = SimpleNamespace(port=47390, layout='qwerty')
        pair = live.Pair(a, Path('unused'), Mock())
        # Far changes immediately. Near still reads as plugged once.
        with (patch.object(near, 'qmp', side_effect=[None, False, True, False]) as qmp,
              patch.object(live.time, 'sleep') as pause):
            pair.cable(False)
        self.assertEqual([(call.args[0], call.args[1]) for call in qmp.call_args_list],
                         [(47391, 'qom-set'), (47391, 'qom-get'),
                          (47393, 'qom-get'), (47393, 'qom-get')])
        self.assertTrue(all(call.args[2]['path'] == '/machine/peripheral/xd0'
                            for call in qmp.call_args_list))
        pause.assert_called_once_with(0.25)

    def test_unplugged_trace_observation_requires_transition_and_detects_tx(self):
        a = SimpleNamespace(port=47390, layout='qwerty')
        port1_out = 'usb4_xd_ctl control packet out port 1 pdf 7 route 0x1: inject\n'
        cable_down = 'usb4_xd_link port 1 transport 1 open 1 cable 0 link up 0 bonded 0\n'
        for trace, expected in ((port1_out, None), (port1_out + cable_down, False),
                                (cable_down + port1_out, True)):
            with (self.subTest(trace=trace), tempfile.TemporaryDirectory() as tmp,
                  patch.object(live.time, 'sleep')):
                pair = live.Pair(a, Path(tmp), Mock())
                pair.trace_start = 0
                pair.property = Mock(return_value='ctl-out=13')
                pair.cable = Mock(side_effect=lambda plugged: None if plugged
                                  else pair.trace.write_text(trace))
                evidence = {}
                pair.replug('teardown', evidence)
                self.assertIs(evidence.get('down_control_tx'), expected)

    def test_leg_preserves_failure_when_later_ports_are_busy(self):
        with (patch.object(Path, 'is_file', return_value=True),
              patch.object(Path, 'is_dir', return_value=True),
              patch.object(near.q, 'port_free', side_effect=[True] * 4 + [False]),
              patch.object(live, 'run_case', return_value=2) as run,
              redirect_stdout(io.StringIO()) as output):
            path = Path('unused')
            a = SimpleNamespace(port=47390, out=path, qemu=path, bios=path, near_disk=path,
                                near_package=path, near_tool=path,
                                alpine_iso=path, alpine_kernel=path, alpine_initrd=path)
            self.assertEqual(live.run_leg(a, ('first', 'second'), Mock(), Mock(), {}, set()), 2)
        run.assert_called_once()
        self.assertIn('second: NOT READ (RIG) - pair ports are already in use', output.getvalue())

    def test_drop_stimulus_waits_for_and_brings_up_the_far_netdev(self):
        a = SimpleNamespace(port=47390, layout='qwerty')
        shell = Mock()
        shell.run.side_effect = [(2, 'no device'), (0, 'interface renamed1')]
        with tempfile.TemporaryDirectory() as tmp, patch.object(live.time, 'sleep') as pause:
            pair = live.Pair(a, Path(tmp), shell)
            pair.start_drop_stimulus()
            self.assertEqual((pair.folder / 'drop-stimulus.log').read_text(),
                             'Alpine status 0\ninterface renamed1')
        pause.assert_called_once_with(1)
        self.assertEqual(shell.run.call_count, 2)
        args = shell.run.call_args.args
        self.assertEqual(args, (['( ' + far.NETDEV_UP + ' )'], 10))
        self.assertIn('ip link set "$ifname" up', args[0][0])
        self.assertNotIn('ping ', args[0][0])

    def test_cold_uuid_arms_before_cont_and_plugs_only_after_ready(self):
        a = SimpleNamespace(port=47390, layout='qwerty')
        xp = Mock()
        xp.poll.return_value = None
        pair = live.Pair(a, Path('unused'), Mock())
        steps = Mock()
        pair.set_property = steps.set_property
        pair.ready = steps.ready
        pair.cable = steps.cable
        pair.property = Mock(return_value='rule0=1/1')
        pair.far_inventory = Mock()
        pair.dmesg = Mock(return_value='')
        rule = run_xd.RULES['uuid-cold']
        evidence = {}
        with (patch.object(near, 'qmp', steps.qmp),
              patch.object(live.time, 'sleep', steps.sleep),
              patch.object(near, 'probe', return_value=True),
              patch.object(near, 'read_text', return_value=('cm.stop=00000002\n', 0)),
              patch.object(near, 'run_guest'), patch.object(live, 'save')):
            pair.collect('uuid-cold', xp, {}, rule, False, evidence)
        self.assertEqual([call[0] for call in steps.mock_calls],
                         ['set_property', 'qmp', 'ready', 'cable', 'sleep'])
        steps.set_property.assert_called_once_with(47393, near.HOST, 'x-reply-faults', rule)
        steps.qmp.assert_called_once_with(47393, 'cont')
        steps.cable.assert_called_once_with(True)
        pair.property.assert_called_once_with(47393, near.HOST, 'x-reply-fault-state')
        self.assertEqual(evidence['fault_state'], 'rule0=1/1')
        self.assertTrue(evidence['window_complete'])
        self.assertNotIn('baseline', evidence)

    def test_missing_stop_record_leaves_observation_incomplete(self):
        a = SimpleNamespace(port=47390, layout='qwerty')
        xp = Mock()
        xp.poll.return_value = None
        pair = live.Pair(a, Path('unused'), Mock())
        pair.ready = Mock()
        pair.traffic = Mock(return_value=True)
        pair.dmesg = Mock(return_value='')
        pair.far_inventory = Mock()
        evidence = {}
        with (patch.object(near, 'qmp'), patch.object(near, 'probe', return_value=True),
              patch.object(near, 'read_text', return_value=('', 0)),
              patch.object(near, 'run_guest'), patch.object(live, 'save')):
            with self.assertRaisesRegex(RuntimeError, 'CM stop record missing'):
                pair.collect('login-id', xp, {}, None, False, evidence)
        self.assertNotIn('window_complete', evidence)

    def test_case_reports_artifact_errors_and_unexpected_verdicts(self):
        with tempfile.TemporaryDirectory() as tmp, redirect_stdout(io.StringIO()) as output:
            folder = Path(tmp)
            args = (Mock(), folder, 'teardown', Mock(), {}, None, True)
            self.assertEqual(live.run_case(*args), 3)
            with patch.object(live, 'collect_case', side_effect=OSError('disk full')):
                self.assertEqual(live.run_case(args[0], folder / 'new', *args[2:]), 3)
            with patch.object(live, 'collect_case', return_value=('unknown', '')):
                self.assertEqual(live.run_case(args[0], folder / 'next', *args[2:]), 3)
        self.assertIn('disk full', output.getvalue())
        self.assertIn('unexpected evaluator verdict', output.getvalue())

    def test_backward_generation_stops_before_arming_and_prints_baseline_detail(self):
        a = SimpleNamespace(port=47390, layout='qwerty', near_package=Path('unused'),
                            near_tool=Path('unused tool'))
        case = 'rediscover-v2'
        xp, alpine = Mock(), Mock()
        shell = Mock()
        shell.run.return_value = (0, '')
        xp.poll.return_value = None

        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp) / case

            def qmp(port, command, args=None):
                if command == 'cont':
                    (folder / 'debugcon.log').write_text(BASELINE_DEBUG)
                    (folder / 'near-trace.log').write_text(BASELINE_TRACE)
                elif command == 'qom-get':
                    return ''
                else:
                    self.fail('unexpected QMP command ' + command)

            with (patch.object(near, 'stage_medium'),
                  patch.object(far, 'start', return_value=alpine),
                  patch.object(far, 'SerialShell', return_value=shell),
                  patch.object(near, 'start', return_value=xp),
                  patch.object(near, 'wait_ready', return_value=MockSocket()),
                  patch.object(near, 'stop'),
                  patch.object(near, 'qmp', side_effect=qmp),
                  patch.object(live.Pair, 'ready'),
                  patch.object(live.Pair, 'traffic', return_value=False),
                  redirect_stdout(io.StringIO()) as output):
                result = live.run_case(a, folder, case, Mock(), {}, run_xd.RULES[case], True)
            self.assertEqual(result, 3)
            evidence_file = folder / 'evidence.json'
            evidence = json.loads(evidence_file.read_text())['evidence']
            baseline = evidence['baseline']
            self.assertFalse(evidence['armed'])
            self.assertEqual(baseline['driver_starts'], 3)
            self.assertEqual(baseline['driver_start_ms'], [313, 766, 4876])
            self.assertEqual(baseline['near_generations'], [
                {'remote_uuid': REMOTE_UUID, 'generation': generation}
                for generation in (0x5a5a009c, 0x5a5a008c, 0x5a5a008d, 0x5a5a008e, 0x5a5a008e)])
            line = output.getvalue().strip()
            self.assertIn('NOT READ (baseline) - backward generation 0x5a5a009c->0x5a5a008c, '
                          'driver starts 3, guest ms [313, 766, 4876]', line)
            self.assertEqual(line.count('0x5a5a008e@' + REMOTE_UUID), 2)
            self.assertEqual(len(line.splitlines()), 1)
            with (patch('sys.argv', ['xd_eval.py', str(evidence_file)]),
                  redirect_stdout(io.StringIO()) as offline):
                self.assertEqual(judge.main(), 3)
            self.assertEqual(line, case + ': ' + offline.getvalue().strip())

    def test_baseline_generations_are_compared_per_remote_uuid(self):
        first, second, third, fourth, fifth = BASELINE_TRACE.splitlines()
        other_peer = second.replace('46f412df', '00000001')
        ignored = [
            second.replace('CM->fabric', 'fabric->CM'),
            second.replace('00000004 44332211', '00000003 44332211'),
            second.replace('0ed738b6', '9e588f79'),
            second.replace('5a5a008c', '00000000') + ' 5a5a008c',
        ]
        trace = '\n'.join([first, other_peer, *ignored, fourth.replace('5a5a008e', '5a5a009d'),
                           fifth.replace('5a5a008e', '5a5a009d')])
        markers = judge.baseline_markers(near.debug_records('cm.start=00000001\n'), trace)
        self.assertEqual(markers['driver_start_ms'], [None])
        self.assertEqual([item['generation'] for item in markers['near_generations']],
                         [0x5a5a009c, 0x5a5a008c, 0x5a5a009d, 0x5a5a009d])
        self.assertIsNone(judge.backward_generation(markers))

        markers = judge.baseline_markers([], '\n'.join([first, other_peer, third]))
        self.assertEqual(judge.backward_generation(markers), (0x5a5a009c, 0x5a5a008d))

    def test_teardown_captures_baseline_phase_counters_and_dmesg(self):
        a = SimpleNamespace(port=47390, layout='qwerty', near_package=Path('unused'),
                            near_tool=Path('unused tool'))
        xp, alpine = Mock(), Mock()
        xp.poll.return_value = None
        shell = Mock()
        shell.run.side_effect = [(0, 'on'), (0, 'modprobe output'), (0, 'startup inventory'),
                                 (0, 'before replug'), (0, 'baseline inventory'),
                                 (0, 'phase inventory'), (0, 'after replug')]
        calls = []
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp) / 'teardown'
            debug = folder / 'debugcon.log'
            trace = folder / 'near-trace.log'
            properties = run_xd.firmware('teardown')
            properties['x-reply-faults'] = ''
            cable = True

            def qmp(port, command, args=None):
                nonlocal cable
                calls.append((port, command, args))
                if command == 'cont':
                    self.assertEqual(port, a.port + 3)
                    debug.write_text('cm.ms=00000010\ncm.start=00000001\ncm.net.up=00000001\n')
                    trace.write_text(judge.CONNECTED + '\n')
                elif command == 'qom-set':
                    self.assertEqual((port, args['path'], args['property']),
                                     (a.port + 1, '/machine/peripheral/xd0', 'plugged'))
                    cable = args['value']
                    with trace.open('a') as log:
                        if cable:
                            log.write('ICM mailbox command 0x10 data 0x00000001 ok 1\n'
                                      'ICM mailbox command 0x10 data 0x00000002 ok 1\n' +
                                      judge.CONNECTED + '\n')
                            with debug.open('a') as ring:
                                ring.write('cm.net.up=00000001\n')
                        else:
                            log.write('usb4_xd_link port 1 transport 1 open 1 cable 0 link up 0 bonded 0\n'
                                      + judge.DISCONNECTED + '\n')
                            with debug.open('a') as ring:
                                ring.write('cm.net.teardown.gone=00000001\n')
                elif command == 'qom-get':
                    path, name = args['path'], args['property']
                    if path == '/machine/peripheral/u4':
                        self.assertEqual(port, a.port + 3)
                        return properties[name]
                    self.assertEqual(path, '/machine/peripheral/xd0')
                    if name == 'plugged':
                        self.assertIn(port, (a.port + 1, a.port + 3))
                        return cable
                    self.assertEqual((port, name), (a.port + 3, 'stats'))
                    return 'ctl-in=42;ctl-out=13'
                else:
                    self.fail('unexpected QMP command ' + command)

            def shutdown(*args):
                with debug.open('a') as ring:
                    ring.write('cm.stop=00000001\nflush.dropped=00000000\nflush.truncated=00000000\n')
                with trace.open('a') as log:
                    log.write('shutdown chatter\n')

            def probe(port, path, layout, action, **kwargs):
                if action == 'stop':
                    shutdown()
                return True

            with (patch.object(near, 'stage_medium'),
                  patch.object(near, 'provision'),
                  patch.object(far, 'start', return_value=alpine),
                  patch.object(far, 'SerialShell', return_value=shell),
                  patch.object(near, 'start', return_value=xp),
                  patch.object(near, 'wait_ready', return_value=MockSocket()),
                  patch.object(near, 'stop') as stop,
                  patch.object(near, 'qmp', side_effect=qmp),
                  patch.object(near, 'probe', side_effect=probe),
                  patch.object(near, 'run_guest'),
                  patch.object(live.Pair, 'traffic', return_value=True),
                  patch.object(live.time, 'sleep'),
                  redirect_stdout(io.StringIO()) as output):
                result = live.run_case(a, folder, 'teardown', Mock(), run_xd.firmware('teardown'),
                                       None, True)
            self.assertEqual(result, 0)
            self.assertIn('baseline driver starts 1, guest ms [16], near generations []',
                          output.getvalue())
            evidence = json.loads((folder / 'evidence.json').read_text())['evidence']
            self.assertEqual(evidence['baseline']['driver_start_ms'], [16])
            self.assertEqual(evidence['down_ctl'], [13, 13])
            self.assertIs(evidence['down_control_tx'], False)
            self.assertTrue(evidence['window_complete'])
            self.assertEqual([call.args[0] for call in shell.run.call_args_list],
                             [[far.KEEP_AWAKE], ['modprobe -v thunderbolt_net'], far.INVENTORY,
                              ['dmesg -c'], far.INVENTORY, far.INVENTORY, ['dmesg -c']])
            self.assertIn('baseline inventory', (folder / 'baseline-far-net.log').read_text())
            self.assertIn('phase inventory', (folder / 'phase-far-net.log').read_text())
            self.assertEqual((folder / 'baseline-dmesg.log').read_text(), 'before replug')
            self.assertEqual((folder / 'dmesg.log').read_text(), 'after replug')
            self.assertNotIn('shutdown chatter', evidence['trace'])
            self.assertEqual([args['value'] for _, command, args in calls if command == 'qom-set'],
                             [False, True])
            self.assertEqual([call.args for call in stop.call_args_list], [(xp,), (alpine,)])


class MockSocket:
    def __enter__(self):
        return self

    def __exit__(self, *exc):
        pass


if __name__ == '__main__':
    unittest.main()
