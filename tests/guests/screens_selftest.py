"""Host checks of screens.py's 98 SE and ME readers, on made-up screens; no
guest.

  python screens_selftest.py                  the checks
  python screens_selftest.py --altered        altered copies of screens.py,
                                              each of which must fail them
  python screens_selftest.py --screens <file> the checks on another copy
  python screens_selftest.py --modal-evidence <archive root>
                                              replay retained PNGs (Pillow)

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
from base64 import b64decode
from pathlib import Path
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
    # The balloon-free x98sim desktops are for the x98sim runner alone: every other rig keeps the exact templates.
    check('x98sim desktops are off unless the x98sim runner turns them on', sc.X98SIM_DESKTOPS is False)
    check('the x98sim XP and 7 desktops are fixed templates of their own',
          all(k in sc.FIXED_TEMPLATES for k in ('desktop-xp-x98a', 'desktop-xp-x98b', 'desktop-7-x98')))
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

    def insert_disk(width, height, field_x=None, field_width=0, lower_width=None, list_box=False,
                    mark_title=True):
        # Recreate the frame, title and combo-box rows from the 98 SE
        # captures without tracking Windows screenshots.
        c = desktop(TEALDESK)
        x, y = 35, 36
        window(c, x, y, width, height)
        c.rect(x - 2, y, x - 1, y + height, WHITE)
        c.rect(x + width + 1, y, x + width + 2, y + height, (135, 136, 143))
        if mark_title:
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
        copy = insert_disk(375, 197, 97, 192, mark_title=False)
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
    ("text-mode template ignores the title and prompt fingerprints",
     " and patch_matches(s, 0, 0, boxes, digest)", ""),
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
            r = subprocess.run([sys.executable, '-B', '-I', os.path.join(HERE, 'screens_selftest.py'),
                                '--screens', p], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            if r.returncode == 0:
                print('FAIL altered copy %d passed: %s' % (i, what))
                bad += 1
            else:
                fails = r.stdout.decode('ascii', 'replace').count('FAIL ')
                print('PASS altered copy %d fails (%d checks): %s' % (i, fails, what))
    print('%d altered copies, %d not caught' % (len(ALTERED), bad))
    return 1 if bad else 0


def modal_checks(sc):
    watch = sc.ModalWatcher(1234, 'qwerty', '9x', HERE, lambda line: None)
    watch.question_key = 'alt-n'
    # The old matrix counted navy pixels at any resolution.
    desktop = Canvas(640, 480, NAVY)
    desktop.rect(0, 455, 640, 480, GREY)
    s = q.Screen(640, 480, desktop.rgb)
    with patch.object(q, 'send_chord') as key, patch.object(q, 'hmp') as click, \
            patch.object(watch, 'keep', return_value='desktop.png') as keep:
        watch.look9x(s)
        watch.look9x(s)
        check('navy desktop saves one unmatched frame and sends no input',
              not key.called and not click.called
              and keep.call_args_list == [((s, 'modal-not-recognised'), {})])

    decoy = Canvas(720, 400, NAVY)
    decoy.rect(260, 176, 450, 192, TEXT_GREY)
    with patch.object(q, 'send_chord') as key, patch.object(watch, 'keep') as keep, \
            patch.object(sc.time, 'sleep'):
        watch.look9x(q.Screen(720, 400, decoy.rgb))
        check('text-mode dimensions and grey band alone do not authorize a key',
              not key.called and keep.call_args.args[1] == 'modal-not-recognised')


def run_shortcut_checks():
    from types import SimpleNamespace
    from unittest.mock import Mock
    sys.path.insert(0, os.path.join(HERE, 'matrix'))
    import run_matrix as rm

    reading = rm.run_e0.Reading
    screens = rm.run_e0.screens
    desktop = Canvas(8, 8, TEAL).screen()
    unexpected = Canvas(8, 8, NAVY).screen()
    template = ((8, 8), ((0, 0, 8, 8),), desktop.digest())
    routes = (
        ('E0 setup', reading, lambda r: r.run_box('E0SETUP.CMD')),
        ('E0 elevation', reading, lambda r: r.elevated_box('E0SETUP.CMD', 'runbox')),
        ('E0 signing', reading, lambda r: r.signing_ignore()),
        ('E0 USB keyboard', reading, lambda r: r.type_kbd('kbd', 'D')),
        ('matrix NT setup', rm.Matrix, lambda r: r.run_box('MLEG.CMD')),
    )
    run = Canvas(8, 8, GREY).screen()
    for label, runner, launch in routes:
        for desktop_frame, run_frame in ((desktop, run), (unexpected, None),
                                         (None, None), (desktop, desktop)):
            r = object.__new__(runner)
            r.a = SimpleNamespace(guest='10')
            r.p = {'family': 'nt'}
            r.qmp, r.layout, r.dir, r.shots = 1234, 'dvorak', HERE, HERE
            r.serial, r.tokens = 'serial.log', {}
            r.note, r.shot, r.signing_key = Mock(), Mock(), Mock()
            r.watcher = screens.Watcher(1234, r.layout, 'nt6', HERE, r.note)
            usb = label == 'E0 USB keyboard'
            events = []
            captures = iter([desktop_frame])

            def capture(*args):
                frame = next(captures, run_frame if desktop_frame is desktop else desktop_frame)
                events.append(('capture', frame))
                return frame

            with patch.dict(screens.FIXED_TEMPLATES, {'desktop-10': template}), \
                    patch.object(screens, 'window_match',
                                 side_effect=lambda frame, kind: (0, 0)
                                 if frame is run and kind == 'run' else None), \
                    patch.object(q, 'grab', side_effect=capture), \
                    patch.object(q, 'send_chord', side_effect=lambda port, key, *rest:
                                 events.append(('ps2', key))), \
                    patch.object(q, 'console_chord', side_effect=lambda port, display, key, *rest:
                                 events.append(('usb', key))), \
                    patch.object(q, 'send_text', side_effect=lambda port, text, *rest:
                                 events.append(('ps2 text', text))), \
                    patch.object(q, 'console_text', side_effect=lambda port, display, text, *rest:
                                 events.append(('usb text', text))), \
                    patch.object(q, 'write_png'), \
                    patch.object(q, 'serial_lines', side_effect=lambda path: [
                        'E0 SETUP OK', 'E0 KBD ' + r.tokens.get('kbd', '')]), \
                    patch.object(rm.time, 'sleep'):
                expected_abort = False
                try:
                    result = launch(r)
                except RuntimeError as error:
                    expected_abort = label == 'E0 signing' and 'System Properties' in str(error)
                    if not expected_abort:
                        raise

            keyboard = 'usb' if usb else 'ps2'
            inputs = [event for event in events if event[0] != 'capture']
            if run_frame is run:
                command = {'E0 setup': 'E0SETUP.CMD', 'E0 elevation': 'cmd /c E0SETUP.CMD',
                           'E0 signing': 'sysdm.cpl',
                           'E0 USB keyboard': 'D:\\E0KBD.CMD ' + r.tokens.get('kbd', ''),
                           'matrix NT setup': 'MLEG.CMD'}[label]
                enter = 'ctrl-shift-ret' if label == 'E0 elevation' else 'ret'
                check(label + ' matches a fresh Run dialog before each input',
                      events[:2] == [('capture', desktop), (keyboard, 'meta_l-r')]
                      and inputs == [(keyboard, 'meta_l-r'), (keyboard, 'home'),
                                     (keyboard, 'shift-end')]
                      + [(keyboard + ' text', char) for char in command] + [(keyboard, enter)]
                      and all(events[i - 1] == ('capture', run) for i in range(2, len(events))
                              if events[i][0] != 'capture'))
            elif desktop_frame is desktop:
                check(label + ' withholds text and Enter after Win+R leaves the desktop',
                      inputs and all(event == (keyboard, 'meta_l-r') for event in inputs)
                      and not r.signing_key.called and expected_abort == (label == 'E0 signing')
                      and (label not in ('E0 setup', 'matrix NT setup') or result is False))
            else:
                reason = 'screen capture unavailable' if desktop_frame is None else 'no matching desktop-10 template'
                check(label + ' withholds all input: ' + reason,
                      not inputs and not r.signing_key.called
                      and expected_abort == (label == 'E0 signing')
                      and any(reason in call.args[0] for call in r.note.call_args_list))

    # Missing captures must never enter either frame consumer.
    with patch.object(r.watcher, 'capture', return_value=None), \
            patch.object(r.watcher, 'unrecognised') as unmatched, \
            patch.object(screens, 'run_desktop_match') as match:
        check('Win+R handles a missing capture before matching or saving it',
              r.open_run(r.watcher) is False and not unmatched.called and not match.called)

    with patch.dict(screens.FIXED_TEMPLATES, {'desktop-10': template}), \
            patch.object(r.watcher, 'capture', side_effect=[run, desktop]), \
            patch.object(screens, 'window_match', side_effect=lambda frame, kind:
                         (0, 0) if frame is run and kind == 'run' else None), \
            patch.object(q, 'send_chord') as key, patch.object(rm.time, 'sleep'):
        check('a stale Run window is dismissed before a fresh desktop authorizes the retry',
              r.open_run(r.watcher)
              and [call.args[1] for call in key.call_args_list] == ['esc', 'meta_l-r'])


def capture_checks(sc):
    from pathlib import Path
    from types import SimpleNamespace
    from unittest.mock import Mock
    import capture_shell_template as capture
    import run_e0
    def frame(profile, offset, width=None, height=None):
        if width is None:
            (width, height), *_ = capture.CAPTURE_GRID[profile]
        c = Canvas(width, height, BLACK)
        x, bottom, width, height = sc.SHELL_MENU_BOXES[sc.SHELL_MENU_TEMPLATES[profile]]
        y = c.h - bottom
        for row in range(16):
            c.rect(x, y + row, x + width, y + row + 1, (39 + row, 75, 128))
        c.rect(x, y + height - 8, x + width, y + height, (offset, 0, 0))
        return c.screen()

    def field(screen, text_x, *, caret=None):
        rgb = bytearray(screen.rgb)
        for y in range(screen.h - 56, screen.h - 41):
            row = y * screen.w
            rgb[(row + 14) * 3:(row + 225) * 3] = b'\xff' * (211 * 3)
            if caret is not None:
                rgb[(row + caret) * 3:(row + caret + 1) * 3] = b'\0' * 3
            if screen.h - 53 <= y < screen.h - 44:
                rgb[(row + text_x) * 3:(row + text_x + 1) * 3] = b'\0' * 3
        return q.Screen(screen.w, screen.h, bytes(rgb))

    def selection(screen, text_x, end):
        rgb = bytearray(screen.rgb)
        for y in range(screen.h - 56, screen.h - 41):
            for x in range(14, end):
                i = (y * screen.w + x) * 3
                rgb[i:i + 3] = (b'\xff\xff\xff' if x == text_x and y == screen.h - 50
                                else bytes((51, 153, 255)))
        return q.Screen(screen.w, screen.h, bytes(rgb))

    def change_pixel(screen, x, y):
        i = (y * screen.w + x) * 3
        return q.Screen(screen.w, screen.h, screen.rgb[:i] + bytes((1, 2, 3)) + screen.rgb[i + 3:])

    desktop_canvas = Canvas(1024, 768, BLACK)
    desktop_canvas.rect(967, 742, 979, 751, GREY)
    desktop_canvas.rect(985, 753, 1003, 760, WHITE)
    names = {'vista': 'start-search-vista', 'vista64': 'start-search-vista64', '8164': 'winx-menu-8164'}
    check('the three capture profiles have distinct menu template names', sc.SHELL_MENU_TEMPLATES == names)
    for profile, kind in names.items():
        desktop = Canvas(800, 600, BLACK).screen() if profile == 'vista' else desktop_canvas.screen()
        menu = frame(profile, 10)
        varied = menu
        search = []
        variants = []
        closing = [desktop]
        if profile != '8164':
            focused = field(menu, 45, caret=14)
            empty = field(menu, 45)
            queries = [field(menu, x) for x in (18, 22, 26)]
            variants = queries
            varied = queries[0]
            focus_cmd, focus_d = field(menu, 18, caret=31), field(menu, 22, caret=28)
            selected_cmd, selected_d = selection(menu, 18, 31), selection(menu, 22, 28)
            search = [focused, queries[0], focus_cmd, selected_cmd, queries[1],
                      focus_d, selected_d, queries[2]]
            menu = focused
            if profile == 'vista64':
                closing.insert(0, empty)
        opening = [desktop, menu, menu]
        before_escape = variants[-1] if variants else menu
        pins = {profile: capture.vista_search(menu)[0]} if variants else {}
        digests = dict(zip(capture.VISTA_SEARCH_QUERIES, (capture.vista_search(s)[0] for s in variants)))
        size, tray, *_ = capture.CAPTURE_GRID[profile]
        sample = capture.sample_screen(desktop)
        sample_pin = hashlib.sha256(b''.join(
            row for box in capture.capture_desktop_boxes(tray)
            for row in capture.rectangle_rows(sample, box))).hexdigest()
        grid = {profile: (size, tray, sample_pin)}
        with tempfile.TemporaryDirectory() as directory, patch.object(sc, 'TEMPLATE_DIR', directory), \
                patch.dict(capture.CAPTURE_GRID, grid), patch.dict(capture.VISTA_EMPTY_SEARCH, pins), \
                patch.dict(capture.VISTA_SEARCH_QUERIES, digests):
            job = Path(directory)
            output = job / 'fixtures'
            for name, scr in (('desktop', desktop), ('menu', menu), *enumerate(variants)):
                q.write_png(job / (str(name) + '.png'), scr)
            screenshot_args = [profile, '--screenshot', str(job / 'menu.png')]
            desktop_args = ['--desktop', str(job / 'desktop.png')]
            for index in range(len(variants)):
                desktop_args.extend(('--verify', str(job / (str(index) + '.png'))))
            check(kind + ' is withheld before its PNG has been captured',
                  not sc.input_match(menu, kind) and sc.load_captured_template(kind) is None)
            check(kind + ' screenshot mode writes exactly the expected PNGs',
                  capture.main(screenshot_args + desktop_args + ['--out', str(output)]) == 0
                  and {p.name for p in output.iterdir()} == ({kind + '.png', 'desktop-vista64.png'}
                                                            if profile == 'vista64' else {kind + '.png'}))
            with patch('sys.stderr'):
                try:
                    capture.main(screenshot_args + ['--out', str(job / 'menu-only')])
                except SystemExit as error:
                    check(profile + ' requires the desktop screenshot', error.code == 2)
                else:
                    check(profile + ' requires the desktop screenshot', False)
            invalid = [('unpinned desktop', menu, menu, variants)]
            if variants:
                invalid.extend((
                    ('unfocused empty search field', desktop, empty, variants),
                    ('wrong empty search text', desktop, focus_cmd, variants),
                    ('missing query frame', desktop, menu, variants[:-1]),
                    ('wrong query text', desktop, menu, variants[::-1]),
                ))
            for label, supplied_desktop, supplied_menu, supplied_variants in invalid:
                try:
                    capture.make_templates(profile, supplied_desktop, supplied_menu, supplied_variants)
                except ValueError:
                    accepted = False
                else:
                    accepted = True
                check(kind + ' rejects screenshot input with ' + label, not accepted)

            if profile == 'vista':
                before = (output / (kind + '.png')).read_bytes()
                with patch.object(capture.tempfile, 'gettempdir', return_value=directory):
                    check('default capture output goes to a new job folder',
                          capture.main(screenshot_args + desktop_args) == 0
                          and len(list(job.glob('shell-templates-*-output/' + kind + '.png'))) == 1
                          and not (job / (kind + '.png')).exists())
                with patch('sys.stderr'):
                    try:
                        capture.main(screenshot_args + desktop_args + ['--out', str(output)])
                    except SystemExit as error:
                        check('capture refuses to replace an existing output',
                              error.code == 1 and (output / (kind + '.png')).read_bytes() == before)
                    else:
                        check('capture refuses to replace an existing output', False)
            with patch.object(sc, 'TEMPLATE_DIR', str(output)):
                check(kind + ' loads and matches the crop across a text change',
                      sc.load_captured_template(kind) is not None
                      and sc.input_match(menu, kind) and sc.input_match(varied, kind))
                check(kind + ' refuses an ordinary desktop',
                      not sc.input_match(desktop, kind))
                saved = sc.load_captured_template(kind)
                check(kind + ' masks desktop pixels and retains the menu controls',
                      saved is not None and saved.px(0, 17) == (255, 0, 255)
                      and saved.px(0, saved.h - 1) == (10, 0, 0)
                      and saved.px(0, 0) == (39, 75, 128))
                if profile == 'vista64':
                    saved = q.read_rig_png(output / 'desktop-vista64.png')
                    check('the captured Vista x64 desktop blanks the clock and tray',
                          desktop.px(970, 745) == GREY and desktop.px(990, 755) == WHITE
                          and saved.rgb == Canvas(1024, 768, BLACK).screen().rgb
                          and sc.input_match(desktop, 'desktop-vista64')
                          and not sc.input_match(menu, 'desktop-vista64'))
                rig = object.__new__(run_e0.Reading)
                rig.a = SimpleNamespace(guest=profile)
                rig.qmp, rig.layout, rig.dir, rig.shots = 1234, 'dvorak', directory, directory
                rig.note, rig.shot = Mock(), Mock()
                rig.answer_consent = Mock(return_value=True)
                rig.submit_admin_console = Mock(return_value=True)
                consent = 'winx' if profile == '8164' else 'alt-c'
                desktop_kind = sc.desktop_kind(profile)
                desktop_template = ((desktop.w, desktop.h), ((0, 0, desktop.w, desktop.h),),
                                    desktop.digest())
                with patch.dict(sc.FIXED_TEMPLATES, {desktop_kind: desktop_template}), \
                        patch.object(run_e0, 'screens', sc), patch.object(q, 'grab',
                            side_effect=[desktop, menu, varied, menu]), \
                        patch.object(q, 'send_chord') as keys, patch.object(q, 'send_text') as text, \
                        patch.object(q, 'serial_lines', return_value=['E0 SETUP OK']), \
                        patch.object(capture.time, 'sleep'):
                    rig.elevated_box('DE', consent)
                if profile == '8164':
                    check('8.1 setup selects the checked Win+X menu entry',
                          [call.args[1] for call in keys.call_args_list] == ['meta_l-x', 'a']
                          and rig.submit_admin_console.call_args_list[0].args == ('DE',))
                else:
                    check(profile + ' setup uses its own Start-search template on each key',
                          [call.args[1] for call in keys.call_args_list] == ['meta_l', 'ctrl-shift-ret']
                          and [call.args[1] for call in text.call_args_list] == list('DE')
                          and rig.answer_consent.called)
                with patch.dict(sc.FIXED_TEMPLATES, {desktop_kind: desktop_template}), \
                        patch.object(run_e0, 'screens', sc), \
                        patch.object(q, 'grab', side_effect=[menu, desktop]), \
                        patch.object(q, 'send_chord') as keys, patch.object(capture.time, 'sleep'):
                    shortcut = 'meta_l-x' if profile == '8164' else 'meta_l'
                    opened = rig.open_shell_menu(rig.setup_watcher(), desktop_kind, kind, shortcut)
                check(kind + ' retry dismisses the stale menu before checking the desktop',
                      opened and [call.args[1] for call in keys.call_args_list] == ['esc', shortcut])
                (output / (kind + '.png')).write_bytes(b'broken')
                check(kind + ' remains withheld with a malformed PNG',
                      not sc.input_match(menu, kind))

            live = job / 'live'
            with patch.object(sc, 'TEMPLATE_DIR', str(live)), \
                    patch.object(q, 'grab', side_effect=[desktop, desktop, *opening, *search,
                                                        before_escape, *closing]), \
                    patch.object(q, 'send_chord') as key, patch.object(q, 'send_text') as text, \
                    patch.object(capture.time, 'sleep'):
                check(kind + ' live output loads from its job directory',
                      capture.main([profile, '--qmp', '1234', '--out', str(live)]) == 0
                      and sc.input_match(varied, kind))
                if profile == '8164':
                    check('live capture opens and dismisses Win+X and types no search',
                          not text.called and [call.args[1:] for call in key.call_args_list]
                          == [('meta_l-x', 'qwerty'), ('esc', 'qwerty')])
                else:
                    check(profile + ' live capture samples Dvorak search and dismisses Start',
                          [call.args[1:] for call in key.call_args_list] ==
                          [(('ctrl-esc' if profile == 'vista64' else 'meta_l'), 'dvorak'),
                           ('ctrl-a', 'dvorak'), ('ctrl-a', 'dvorak'),
                           ('esc', 'dvorak')] + ([('meta_l', 'dvorak')] if profile == 'vista64' else [])
                          and [call.args[1:] for call in text.call_args_list] ==
                          [(word, 'dvorak') for word in ('cmd', 'D:', 'E:')]
                          and sc.input_match(menu, kind))
            if profile == 'vista':
                for description, search_frames, expected_text, expected_keys in (
                        ('unfocused field', [empty] * 9, [], ['meta_l']),
                        ('dropped query', [focused, empty], ['cmd'], ['meta_l']),
                        ('focus lost before Ctrl+A', [*search[:2], queries[0]] + [queries[0]] * 8,
                         ['cmd'], ['meta_l']),
                        ('focus lost before replacement text', [*search[:3], queries[0]] + [queries[0]] * 8,
                         ['cmd'], ['meta_l', 'ctrl-a']),
                        ('wrong replacement', [*search[:4], queries[0]],
                         ['cmd', 'D:'], ['meta_l', 'ctrl-a']),
                        ('menu lost before Escape', [*search, desktop],
                         ['cmd', 'D:', 'E:'], ['meta_l', 'ctrl-a', 'ctrl-a']),
                        ('unknown foreground after Escape',
                         [*search, before_escape, Canvas(800, 600, WHITE).screen()],
                         ['cmd', 'D:', 'E:'], ['meta_l', 'ctrl-a', 'ctrl-a', 'esc'])):
                    failed_output = job / 'failed'
                    with patch.object(q, 'grab', side_effect=[desktop, desktop, *opening, *search_frames]), \
                            patch.object(q, 'send_chord') as key, patch.object(q, 'send_text') as text, \
                            patch.object(capture.time, 'sleep'), patch('sys.stderr'):
                        try:
                            capture.main([profile, '--qmp', '1234', '--out', str(failed_output)])
                        except SystemExit as error:
                            check(description + ' stops capture', error.code == 1
                                  and not failed_output.exists()
                                  and [call.args[1] for call in key.call_args_list] == expected_keys
                                  and [call.args[1] for call in text.call_args_list] == expected_text)
                        else:
                            check(description + ' stops capture', False)
    vista_kind = names['vista']
    vista_desktop = Canvas(800, 600, BLACK).screen()
    vista_menu = frame('vista', 10, 800, 600)
    vista_varied = change_pixel(vista_menu, 303, 509)
    template = capture.menu_template(vista_kind, vista_menu, desktop=vista_desktop, variants=(vista_varied,))
    off_grid = frame('vista', 10, 800, 550)
    off_grid_patch = capture.menu_template(vista_kind, off_grid)
    check('Vista balloon mask is confined to the measured rectangle',
          off_grid_patch.px(41, 0) == (39, 75, 128)
          and off_grid_patch.px(40, 48) == (10, 0, 0)
          and off_grid_patch.px(41, 48) == (255, 0, 255)
          and template.px(41, 0) == (255, 0, 255))
    for y in (509, 526):
        try:
            capture.menu_template(vista_kind, vista_menu, desktop=vista_desktop,
                                  variants=(change_pixel(vista_menu, 302, y),))
        except ValueError as error:
            rejected = f'(302, {y})' in str(error)
        else:
            rejected = False
        check('a variant cannot hide a changed pixel outside the balloon at y=' + str(y), rejected)
    try:
        tuple(capture.rectangle_rows(vista_desktop, (799, 0, 2, 1)))
    except ValueError:
        bounded = True
    else:
        bounded = False
    check('rectangle reads cannot cross the frame edge', bounded)
    for frames in ((off_grid, off_grid, ()), (off_grid, vista_menu, ()),
                   (vista_desktop, vista_menu, (off_grid,))):
        try:
            capture.make_templates('vista', *frames)
        except ValueError as error:
            check('screenshot capture requires each frame to use the pinned grid', '800x600' in str(error))
        else:
            check('screenshot capture requires each frame to use the pinned grid', False)
    for label, frames, expected_keys in (
            ('still open after Escape', [vista_varied, vista_desktop], ['meta_l']),
            ('already closed', [vista_desktop], []),
            ('unknown foreground', [Canvas(800, 600, WHITE).screen()], []),
            ('still open after toggle', [vista_menu, vista_menu], ['meta_l'])):
        with patch.object(q, 'grab', side_effect=frames) as grab, \
                patch.object(q, 'send_chord') as keys, patch.object(capture.time, 'sleep'):
            final = capture.desktop_after_escape('vista', 1234, 'unused.ppm', template,
                                                 lambda screen: screen is vista_desktop)
        check('Vista post-Escape: ' + label,
              final is frames[-1]
              and [call.args[1] for call in keys.call_args_list] == expected_keys
              and grab.call_count == len(frames))

    rig.a = SimpleNamespace(guest='7')
    with patch.object(q, 'grab') as grab, patch.object(q, 'send_chord') as keys:
        check('alt-c on an unsupported profile cannot fall back to Windows 7',
              rig.elevated_box('DE', 'alt-c') is False and not grab.called and not keys.called)

    for profile, shortcut, layout in (('vista', 'meta_l', 'dvorak'),
                                      ('8164', 'meta_l-x', 'qwerty')):
        baseline = vista_desktop if profile == 'vista' else desktop
        with patch.object(q, 'grab', return_value=baseline), \
                patch.object(q, 'send_chord') as keys, patch.object(q, 'send_text') as text, \
                patch.object(capture.time, 'sleep'):
            try:
                capture.capture_live(profile, 1234, 'unused.ppm', desktop_check=Mock(side_effect=[True, False]))
            except ValueError as error:
                reason = str(error)
            else:
                reason = ''
        check(profile + ' live capture refuses a menu frame identical to the desktop',
              'did not show stable menu pixels' in reason and not text.called)
        check(profile + ' live capture withholds Esc when the menu was not seen',
              [call.args for call in keys.call_args_list]
              == [(1234, shortcut, layout)])

    for profile in ('vista', '8164'):
        baseline = vista_desktop if profile == 'vista' else desktop
        first, settled = frame(profile, 10), frame(profile, 20)
        with patch.object(q, 'send_chord') as keys, patch.object(capture.time, 'sleep'):
            observe = Mock(side_effect=[first, settled, settled])
            result, _ = capture.open_menu(profile, 1234, baseline, observe)
        check(profile + ' waits for matching crops after the first painted menu',
              result is settled and observe.call_count == 3 and keys.call_count == 1)

    with tempfile.TemporaryDirectory() as directory:
        output = Path(directory) / 'crops'
        with patch.object(q, 'grab', return_value=vista_desktop), \
                patch.object(q, 'send_chord') as keys, patch('sys.stderr'):
            try:
                capture.main(['vista', '--qmp', '1234', '--out', str(output)])
            except SystemExit as error:
                check('standalone live capture rejects an unpinned desktop before input',
                      error.code == 1 and not keys.called and not output.exists())
            else:
                check('standalone live capture rejects an unpinned desktop before input', False)

        write_png = q.write_png
        for conflict in (False, True):
            def write(path, screen):
                check('crop files are staged outside the final directory', not output.exists())
                if path.name == 'second.png':
                    if not conflict:
                        raise OSError('simulated failure writing the second PNG')
                    output.mkdir()
                    (output / 'other').write_bytes(b'competing output')
                write_png(path, screen)

            with patch.object(q, 'write_png', side_effect=write):
                try:
                    capture.publish_templates(output, {'first': template, 'second': template})
                except OSError:
                    check('failed publication exposes no partial crop set',
                          list(Path(directory).iterdir()) == ([output] if conflict else [])
                          and (not conflict or [p.name for p in output.iterdir()] == ['other']))
                else:
                    check('failed publication exposes no partial crop set', False)

    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory) / 'template.png'
        q.write_png(path, desktop)
        data = path.read_bytes()
        for label, payload in (('truncated', data[:-1]),
                               ('foreign chunk', data[:12] + b'acTL' + data[16:]),
                               ('bad checksum', data[:29] + bytes([data[29] ^ 1]) + data[30:])):
            path.write_bytes(payload)
            try:
                q.read_rig_png(path)
            except ValueError:
                check('rig PNG reader rejects ' + label, True)
            else:
                check('rig PNG reader rejects ' + label, False)
        q.write_png(path, desktop)
        kind = 'desktop-vista64'
        path.rename(path.with_name(kind + '.png'))
        path = path.with_name(kind + '.png')
        with patch.object(sc, 'TEMPLATE_DIR', directory):
            old = path.stat()
            first = sc.load_captured_template(kind)
            data = path.read_bytes()
            path.write_bytes(data[:-1] + bytes([data[-1] ^ 1]))
            os.utime(path, ns=(old.st_atime_ns, old.st_mtime_ns))
            check('a same-size PNG replacement with the original mtime is re-read',
                  first is not None and sc.load_captured_template(kind) is None)


def modal_evidence(sc, root):
    # Pillow is needed only for replaying the external PNG evidence.
    from pathlib import Path
    from types import SimpleNamespace
    from PIL import Image

    def load(path):
        with Image.open(root / path) as png:
            im = png.convert('RGB')
            return q.Screen(*im.size, im.tobytes())

    def change_pixel(screen, x, y):
        offset = (y * screen.w + x) * 3
        pixels = bytearray(screen.rgb)
        pixels[offset] ^= 0xff
        return q.Screen(screen.w, screen.h, pixels)

    root = Path(root)
    r3 = 'sleepkeep/98se/sk-fix98r3-98se-matrix/screens/'
    with patch.object(q, 'send_chord') as key, patch.object(q, 'hmp') as click, \
            patch.object(q, 'send_text') as typed, patch.object(q, 'write_png'), \
            patch.object(sc.time, 'sleep'):
        messages = []
        watch = sc.ModalWatcher(1234, 'qwerty', '9x', HERE, messages.append)
        for i in range(1, 19):
            watch.look9x(load(r3 + 'b1-w%03d-bluemsg.png' % i))
        check('all 18 r3 boot-1 desktop captures send no key',
              not key.called and not click.called and not typed.called
              and any('modal not recognised' in line for line in messages))

        for filename in ('b2-w027-bluemsg.png', 'b2-w028-bluemsg.png',
                         'b2-w029-bluemsg.png', 'b2-w030-bluemsg.png'):
            key.reset_mock()
            watch.look9x(load(r3 + filename))
            check(filename + ' is answered with Escape',
                  key.call_args_list == [((1234, 'esc', 'qwerty'), {})])

        # Keep a matching title but remove the actual message prompt.
        disk = load(r3 + 'b2-w030-bluemsg.png')
        offset = 258 * disk.w * 3
        decoy = q.Screen(disk.w, disk.h, disk.rgb[:offset] +
                         bytes(NAVY) * (disk.w * (disk.h - 258)))
        key.reset_mock()
        watch.look9x(decoy)
        watch.look9x(decoy)
        check('blue decoy with a copied title sends no key', not key.called
              and 'modal not recognised' in messages[-1])

        cases9x = (
            (r3 + 'setup-w001-wizard.png', 'wizard'),
            ('buildclean/pfw98/fixtures/me-w001-wizard.png', 'wizard'),
            (r3 + 'b2-w016-insert-disk.png', 'insert-disk'),
            (r3 + 'b2-w017-copy-files.png', 'copy-files'),
            ('decisions/x4p/runs/decisions.x4y-98se-xhci98/98se/screens/'
             'b4-w007-insert-disk-copy.png', 'insert-disk-copy'),
            ('buildclean/pfw98/fixtures/me-restart.png', 'restart'),
        )
        for path, kind in cases9x:
            key.reset_mock()
            typed.reset_mock()
            s = load(path)
            watch.copy_typed = 0
            watch.copy_dirs = ['D:\\TEST']
            with patch.object(watch, 'capture', return_value=s):
                watch.look9x(s)
                watch.look9x(s)
            commands = [c.args[1] for c in key.call_args_list]
            copy = kind.endswith('copy') or kind == 'copy-files'
            check(kind + ' matches and gets its answer',
                  sc.modal98(s) == kind
                  and commands == (['home', 'shift-end', 'ret'] if copy else ['ret'])
                  and ''.join(c.args[1] for c in typed.call_args_list) ==
                  ('D:\\TEST' if copy else ''))
        key.reset_mock()
        typed.reset_mock()
        watch.copy_typed = 0
        s = load(r3 + 'b2-w017-copy-files.png')
        with patch.object(watch, 'capture', side_effect=[s, decoy]):
            watch.look9x(s)
            watch.look9x(s)
        check('copy typing stops immediately when the active dialog changes',
              [c.args[1] for c in key.call_args_list] == ['home'] and not typed.called)

        xp = 'auditfix/rigT/keyguard-fixtures/'
        xp_pages = ('auditfix/rigT/cand/af5/stage/runs/'
                    'auditfix-T-af5.auditfix.xp-hub-report/xp/screens/')
        cases_xp = (
            (xp + 'xp-hardware-installation.png', ['alt-c']),
            (xp + 'xp-software-installation.png', ['alt-c']),
            (xp + 'xp-logo-unfocused.png', []),
            (xp_pages + 'install-w003-fnh-page.png', ['ret']),
            (xp_pages + 'install-w004-fnh-page.png', ['ret']),
            ('pkgset/guest/g8/runs/pkgset-guest8-final.pkgset.l5/xp/screens/'
             'install-a-w004-fnh-no-driver.png', ['esc']),
            ('nvme34t/cxA-runs/nvme34t-a-w2k-ship/screens/install-w002-sig2k.png', ['ret']),
            ('win-next8/remote/a/2000/screens/b2-w001-sig2k.png', ['ret']),
        )
        watch = sc.ModalWatcher(1234, 'qwerty', 'xp', HERE, messages.append)
        for path, keys in cases_xp:
            key.reset_mock()
            s = load(path)
            with patch.object(watch, 'capture', return_value=s):
                watch.lookxp(s)
            check(path.rsplit('/', 1)[-1] + ' has the expected XP/2000 action',
                  [c.args[1] for c in key.call_args_list] == keys)

        initial = load(xp + 'xp-fnh.png')
        # The change is in the former crop at the privacy link. A
        # focus change there must not invalidate the page's fixed text.
        after_alt_t = change_pixel(initial, 223, 163)
        key.reset_mock()
        with patch.object(watch, 'capture', return_value=after_alt_t):
            watch.lookxp(initial)
        check('XP Internet page survives a change at the privacy link',
              [c.args[1] for c in key.call_args_list] == ['alt-t', 'ret'])
        key.reset_mock()
        with patch.object(watch, 'capture', return_value=decoy):
            watch.lookxp(initial)
        check('XP Internet page losing focus gets no Enter',
              [c.args[1] for c in key.call_args_list] == ['alt-t'])

        w2k = 'newrigs/results/newrigs-uas-2000-xhci-r2/screens/'
        for page in ('b2-w001-fnh', 'b2-w002-fnh-page', 'b2-w003-fnh-page',
                     'b2-w004-fnh-page', 'b2-w005-fnh-page'):
            key.reset_mock()
            watch.lookxp(load(w2k + page + '.png'))
            check(page + ' is a Windows 2000 wizard page and gets Enter',
                  [c.args[1] for c in key.call_args_list] == ['ret'])

        sys.path.insert(0, os.path.join(HERE, 'power'))
        from run_power import Win7StandbyWatch
        watch = Win7StandbyWatch(1234, 'qwerty', 'nt6', HERE, messages.append)
        watch.prefix = 'b1-'
        key.reset_mock()
        click.reset_mock()
        watch.looknt6(load('sleepkeep/wga-stuck.png'))
        check('archived foreground WGA closes without a publisher click',
              [c.args[1] for c in key.call_args_list] == ['alt-f4'] and not click.called)
        for name in ('x98regress/results/x98r2-w7',
                     'os-gaps/tbnet/results/osgaps-sk-e1-vista-r3',
                     'os-gaps/tbnet/results/osgaps-sk-e1-w10x86-r2'):
            click.reset_mock()
            watch.looknt6(load(name + '/screens/b1-w001-unsigned.png'))
            check(name + ' publisher template gets one click',
                  [c.args[1] for c in click.call_args_list] == ['mouse_button 1', 'mouse_button 0'])


        matrix_dir = os.path.join(HERE, 'matrix')
        sys.path.insert(0, matrix_dir)
        import run_matrix
        rig = object.__new__(run_matrix.Matrix)
        rig.qmp, rig.layout = 1234, 'qwerty'
        rig.shots, rig.note = HERE, messages.append
        run_cases = (
            'auditfix/rigT/keyguard-fixtures/98-run.png',
            'auditfix/rigT/keyguard-fixtures/xp-run.png',
            'x98regress/results/x98r2-2k/screens/x31ring-kbd-run-1.png',
            'plat1b/remote/me/screens/kbd-run-1.png',
            'x98regress/results/x98r2-w7/screens/x31ring-kbd-run-1.png',
            'treeread/results/treeread-tree-vista-r2/screens/kbd-first-run-1.png',
            'win-next15/readings/xp64-release/screens/kbd-run-1.png',
            'os-gaps/tbnet/results/osgaps-sk-e1-w10x86-r2/screens/setup-run-0.png',
            'os-gaps/tbnet/results/osgaps-sk-e1-w10x64-r2/screens/setup-run-0.png',
            'os-gaps/rdcu/results/osgaps-sk-rdcu-81-p5/screens/kbd-run-1.png',
        )
        for path in run_cases:
            key.reset_mock()
            s = load(path)
            with patch.object(q, 'grab', return_value=s):
                submitted = rig.setup_input(rig.setup_watcher(), 'run', 'ret')
            check(path + ' confirms the Run window',
                  submitted and [c.args[1] for c in key.call_args_list] == ['ret'])

        cases_consent = (
            ('alt-c', 'alt-c',
             'os-gaps/tbnet/results/osgaps-sk-e1-vista-r3/screens/setup-consent.png'),
            ('alt-y', 'alt-y',
             'os-gaps/tbnet/results/osgaps-sk-e1-w7/screens/setup-consent.png'),
            ('runbox', 'alt-y',
             'os-gaps/tbnet/results/osgaps-sk-e1-w10x86-r2/screens/setup-consent-0-0.png'),
            ('winx', 'alt-y',
             'os-gaps/rdcu/results/osgaps-sk-rdcu-81-p5/screens/setup-consent.png'),
        )
        for mode, answer, path in cases_consent:
            key.reset_mock()
            with patch.object(q, 'grab', return_value=load(path)):
                submitted = rig.answer_consent(mode, answer)
            check(mode + ' consent matches the command processor and gets its answer',
                  submitted and [c.args[1] for c in key.call_args_list] == [answer])
        key.reset_mock()
        # Keep the active UAC template's caption and approval prompt
        # but change a pixel of the expected command processor name.
        consent = load(cases_consent[1][2])
        with patch.object(q, 'grab', return_value=change_pixel(consent, 239, 280)):
            check('setup consent with a different application bitmap sends no key',
                  not rig.answer_consent('alt-y', 'alt-y') and not key.called)

        win7 = ('wininst/WSB2-stage/runs/final.wininst.wsb2-w7-xhci-bot/'
                'reading/7/screens/')
        desktop7 = load(win7 + 'setup-desktop.png')
        search_d = load(win7 + 'setup-search-dvorak-D.png')
        search_e = load(win7 + 'setup-search-dvorak-E.png')
        search_decoy = change_pixel(search_d, 269, 525)
        reading = object.__new__(run_matrix.run_e0.Reading)
        reading.qmp, reading.layout = 1234, 'dvorak'
        reading.dir, reading.shots, reading.note = HERE, HERE, messages.append
        with patch.object(reading, 'shot'), patch.object(q, 'grab', side_effect=[
                desktop7, search_d, search_e, search_d, consent]):
            key.reset_mock()
            typed.reset_mock()
            launched = reading.elevated_box('DE', 'alt-y')
        check('Windows 7 matches Start search as the field text changes',
              launched and typed.call_args_list == [((1234, c, 'dvorak'), {}) for c in 'DE']
              and key.call_args_list == [((1234, k, 'dvorak'), {}) for k in
                                         ('meta_l', 'ctrl-shift-ret', 'alt-y')])

        for frames, sent in (([desktop7, search_decoy], ''),
                             ([desktop7, search_d, search_decoy], 'D'),
                             ([desktop7, search_d, search_e, search_decoy], 'DE')):
            with patch.object(q, 'grab', side_effect=frames):
                key.reset_mock()
                typed.reset_mock()
                launched = reading.elevated_box('DE', 'alt-y')
            check('Windows 7 refuses search decoy after %d characters' % len(sent),
                  launched is False and key.call_args_list == [((1234, 'meta_l', 'dvorak'), {})]
                  and typed.call_args_list == [((1234, c, 'dvorak'), {}) for c in sent]
                  and 'modal not recognised' in messages[-1])

        missing_sources = (
            ('alt-c', 'meta_l', 'treeread/res/treeread-tree-vista/screens/mouse-before-a.png',
             run_cases[5]),
            ('winx', 'meta_l-x',
             'os-gaps/rdcu/results/final.os-gaps.rdcu-81/screens/setup-desktop.png',
             cases_consent[3][2]),
        )
        profile81 = load(missing_sources[1][2])
        check('the 8164 mapping matches the archived desktop with the real 8.1 template',
              sc.desktop_kind('8164') == 'desktop-81' and sc.input_match(profile81, sc.desktop_kind('8164')))
        for mode, shortcut, desktop_path, wrong_menu in missing_sources:
            reading.a = SimpleNamespace(guest='vista' if mode == 'alt-c' else '8164')
            key.reset_mock()
            typed.reset_mock()
            with patch.object(q, 'grab', side_effect=[load(desktop_path), load(wrong_menu)]):
                launched = reading.elevated_box('DE', mode)
            check(mode + ' withholds menu input and identifies the missing or invalid PNG',
                  launched is False and key.call_args_list == [((1234, shortcut, 'dvorak'), {})]
                  and not typed.called and 'modal not recognised' in messages[-2]
                  and messages[-1].startswith('missing or invalid screen template: '))

        desktops9x = (
            ('98se', r3 + 'setup-desktop.png', run_cases[0], 605),
            ('me', 'plat1b/remote/me/screens/setup-desktop.png', run_cases[3], 604),
        )
        rig.p = {'family': '9x'}
        for guest, desktop_path, run_path, clock_x in desktops9x:
            rig.a = SimpleNamespace(guest=guest)
            desktop = load(desktop_path)
            run = load(run_path)
            changed_clock = change_pixel(desktop, clock_x, 465)
            with patch.object(q, 'grab', side_effect=[changed_clock] + [run] * 4):
                key.reset_mock()
                typed.reset_mock()
                rig.run_box('D')
            check(guest + ' matches desktop with a changed clock and checks each Run key',
                  key.call_args_list == [((1234, k, 'qwerty'), {}) for k in
                                         ('meta_l-r', 'home', 'shift-end', 'ret')]
                  and typed.call_args_list == [((1234, 'D', 'qwerty'), {})])
            mark = len(messages)
            changed = change_pixel(desktop, 320, 280)
            if guest == 'me':
                # ME accepts one pointer-sized change (screens.tolerant_match); a block as large as a dialog is refused.
                changed = desktop
                for dy in range(0, 60, 2):
                    changed = change_pixel(changed, 400, 300 + dy)
                    changed = change_pixel(changed, 460, 300 + dy)
            with patch.object(q, 'grab', return_value=changed):
                key.reset_mock()
                typed.reset_mock()
                rig.run_box('D')
            check(guest + ' refuses a changed desktop with the same taskbar',
                  not key.called and not typed.called and len(messages) == mark + 2
                  and 'modal not recognised' in messages[mark] and 'Win+R withheld' in messages[-1])
            with patch.object(q, 'grab', side_effect=[desktop, desktop]):
                key.reset_mock()
                rig.run_box('D')
            check(guest + ' withholds Run input when the dialog did not open',
                  key.call_args_list == [((1234, 'meta_l-r', 'qwerty'), {})] and not typed.called)

        rig.a = SimpleNamespace(guest='98se-sl')
        rig.dir = HERE
        with patch.object(q, 'grab', return_value=load(r3 + 'setup-desktop.png')):
            check('98se-sl requires its own setup-poller desktop template',
                  rig.setup_screen(rig.setup_watcher()) != 'desktop')
        key.reset_mock()
        typed.reset_mock()
        with patch.object(q, 'grab', return_value=load(run_cases[0])):
            rig.run_box('D')
        check('98se-sl only dismisses the archived stale Run dialog if it stays open',
              [call.args[1] for call in key.call_args_list] == ['esc']
              and not typed.called and 'Win+R withheld' in messages[-1])
        key.reset_mock()
        with patch.object(q, 'grab', return_value=load(
                'sleepkeep/98se/sk-fix98-98se-matrix/screens/kbd-0.png')), \
                patch.object(q, 'console_chord') as usb:
            opened = rig.open_run(rig.setup_watcher(), console=True)
        check('the archived 98 SE poller desktop authorizes Win+R on the USB keyboard',
              opened and [c.args[2] for c in usb.call_args_list] == ['meta_l-r'] and not key.called)

        for profile, path in (
            ('2000', 'vdulayout/rig/runs/vdulayout-2000-old-local/2000/screens/setup-desktop.png'),
            ('xp', 'plat1b/remote/xp/screens/setup-desktop.png'),
            ('xp64', 'win-next15/readings/xp64-release/screens/kbd-0.png'),
            ('764', 'os-gaps/tbnet/results/osgaps-sk-e1-w7x64-rq-rq-rq/screens/setup-desktop.png'),
            ('10', 'sweepfix/rigs/G7/power-runs/sf-g7-standby-10-keep/10/screens/setup-desktop.png'),
            ('1064pc', 'pkgset/guest/g5/runs/pkgset-guest5-bake.pkgset.g5/1064pc/screens/setup-desktop.png'),
        ):
            rig.a = SimpleNamespace(guest=profile)
            rig.p = run_matrix.run_e0.PROFILES[profile]
            key.reset_mock()
            with patch.object(q, 'grab', return_value=load(path)):
                opened = rig.open_setup_run(rig.setup_watcher())
            check(profile + ' archived desktop authorizes Win+R',
                  opened and [c.args[1] for c in key.call_args_list] == ['meta_l-r'])

        key.reset_mock()
        for name in ('2000', 'xp'):
            reading.layout = run_matrix.run_e0.PROFILES[name]['layout']
            reading.signing_key('properties', 'alt-s')
            reading.signing_key('signing', 'alt-i')
        check('E0 uses the selected Dvorak layout for the 2000 and XP signing keys',
              key.call_args_list == [((1234, k, 'dvorak'), {}) for k in ('alt-s', 'alt-i') * 2])

        properties = ('auditfix/rigT/cand/af5/stage/runs/'
                      'auditfix-T-af5.auditfix.xp-hub-quick/xp/screens/setup-sig-1.png')
        hardware = load(properties)
        key.reset_mock()
        with patch.object(q, 'grab', return_value=hardware):
            rig.signing_key('properties', 'alt-s')
        check('XP Hardware sheet gets its Driver Signing accelerator',
              [c.args[1] for c in key.call_args_list] == ['alt-s'])
        key.reset_mock()
        missing_button = change_pixel(hardware, 245, 431)
        with patch.object(q, 'grab', return_value=missing_button):
            try:
                rig.signing_key('properties', 'alt-s')
                rejected = False
            except RuntimeError:
                rejected = True
        check('System Properties caption without the Hardware control gets no key',
              rejected and not key.called)

        admin = 'os-gaps/rdcu/results/osgaps-sk-rdcu-81-p5/screens/setup-cmd.png'
        key.reset_mock()
        with patch.object(q, 'grab', return_value=load(admin)):
            submitted = rig.submit_admin_console('exit')
        check('Win+X administrator console receives the command',
              submitted and [c.args[1] for c in key.call_args_list] == ['ret'])

        menus = 'os-gaps/tbnet/results/osgaps-sk-e1-w7x64-rq-rq-rq/screens/'
        rig.dir = HERE
        rig.shot = lambda name: None
        key.reset_mock()
        with patch.object(q, 'grab', side_effect=[load(menus + suffix) for suffix in
                          ('bootmenu-1.png', 'bootmenu-1-chosen.png')]):
            booted = rig.boot_menu()
        check('boot menu selects Start Windows Normally only when highlighted',
              booted and [c.args[1] for c in key.call_args_list] == ['down', 'ret'])


def me_tolerant_checks(sc):
    """The ME desktop gate (screens.tolerant_match): the captured desktop with a pointer elsewhere, the poller's
    taskbar button and tray icons is the desktop; a dialog-sized change, two far-apart changes and a missing
    reference are not."""
    ref = q.read_rig_png(os.path.join(HERE, 'screen-templates', 'desktop-me.png'))

    def paint(screen, x0, y0, w, h, rgb=(255, 255, 255)):
        px = bytearray(screen.rgb)
        for y in range(y0, y0 + h):
            for x in range(x0, x0 + w):
                i = (y * screen.w + x) * 3
                px[i:i + 3] = bytes(rgb)
        return q.Screen(screen.w, screen.h, bytes(px))

    check('ME gate: the captured desktop matches', sc.run_desktop_match(ref, 'desktop-me'))
    check('ME gate: the tolerant reading alone also takes the captured desktop', sc.tolerant_match(ref, 'desktop-me'))
    sc._TOLERANT_REFERENCE.clear()
    with patch.dict(sc.FIXED_TEMPLATES, {'desktop-kinda': sc.FIXED_TEMPLATES['desktop-me']}),             patch.object(q, 'read_rig_png', return_value=ref):
        check('ME gate: a kind with a template and a PNG but no tolerant entry has no reference and no diff (no KeyError)',
              sc.tolerant_reference('desktop-kinda') is None and sc.tolerant_diff(ref, 'desktop-kinda')[0] is False)
    sc._TOLERANT_REFERENCE.clear()
    bare = sc.tolerant_reference('desktop-me')
    pointer = paint(bare, 560, 300, 12, 19)
    check('ME gate: a pointer elsewhere matches', sc.run_desktop_match(pointer, 'desktop-me'))
    button = paint(paint(bare, 177, 456, 160, 22, (0, 0, 128)), 540, 460, 16, 14)
    check('ME gate: a poller taskbar button and a tray icon match', sc.run_desktop_match(button, 'desktop-me'))
    both = paint(button, 620, 440, 12, 19)
    check('ME gate: those and the pointer at the bottom right match', sc.run_desktop_match(both, 'desktop-me'))
    arrow = paint(paint(bare, 560, 300, 12, 19), 561, 301, 6, 8, (0, 0, 0))
    check('ME gate: a black and white pointer matches', sc.run_desktop_match(arrow, 'desktop-me'))
    at_reference = paint(ref, 320, 240, 12, 19)
    check('ME gate: a pointer at the captured pointer position matches', sc.run_desktop_match(at_reference, 'desktop-me'))
    title = paint(ref, 200, 200, 28, 18, (0, 0, 128))
    check('ME gate: a 28 by 18 navy title bar piece is refused (not a pointer)',
          not sc.run_desktop_match(title, 'desktop-me'))
    box = paint(ref, 200, 200, 31, 31, (192, 192, 192))
    check('ME gate: a 31 by 31 grey message box piece is refused', not sc.run_desktop_match(box, 'desktop-me'))
    over_pointer = paint(ref, 314, 238, 36, 40, (192, 192, 192))
    check('ME gate: a 36 by 40 overlay over the captured pointer position is refused',
          not sc.run_desktop_match(over_pointer, 'desktop-me'))
    dialog = paint(ref, 150, 120, 340, 200, (192, 192, 192))
    check('ME gate: a dialog-sized change is refused', not sc.run_desktop_match(dialog, 'desktop-me'))
    small_dialog = paint(ref, 250, 200, 60, 40, (192, 192, 192))
    check('ME gate: a 60 by 40 change is refused', not sc.run_desktop_match(small_dialog, 'desktop-me'))
    # A dialog is never read as taskbar. One that reaches into the ignored
    # taskbar rows still differs outside them (its title bar and body), and the ignored rows are 25 pixels tall,
    # less than a dialog's title bar and one row of buttons, so no whole dialog fits in them.
    straddle = paint(ref, 190, 380, 300, 100, (192, 192, 192))
    check('ME gate: a dialog clipped by the taskbar rows is refused', not sc.run_desktop_match(straddle, 'desktop-me'))
    top = sc.TOLERANT_DESKTOPS['desktop-me'][1][-1][3] - sc.TOLERANT_DESKTOPS['desktop-me'][1][-1][1]
    check('ME gate: the ignored taskbar rows are shorter than any dialog (<= 25 rows)', top <= 25)
    two = paint(paint(bare, 100, 100, 12, 19), 500, 350, 12, 19)
    check('ME gate: two far-apart pointer-sized changes are refused', not sc.run_desktop_match(two, 'desktop-me'))
    check('ME gate: another size is refused', not sc.run_desktop_match(q.Screen(800, 600, bytes(800 * 600 * 3)), 'desktop-me'))
    check('ME gate: no screen is refused', not sc.run_desktop_match(None, 'desktop-me'))
    with patch.object(q, 'read_rig_png', side_effect=OSError('missing')):
        sc._TOLERANT_REFERENCE.clear()
        check('ME gate: no reference PNG means exact match only (a changed desktop is refused)',
              not sc.tolerant_match(pointer, 'desktop-me') and sc.fixed_match(ref, 'desktop-me'))
    sc._TOLERANT_REFERENCE.clear()
    ok, count, box, mask, _ = sc.tolerant_diff(dialog, 'desktop-me')
    check('ME gate: the diff mask marks the dialog in red and keeps the screen size',
          ok and count > 1000 and mask.w == 640 and mask.h == 480
          and mask.rgb[(200 * 640 + 300) * 3:(200 * 640 + 300) * 3 + 3] == bytes((255, 0, 0)))


def xp_qxl_desktop_checks(sc):
    fixture = Path(HERE, 'rigcore', 'corpus', 'uasfast3-xp-qxl-desktop.png.b64')
    ref = q.decode_rig_png(b64decode(fixture.read_bytes()))
    check('XP QXL desktop matches the captured 800x600 screen',
          sc.run_desktop_match(ref, 'desktop-xp'))

    canvas = Canvas(ref.w, ref.h, BLACK)
    canvas.rgb[:] = ref.rgb
    canvas.rect(672, 578, 688, 593, WHITE)
    canvas.rect(741, 581, 787, 589, WHITE)
    varied = canvas.screen()
    check('XP QXL desktop allows keyboard indicator and clock changes together',
          sc.run_desktop_match(varied, 'desktop-xp'))
    check('XP QXL desktop does not authorize input for XP x64',
          not sc.run_desktop_match(varied, 'desktop-xp64'))

    for x, y in ((400, 300), (2, 2), (55, 587), (688, 587), (724, 585), (787, 588), (799, 599)):
        changed = bytearray(varied.rgb)
        changed[(y * ref.w + x) * 3] ^= 1
        check('XP QXL desktop requires exact pixels at %d,%d' % (x, y),
              not sc.run_desktop_match(q.Screen(ref.w, ref.h, bytes(changed)), 'desktop-xp'))

    logs = []
    watcher = sc.ModalWatcher(1234, 'qwerty', 'xp', HERE, logs.append)
    canvas.rect(310, 230, 490, 370, WHITE)
    with patch.object(watcher, 'keep', return_value='screen.png'), patch.object(q, 'send_chord') as key:
        watcher.lookxp(canvas.screen())
        check('XP QXL watcher still records an unrecognized foreground',
              len(logs) == 1 and 'modal not recognised' in logs[0])
        watcher.lookxp(varied)
        check('XP QXL watcher idles on the desktop with no modal log or key',
              len(logs) == 1 and watcher.unmatched is None and not key.called)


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
        modal_checks(sc)
        run_shortcut_checks()
        capture_checks(sc)
        me_tolerant_checks(sc)
        xp_qxl_desktop_checks(sc)
        if args[:1] == ['--modal-evidence']:
            modal_evidence(sc, args[1])
    except Exception as e:      # an altered copy may break outright
        check('the checks run to the end (%s: %s)' % (type(e).__name__, e), False)
    print('%d checks, %d failures' % (len(RESULTS), RESULTS.count(False)))
    return 1 if False in RESULTS else 0


if __name__ == '__main__':
    sys.exit(main())
