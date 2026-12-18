"""Host check that the Windows Me Unsafe Removal of Device box is recognised and answered; no guest.

  python screens_me_unsafe_test.py
"""
import os
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, 'stress'))
import qemuguest as q  # noqa: E402
import screens as sc  # noqa: E402
from pngread import read_png  # noqa: E402


def load(name):
    with open(os.path.join(HERE, 'screen-templates', name), 'rb') as f:
        return read_png(f.read(), q.Screen)


class MeUnsafeRemovalTests(unittest.TestCase):
    def test_box_is_recognised_and_answered_with_enter(self):
        screen = load('me-unsafe-removal.png')
        self.assertEqual('unsafe-removal', sc.modal98(screen))
        sent, notes = [], []
        watch = sc.ModalWatcher(1234, 'qwerty', '9x', os.environ.get('TEMP', HERE), notes.append)
        watch.keep = lambda s, what: what + '.png'
        watch.capture = lambda: screen
        sc.q.send_chord = lambda port, key, layout=None: sent.append(key)
        sc.time.sleep = lambda seconds: None
        watch.look()  # the first look only records the frame
        self.assertEqual([], sent)
        watch.look()
        self.assertEqual(['ret'], sent)

    def test_a_changed_box_is_not_recognised(self):
        screen = load('me-unsafe-removal.png')
        rgb = bytearray(screen.rgb)
        rgb[(250 * screen.w + 300) * 3:(250 * screen.w + 300) * 3 + 3] = b'\xc8\x00\x00'
        self.assertIsNone(sc.modal98(q.Screen(screen.w, screen.h, bytes(rgb))))


if __name__ == '__main__':
    unittest.main()
