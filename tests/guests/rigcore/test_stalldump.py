"""Host tests for guest stall evidence with a stub monitor."""

from contextlib import contextmanager
import json
from pathlib import Path
from socketserver import StreamRequestHandler, TCPServer
import sys
import time
from tempfile import TemporaryDirectory
from threading import Event, Thread, current_thread
from types import SimpleNamespace
import unittest
from unittest.mock import ANY, Mock, call, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import run_e0
from rigcore import stalldump


REGISTERS = "EIP=00012345 ESP=00026000\n"


class StallDumpTests(unittest.TestCase):
    def setUp(self):
        self.logs = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.clock = self.enterContext(patch.object(stalldump.time, "monotonic", return_value=0))
        self.qmp = self.enterContext(patch.object(stalldump.q, "qmp", side_effect=self.save))

    def save(self, port, command, args, **kwargs):
        self.assertEqual((port, command, args["val"], args["size"]), (6200, "pmemsave", 0, 0x110000))
        Path(args["filename"]).write_bytes(b"M" * args["size"])
        return {}

    def test_late_memory_save_stays_out_of_evidence_until_exit_cleanup(self):
        pending = None

        def command(name, args):
            nonlocal pending
            pending = Path(args["filename"])
            self.clock.return_value = 5
            raise TimeoutError("save still in flight")

        with self.assertRaises(TimeoutError):
            stalldump.save_memory(command, self.logs / "b1-episode-1-lowmem.bin", 4)
        self.clock.return_value = 6
        pending.write_bytes(b"late")
        self.assertEqual(list(self.logs.glob("b1-episode-1-*")), [])
        self.clock.return_value = 7
        stalldump.clear_pending(self.logs, "b1")
        self.assertFalse(pending.exists())

    def test_queries_and_image_header(self):
        for magic, device in (("0x4d 0x5a", "1b36:000d"), ("0x4c 0x45", "1033:0194")):
            with self.subTest(magic=magic, device=device):
                replies = {
                    "x/2bx 0x00011000": f"00011000: {magic}",
                    "x/1024bx 0x00011000": "image bytes",
                    "info pci": (
                        f"Bus 0, device 4\nUSB controller {device}\nBAR0: 64 bit memory at 0xf000\n"
                        "Bus 0, device 5\nUSB controller 8086:293a\nBAR0: 32 bit memory at 0xe000"),
                    "xp /16wx 0xf020": "f020:" + " 0x0" * 12 + " 0x8043 0x1",
                    "xp /8gx 0x100008040": "100008040: 0x9000 0xa000",
                    "xp /8gx 0xa000": "a000: 0x12",
                    "xp /8wx 0xe000": "e000: 0x10",
                    "xp /8wx 0xf000": "f000: 0x20 0x0 0x0 0x0 0x0 0x0 0x400",
                }
                lowmem = self.logs / "b1-lowmem-2.bin"
                def monitor(port, command, **kwargs):
                    return replies.get(command, "")

                hmp = Mock(side_effect=monitor)
                stalldump.dump_code(6200, self.logs, "b1", REGISTERS, hmp=hmp, deadline=30, number=2)
                self.assertEqual(hmp.call_args_list, [
                    call(6200, command, timeout=15, transaction_timeout=30) for command in (
                        "x/64i 0x000122e5", "x/512bx 0x00012245",
                        "x/2bx 0x00012000", "x/2bx 0x00011000", "x/1024bx 0x00011000",
                        "x/256wx 0x00026000", "info pci", "xp /8wx 0xf000",
                        "xp /16wx 0xf020", "xp /8wx 0xf420", "xp /8gx 0x100008040",
                        "xp /8gx 0xa000", "xp /8wx 0xe000", "xp /8wx 0xe010",
                        "info mem", "info tlb")
                ])
                code = (self.logs / "b1-code-2.txt").read_text(encoding="ascii")
                self.assertIn(f"--- x/2bx 0x00011000\n00011000: {magic}", code)
                self.assertNotIn("--- x/2bx 0x00012000", code)
                self.assertIn("--- x/1024bx 0x00011000\nimage bytes", code)
                self.assertIn("DCBAA entry 0 (scratchpad array): 0x9000", code)
                self.assertEqual(lowmem.read_bytes(), b"M" * 0x110000)

    def test_segmented_registers_and_low_address_header_miss(self):
        registers = ("EIP=00000080 ESP=00000020\n"
                     "CS =0010 00002000 0000ffff 00009b00\n"
                     "SS =0020 00030000 0000ffff 00009300\n")
        hmp = Mock(return_value="")
        stalldump.dump_code(6200, self.logs, "b1", registers, hmp=hmp, deadline=30)
        commands = [request.args[1] for request in hmp.call_args_list]
        self.assertEqual(commands[:6], [
            "x/64i 0x00002020", "x/512bx 0x00001f80", "x/2bx 0x00002000",
            "x/2bx 0x00001000", "x/2bx 0x00000000", "x/256wx 0x00030020",
        ])
        self.assertFalse(any(command.startswith("x/2bx ") for command in commands[6:]))
        code = (self.logs / "b1-code.txt").read_text(encoding="ascii")
        self.assertIn("CS base: 0x00002000", code)
        self.assertIn("SS base: 0x00030000", code)
        self.assertIn("no header in 0x00000000-0x00002fff", code)

    def test_header_search_is_bounded(self):
        hmp = Mock(return_value="")
        stalldump.dump_code(6200, self.logs, "b1", "EIP=00080010", hmp=hmp, deadline=30)
        pages = [request.args[1] for request in hmp.call_args_list
                 if request.args[1].startswith("x/2bx ")]
        self.assertEqual(len(pages), 64)
        self.assertEqual(pages[-1], "x/2bx 0x00041000")
        code = (self.logs / "b1-code.txt").read_text(encoding="ascii")
        self.assertIn("no header in 0x00041000-0x00080fff", code)

    def test_stack_address_width(self):
        cases = (
            ("real", "00000010", "00000002", "00409300", "0x00030020"),
            ("virtual-8086", "00000011", "00020002", "00409300", "0x00030020"),
            ("protected 16-bit", "00000011", "00000002", "00009300", "0x00030020"),
            ("protected 32-bit", "00000011", "00000002", "00409300", "0x12370020"),
        )
        for mode, cr0, efl, flags, address in cases:
            with self.subTest(mode=mode):
                registers = (f"ESP=12340020\nEFL={efl} [-------] CPL=0 HLT=0\n"
                             f"SS =0020 00030000 0000ffff {flags} DPL=0 DS   [-WA]\n"
                             f"CR0={cr0} CR2=00000000 CR3=00000000 CR4=00000000\n")
                hmp = Mock(return_value="")
                stalldump.dump_code(6200, self.logs, "b1", registers, hmp=hmp, deadline=30)
                stack = [request.args[1] for request in hmp.call_args_list
                         if request.args[1].startswith("x/256wx ")]
                self.assertEqual(stack, [f"x/256wx {address}"])

    def test_first_unavailable_query_ends_capture(self):
        for unavailable in (run_e0.q.QmpError("monitor closed"), "unavailable: monitor closed"):
            with self.subTest(unavailable=unavailable):
                hmp = Mock(side_effect=["instructions", "bytes", unavailable])
                stalldump.dump_code(6200, self.logs, "b1", REGISTERS, hmp=hmp, deadline=30)
                self.assertEqual(hmp.call_count, 3)
                code = (self.logs / "b1-code.txt").read_text(encoding="ascii")
                self.assertIn("--- x/2bx 0x00012000\nunavailable:", code)
                self.assertNotIn("no header in", code)

    def test_deadline_stops_header_scan(self):
        elapsed = 0
        self.clock.side_effect = lambda: elapsed
        budgets = []

        def monitor(port, command, *, timeout, transaction_timeout):
            nonlocal elapsed
            budgets.append(transaction_timeout)
            elapsed += min(12, transaction_timeout)
            return ""

        stalldump.dump_code(6200, self.logs, "b1", REGISTERS, hmp=monitor, deadline=30)
        self.assertEqual(budgets, [30, 18, 6])
        self.assertEqual(elapsed, 30)
        self.qmp.assert_not_called()
        code = (self.logs / "b1-code.txt").read_text(encoding="ascii")
        self.assertIn("unavailable: TimeoutError", code)
        self.assertNotIn("no header in", code)

    def test_dump_rejects_failed_missing_and_short_saves(self):
        for reply, data in (({"error": {}}, b"M" * 0x110000), ({}, None), ({}, b"short")):
            with self.subTest(reply=reply, size=None if data is None else len(data)):
                lowmem = self.logs / "b1-lowmem.bin"
                lowmem.write_bytes(b"S" * 0x110000)

                def save(port, command, args, **kwargs):
                    self.assertFalse(lowmem.exists())
                    if data is not None:
                        Path(args["filename"]).write_bytes(data)
                    return reply

                self.qmp.side_effect = save
                stalldump.dump_code(6200, self.logs, "b1", "", hmp=Mock(return_value=""), deadline=30)
                self.assertFalse(lowmem.exists())
                self.assertEqual(list(self.logs.glob("*.part")), [])
                code = (self.logs / "b1-code.txt").read_text(encoding="ascii")
                self.assertIn("pmemsave failed", code)

    def test_low_memory_watch_keeps_changes_and_stops_at_cap(self):
        proc = Mock(**{"poll.return_value": None})
        elapsed = samples = 0
        self.clock.side_effect = lambda: elapsed

        def monitor(command, args, *, deadline, allow_error):
            nonlocal samples
            self.assertEqual((command, args["val"], args["size"]), ("pmemsave", 0, 0x2000))
            self.assertEqual(deadline, elapsed + 10)
            data = (samples // 2).to_bytes(2, "little") * 0x1000
            Path(args["filename"]).write_bytes(data)
            samples += 1
            return {}

        def wait(seconds):
            nonlocal elapsed
            self.assertEqual(seconds, 2)
            elapsed += seconds

        with (patch.object(stalldump.threading, "Thread") as thread,
              patch.object(stalldump.q, "qmp_session") as session):
            session.return_value.__enter__.return_value = monitor
            watch = stalldump.LowMemoryWatch(6203, proc, self.logs, "b1")
            with patch.object(watch.stop, "wait", side_effect=wait):
                watch.start()
                thread.return_value.start.assert_called_once_with()
                thread.call_args.kwargs["target"]()
            session.assert_called_once_with(6203, proc=proc, deadline=10)

        snapshots = sorted(self.logs.glob("b1-low-[0-9]*.bin"))
        self.assertEqual(samples, 799)
        self.assertEqual([path.read_bytes() for path in snapshots],
                         [index.to_bytes(2, "little") * 0x1000 for index in range(400)])
        self.assertEqual(snapshots[-1].name, "b1-low-400-01596.0s.bin")

    def test_sampler_rejects_bad_saves_and_discards_inflight_sample_on_stop(self):
        proc = Mock(**{"poll.return_value": None})
        entered, release = Event(), Event()
        scratch = self.logs / "b1-low-now.bin"
        scratch.write_bytes(b"S" * 0x2000)
        replies = iter((({"error": {}}, b"F" * 0x2000), ({}, b"short")))

        def monitor(command, args, **kwargs):
            self.assertFalse(scratch.exists())
            reply, data = next(replies, (None, b"M" * 0x2000))
            if reply is None:
                entered.set()
                if not release.wait(5):
                    raise TimeoutError("test did not release save")
            Path(args["filename"]).write_bytes(data)
            return {} if reply is None else reply

        @contextmanager
        def session(*args, **kwargs):
            yield monitor

        with patch.object(stalldump.q, "qmp_session", side_effect=session) as connect:
            watch = stalldump.LowMemoryWatch(6203, proc, self.logs, "b1")
            with patch.object(watch.stop, "wait", return_value=False):
                watch.start()
                try:
                    self.assertTrue(entered.wait(5))
                finally:
                    watch.stop.set()
                    release.set()
                    watch.join()
            self.assertFalse(watch.thread.is_alive())
            self.assertEqual(connect.call_count, 1)
        self.assertEqual(list(self.logs.glob("b1-low-*.bin")), [])

    def test_session_rejects_port_reused_during_connect(self):
        proc = Mock(**{"poll.side_effect": [None, 0]})
        with patch.object(stalldump.q.socket, "create_connection") as connect:
            with self.assertRaisesRegex(stalldump.q.QmpError, "process exited"):
                with stalldump.q.qmp_session(6203, proc=proc, deadline=10):
                    self.fail("replacement monitor admitted")
        connect.return_value.__enter__.return_value.sendall.assert_not_called()


class ReadingTests(unittest.TestCase):
    def setUp(self):
        work = self.enterContext(TemporaryDirectory())
        self.reading = run_e0.Reading(SimpleNamespace(
            guest="me", layout=None, work=work, port=6200, qemu="qemu.exe"))
        self.logs = Path(self.reading.dir)
        self.logs.mkdir()
        self.reading.note = Mock()
        self.reading.disk = "disk"
        self.reading.medium = "medium"
        self.proc = Mock(pid=22, returncode=None, **{"poll.return_value": None})
        self.enterContext(patch.object(run_e0.q, "port_free", return_value=True))
        self.enterContext(patch.object(run_e0.q, "start_qemu", return_value=self.proc))
        self.dump = self.enterContext(patch.object(stalldump, "dump_code"))
        self.hmp = self.enterContext(patch.object(run_e0.q, "hmp", return_value=REGISTERS))

    def test_boot_checks_and_launches_both_monitors(self):
        args = self.reading.qemu_args("b1")
        self.assertEqual([value for option, value in zip(args, args[1:]) if option == "-qmp"], [
            "tcp:127.0.0.1:6200,server=on,wait=off",
            "tcp:127.0.0.1:6204,server=on,wait=off",
        ])
        with patch.object(run_e0.q, "port_free", side_effect=lambda port: port != 6204) as free:
            with self.assertRaisesRegex(RuntimeError, "port 6204 is in use"):
                self.reading.start("b1")
        self.assertEqual(free.call_args_list, [call(6200), call(6201), call(6204)])
        run_e0.q.start_qemu.assert_not_called()

    def test_three_numbered_dumps_per_boot_and_only_while_running(self):
        self.reading.start("b1")
        for _ in range(4):
            self.reading.stall_dump("b1")
        self.assertEqual(self.dump.call_args_list, [
            call(6204, self.reading.dir, "b1", REGISTERS, deadline=ANY, number=number)
            for number in range(1, 4)
        ])
        self.assertEqual(sorted(path.name for path in self.logs.glob("b1-stall-regs-*")),
                         [f"b1-stall-regs-{number}.txt" for number in range(1, 4)])
        self.assertEqual((self.logs / "b1-stall-regs-3.txt").read_text(encoding="ascii"), REGISTERS)

        self.reading.start("b2")
        self.reading.stall_dump("b2")
        self.dump.assert_called_with(6204, self.reading.dir, "b2", REGISTERS, deadline=ANY, number=1)
        self.proc.poll.return_value = 0
        self.reading.stall_dump("b2")
        self.assertEqual(self.hmp.call_count, 4)
        self.assertFalse((self.logs / "b2-stall-regs-2.txt").exists())

    def test_qmp_error_is_logged_and_counts_toward_cap(self):
        self.reading.start("b1")
        self.hmp.side_effect = run_e0.q.QmpError("monitor closed")
        for _ in range(4):
            self.reading.stall_dump("b1")
        self.assertEqual(self.hmp.call_count, 3)
        self.dump.assert_not_called()
        self.reading.note.assert_called_with("b1: stall dump failed: monitor closed")

    def test_shutdown_reuses_registers(self):
        self.reading.start("b1")
        self.reading.shot = Mock()
        with patch.object(run_e0.time, "sleep"):
            self.reading.poweroff_regs(60)
            self.reading.poweroff_regs(300)
        self.assertEqual(self.hmp.call_count, 6)
        self.dump.assert_called_once_with(6204, self.reading.dir, "b1", REGISTERS, deadline=ANY, number=1)

    def test_leg_captures_quiet_stretches_and_deadlines(self):
        cases = (
            ({}, [1600]),
            ({800: b"E0 BOOT\n"}, [1400, 14400]),
            ({0: b"E0 BOOT\n", 800: b"partial"}, [600, 1400, 14400]),
            ({0: b"E0 BOOT\n", 800: b"partial", 1600: b" bytes", 2400: b" again"},
             [600, 1400, 2200]),
            ({0: b"E0 BOOT\n", 14200: b"partial"}, [600, 14400]),
        )
        for activity, expected in cases:
            with self.subTest(activity=activity):
                elapsed = 0
                capture_times = []
                serial = self.logs / "serial-b1.log"
                serial.write_bytes(activity.get(0, b""))
                self.reading.max_boots = 1
                self.reading.shot = Mock()
                watcher = Mock()

                def sleep(seconds):
                    nonlocal elapsed
                    elapsed += 200
                    if elapsed in activity:
                        with serial.open("ab") as stream:
                            stream.write(activity[elapsed])

                def thread(target, args, kwargs):
                    return Mock(start=lambda: target(*args, **kwargs), ident=1,
                                **{"is_alive.return_value": False})

                with (patch.object(run_e0.time, "time", side_effect=AssertionError("wall clock used")),
                      patch.object(run_e0.time, "monotonic", side_effect=lambda: elapsed),
                      patch.object(run_e0.time, "sleep", side_effect=sleep),
                      patch.object(run_e0.threading, "Thread", side_effect=thread),
                      patch.object(self.reading, "capture_stall_dump",
                                   side_effect=lambda *a, **kw: capture_times.append(elapsed)),
                      patch.object(run_e0.q, "stop_qemu")):
                    self.assertFalse(self.reading.leg(lambda mode: watcher))
                self.assertEqual(capture_times, expected)

    def test_quiet_worker_leaves_dialog_checks_running_and_closes_at_teardown(self):
        elapsed = 0
        entered, release, closed = Event(), Event(), Event()
        watcher = Mock()
        host = current_thread()
        self.reading.max_boots = 1
        self.reading.shot = Mock()

        @contextmanager
        def session(port, *, proc, deadline):
            self.assertEqual(port, 6204)
            self.assertIs(proc, self.proc)
            self.assertEqual(deadline, 605)
            self.assertIsNot(current_thread(), host)
            entered.set()
            try:
                if not release.wait(3):
                    raise AssertionError("dialog loop stopped")
                yield Mock(return_value=REGISTERS)
            finally:
                closed.set()

        def sleep(seconds):
            nonlocal elapsed
            if elapsed == 600:
                self.assertTrue(entered.wait(3))
            elapsed += 600 if elapsed == 0 else 10
            if elapsed == 620:
                self.proc.poll.return_value = 0

        with (patch.object(run_e0.time, "monotonic", side_effect=lambda: elapsed),
              patch.object(run_e0.time, "sleep", side_effect=sleep),
              patch.object(run_e0.q, "serial_lines", return_value=["E0 BOOT"]),
              patch.object(run_e0.q, "qmp_session", side_effect=session),
              patch.object(run_e0.q, "stop_qemu", side_effect=lambda *args: release.set())):
            self.assertFalse(self.reading.leg(lambda mode: watcher))
        self.assertGreaterEqual(watcher.look.call_count, 3)
        self.assertTrue(closed.is_set())

    def test_hal_shutdown_cutoff_and_exit_screenshot_budget(self):
        elapsed = 0
        self.reading.start("b1")
        self.reading.p = dict(self.reading.p, family="nt", watch="xp", host_poweroff=True)

        def sleep(seconds):
            nonlocal elapsed
            elapsed += seconds

        def blockstats(port, command, *, transaction_timeout, **kwargs):
            self.assertEqual(transaction_timeout, cutoff - elapsed)
            self.assertGreater(transaction_timeout, 0)
            if command == "quit":
                self.proc.poll.return_value = 0
                return {}
            return [{"device": "hd0", "stats": {"wr_operations": 1}}]

        self.reading.shot = Mock()
        with (patch.object(run_e0.time, "monotonic", side_effect=lambda: elapsed),
              patch.object(run_e0.time, "sleep", side_effect=sleep),
              patch.object(run_e0.q, "qmp", side_effect=blockstats) as monitor,
              patch.object(run_e0.q, "grab", return_value=Mock(**{"digest.return_value": 1})) as grab):
            cutoff = 50
            self.assertFalse(self.reading.wait_off(self.proc, seconds=50))
            monitor.assert_not_called()
            elapsed, cutoff = 0, 100
            self.assertTrue(self.reading.wait_off(self.proc, seconds=100))
            self.assertTrue(all(c.kwargs["deadline"] == cutoff for c in grab.call_args_list))
            self.reading.shot.assert_called_once_with("poweroff-1", deadline=cutoff)

        self.proc.poll.return_value = None
        self.reading.max_boots = 1
        self.reading.shot.reset_mock()
        with (patch.object(run_e0.time, "monotonic", side_effect=lambda: elapsed),
              patch.object(run_e0.q, "serial_lines", return_value=["E0 POWEROFF"]),
              patch.object(self.reading, "wait_off", side_effect=lambda proc: sleep(420)),
              patch.object(run_e0.q, "stop_qemu")):
            self.assertFalse(self.reading.leg(lambda mode: Mock()))
        self.reading.shot.assert_called_once_with("b1-end", deadline=elapsed + 30)

    def test_stress_limits_leave_time_for_scheduled_samples(self):
        self.reading.start("b1")
        self.reading.p = dict(self.reading.p, family="9x")
        for limit, expected in ((60, [(30, 60)]), (300, [(60, 60), (288, 300)])):
            with self.subTest(limit=limit):
                elapsed, samples = 0, []

                def sleep(seconds):
                    nonlocal elapsed
                    elapsed += seconds

                def sample(at, *, deadline):
                    samples.append((elapsed, at))
                    sleep(5)
                    self.assertLessEqual(elapsed, deadline)

                with (patch.object(run_e0.time, "monotonic", side_effect=lambda: elapsed),
                      patch.object(run_e0.time, "sleep", side_effect=sleep),
                      patch.object(self.reading, "poweroff_regs", side_effect=sample)):
                    self.assertFalse(self.reading.wait_off(self.proc, seconds=limit))
                self.assertEqual(samples, expected)
                self.assertEqual(elapsed, limit)


class CaptureMonitorTests(unittest.TestCase):
    def test_main_monitor_serves_screenshot_during_memory_save(self):
        saving, release = Event(), Event()

        class Monitor(StreamRequestHandler):
            timeout = 5

            def reply(self, message):
                self.wfile.write(json.dumps(message).encode("ascii") + b"\r\n")

            def handle(self):
                self.reply({"QMP": {}})
                for line in self.rfile:
                    request = json.loads(line)
                    command = request["execute"]
                    args = request.get("arguments", {})
                    result = {}
                    if command != "qmp_capabilities":
                        self.server.commands.append(args.get("command-line", command))
                    if command == "human-monitor-command":
                        result = REGISTERS if args["command-line"] == "info registers" else ""
                    elif command == "pmemsave":
                        saving.set()
                        if not release.wait(5):
                            return
                        Path(args["filename"]).write_bytes(b"M" * args["size"])
                    elif command == "screendump":
                        Path(args["filename"]).write_bytes(b"P6\n1 1\n255\n\x00\x00\x00")
                    self.reply({"return": result})

        @contextmanager
        def monitor():
            # Each listener handles one client at a time, including its greeting.
            with TCPServer(("127.0.0.1", 0), Monitor) as server:
                server.commands = []
                listener = Thread(target=server.serve_forever, kwargs={"poll_interval": 0.05})
                listener.start()
                try:
                    yield server
                finally:
                    server.shutdown()
                    listener.join()

        with TemporaryDirectory() as work, monitor() as main, monitor() as capture:
            reading = run_e0.Reading(SimpleNamespace(
                guest="me", layout=None, work=work, port=main.server_address[1], qemu="unused"))
            reading.capture_port = capture.server_address[1]
            Path(reading.shots).mkdir(parents=True)
            proc = SimpleNamespace(poll=lambda: None)
            worker = Thread(target=reading.capture_stall_dump, args=("b1", 1),
                            kwargs=dict(proc=proc, stop=Event(), deadline=time.monotonic() + 30))
            worker.start()
            try:
                self.assertTrue(saving.wait(3), "capture did not reach pmemsave")
                self.assertIsNotNone(reading.shot("during-capture", deadline=time.monotonic() + 2))
                self.assertTrue(worker.is_alive())
            finally:
                release.set()
                worker.join()
            self.assertEqual(main.commands, ["screendump"])
            self.assertEqual(capture.commands[0], "info registers")
            self.assertIn("info pci", capture.commands)
            self.assertEqual(capture.commands[-3:], ["pmemsave", "info mem", "info tlb"])
            self.assertEqual((Path(reading.dir) / "b1-lowmem-1.bin").stat().st_size, 0x110000)


if __name__ == "__main__":
    unittest.main()
