"""Host tests of the snapshot-resume store (task 11.61). Run with python -B -I."""
import json
from pathlib import Path
import sys
import tempfile
import unittest

GUESTS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(GUESTS))

from rigcore import resume

INPUTS = {"leg": "xp-present", "package": {"SETUP.EXE": "aa"}, "rig": {"X98HB.EXE": "bb"}}


def make_work(root, marker=b"one"):
    work = Path(root) / "work"
    (work / "logs").mkdir(parents=True)
    (work / "medium" / "PKG").mkdir(parents=True)
    (work / "disk.qcow2").write_bytes(b"disk-" + marker)
    (work / "logs" / "A.TXT").write_bytes(b"log-" + marker)
    (work / "medium" / "PKG" / "SETUP.EXE").write_bytes(b"rebuilt")
    (work / "medium" / "RAND.BIN").write_bytes(b"challenge")
    return work


class StoreTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.work = make_work(self.root)
        self.store = resume.Store(self.root / "snaps", INPUTS, keep=2)
        self.skip = ("medium/PKG",)

    def test_save_and_restore_the_stage(self):
        folder = self.store.save("setup", self.work, {"boots": ["pnp", "setup"]}, self.skip)
        self.assertEqual(folder.name, "001-setup")
        record = self.store.load("setup")
        self.assertEqual(sorted(record["files"]), ["disk.qcow2", "logs/A.TXT", "medium/RAND.BIN"])
        fresh = self.root / "fresh"
        (fresh / "medium" / "PKG").mkdir(parents=True)
        (fresh / "medium" / "PKG" / "SETUP.EXE").write_bytes(b"rebuilt")
        state = self.store.restore(record, fresh)
        self.assertEqual(state, {"boots": ["pnp", "setup"]})
        self.assertEqual((fresh / "disk.qcow2").read_bytes(), b"disk-one")
        self.assertEqual((fresh / "medium" / "RAND.BIN").read_bytes(), b"challenge")
        self.assertEqual((fresh / "medium" / "PKG" / "SETUP.EXE").read_bytes(), b"rebuilt")

    def test_snapshot_is_a_copy_not_a_link(self):
        self.store.save("setup", self.work, {}, self.skip)
        (self.work / "disk.qcow2").write_bytes(b"changed afterwards")
        fresh = self.root / "fresh"
        self.store.restore(self.store.load("setup"), fresh)
        self.assertEqual((fresh / "disk.qcow2").read_bytes(), b"disk-one")

    def test_keeps_the_newest_and_drops_the_rest(self):
        for tag in ("a", "b", "c"):
            self.store.save(tag, self.work, {}, self.skip)
        self.assertEqual([item[1] for item in self.store.snapshots()], ["b", "c"])
        self.assertEqual(self.store.find()[1], "c")
        with self.assertRaises(resume.ResumeError):
            self.store.find("a")

    def test_other_inputs_refuse_the_resume_and_name_what_differs(self):
        self.store.save("setup", self.work, {}, self.skip)
        other = resume.Store(self.store.root, dict(INPUTS, package={"SETUP.EXE": "cc"}))
        with self.assertRaises(resume.ResumeError) as caught:
            other.load("setup")
        self.assertIn("package", str(caught.exception))
        self.assertNotIn("rig", str(caught.exception).split("(")[-1])

    def test_a_damaged_file_is_refused_before_anything_is_copied(self):
        folder = self.store.save("setup", self.work, {}, self.skip)
        (folder / "files" / "logs" / "A.TXT").write_bytes(b"log-oneX")
        fresh = self.root / "fresh"
        with self.assertRaises(resume.ResumeError):
            self.store.restore(self.store.load("setup"), fresh)
        self.assertFalse(fresh.exists())
        (folder / "files" / "logs" / "A.TXT").write_bytes(b"log-two")
        with self.assertRaises(resume.ResumeError):
            self.store.restore(self.store.load("setup"), fresh)

    def test_a_missing_file_is_refused(self):
        folder = self.store.save("setup", self.work, {}, self.skip)
        (folder / "files" / "disk.qcow2").unlink()
        with self.assertRaises(resume.ResumeError):
            self.store.restore(self.store.load("setup"), self.root / "fresh")

    def test_a_record_edited_by_hand_is_refused(self):
        folder = self.store.save("setup", self.work, {}, self.skip)
        path = folder / resume.STATE
        record = json.loads(path.read_text(encoding="ascii"))
        record["inputs"]["leg"] = "other"
        path.write_text(json.dumps(record), encoding="ascii")
        with self.assertRaises(resume.ResumeError):
            self.store.load("setup")

    def test_an_unfinished_copy_is_never_offered_and_is_swept(self):
        unfinished = self.store.root / ".building-001-setup" / "files"
        unfinished.mkdir(parents=True)
        (unfinished / "disk.qcow2").write_bytes(b"half")
        incomplete = self.store.root / "002-final"
        incomplete.mkdir()
        self.assertEqual(self.store.snapshots(), [])
        with self.assertRaises(resume.ResumeError):
            self.store.load()
        self.store.save("setup", self.work, {}, self.skip)
        self.assertFalse(unfinished.parent.exists())

    def test_a_failed_copy_leaves_no_snapshot(self):
        self.store.save("setup", self.work, {}, self.skip)
        (self.work / "logs" / "B.TXT").write_bytes(b"x")
        original = resume.shutil.copyfile

        def failing(source, target):
            if str(source).endswith("B.TXT"):
                raise OSError("disk full")
            return original(source, target)

        resume.shutil.copyfile = failing
        try:
            with self.assertRaises(OSError):
                self.store.save("final", self.work, {}, self.skip)
        finally:
            resume.shutil.copyfile = original
        self.assertEqual([item[1] for item in self.store.snapshots()], ["setup"])
        self.assertEqual([p.name for p in self.store.root.glob(".building-*")], [])

    def test_a_store_inside_the_work_folder_does_not_copy_itself(self):
        store = resume.Store(self.work / "snaps", INPUTS)
        store.save("a", self.work, {})
        record = store.save("b", self.work, {})
        names = json.loads((record / resume.STATE).read_text(encoding="ascii"))["files"]
        self.assertFalse([name for name in names if name.startswith("snaps/")])

    def test_a_manifest_that_names_files_outside_the_folders_is_refused(self):
        folder = self.store.save("setup", self.work, {}, self.skip)
        path = folder / resume.STATE
        for bad in ("../escape.txt", "/abs.txt", "C:/win.txt", "a/../../b", "x" + chr(92) + "..", ""):
            record = json.loads(path.read_text(encoding="ascii"))
            record["files"][bad] = record["files"]["disk.qcow2"]
            path.write_text(json.dumps(record), encoding="ascii")
            fresh = self.root / "fresh"
            with self.subTest(name=bad):
                with self.assertRaisesRegex(resume.ResumeError, "unsafe name"):
                    self.store.restore(self.store.load("setup"), fresh)
                self.assertFalse(fresh.exists())
                self.assertFalse((self.root / "escape.txt").exists())
            record["files"].pop(bad)
            path.write_text(json.dumps(record), encoding="ascii")

    def test_the_stores_inputs_are_a_copy(self):
        inputs = {"hashes": {"a": "1"}}
        store = resume.Store(self.root / "s", inputs)
        inputs["hashes"]["b"] = "2"
        self.assertEqual(store.inputs, {"hashes": {"a": "1"}})

    def test_invalid_tag_and_keep(self):
        with self.assertRaises(ValueError):
            self.store.save("../x", self.work, {})
        with self.assertRaises(ValueError):
            resume.Store(self.root, INPUTS, keep=0)

    def test_fingerprint_is_stable_and_order_free(self):
        self.assertEqual(resume.fingerprint({"a": 1, "b": 2}), resume.fingerprint({"b": 2, "a": 1}))
        self.assertNotEqual(resume.fingerprint({"a": 1}), resume.fingerprint({"a": 2}))


if __name__ == "__main__":
    unittest.main()
