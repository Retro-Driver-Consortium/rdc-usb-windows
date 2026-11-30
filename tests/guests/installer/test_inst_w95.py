"""The host self-test of inst_w95.py's real-mode batch files: every command
line of the disk's C:\\AUTOEXEC.BAT (c_autoexec, both forms) and of the
set-up floppy's AUTOEXEC.BAT (autoexec) keeps its arguments within the 127
characters a real-mode MS-DOS command line holds. No guest, no QEMU.
Python 3, standard library only.

  python test_inst_w95.py
"""

import os
import sys
import unittest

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


if __name__ == "__main__":
    unittest.main()
