"""Host tests of the raw-log seal (task 11.51). Run with python -B -I."""
import sys
import tempfile
import unittest
from pathlib import Path

GUESTS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(GUESTS))

from rigcore import rawlog


def leg(d):
    (d / "serial.log").write_text("E0 BOOT\nE0 END\n")
    (d / "screens").mkdir()
    (d / "screens" / "a.png").write_bytes(b"png")
    return d


class RawLogTests(unittest.TestCase):
    def test_sealed_logs_check_clean_and_verdicts_name_the_seal(self):
        with tempfile.TemporaryDirectory() as t:
            d = leg(Path(t))
            rawlog.seal(d)
            rawlog.record(d, "PASS", "first")
            rawlog.record(d, "PASS", "rejudge")
            self.assertEqual(rawlog.check(d), [])

    def test_the_digest_seal_returns_is_the_digest_verdicts_record(self):
        with tempfile.TemporaryDirectory() as t:
            d = leg(Path(t))
            self.assertEqual(rawlog.seal(d), rawlog.seal_digest(d))

    def test_a_missing_or_changed_log_stops_a_rejudge(self):
        with tempfile.TemporaryDirectory() as t:
            d = leg(Path(t))
            rawlog.seal(d)
            (d / "serial.log").write_text("edited\n")
            with self.assertRaises(ValueError):
                rawlog.require_raw(d)
            (d / "serial.log").unlink()
            self.assertTrue(any("missing" in p for p in rawlog.check(d)))

    def test_no_seal_is_a_problem(self):
        with tempfile.TemporaryDirectory() as t:
            self.assertEqual(len(rawlog.check(Path(t))), 1)

    def test_a_file_added_after_the_seal_is_found(self):
        with tempfile.TemporaryDirectory() as t:
            d = leg(Path(t))
            rawlog.seal(d)
            (d / "later.log").write_text("x")
            self.assertTrue(any("added after" in p for p in rawlog.check(d)))

    def test_a_different_second_seal_is_refused(self):
        with tempfile.TemporaryDirectory() as t:
            d = leg(Path(t))
            rawlog.seal(d)
            (d / "serial.log").write_text("edited\n")
            with self.assertRaises(ValueError):
                rawlog.seal(d)

    def test_a_verdict_on_another_seal_is_found(self):
        with tempfile.TemporaryDirectory() as t:
            d = leg(Path(t))
            rawlog.seal(d)
            (d / "JUDGED.jsonl").write_text('{"judge": "x", "seal_sha256": "00", "verdict": "PASS"}\n')
            self.assertTrue(any("another seal" in p for p in rawlog.check(d)))


if __name__ == "__main__":
    unittest.main(verbosity=2)
