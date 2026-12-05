"""Exercise scripts/stamp-pe.py on synthetic PE images, with no toolchain."""

import os
from pathlib import Path
import runpy
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

SCRIPTS = Path(__file__).resolve().parents[1] / "scripts"
STAMP = runpy.run_path(str(SCRIPTS / "stamp-pe.py"))
PE_AT = 0x40
OPT = PE_AT + 24
TABLE = OPT + 224
RAW = 0x200
VA = 0x1000
DEBUG, RSDS, NB10, EXPORT, RESOURCE = (VA + n for n in (0, 0x100, 0x180, 0x200, 0x240))


def image(stamp=0x11111111, guid=b"G" * 16, signature=0x22222222, code=b"\x90" * 16,
          checksum=True, debug=True, secure=False, rsds=True):
    """A PE32 image with a debug directory (RSDS and NB10 records), an export and a resource directory."""
    data = bytearray(0x600)
    data[:2] = b"MZ"
    struct.pack_into("<I", data, 60, PE_AT)
    data[PE_AT:PE_AT + 4] = b"PE\0\0"
    struct.pack_into("<HHIIIHH", data, PE_AT + 4, 0x14C, 1, stamp, 0, 0, 224, 0x2102)
    struct.pack_into("<H", data, OPT, 0x10B)
    struct.pack_into("<I", data, OPT + 92, 16)
    if debug:
        struct.pack_into("<II", data, OPT + 96 + 8 * 6, DEBUG, 56)
    struct.pack_into("<II", data, OPT + 96 + 8 * 0, EXPORT, 40)
    struct.pack_into("<II", data, OPT + 96 + 8 * 2, RESOURCE, 16)
    if secure:
        struct.pack_into("<II", data, OPT + 96 + 8 * 4, 0x500, 0x40)
    table = TABLE
    data[table:table + 8] = b".text\0\0\0"
    struct.pack_into("<IIII", data, table + 8, 0x1000, VA, 0x400, RAW)
    base = RAW - VA
    if debug:
        # Entry one: CodeView RSDS (or NB10), entry two: a miscellaneous record with a time only.
        struct.pack_into("<IIHHIIII", data, base + DEBUG, 0, stamp, 0, 0, 2, 40, RSDS, RSDS + base)
        struct.pack_into("<IIHHIIII", data, base + DEBUG + 28, 0, stamp, 0, 0, 4, 4, NB10, NB10 + base)
        if rsds:
            data[base + RSDS:base + RSDS + 4] = b"RSDS"
            data[base + RSDS + 4:base + RSDS + 20] = guid
            struct.pack_into("<I", data, base + RSDS + 20, 1)
            data[base + RSDS + 24:base + RSDS + 28] = b"x.pd"
        else:
            data[base + RSDS:base + RSDS + 4] = b"NB10"
            struct.pack_into("<II", data, base + RSDS + 8, signature, 1)
            data[base + RSDS + 16:base + RSDS + 20] = b"x.pd"
    struct.pack_into("<I", data, base + EXPORT + 4, stamp)
    struct.pack_into("<I", data, base + RESOURCE + 4, stamp)
    data[RAW + 0x300:RAW + 0x300 + len(code)] = code
    if checksum:
        struct.pack_into("<I", data, OPT + 64, STAMP["checksum"](data, OPT + 64))
    return bytes(data)


def field(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


class StampTests(unittest.TestCase):
    EPOCH = 1700000000

    def test_build_time_fields_are_set_from_the_epoch(self):
        out = STAMP["normalize"](image(), self.EPOCH)
        base = RAW - VA
        self.assertEqual(field(out, PE_AT + 8), self.EPOCH)
        self.assertEqual(field(out, base + DEBUG + 4), self.EPOCH)
        self.assertEqual(field(out, base + DEBUG + 28 + 4), self.EPOCH)
        self.assertEqual(field(out, base + EXPORT + 4), self.EPOCH)
        self.assertEqual(field(out, base + RESOURCE + 4), self.EPOCH)
        self.assertNotEqual(out[base + RSDS + 4:base + RSDS + 20], b"G" * 16)
        self.assertEqual(out[base + RSDS + 24:base + RSDS + 28], b"x.pd")
        self.assertEqual(field(out, base + RSDS + 20), 1)
        self.assertEqual(field(out, OPT + 64), STAMP["checksum"](out, OPT + 64))

    def test_two_links_of_one_image_become_the_same_bytes(self):
        one = image(stamp=0x11111111, guid=b"A" * 16)
        two = image(stamp=0x33333333, guid=b"B" * 16)
        self.assertNotEqual(one, two)
        self.assertEqual(STAMP["normalize"](one, self.EPOCH), STAMP["normalize"](two, self.EPOCH))
        a = image(signature=0x22222222, rsds=False)
        b = image(stamp=0x44444444, signature=0x55555555, rsds=False)
        self.assertEqual(STAMP["normalize"](a, self.EPOCH), STAMP["normalize"](b, self.EPOCH))
        self.assertEqual(field(STAMP["normalize"](a, self.EPOCH), RAW - VA + RSDS + 8), self.EPOCH)

    def test_different_code_stays_different_and_is_idempotent(self):
        one = STAMP["normalize"](image(code=b"\x90" * 16), self.EPOCH)
        two = STAMP["normalize"](image(code=b"\xcc" * 16), self.EPOCH)
        base = RAW - VA
        self.assertNotEqual(one[base + RSDS + 4:base + RSDS + 20], two[base + RSDS + 4:base + RSDS + 20])
        self.assertEqual(STAMP["normalize"](one, self.EPOCH), one)
        self.assertNotEqual(STAMP["normalize"](one, self.EPOCH + 1), one)

    def test_zero_checksum_stays_zero_and_no_debug_directory_is_fine(self):
        out = STAMP["normalize"](image(checksum=False, debug=False), self.EPOCH)
        self.assertEqual(field(out, OPT + 64), 0)
        self.assertEqual(field(out, PE_AT + 8), self.EPOCH)

    def test_signed_images_are_refused_or_skipped_and_other_files_ignored(self):
        signed = image(secure=True)
        with self.assertRaisesRegex(ValueError, "signed"):
            STAMP["normalize"](signed, self.EPOCH)
        with TemporaryDirectory() as work:
            folder = Path(work)
            (folder / "a.sys").write_bytes(image())
            (folder / "b.sys").write_bytes(signed)
            (folder / "c.vxd").write_bytes(b"LE" + bytes(100))
            (folder / "d.exe").write_bytes(b"MZ" + bytes(60))
            (folder / "e.inf").write_text("; not an image")
            with self.assertRaisesRegex(ValueError, "b.sys"):
                STAMP["stamp"]([folder], self.EPOCH, change=False)
            self.assertEqual(STAMP["stamp"]([folder], self.EPOCH, skip_signed=True), (2, 1))
            self.assertEqual((folder / "b.sys").read_bytes(), signed)
            self.assertEqual(STAMP["stamp"]([folder], self.EPOCH, skip_signed=True), (2, 0))
            self.assertEqual(field((folder / "a.sys").read_bytes(), PE_AT + 8), self.EPOCH)

    def test_epoch_is_the_commit_time_unless_source_date_epoch_is_set(self):
        with TemporaryDirectory() as work:
            root = Path(work)
            git = ["git", "-C", str(root), "-c", "user.name=Fixture", "-c", "user.email=fixture@example.invalid",
                   "-c", "commit.gpgsign=false"]
            subprocess.run(["git", "init", "-q", str(root)], check=True)
            env = dict(os.environ, GIT_COMMITTER_DATE="2024-01-02T03:04:05+00:00",
                       GIT_AUTHOR_DATE="2025-05-05T05:05:05+00:00")
            subprocess.run(git + ["commit", "-q", "--allow-empty", "-m", "Fixture"], check=True, env=env)
            with patch.dict(os.environ):
                os.environ.pop("SOURCE_DATE_EPOCH", None)
                self.assertEqual(STAMP["commit_epoch"](root), 1704164645)
                os.environ["SOURCE_DATE_EPOCH"] = "1234"
                self.assertEqual(STAMP["commit_epoch"](root), 1234)
                os.environ["SOURCE_DATE_EPOCH"] = "soon"
                with self.assertRaises(ValueError):
                    STAMP["commit_epoch"](root)

    def test_misc_reserved_bytes_and_build_string(self):
        data = bytearray(image())
        base = RAW - VA
        # Point the second debug entry (type 4) at an IMAGE_DEBUG_MISC record with junk in Reserved.
        data[base + NB10:base + NB10 + 12] = struct.pack("<IIB", 1, 0x20, 0) + b"\x00\x09\x00"
        struct.pack_into("<I", data, base + DEBUG + 28 + 16, 0x20)
        out = STAMP["normalize"](bytes(data), self.EPOCH)
        self.assertEqual(out[base + NB10 + 9:base + NB10 + 12], bytes(3))
        text = b"x\x00Dec  2 2026 23:06:25\x00y"
        result = STAMP["stamp_build_string"](text, 1704164645)
        self.assertEqual(result, b"x\x00Jan  2 2024 03:04:05\x00y")
        for bad in (b"none", text + text.replace(b"23:06:25", b"23:06:26")):
            with self.assertRaises(ValueError):
                STAMP["stamp_build_string"](bad, 1)

    def test_build_string_is_spliced_at_the_single_match(self):
        stamp = "Dec  2 2026 23:06:25"
        # The first copy is glued to a letter, so it is not a build string; only the second is.
        text = ("x" + stamp + " and %s" + stamp + "%s").encode("ascii") % (b"\0", b"\0")
        out = STAMP["stamp_build_string"](text, 1704164645)
        self.assertEqual(out, ("x" + stamp + " and ").encode("ascii") + b"\0Jan  2 2024 03:04:05\0")
        self.assertEqual(len(out), len(text))

    def test_build_string_check_mode(self):
        with TemporaryDirectory() as work:
            target = Path(work) / "q.exe"
            target.write_bytes(b"MZ\0Dec  2 2026 23:06:25\0")
            run = [sys.executable, "-I", str(SCRIPTS / "stamp-pe.py"), "--build-string", "--epoch", "1704164645"]
            result = subprocess.run(run + ["--check", str(target)], capture_output=True, text=True)
            self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
            self.assertIn("1 would change", result.stdout)
            self.assertIn(b"Dec  2 2026", target.read_bytes())
            result = subprocess.run(run + [str(target)], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn(b"Jan  2 2024 03:04:05", target.read_bytes())
            result = subprocess.run(run + ["--check", str(target)], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_malformed_images_raise_pe_errors(self):
        good = image()
        for cut in (0x30, PE_AT + 10, OPT + 20, TABLE + 10):
            with self.assertRaises(ValueError):
                STAMP["normalize"](good[:cut], self.EPOCH)
        # A resource directory entry pointing outside the declared range changes nothing outside it.
        data = bytearray(good)
        base = RAW - VA
        struct.pack_into("<HH", data, base + RESOURCE + 12, 1, 0)
        struct.pack_into("<II", data, base + RESOURCE + 16, 0, 0x80000000 | 0x3000)
        out = STAMP["normalize"](bytes(data), self.EPOCH)
        self.assertEqual(out[0x500:], bytes(data)[0x500:])

    def test_command_line(self):
        with TemporaryDirectory() as work:
            target = Path(work) / "a.sys"
            target.write_bytes(image())
            run = [sys.executable, "-I", str(SCRIPTS / "stamp-pe.py")]
            result = subprocess.run(run + ["--epoch", "5", "--check", str(target)], capture_output=True, text=True)
            self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
            self.assertEqual(field(target.read_bytes(), PE_AT + 8), 0x11111111)
            result = subprocess.run(run + ["--epoch", "5", str(target)], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertEqual(field(target.read_bytes(), PE_AT + 8), 5)
            result = subprocess.run(run + ["--epoch", "5", "--check", str(target)], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)


if __name__ == "__main__":
    unittest.main(verbosity=2)
