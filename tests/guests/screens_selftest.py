"""Host checks of screens.py's 98 SE and ME readers, on made-up screens; no
guest.

  python screens_selftest.py                  the checks
  python screens_selftest.py --altered        altered copies of screens.py,
                                              each of which must fail them
  python screens_selftest.py --screens <file> the checks on another copy

Exits 0 when every check passes (with --altered: when every altered copy
fails at least one). Each check is one line: PASS or FAIL and what it holds.

The made-up screens follow what 98 SE and ME showed in QEMU: the active
title colour navy (0,0,128) or the desktop's (0,0,168), the dialog face
grey (192,192,192), the wizard's picture panel teal, a console window black
with white edges, and the text mode's messages 720 by 400 pixels of blue
(0,0,168) with a light grey (168,168,168) band.
"""
import hashlib
import importlib.util
import os
import subprocess
import sys
import tempfile
from unittest.mock import patch

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import qemuguest as q  # noqa: E402

NAVY = (0, 0, 168)      # a desktop painted navy, and the text mode's blue
TITLE = (0, 0, 128)     # an active title bar
GREY = (192, 192, 192)  # a dialog's face
TEAL = (0, 128, 128)
TEXT_GREY = (168, 168, 168)
BLACK = (0, 0, 0)
WHITE = (255, 255, 255)
TEALDESK = (0, 128, 128)

RESULTS = []


def check(name, ok):
    RESULTS.append(ok)
    print('%s %s' % ('PASS' if ok else 'FAIL', name))


class Canvas(object):
    def __init__(self, w, h, colour):
        self.w, self.h = w, h
        self.rgb = bytearray(bytes(colour) * (w * h))

    def rect(self, x0, y0, x1, y1, colour):
        row = bytes(colour) * (x1 - x0)
        for y in range(y0, y1):
            i = (y * self.w + x0) * 3
            self.rgb[i:i + len(row)] = row

    def screen(self):
        return q.Screen(self.w, self.h, bytes(self.rgb))


def window(c, x, y, w, h, title=TITLE, face=GREY):
    """A window: a grey frame row above its title bar, the title bar (18
    rows), then the face."""
    c.rect(x - 2, y - 2, x + w + 2, y + h + 2, GREY)
    c.rect(x, y, x + w, y + 18, title)
    c.rect(x, y + 18, x + w, y + h, face)


def desktop(colour):
    return Canvas(800, 600, colour)


def wizard(bg):
    c = desktop(bg)
    window(c, 120, 100, 520, 330)
    c.rect(124, 122, 280, 400, TEAL)       # the picture panel
    return c.screen()


def copy_files(bg):
    c = desktop(bg)
    window(c, 200, 160, 360, 220)
    c.rect(220, 250, 540, 270, WHITE)      # the "Copy files from" field
    return c.screen()


def box(bg):
    c = desktop(bg)
    window(c, 250, 220, 300, 140)
    return c.screen()


def console(bg, active=True):
    """A console window: black, the white of its edges a run of pixels
    wider than the 120 that the copy dialog's field is taken for."""
    c = desktop(bg)
    window(c, 80, 60, 640, 400, title=TITLE if active else (128, 128, 128), face=BLACK)
    c.rect(82, 400, 700, 420, WHITE)
    return c.screen()


def message(cursor_at=None, extra_cell=None, band=True):
    """A text-mode message: 720 by 400, blue, a light grey band across the
    middle; the cursor's cell (9 by 16 pixels) drawn at cursor_at (column,
    row), a second cell at extra_cell."""
    c = Canvas(720, 400, NAVY)
    if band:
        c.rect(120, 160, 600, 176, TEXT_GREY)
    for at in (cursor_at, extra_cell):
        if at is not None:
            c.rect(at[0] * 9, at[1] * 16, at[0] * 9 + 9, at[1] * 16 + 16, TEXT_GREY)
    return c.screen()


def load(path):
    spec = importlib.util.spec_from_file_location('screens', path)
    m = importlib.util.module_from_spec(spec)
    sys.modules['screens'] = m
    spec.loader.exec_module(m)
    return m


class Fake(object):
    """Stands in for qemuguest in screens.q: the grabs in turn, the keys
    sent, no pause."""

    def __init__(self, shots):
        self.shots = list(shots)
        self.sent = []

    def grab(self, port, path):
        return self.shots.pop(0)

    def send_chord(self, port, chord, layout='qwerty', hold_ms=80):
        self.sent.append(chord)

    def send_text(self, port, text, layout='qwerty'):
        self.sent.append('text:' + text)

    def write_png(self, path, scr):
        pass


def watch(sc, shots, question_key='ret', restart_key=None, copy_dirs=(), setup_media_dir=None):
    """A 9x Watcher given these looks in turn; returns (keys, log lines)."""
    fake = Fake(shots)
    saved = sc.q, sc.time.sleep
    sc.q = fake
    sc.time.sleep = lambda t: None
    lines = []
    w = sc.Watcher(0, 'qwerty', '9x', tempfile.gettempdir(), lines.append)
    w.question_key = question_key
    w.copy_dirs = copy_dirs
    w.setup_media_dir = setup_media_dir
    if restart_key is not None:
        w.restart_key = restart_key
    try:
        for _ in range(len(shots)):
            w.look()
    finally:
        sc.q, sc.time.sleep = saved
    return fake.sent, lines


def checks(sc):
    # The dialogs, on a teal desktop and on a navy one.
    for bg, what in ((TEALDESK, 'teal desktop'), (NAVY, 'navy desktop')):
        check('wizard on a %s' % what, sc.dialog98(wizard(bg)) == 'wizard')
        check('copy files on a %s' % what, sc.dialog98(copy_files(bg)) == 'copy-files')
        check('box on a %s' % what, sc.dialog98(box(bg)) == 'box')
        check('title bar of the wizard on a %s is its own' % what,
              sc.titlebar(wizard(bg)) == (100, 120, 639))

    # A navy desktop alone is no title bar and no dialog.
    check('navy desktop: no title bar', sc.titlebar(desktop(NAVY).screen()) is None)
    check('navy desktop: other', sc.dialog98(desktop(NAVY).screen()) == 'other')
    check('teal desktop: other', sc.dialog98(desktop(TEALDESK).screen()) == 'other')
    check('no screen: unknown', sc.dialog98(None) == 'unknown')

    # A console is no dialog, active or minimised to its grey bar, on either
    # desktop: no key is sent to it.
    for bg, what in ((TEALDESK, 'teal desktop'), (NAVY, 'navy desktop')):
        check('active console on a %s: other' % what, sc.dialog98(console(bg)) == 'other')
        check('inactive console on a %s: other' % what,
              sc.dialog98(console(bg, active=False)) == 'other')
    check('grey share of a console is below the bar',
          sc.face_share(console(NAVY), 60, 80, 719) < sc.FACE_SHARE_MIN)
    check('grey share of the wizard is above the bar',
          sc.face_share(wizard(NAVY), 100, 120, 639) >= sc.FACE_SHARE_MIN)

    # The Watcher answers a dialog that stays, and sends nothing to a
    # console or a navy desktop however long they stay.
    keys, _ = watch(sc, [wizard(NAVY), wizard(NAVY)])
    check('watcher: the wizard on a navy desktop gets Enter at the second look', keys == ['ret'])
    keys, _ = watch(sc, [console(NAVY)] * 4)
    check('watcher: a console gets no key', keys == [])
    keys, _ = watch(sc, [desktop(NAVY).screen()] * 4)
    check('watcher: a navy desktop gets no key', keys == [])
    keys, _ = watch(sc, [console(TEALDESK)] * 4)
    check('watcher: a console on a teal desktop gets no key', keys == [])

    keys, _ = watch(sc, [box(NAVY)] * 2, question_key='alt-n')
    check('box: the configured question key is still used', keys == ['alt-n'])

    def insert_disk(width, height, field_x=None, field_width=0, lower_width=None, list_box=False):
        # Recreate the frame, title and combo-box rows from the 98 SE
        # captures without tracking Windows screenshots.
        c = desktop(TEALDESK)
        x, y = 35, 36
        window(c, x, y, width, height)
        c.rect(x - 2, y, x - 1, y + height, WHITE)
        c.rect(x + width + 1, y, x + width + 2, y + height, (135, 136, 143))
        c.rect(x + 5, y + 5, x + 64, y + 12, WHITE)
        if field_x is not None:
            end = field_x + field_width
            c.rect(field_x, y + 166, end, y + 167, WHITE)
            c.rect(field_x, y + 167, end, y + 180, WHITE)
            c.rect(field_x, y + 167, field_x + 50, y + 180, TITLE)
            lower_end = end if lower_width is None else field_x + lower_width
            c.rect(field_x, y + 180, lower_end, y + 183, WHITE)
            if list_box:
                c.rect(field_x, y + 163, end, y + 186, WHITE)
        return c.screen()

    disk = insert_disk(348, 114)
    behind = insert_disk(420, 114, 107, 227)
    wide = insert_disk(438, 197, 107, 227)
    narrow = insert_disk(375, 197, 97, 192)
    incomplete = insert_disk(375, 197, 97, 192, lower_width=119)
    list_box = insert_disk(375, 197, 97, 192, list_box=True)
    title_hash = sc.rig98_plan.region_hash(disk.px, 36, 35, sc.INSERT_DISK_REGION)
    with patch.object(sc, 'INSERT_DISK_TITLE', title_hash):
        copy = copy_files(TEALDESK)
        for description, prompt in (('OK-only', disk), ('background field', behind),
                                    ('short second row', incomplete), ('list box', list_box)):
            keys, lines = watch(sc, [prompt, prompt, copy, copy], question_key='alt-n',
                                copy_dirs=[r'C:\RDCUSB'], setup_media_dir=r'E:\WIN98')
            check('insert disk: %s gets Enter and preserves the copy turn' % description,
                  keys == ['ret', 'home', 'shift-end', r'text:C:\RDCUSB', 'ret']
                  and len(lines) == 2 and '9x insert-disk: Enter' in lines[0])
        for description, prompt in (('wide usbd.sys', wide), ('narrow ks.sys', narrow)):
            keys, lines = watch(sc, [prompt, prompt, copy, copy],
                                copy_dirs=[r'C:\RDCUUAC1'], setup_media_dir=r'E:\WIN98')
            check('insert disk: %s gets the CD path and preserves the driver copy turn' % description,
                  keys == ['home', 'shift-end', r'text:E:\WIN98', 'ret',
                           'home', 'shift-end', r'text:C:\RDCUUAC1', 'ret'])
            check('insert disk: %s path and screenshot are logged' % description,
                  len(lines) == 2 and r'9x insert-disk-copy: typed E:\WIN98' in lines[0]
                  and 'w001-insert-disk-copy.png' in lines[0])
        keys, _ = watch(sc, [wide, wide], copy_dirs=[r'C:\WIN98'])
        check('insert disk: a caller without CD media can supply its ordinary copy folder',
              keys == ['home', 'shift-end', r'text:C:\WIN98', 'ret'])

    # Model the restart box over a white field from the wizard behind it.
    # The synthetic title is a solid colour, so use its own fingerprint.
    restart = copy_files(NAVY)
    title_hash = hashlib.sha256(bytes(TITLE) * (13 * 146)).hexdigest()
    with patch.object(sc.rig98_plan, 'RESTART_BOX_TITLE', title_hash):
        check('restart: default classification preserves other callers',
              sc.dialog98(restart) == 'copy-files')
        keys, _ = watch(sc, [restart])
        check('restart: one look sends nothing', keys == [])
        keys, lines = watch(sc, [restart, restart])
        check('restart: two looks press Enter on Yes', keys == ['ret'])
        check('restart: the act is logged', len(lines) == 1 and '9x restart: ret' in lines[0])
        keys, _ = watch(sc, [restart, restart], question_key='alt-n')
        check('restart: an install boot presses Enter even when other boxes take Alt+N',
              keys == ['ret'])
        keys, _ = watch(sc, [restart] * 4, question_key='alt-n', restart_key='alt-n')
        check('restart: a repeated prompt during the reading gets No each time',
              keys == ['alt-n', 'alt-n'])

    # The text-mode messages.
    check('message: blue with a band is one', sc.blue_message(message()))
    check('message: without the band is not', not sc.blue_message(message(band=False)))
    check('message: not 720 by 400 is not', not sc.blue_message(desktop(NAVY).screen()))
    check('message: a dialog is not', not sc.blue_message(wizard(TEALDESK)))
    check('message: none is not', not sc.blue_message(None))
    check('cursor: two looks that differ in the cursor cell only are the same',
          sc.same_but_cursor(message(), message(cursor_at=(30, 12))))
    check('cursor: the cursor in two places is two cells',
          not sc.same_but_cursor(message(cursor_at=(2, 3)), message(cursor_at=(30, 12))))
    check('cursor: another text on the screen is not the same',
          not sc.same_but_cursor(message(), message(cursor_at=(30, 12), extra_cell=(40, 5))))
    check('cursor: the digests differ', message().digest() != message(cursor_at=(30, 12)).digest())

    a, b = message(), message(cursor_at=(30, 12))
    keys, lines = watch(sc, [a])
    check('message: one look sends nothing', keys == [])
    keys, lines = watch(sc, [a, b])
    check('message: two looks, the cursor blinking between them, get Escape', keys == ['esc'])
    check('message: the act is logged', len(lines) == 1 and '9x message: Escape' in lines[0])
    keys, _ = watch(sc, [a, a])
    check('message: two identical looks get Escape', keys == ['esc'])
    keys, _ = watch(sc, [message(cursor_at=(2, 3)), message(cursor_at=(30, 12), extra_cell=(40, 5))])
    check('message: two looks that differ elsewhere get nothing', keys == [])
    keys, _ = watch(sc, [a, b, a, b])
    check('message: a screen that stays is answered once per two looks', keys == ['esc', 'esc'])
    keys, _ = watch(sc, [a, wizard(NAVY), a, wizard(NAVY), wizard(NAVY)])
    check('message: looks apart do not count; the wizard after them is answered', keys == ['ret'])
    keys, _ = watch(sc, [wizard(NAVY), a, wizard(NAVY)])
    check('message: between two looks of a wizard it breaks their staying the same', keys == [])
    keys, _ = watch(sc, [wizard(NAVY), a, wizard(NAVY), wizard(NAVY)])
    check('message: the wizard that stays after it is answered', keys == ['ret'])
    keys, _ = watch(sc, [a, b, wizard(TEALDESK), wizard(TEALDESK)])
    check('message: the wizard that follows is still answered', keys == ['esc', 'ret'])


# Altered copies of screens.py: each makes one guard the wrong way and must
# fail at least one check.
ALTERED = [
    ('the title bar search starts at the first row, which has no row above',
     ['for y in range(1, s.h - 40):',
      'if above * 5 < b - a + 1:'],
     ['for y in range(0, s.h - 40):',
      'if above * 5 < b - a + 1 or y == 0:']),
    ('the frame test accepts any run',
     "if above * 5 < b - a + 1:", "if True:"),
    ('the frame test refuses every run',
     "if above * 5 < b - a + 1:", "if False:"),
    ('no grey face needed',
     "    if face_share(s, y, x0, x1) < FACE_SHARE_MIN:\n        return 'other'\n", ""),
    ('the grey face share bar is 35 per cent of nothing',
     "FACE_SHARE_MIN = 0.35", "FACE_SHARE_MIN = 0.0"),
    ('the grey face share bar is 100 per cent',
     "FACE_SHARE_MIN = 0.35", "FACE_SHARE_MIN = 1.01"),
    ('the face colour takes black',
     "return min(c) >= 170 and max(c) <= 225", "return max(c) <= 225"),
    ('the Insert Disk title is not looked for',
     'if (recognize_insert_disk and x1 - x0 >= INSERT_DISK_REGION[3]',
     'if (False and x1 - x0 >= INSERT_DISK_REGION[3]'),
    ('the Insert Disk source field can sit outside the frame',
     '    if not all(min(s.px(x0 - 2, yy)) > 245 and dim(s.px(x1 + 2, yy))\n'
     '               for yy in range(y, bottom + 1)):\n        return False\n',
     ''),
    ('the Insert Disk source field requires only one white row',
     'if (min(s.px(x, upper)) > 245 and min(s.px(x, lower)) > 245',
     'if (min(s.px(x, upper)) > 245'),
    ('the Insert Disk source field can be a multiline list box',
     'and min(s.px(x, top)) <= 245 and min(s.px(x, bottom)) <= 245',
     'and True'),
    ('the restart title is not looked for',
     'if recognize_restart and rig98_plan.is_restart_box(s.px, t):', 'if False:'),
    ('the restart takes the generic question key',
     'key = self.restart_key', 'key = self.question_key'),
    ('the message is not looked for',
     "        if blue_message(s):\n            # The system's", "        if False:\n            # The system's"),
    ('the message is answered at the first look',
     "if self.blue_last is not None and same_but_cursor(self.blue_last, s):",
     "if True:"),
    ('the message looks must be identical, the cursor not masked',
     "if self.blue_last is not None and same_but_cursor(self.blue_last, s):",
     "if self.blue_last is not None and self.blue_last.rgb == s.rgb:"),
    ('the message looks are not compared',
     "if self.blue_last is not None and same_but_cursor(self.blue_last, s):",
     "if self.blue_last is not None:"),
    ('a message does not forget the last dialog look',
     "            self.last = None    # breaks their staying the same",
     "            pass"),
    ('the message is answered with Enter',
     "q.send_chord(self.port, 'esc')\n                self.log('9x message",
     "q.send_chord(self.port, 'ret')\n                self.log('9x message"),
    ('the cursor mask is any number of cells',
     "if len(cells) > 1:", "if len(cells) > 10000:"),
    ('a text screen of any size is a message',
     "(s.w, s.h) != (720, 400)", "False"),
    ('the grey band is not needed',
     "and grey >= 10", "and grey >= 0"),
]


def altered():
    with open(os.path.join(HERE, 'screens.py'), 'rb') as f:
        text = f.read().decode('ascii').replace(chr(13) + chr(10), chr(10))
    bad = 0
    with tempfile.TemporaryDirectory() as d:
        for i, (what, old, new) in enumerate(ALTERED):
            olds = old if isinstance(old, list) else [old]
            news = new if isinstance(new, list) else [new]
            made = text
            for o, n in zip(olds, news):
                if made.count(o) < 1:
                    made = None
                    break
                made = made.replace(o, n, 1)
            if made is None:
                print('FAIL altered copy %d cannot be made (text not found): %s' % (i, what))
                bad += 1
                continue
            p = os.path.join(d, 'screens_alt%d.py' % i)
            with open(p, 'wb') as f:
                f.write(made.encode('ascii'))
            r = subprocess.run([sys.executable, '-I', os.path.join(HERE, 'screens_selftest.py'),
                                '--screens', p], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            if r.returncode == 0:
                print('FAIL altered copy %d passed: %s' % (i, what))
                bad += 1
            else:
                fails = r.stdout.decode('ascii', 'replace').count('FAIL ')
                print('PASS altered copy %d fails (%d checks): %s' % (i, fails, what))
    print('%d altered copies, %d not caught' % (len(ALTERED), bad))
    return 1 if bad else 0


def main():
    args = sys.argv[1:]
    if args[:1] == ['--altered']:
        return altered()
    path = os.path.join(HERE, 'screens.py')
    if args[:1] == ['--screens']:
        path = args[1]
    try:
        sc = load(path)
        checks(sc)
    except Exception as e:      # an altered copy may break outright
        check('the checks run to the end (%s: %s)' % (type(e).__name__, e), False)
    print('%d checks, %d failures' % (len(RESULTS), RESULTS.count(False)))
    return 1 if False in RESULTS else 0


if __name__ == '__main__':
    sys.exit(main())
