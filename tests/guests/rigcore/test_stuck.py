"""Host tests of the stuck-leg judge and watcher (task 11.51). No QEMU: QMP is replaced. Run with python -B -I."""
import json
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

GUESTS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(GUESTS))

import qemuguest
from rigcore import corpus, stuck, stuckwatch


class Clock:
    def __init__(self):
        self.t = 0.0

    def __call__(self):
        return self.t

    def sleep(self, s):
        self.t += s


def screen(n):
    return qemuguest.Screen(64, 48, bytes([n % 256, 7, 9]) * (64 * 48))


class JudgeTests(unittest.TestCase):
    def test_quiet_for_the_limit_stops(self):
        c = Clock()
        j = stuck.StuckJudge(10, c)
        self.assertFalse(j.look("a", 1).stop)
        c.t = 599
        self.assertFalse(j.look("a", 1).stop)
        c.t = 600
        self.assertTrue(j.look("a", 1).stop)

    def test_progress_or_screen_change_restarts_the_count(self):
        c = Clock()
        j = stuck.StuckJudge(1, c)
        j.look("a", 1)
        c.t = 50
        self.assertFalse(j.look("a", 2).stop)          # progress marker moved
        c.t = 100
        self.assertFalse(j.look("b", 2).stop)          # screen changed
        c.t = 159
        self.assertFalse(j.look("b", 2).stop)
        c.t = 160
        self.assertTrue(j.look("b", 2).stop)

    def test_bad_limit(self):
        with self.assertRaises(ValueError):
            stuck.StuckJudge(0, Clock())


class WatchTests(unittest.TestCase):
    def run_watch(self, screens, extra=(), progress=None):
        clock = Clock()
        seq = iter(screens)

        def grab(port, path):
            try:
                return next(seq)
            except StopIteration:
                raise OSError("qemu gone")
        calls = []
        with tempfile.TemporaryDirectory() as d, \
                mock.patch.object(stuckwatch.q, "grab", grab), \
                mock.patch.object(stuckwatch.q, "hmp", lambda p, l, timeout=0: "EIP=0010"), \
                mock.patch.object(stuckwatch.q, "qmp", lambda *a, **k: calls.append(a[1])), \
                mock.patch.object(stuckwatch.time, "sleep", clock.sleep), \
                mock.patch.object(stuckwatch.time, "monotonic", clock):
            args = ["--qmp-port", "1", "--minutes", "2", "--poll", "30", "--evidence", d, "--stop-qemu", *extra]
            code = stuckwatch.main(args)
            files = sorted(p.name for p in Path(d).iterdir())
            rec = json.loads((Path(d) / "stuck.json").read_text()) if (Path(d) / "stuck.json").exists() else None
        return code, files, rec, calls

    def test_static_screen_is_stopped_with_evidence(self):
        code, files, rec, calls = self.run_watch([screen(1)] * 20)
        self.assertEqual(code, stuck.STUCK_EXIT)
        self.assertIn("stuck-screen.png", files)
        self.assertIn("stuck-registers.txt", files)
        self.assertEqual(rec["verdict"], "stuck")
        self.assertEqual(calls, ["quit"])

    def test_changing_screen_is_never_stopped(self):
        code, files, rec, calls = self.run_watch([screen(i) for i in range(40)])
        self.assertEqual(code, 0)
        self.assertIsNone(rec)
        self.assertEqual(calls, [])

    def test_the_watchers_own_evidence_is_not_progress(self):
        with tempfile.TemporaryDirectory() as d:
            run = Path(d) / "run"
            ev = run / "evidence"
            ev.mkdir(parents=True)
            (run / "serial.log").write_text("a")
            before = stuckwatch.progress_value([run], skip=ev)
            (ev / "stuckwatch-shot.png").write_bytes(b"x" * 5)
            self.assertEqual(stuckwatch.progress_value([run], skip=ev), before)
            self.assertNotEqual(stuckwatch.progress_value([run]), before)

    def test_a_storage_error_screen_stops_with_its_own_exit(self):
        by_id = {e["id"]: e for e in corpus.load()}
        shot = qemuguest.read_rig_png(str(corpus.CORPUS / by_id["98se-disk-error"]["file"]))
        code, files, rec, calls = self.run_watch([shot] * 5, extra=("--catalogue", "98se"))
        self.assertEqual(code, 86)
        self.assertEqual(calls, ["quit"])

    def test_unknown_dialog_stops_at_once(self):
        by_id = {e["id"]: e for e in corpus.load()}
        dialog = qemuguest.read_rig_png(str(corpus.CORPUS / by_id["2000-pnp-wizard"]["file"]))
        code, files, rec, calls = self.run_watch([dialog] * 10, extra=("--catalogue", "2000"))
        self.assertEqual(code, 87)
        self.assertIn("unknown-dialog.json", files)
        self.assertEqual(calls, ["quit"])


if __name__ == "__main__":
    unittest.main(verbosity=2)
