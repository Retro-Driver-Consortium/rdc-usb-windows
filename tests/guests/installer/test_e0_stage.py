"""Host tests of the shared E0 and 98 FE media staging paths."""

import argparse
import hashlib
import json
from pathlib import Path
import shutil
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path[:0] = [str(Path(__file__).resolve().parent), str(Path(__file__).resolve().parents[1])]
import old_tbnet
import run_e0


class StageHelper(unittest.TestCase):
    def setUp(self):
        root = tempfile.TemporaryDirectory()
        self.addCleanup(root.cleanup)
        self.work = Path(root.name)
        self.guest = self.work / 'guest'
        self.guest.mkdir()
        (self.guest / 'rig2').mkdir()
        for name in run_e0.HELPER_SETUP:
            shutil.copyfile(Path(run_e0.GUEST_DIR) / 'rig2' / name, self.guest / 'rig2' / name)
        for name in ('E0NAP.BAT', 'E0SEND.BAT'):
            shutil.copyfile(Path(run_e0.GUEST_DIR) / name, self.guest / name)
        self.bin = self.work / 'bin'
        self.bin.mkdir()
        self.e0cm = self.bin / 'E0CM.EXE'
        self.e0cm.write_bytes(b'cm')
        self.pkg = self.work / 'pkg'
        self.pkg.mkdir()
        self.data = b'test helper bytes'
        self.digest = hashlib.sha256(self.data).hexdigest()
        for target, value in ((run_e0, 'GUEST_DIR'), (old_tbnet, 'HERE')):
            new_value = str(self.guest) if target is run_e0 else self.work / 'installer'
            active = patch.object(target, value, new_value)
            active.start()
            self.addCleanup(active.stop)
        active = patch.object(run_e0, 'HELPER_SHA256', self.digest)
        active.start()
        self.addCleanup(active.stop)

    def medium(self, fe, work, helper=None):
        args = argparse.Namespace(guest='98se', work=str(work), package=str(self.pkg),
                                  pkg=self.pkg, base='unused', qemu='unused', port=48901,
                                  layout=None, e0cm=str(self.e0cm), e0help=helper)
        if fe:
            return old_tbnet.fe_medium(args, work / 'medium')
        reader = run_e0.Reading(args)
        with (patch.object(run_e0.q, 'image_format', return_value='qcow2'),
              patch.object(run_e0.q, 'new_overlay'), patch.object(run_e0.q, 'make_fat_image'),
              patch.object(reader, 'note')):
            reader.prepare()
        return reader

    def test_verified_fallback_and_result_hash(self):
        (self.bin / 'E0HELP.EXE').write_bytes(self.data)
        e0 = self.medium(False, self.work / 'e0', self.bin / 'E0HELP.EXE')
        with (patch.object(e0, 'logs', return_value={}),
              patch.object(e0, 'all_lines', return_value=[]),
              patch.object(e0, 'qemu_args', return_value=[]),
              patch.object(e0, 'audio_record', return_value={}),
              patch.object(run_e0.q, 'fat_read_file', return_value=None),
              patch.object(run_e0.q, 'qemu_version', return_value='qemu')):
            e0.finish()
        self.assertEqual(json.loads((Path(e0.dir) / 'result.json').read_text())['e0help_sha256'], self.digest)
        self.assertEqual((Path(e0.medium) / 'E0HELP.EXE').read_bytes(), self.data)

        work = self.work / 'fe'
        digest = self.medium(True, work)
        self.assertEqual((work / 'medium/E0HELP.EXE').read_bytes(), self.data)
        result = self.work / 'fe-result'
        with (patch.object(old_tbnet, 'fe_run', return_value=([('ended', True)], work, digest)),
              patch.object(sys, 'argv', ['old_tbnet.py', '--system', '98fe', '--pkg', str(self.pkg),
                           '--run', str(result), '--base', 'unused', '--qemu', 'unused',
                           '--qemu-img', 'unused', '--firmware', 'unused', '--port', '48901',
                           '--e0cm', str(self.e0cm)])):
            self.assertEqual(old_tbnet.main(), 0)
        self.assertEqual(json.loads((work / 'result.json').read_text())['e0help_sha256'], self.digest)

    def test_wrong_hash_is_refused_from_either_location(self):
        for fe in (False, True):
            for fallback in (False, True):
                with self.subTest(fe=fe, fallback=fallback):
                    work = self.work / f'run-{fe}-{fallback}'
                    preferred = self.guest / 'E0HELP.EXE'
                    preferred.unlink(missing_ok=True)
                    (self.bin / 'E0HELP.EXE').write_bytes(b'wrong' if fallback else self.data)
                    if not fallback:
                        preferred.write_bytes(b'wrong')
                    error = ValueError if fe else SystemExit
                    helper = self.bin / 'E0HELP.EXE' if fallback else preferred
                    with self.assertRaisesRegex(error, f'E0HELP.EXE.*SHA-256.*{self.digest}'):
                        self.medium(fe, work, helper)
                    self.assertFalse(list(work.rglob('E0HELP.EXE')))


if __name__ == '__main__':
    unittest.main()
