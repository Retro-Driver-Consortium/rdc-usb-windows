"""The host self-test of inst_w95.py's batch files and boot loop. Every command
line of the disk's C:\\AUTOEXEC.BAT (c_autoexec, both forms) and of the
set-up floppy's AUTOEXEC.BAT (autoexec) keeps its arguments within the 127
characters a real-mode MS-DOS command line holds. No guest, no QEMU.
Python 3, standard library only.

  python test_inst_w95.py
"""

import os
import sys
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import Mock, patch

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import inst_w95 as I   # noqa: E402

DOS_TAIL = 127


def tails(text):
    """(line, length of its arguments) of each line of a batch file."""
    out = []
    for line in text.replace("\r\n", "\n").split("\n"):
        parts = line.split(" ", 1)
        out.append((line, len(parts[1]) if len(parts) > 1 else 0))
    return out


class Lengths(unittest.TestCase):
    def test_c_autoexec_lines_fit(self):
        for mode4 in (False, True):
            for line, n in tails(I.c_autoexec(mode4)):
                self.assertLessEqual(n, DOS_TAIL, line)

    def test_c_autoexec_exports_rdcusb_in_mode4(self):
        text = I.c_autoexec(True)
        self.assertIn(I.RDCUSB_KEY, text)
        self.assertNotIn(I.RDCUSB_KEY, I.c_autoexec(False))

    def test_c_autoexec_runs_regedit_from_the_windows_folder(self):
        lines = I.c_autoexec(True).replace("\r\n", "\n").split("\n")
        cd = lines.index("CD \\WINDOWS")
        back = lines.index("CD \\")
        regs = [i for i, l in enumerate(lines) if l.startswith("REGEDIT ")]
        self.assertTrue(regs)
        self.assertTrue(all(cd < i < back for i in regs))

    def test_autoexec_lines_fit(self):
        for line, n in tails(I.autoexec("m2", ["A", "B"])):
            self.assertLessEqual(n, DOS_TAIL, line)

    def test_tails_counts_the_arguments(self):
        self.assertEqual(tails("REGEDIT " + "x" * 128), [("REGEDIT " + "x" * 128, 128)])


class Legs(unittest.TestCase):
    def test_osr2_ohci_legs_use_the_r15_wizard_pattern(self):
        pattern = {key: I.LEGS["r15"][key] for key in ("base", "winwdm", "hc", "wizard")}
        self.assertEqual(pattern, {"base": "osr2", "winwdm": True, "hc": "ohci", "wizard": "ret"})
        self.assertEqual(I.LEGS["u1"], dict(
            pattern, starts=[["previnstall"], ["netfixture", "upgrade"], []]))
        self.assertEqual(I.LEGS["r16"], dict(
            pattern, starts=[["list", "install"], [], ["uninstall"], []]))
        self.assertEqual(I.LEGS["r16"]["starts"], I.LEGS["r7"]["starts"])

    def test_r16_runs_r7_checks_with_ohci_restart_evidence(self):
        with tempfile.TemporaryDirectory() as work, patch.object(I, "served", return_value=True) as served:
            r7, _, _ = I.checks("r7", work)
            served.assert_called_once_with("", None, None, "xhci")
            served.reset_mock()
            r16, _, _ = I.checks("r16", work)
            served.assert_called_once_with("", None, None, "ohci")
        self.assertEqual(r16, r7)
        self.assertIn(("/list exit 0", False), r16)
        self.assertIn(("uninstall exit 3", False), r16)


class Boot(unittest.TestCase):
    def boot(self, label, lines, power_off, answer=False):
        now = 0
        keys = []
        with tempfile.TemporaryDirectory() as work:
            serial = Path(work) / ("%s-serial.log" % label)

            def sleep(seconds):
                nonlocal now
                now += seconds
                if now in lines:
                    with serial.open("ab") as log:
                        log.write(lines[now] + b"\n")

            guest = Mock()
            guest.p.poll.side_effect = lambda: 0 if now >= power_off else None
            guest.q.key.side_effect = lambda key: keys.append((now, key))
            clock = SimpleNamespace(time=lambda: now, sleep=sleep)
            mark = b"##DONE##" if label == "setup" else b"RD START 1 end"
            with patch.object(I, "time", clock), patch.object(I.ww, "Guest", return_value=guest), \
                    patch.object(I.ww, "say"), patch.object(I, "answer_scandisk") as scandisk, \
                    patch.object(I, "answer_box") as box:
                state = I.boot(SimpleNamespace(qemu="qemu", port=1), work, label, [],
                               power_off + 3, lambda data: mark in data, shots=False, answer=answer)
            guest.quit.assert_called_once()
        return state, keys, scandisk.call_count, box.call_count

    def test_windows_sends_enter_every_15_seconds_after_end_until_power_off(self):
        self.assertEqual(self.boot("start1", {6: b"RD START 1 begin", 45: b"RD START 1 end"}, 90),
                         ("done", [(60, "ret"), (75, "ret")], 0, 0))

    def test_windows_never_sends_shutdown_enter_before_end(self):
        self.assertEqual(self.boot("start1", {6: b"RD START 1 begin"}, 90),
                         ("stopped", [], 0, 0))

    def test_setup_keeps_its_dos_prompt_timing_after_end(self):
        self.assertEqual(self.boot("setup", {21: b"##DONE##"}, 66),
                         ("done", [(30, "ret"), (45, "ret"), (60, "ret")], 0, 0))

    def test_scandisk_is_checked_before_go_bat_and_wizard_schedule_is_kept(self):
        self.assertEqual(self.boot("start1", {180: b"RD START 1 begin"}, 216, answer="ret"),
                         ("stopped", [], 1, 2))
        self.assertEqual(self.boot("start1", {}, 153), ("stopped", [], 1, 0))


if __name__ == "__main__":
    unittest.main()
