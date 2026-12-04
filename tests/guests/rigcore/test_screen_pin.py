"""The screen fingerprint pin of rigcore.templates must name the screens.py in the tree.

rigcore.templates refuses to import when SCREEN_SHA256 differs from the SHA-256 of
tests/guests/screens.py (line endings read as LF, as pins.repo_digest does). This test
reads the pin from the source text, so it fails with the two values when they differ
instead of the import failing under every rig. Run with python -B -I.
"""
import re
import sys
import unittest
from pathlib import Path

GUESTS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(GUESTS))

from rigcore import pins


class ScreenPinTests(unittest.TestCase):
    def test_pin_names_the_screens_source(self):
        source = (GUESTS / "rigcore/templates/__init__.py").read_text(encoding="ascii")
        found = re.findall(r'(?m)^SCREEN_SHA256 = "([0-9a-f]{64})"\s*$', source)
        self.assertEqual(len(found), 1, "rigcore/templates/__init__.py must carry one SCREEN_SHA256 pin")
        actual = pins.repo_digest(GUESTS / "screens.py")
        self.assertEqual(found[0], actual,
                         "SCREEN_SHA256 in rigcore/templates/__init__.py is stale: set it to " + actual)

    def test_templates_import(self):
        from rigcore import templates
        self.assertEqual(Path(templates.screens.__file__), GUESTS / "screens.py")


if __name__ == "__main__":
    unittest.main(verbosity=2)
