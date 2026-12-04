"""Host tests of the known-dialog catalogue and the screenshot replay corpus (tasks 11.52 and 11.53).

The corpus replay is the gate: a change to screens.py, the catalogue or a rig's use of them must keep every
kept screen reading as recorded. Run with python -B -I.
"""
import json
import sys
import tempfile
import unittest
from pathlib import Path

GUESTS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(GUESTS))

import qemuguest
from rigcore import catalogue, corpus


def solid(rgb, w=640, h=480):
    return qemuguest.Screen(w, h, bytes(rgb) * (w * h))


class CatalogueTests(unittest.TestCase):
    def test_corpus_replay(self):
        n, problems = corpus.replay()
        self.assertGreaterEqual(n, 10)
        self.assertEqual(problems, [])

    def test_every_placement_guest_has_a_group(self):
        placement = json.loads((GUESTS / "placement.json").read_text(encoding="ascii"))
        names = set(placement["box2_whpx_guests"]) | set(placement["tcg_only_guests"])
        for name in names:
            catalogue.group_of(name)

    def test_unknown_profile_is_refused(self):
        with self.assertRaises(ValueError):
            catalogue.group_of("1064x")

    def test_every_entry_names_a_real_template(self):
        from rigcore.templates import screens
        for group, entries in catalogue.ENTRIES.items():
            for e in entries:
                self.assertTrue(e.template in screens.WINDOW_TEMPLATES or e.template in screens.FIXED_TEMPLATES,
                                "%s/%s: no template %s" % (group, e.name, e.template))
        for guest, kinds in catalogue.DESKTOPS.items():
            for kind in kinds:
                self.assertTrue(kind in screens.FIXED_TEMPLATES or kind in screens.CAPTURED_DESKTOPS,
                                "%s: no desktop %s" % (guest, kind))

    def test_black_screen_is_blank_and_never_stops(self):
        w = catalogue.Watch("xp")
        for _ in range(5):
            self.assertFalse(w.look(solid((0, 0, 0))).stop)

    def test_same_unknown_screen_stops_after_confirm_looks(self):
        s = solid((200, 60, 60))
        w = catalogue.Watch("me", confirm=3)
        self.assertFalse(w.look(s).stop)
        self.assertFalse(w.look(s).stop)
        v = w.look(s)
        self.assertTrue(v.stop)
        self.assertEqual(v.verdict, catalogue.UNKNOWN_VERDICT)

    def test_changing_unknown_screen_does_not_stop(self):
        w = catalogue.Watch("me", confirm=3)
        for i in range(8):
            self.assertFalse(w.look(solid((200, 60, 60 + i))).stop)

    def test_a_static_unknown_screen_is_not_a_dialog_by_default(self):
        w = catalogue.Watch("me")
        for _ in range(10):
            self.assertFalse(w.look(solid((200, 60, 60))).stop)

    def test_the_9x_rig_dialog_readings_are_known(self):
        by_id = {e["id"]: e for e in corpus.load()}
        for cid in ("98se-copyfiles-b3", "me-unrecognised"):
            shot = qemuguest.read_rig_png(str(corpus.CORPUS / by_id[cid]["file"]))
            v = catalogue.classify(shot, by_id[cid]["guest"])
            self.assertEqual((v.state, v.name, v.action), ("known", "copy-files", "path"))

    def test_the_xp_internet_page_is_answered_in_two_steps(self):
        entry = [e for e in catalogue.ENTRIES["xp"] if e.name == "fnh-internet"][0]
        self.assertEqual(entry.action, "alt-t,ret")

    def test_known_dialog_resets_the_count(self):
        names = {e["id"]: e for e in corpus.load()}
        e = names["xp-logo"]
        shot = qemuguest.read_rig_png(str(corpus.CORPUS / e["file"]))
        w = catalogue.Watch("xp", confirm=2)
        v = w.look(shot)
        self.assertEqual((v.state, v.name, v.action), ("known", "xp-logo", "alt-c"))

    def test_stop_leg_writes_screenshot_and_verdict(self):
        s = solid((200, 60, 60))
        v = catalogue.classify(s, "me")
        with tempfile.TemporaryDirectory() as d:
            out = catalogue.stop_leg(v, d, qemuguest.write_png, s, "me", leg="x")
            rec = json.loads(out.read_text(encoding="ascii"))
            self.assertEqual(rec["verdict"], "unknown dialog")
            self.assertEqual(rec["exit"], catalogue.UNKNOWN_EXIT)
            self.assertTrue((Path(d) / rec["screenshot"]).is_file())


if __name__ == "__main__":
    unittest.main(verbosity=2)
