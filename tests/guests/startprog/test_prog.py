"""Host self-test of run_prog.py (no QEMU, no guest).

  python test_prog.py

Exit 0 when every check passes, 1 otherwise. Python 3, standard library only.
Each altered copy of a made-up report is a case the checks must fail.
"""

import os
import struct
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_prog as R   # noqa: E402

LOADER_NT = ("RDCUMSG 1 d:\\SETUP.EXE\r\nCREATE ok\r\nDIALOG #32770 SETUP.EXE - Unable to Locate DLL\r\n"
             "  TEXT The dynamic link library USBD.SYS could not be found in the specified path D:\\;C:\\.\r\n"
             "  BUTTON OK\r\nEXIT C0000135\r\nEND\r\n")
BAD_FORMAT = "RDCUMSG 1 d:\\SETUP.EXE\r\nCREATE failed 193\r\nEND\r\n"
WWDM = ("RDCUMSG 1 d:\\RDCUINST.EXE\r\nCREATE ok\r\nDIALOG #32770 Setup\r\n"
        "  TEXT This Windows needs rdc-winwdm, installed first, and it was not found: the key is not in the registry.\r\n"
        "  BUTTON OK\r\nEXIT 00000001\r\nEND\r\n")
CONSOLE = "RDCUMSG 1 d:\\RDCUINST.EXE /list\r\nCREATE ok\r\nEXIT 00000001\r\nEND\r\n"


def failed(res):
    return [n for n, v, _ in res if v == R.FAIL]


class Report(unittest.TestCase):
    def test_parse(self):
        r = R.parse_report(LOADER_NT)
        self.assertEqual(r["created"], True)
        self.assertEqual(r["exit"], 0xC0000135)
        self.assertEqual(len(r["dialogs"]), 1)
        self.assertEqual(r["dialogs"][0]["buttons"], ["OK"])
        self.assertIn("USBD.SYS", r["dialogs"][0]["texts"][0])
        self.assertTrue(r["ended"])
        b = R.parse_report(BAD_FORMAT)
        self.assertEqual((b["created"], b["error"], b["exit"]), (False, 193, None))

    def test_too_many_windows_is_no_reading(self):
        r = R.prog_checks("A.EXE", "RDCUMSG 1 x\r\nTOO MANY WINDOWS\r\nEND\r\n", "", "none")
        self.assertTrue(any(v == R.FAIL and "every window" in w for w, v, d in r))

    def test_helper_imports(self):
        img = fake_pe([("KERNEL32.dll", ["Sleep", "ExitProcess"]), ("USER32.dll", ["wsprintfA"])])
        self.assertEqual(R.helper_imports(img),
                         {"KERNEL32.DLL": {"Sleep", "ExitProcess"}, "USER32.DLL": {"wsprintfA"}})
        with tempfile.TemporaryDirectory() as d:
            ok = os.path.join(d, "ok.exe")
            with open(ok, "wb") as f:
                f.write(img)
            R.check_helper(ok)
            bad = os.path.join(d, "bad.exe")
            with open(bad, "wb") as f:
                f.write(fake_pe([("KERNEL32.dll", ["Sleep", "GetShortPathNameA"])]))
            with self.assertRaises(SystemExit):
                R.check_helper(bad)

    def test_timeout_and_cut(self):
        r = R.parse_report("RDCUMSG 1 x\r\nCREATE ok\r\nTIMEOUT\r\nEND\r\n")
        self.assertTrue(r["timeout"] and r["ended"])
        self.assertFalse(R.parse_report("RDCUMSG 1 x\r\nCREATE ok\r\n")["ended"])


class Checks(unittest.TestCase):
    def test_none_keeps_every_outcome(self):
        for rep, out in ((LOADER_NT, None), (BAD_FORMAT, None), (WWDM, None), (CONSOLE, "usage: rdcuinst\r\n"),
                         ("RDCUMSG 1 x\r\nCREATE ok\r\nTIMEOUT\r\nEND\r\n", None)):
            res = R.prog_checks("P.EXE", rep, out, "none")
            self.assertEqual(failed(res), [], rep)

    def test_none_says_which_it_was(self):
        names = [n for n, _, _ in R.prog_checks("P.EXE", LOADER_NT, None, "none")]
        self.assertTrue(any("refused or did not load" in n for n in names))
        names = [n for n, _, _ in R.prog_checks("P.EXE", WWDM, None, "none")]
        self.assertTrue(any(n.endswith("loaded") for n in names))

    def test_winwdm_passes(self):
        self.assertEqual(failed(R.prog_checks("RDCUINST.EXE", WWDM, None, "winwdm")), [])
        out = R.prog_checks("RDCUINST.EXE", CONSOLE, "This Windows needs rdc-winwdm, installed first.\r\n", "winwdm")
        self.assertEqual(failed(out), [])

    # --- altered copies: each must fail

    def test_altered_no_report(self):
        self.assertTrue(failed(R.prog_checks("P.EXE", None, None, "none")))

    def test_altered_report_cut(self):
        self.assertTrue(failed(R.prog_checks("P.EXE", LOADER_NT.replace("END\r\n", ""), None, "none")))

    def test_altered_nothing_said(self):
        self.assertTrue(failed(R.prog_checks("P.EXE", "RDCUMSG 1 x\r\nCREATE ok\r\nEND\r\n", None, "none")))

    def test_altered_winwdm_loader_refusal(self):
        self.assertTrue(failed(R.prog_checks("SETUP.EXE", LOADER_NT, None, "winwdm")))
        self.assertTrue(failed(R.prog_checks("SETUP.EXE", BAD_FORMAT, None, "winwdm")))

    def test_altered_winwdm_other_message(self):
        other = WWDM.replace("This Windows needs rdc-winwdm", "This is not Windows 98 SE or ME")
        self.assertTrue(failed(R.prog_checks("SETUP.EXE", other, None, "winwdm")))

    def test_altered_winwdm_failing_exit(self):
        bad = WWDM.replace("EXIT 00000001", "EXIT C0000005")
        self.assertTrue(failed(R.prog_checks("SETUP.EXE", bad, None, "winwdm")))


class Media(unittest.TestCase):
    def test_run_files(self):
        c = R.nt_run_cmd(["SETUP.EXE", "RDCUINST.EXE"], 60, 4)
        self.assertIn("a:\\rdcumsg.exe a:\\r1.txt 60:4 d:\\SETUP.EXE > a:\\o1.txt", c)
        self.assertIn("a:\\r2.txt", c)
        self.assertTrue(c.rstrip().endswith("echo DONE > a:\\done.txt"))
        self.assertIn("\"RdcuProg\"=\"A:\\\\RUN.BAT\"", R.W95_SETUP_REG)

    def test_stage_refuses_a_missing_program(self):
        with tempfile.TemporaryDirectory() as d:
            with self.assertRaises(SystemExit):
                R.stage_progs(d, ["NOPE.EXE"], d)

    def test_stage_refuses_a_run_folder_inside_the_package(self):
        with tempfile.TemporaryDirectory() as d:
            with open(os.path.join(d, "SETUP.EXE"), "wb") as f:
                f.write(b"MZ")
            run = os.path.join(d, "run")
            os.makedirs(run)
            with self.assertRaises(SystemExit):
                R.stage_progs(d, ["SETUP.EXE"], run)
            self.assertFalse(os.path.exists(os.path.join(run, "progs")))

    def test_stage_takes_a_run_folder_on_another_drive(self):
        old = R.shutil.copytree
        R.shutil.copytree = lambda a, b: b
        try:
            with tempfile.TemporaryDirectory() as d:
                with open(os.path.join(d, "SETUP.EXE"), "wb") as f:
                    f.write(b"MZ")
                drive = os.path.splitdrive(os.path.abspath(d))[0]
                other = "Q:" if drive.upper() != "Q:" else "R:"
                if drive:
                    s = R.stage_progs(d, ["SETUP.EXE"], os.path.join(other + os.sep, "run"))
                    self.assertEqual(s, os.path.join(os.path.join(other + os.sep, "run"), "progs"))
        finally:
            R.shutil.copytree = old

    def test_stage_copies_the_package_with_its_layout(self):
        with tempfile.TemporaryDirectory() as d:
            pkg = os.path.join(d, "pkg")
            os.makedirs(os.path.join(pkg, "tools", "rdcuinst"))
            for n in ("SETUP.EXE", os.path.join("tools", "rdcuinst", "RDCUWIZ.EXE")):
                with open(os.path.join(pkg, n), "wb") as f:
                    f.write(b"MZ")
            run = os.path.join(d, "run")
            os.makedirs(run)
            s = R.stage_progs(pkg, ["SETUP.EXE"], run)
            self.assertTrue(os.path.isfile(os.path.join(s, "tools", "rdcuinst", "RDCUWIZ.EXE")))


def fake_pe(imports):
    """A PE32 image of one section holding only an import table."""
    sec = bytearray(0x400)
    va = 0x1000
    desc, pos = 0, 20 * (len(imports) + 1)
    for dll, names in imports:
        thunks = pos
        pos += 4 * (len(names) + 1)
        for i, n in enumerate(names):
            struct.pack_into("<I", sec, thunks + 4 * i, va + pos)
            sec[pos + 2:pos + 2 + len(n)] = n.encode("ascii")
            pos += 2 + len(n) + 1
        dname = pos
        sec[pos:pos + len(dll)] = dll.encode("ascii")
        pos += len(dll) + 1
        struct.pack_into("<IIIII", sec, desc, va + thunks, 0, 0, va + dname, va + thunks)
        desc += 20
    head = bytearray(0x200)
    struct.pack_into("<I", head, 0x3C, 0x40)
    head[0x40:0x44] = b"PE" + bytes(2)
    struct.pack_into("<HHIIIHH", head, 0x44, 0x14C, 1, 0, 0, 0, 224, 0x102)
    opt = 0x58
    struct.pack_into("<H", head, opt, 0x10B)
    struct.pack_into("<II", head, opt + 104, va, 20 * len(imports))
    struct.pack_into("<IIIII", head, opt + 224 + 8, len(sec), va, len(sec), 0x200, 0)
    return bytes(head + sec)


def selftest(a, mod):
    suite = unittest.defaultTestLoader.loadTestsFromModule(sys.modules[__name__])
    return 0 if unittest.TextTestRunner(verbosity=1).run(suite).wasSuccessful() else 1


if __name__ == "__main__":
    unittest.main()
