"""Replay confirmed and rejected input on captured 9x and XP screens."""
import base64
import sys
from functools import lru_cache
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent)]

from guest_stage import HELPER_RECEIPT, HELPER_SHA256
from guarded import EXPLORER_98_BOXES, EXPLORER_98_HASH, Watcher, dialog98, fnh_page
import keyguard
import qemuguest as q
from run_e0 import screens
from setup_guest import SetupGuest
from titlerefs import REFS
from pngread import read_png

fixtures = HERE / 'fixtures' / 'keyguard'
keyguard.install(q, screens, REFS)

FAILS = []


def ok(c, msg):
    print(('ok   ' if c else 'FAIL ') + msg)
    if not c:
        FAILS.append(msg)


@lru_cache(maxsize=None)
def png(name):
    return read_png(base64.b64decode((fixtures / (name + '.b64')).read_bytes()), q.Screen)


ok(q.send_chord._stress_guarded, 'keyguard installed on the shared input path')

# 1. Title recognition of every fixture.
want = {
    '98-wizard.png': 'Add New Hardware Wizard', '98-insert-disk.png': 'Insert Disk',
    '98-copy-files.png': 'Copying Files...', '98-restart.png': 'System Settings Change',
    '98-new-hardware-found.png': 'New Hardware Found', '98-run.png': 'Run', '98-desktop.png': None,
    '98-rc8-run-missed.png': None, '98-rc8-run-open.png': 'Run',
    'xp-fnh.png': 'Found New Hardware Wizard', 'xp-system-properties.png': 'System Properties',
    'xp-driver-signing.png': 'Driver Signing Options', 'xp-run.png': 'Run', 'xp-desktop.png': None,
    'xp-run-autocomplete.png': 'Run', 'xp-run-unavailable.png': 'Run', 'xp-run-cannot-find-e.png': 'E',
    'xp-hardware-installation.png': 'Hardware Installation', 'xp-software-installation.png': 'Software Installation',
}
for name, title in want.items():
    got = keyguard.active_title(png(name))
    ok(got == title, 'active title of %s is %r (got %r)' % (name, title, got))
got = keyguard.active_title(png('98-misclassified-recycle-bin.png'))
ok(got not in keyguard.REFS.values(), '98 SE Recycle Bin window (classifier said copy-files) is no known title (%r)' % got)
got = keyguard.active_title(png('xp-logo-unfocused.png'))
ok(got is None, 'XP Software Installation box without focus (pale caption): no active title (%r)' % got)

for name, expected in (
    ('xp-run.png', 'Run'),
    ('xp-run-autocomplete.png', 'Run'),
    ('xp-run-unavailable.png', 'XP unavailable location'),
    ('xp-run-cannot-find-e.png', 'XP cannot find E'),
    ('xp-desktop.png', 'XP desktop'),
    ('xp-logo-unfocused.png', None),
):
    got = keyguard.xp_setup_window(png(name))
    ok(got == expected, '%s: XP setup window is %r (got %r)' % (name, expected, got))

# 2. Fake QMP: record keys instead of sending.
CUR = {}
SENT = []
TRANSMITTED = []
q.grab = lambda port, path: CUR['s']
q.write_png = lambda p, s: None


def fake_qmp(port, cmd, args=None, **kw):
    if cmd == 'send-key':
        SENT.append('+'.join(k['data'] for k in args['keys']))
        TRANSMITTED.append((port, SENT[-1], len(keyguard.decisions())))
        hook = CUR.get('after_key')
        if hook:
            hook(SENT[-1])
    elif cmd == 'input-send-event':
        SENT.append(cmd)
        TRANSMITTED.append((port, cmd, len(keyguard.decisions())))
    return {}


def fake_hmp(port, line, timeout=30.0):
    if line.lower().startswith('sendkey '):
        SENT.append(line)
        TRANSMITTED.append((port, line, len(keyguard.decisions())))
    return ''


q.qmp = fake_qmp
q.hmp = fake_hmp
keyguard.time.sleep = lambda seconds: None

# 2a. An unarmed key is refused (RIG) and never reaches QMP.
SENT.clear()
try:
    q.send_chord(1, 'ret')
    ok(False, 'unarmed Enter refused')
except keyguard.Unconfirmed as e:
    ok(str(e).startswith('RIG:') and not SENT, 'unarmed Enter refused as RIG, nothing sent')
try:
    q.send_text(1, 'abc')
    ok(False, 'unarmed text refused')
except keyguard.Unconfirmed:
    ok(not SENT, 'unarmed text refused, nothing sent')
SENT.clear()
try:
    q.send_chord(1, 'alt-tab')
    ok(False, 'unarmed Alt+Tab refused')
except keyguard.Unconfirmed:
    ok(not SENT, 'unarmed Alt+Tab refused, nothing sent')

CUR['s'] = png('xp-logo-unfocused.png')
ok(keyguard.switch_window(1, 'screen.ppm', 'Found New Hardware Wizard', 'test', None) is None and not SENT,
   'unknown foreground window gets no Alt+Tab')
CUR['s'] = png('xp-system-properties.png')
CUR['after_key'] = lambda key: CUR.update(s=png('xp-fnh.png')) if key == 'alt+tab' else None
focused = keyguard.switch_window(1, 'screen.ppm', 'Found New Hardware Wizard', 'test', None)
if focused:
    q.send_chord(1, 'esc')
ok(focused == 'Found New Hardware Wizard' and SENT == ['alt+tab', 'esc'],
   'Alt+Tab confirms the foreground before the switch and the destination before Escape')
del CUR['after_key']

# 2b. 9x watcher on each dialog: which keys go out.
def look9x(frame, looks=3, close_at=None, note=lambda _: None, evidence=None):
    SENT.clear()
    CUR['s'] = png(frame) if isinstance(frame, str) else frame
    w = Watcher(1, 'qwerty', '9x', str(fixtures), note)
    w.keep = lambda s, what: what
    if evidence is not None:
        w.evidence = evidence
    err = None
    try:
        for look in range(looks):
            if look == close_at:
                CUR['s'] = png('98-desktop.png')
            w.look9x(CUR['s'])
    except keyguard.Unconfirmed as e:
        err = str(e)
    return list(SENT), err


keys, err = look9x('98-wizard.png')
ok(keys == ['ret'] and err is None, '98 SE wizard confirmed: Enter only (%s)' % keys)
keys, err = look9x('98-insert-disk.png')
ok(keys == ['ret'] and err is None, '98 SE Insert Disk confirmed: Enter only (%s)' % keys)
keys, err = look9x('98-restart.png')
ok(keys == ['ret'] and err is None, '98 SE System Settings Change confirmed: restart key (%s)' % keys)
copy_keys = ['home', 'shift+end', 'shift+c', 'shift+semicolon', 'backslash',
             *('shift+' + letter for letter in 'windows'), 'backslash',
             *('shift+' + letter for letter in 'options'), 'backslash',
             *('shift+' + letter for letter in 'cabs'), 'ret']
# The composite keeps the real copy dialog pixels and the inactive Explorer's
# menu and Address bar from 98-explorer-vvfat.png at their original positions.
copy_over_explorer = png('98-copy-files-over-explorer.png')
ok(screens.patch_matches(copy_over_explorer, 4, 4, EXPLORER_98_BOXES, EXPLORER_98_HASH),
   '98 SE Copying Files composite still has the background Explorer fingerprint')
for name in ('98-copy-files.png', '98-copy-files-over-explorer.png'):
    frame = png(name)
    ok(dialog98(frame) == 'copy-files' and keyguard.active_title(frame) == 'Copying Files...',
       '98 SE %s: active Copying Files prompt classified as copy-files' % name)
    keys, err = look9x(frame)
    ok(keys == copy_keys and err is None, '98 SE %s: complete copy path and Enter (%s)' % (name, keys))
disk_full = png('98-hard-disk-full.png')
ok(keyguard.active_title(disk_full) == 'Hard Disk is Full' and dialog98(disk_full) == 'hard-disk-full',
   '98 SE Hard Disk is Full title and dialog recognized')
notes = []
rows = []
keys, err = look9x(disk_full, note=notes.append, evidence=lambda event, **f: rows.append((event, f)))
ok(keys == ['esc'] and err is None and '9x hard-disk-full: esc' in notes,
   '98 SE Hard Disk is Full confirmed: Escape only, logged')
ok(rows == [('hard-disk-full-dismissed', {'screenshot': 'screens/hard-disk-full', 'key': 'esc'})],
   '98 SE Hard Disk is Full dismissal is host evidence')
with patch.object(q, 'grab', return_value=png('98-run.png')):
    keys, err = look9x(disk_full, looks=6)
ok(not keys and err and err.startswith('RIG: hard-disk-full stayed on screen'),
   '98 SE Hard Disk is Full with a different live title: no key, RIG')
notes = []
keys, err = look9x('98-new-hardware-found.png', looks=8, close_at=4, note=notes.append)
ok(not keys and err is None and any('New Hardware Found' in line for line in notes),
   '98 SE New Hardware Found recognized while waiting for it to close without input')
for name in ('98-explorer-vvfat.png', '98-misclassified-recycle-bin.png'):
    keys, err = look9x(name, looks=8)
    ok(not keys and err is None, '98 SE Explorer %s: no copy keys or rig error' % name)
keys, err = look9x('98-run.png', looks=8)
ok(not keys and err and err.startswith('RIG:'), '98 SE Run box misclassified as copy-files: no key, RIG')

# An unknown application's window has a grey face and an edit field. Its
# active caption and shape are visible, but it matches no known dialog.
width, height = 320, 240
rgb = bytearray(b'\xc0\xc0\xc0' * width * height)
rgb[20 * width * 3:38 * width * 3] = b'\x00\x00\x80' * width * 18
rgb[(24 * width + 10) * 3:(24 * width + 20) * 3] = b'\xff\xff\xff' * 10
rgb[(100 * width + 20) * 3:(100 * width + 190) * 3] = b'\xff\xff\xff' * 170
unknown = q.Screen(width, height, bytes(rgb))
ok(dialog98(unknown) == 'copy-files' and keyguard.active_title(unknown).startswith('?'),
   '98 SE unknown window has a copy-like shape and an unrecognized active caption')
keys, err = look9x(unknown, looks=5)
ok(not keys and err is None, '98 SE unknown window still withholds keys before the RIG threshold')
keys, err = look9x(unknown, looks=6)
ok(not keys and err and err.startswith('RIG: copy-files stayed on screen with active title'),
   '98 SE persistent unknown window raises the RIG diagnostic without sending a key')

# 2c. XP watcher.
def lookxp(name):
    SENT.clear()
    CUR['s'] = png(name)
    w = Watcher(1, 'qwerty', 'xp', str(fixtures), lambda m: None, any_size_logo=True)
    w.keep = lambda s, what: what
    def close(key):
        if key in ('ret', 'alt+c'):
            CUR['s'] = png('xp-desktop.png')

    CUR['after_key'] = close
    err = None
    try:
        w.lookxp(CUR['s'])
        w.lookxp(CUR['s'])   # the wizard walk acts on the second identical look
    except keyguard.Unconfirmed as e:
        err = str(e)
    finally:
        del CUR['after_key']
    return list(SENT), err


keys, err = lookxp('xp-fnh.png')
ok(keys == ['alt+t', 'ret'] and err is None, 'XP Found New Hardware: Alt+T and Enter (%s)' % keys)
keys, err = lookxp('xp-hardware-installation.png')
ok(keys == ['alt+c'] and err is None, 'XP Hardware Installation: one Alt+C (%s)' % keys)
keys, err = lookxp('xp-logo-unfocused.png')
ok(not keys and err is None, 'XP logo box without confirmed foreground: no key (%s)' % keys)

internet = png('xp-fnh.png')
selected = png('xp-fnh-internet-selected.png')
next_page = png('xp-fnh-next.png')
finish = png('xp-fnh-finish.png')
desktop = png('xp-desktop.png')

# Shake 5 XP upgrade, previous-w002-fnh.png: Alt+T selected the radio
# option and the next watcher look still saw the Internet page before Enter.
ok(fnh_page(internet) == fnh_page(selected) == 'xp-fnh-internet' and
   internet.px(219, 294) == (241, 241, 239) and selected.px(219, 294) == (56, 185, 53),
   'XP captured Alt+T selection changes the radio center to green and leaves the Internet page open')


def replay_fnh(after_alt, after_enter, expected_frames):
    SENT.clear()
    CUR['s'] = internet
    enter_frames = []
    following = iter(after_enter)

    def advance(key):
        if key == 'alt+t':
            CUR['s'] = after_alt
        elif key == 'ret':
            enter_frames.append(CUR['s'])
            CUR['s'] = next(following)

    w = Watcher(1, 'qwerty', 'xp', str(fixtures), lambda _: None, any_size_logo=True)
    with patch.dict(CUR, after_key=advance):
        for keys, frame in expected_frames:
            w.lookxp(CUR['s'])
            w.lookxp(CUR['s'])
            ok(SENT == keys and CUR['s'] is frame, 'XP wizard replay sent %s' % SENT)
    return enter_frames


# A second wizard opens immediately after Finish, with its privacy link
# focused. It must be handled by a fresh walk starting with Alt+T.
full_walk = ['alt+t', 'ret', 'ret', 'ret']
entered = replay_fnh(selected, (next_page, finish, internet, next_page, finish, desktop),
                     [(full_walk, internet), (full_walk * 2, desktop)])
ok(entered == [selected, next_page, finish] * 2,
   'XP Finish ends each walk and both wizards select the Internet option before Enter')
entered = replay_fnh(next_page, (finish, desktop), [(['alt+t', 'ret', 'ret'], desktop)])
ok(entered == [next_page, finish], 'XP page change after Alt+T: Enter targets the newly confirmed page')
unfocused = png('xp-logo-unfocused.png')
ok(not replay_fnh(unfocused, (), [(['alt+t'], unfocused)]),
   'XP unconfirmed foreground after Alt+T receives no Enter')

# A changed pixel in the former strip can leave the caption and the page
# recognizable. The strip must still match before Enter is allowed.
rgb = bytearray(next_page.rgb)
rgb[(56 * next_page.w + 32) * 3] ^= 1
changed_strip = q.Screen(next_page.w, next_page.h, bytes(rgb))
ok(fnh_page(changed_strip) == 'xp-fnh-next' and
   not replay_fnh(changed_strip, (), [(['alt+t'], changed_strip)]),
   'XP changed caption strip blocks Enter even when the next page still matches')

# 3. run_box: Win+R only on a free desktop; text and Enter only into a confirmed Run box.
class FakeReading(object):
    qmp = 1
    layout = 'qwerty'
    dir = shots = str(fixtures)
    a = SimpleNamespace(guest='xp')
    run_box = SetupGuest.run_box
    signing_ignore = SetupGuest.signing_ignore

    def note(self, m):
        pass

    def shot(self, name):
        pass


class Clock:
    now = 1000.0

    def read(self):
        return self.now

    def sleep(self, seconds):
        self.now += seconds


def run_box(desktop, after, text='C:\\E0\\X.BAT', after_text=None, after_prefix=None,
            after_retry=None, before_shortcut=None, guest=None, prefix_length=1):
    SENT.clear()
    CUR['s'] = png(desktop)

    def advance(k):
        if k.startswith('meta_l'):
            CUR['s'] = png(after_retry if after_retry and len(SENT) == 2 else after)
        elif after_prefix and len(SENT) == 1 + prefix_length:
            CUR['s'] = png(after_prefix)
        elif after_text and len(SENT) == 1 + len(text):
            CUR['s'] = png(after_text)

    CUR['after_key'] = advance
    reading = FakeReading()
    reading.a = SimpleNamespace(guest=guest or ('98se' if desktop.startswith('98-') else 'xp'))
    clock = Clock()

    def sleep(seconds):
        clock.sleep(seconds)
        if before_shortcut and not SENT:
            CUR['s'] = png(before_shortcut)

    err = None
    with patch.multiple(keyguard.time, time=clock.read, monotonic=clock.read, sleep=sleep):
        try:
            reading.run_box(text)
        except keyguard.Unconfirmed as e:
            err = str(e)
    CUR['after_key'] = None
    return list(SENT), err


keys, err = run_box('98-desktop.png', '98-run.png')
path_keys = ['meta_l+r', 'shift+c', 'shift+semicolon', 'backslash', 'shift+e', '0',
             'backslash', 'shift+x', 'dot', 'shift+b', 'shift+a', 'shift+t', 'ret']
ok(err is None and keys == path_keys,
   '98 SE run_box: Win+R, text, Enter into the confirmed Run box (%d keys)' % len(keys))
keys, err = run_box('xp-desktop.png', 'xp-run.png')
ok(err is None and keys == path_keys, 'XP run_box: Win+R, text, Enter into the confirmed Run box')
keys, err = run_box('xp-desktop.png', 'xp-run.png', text='Dev', after_prefix='xp-run-autocomplete.png')
ok(err is None and keys == ['meta_l+r', 'shift+d', 'e', 'v', 'ret'],
   'XP run_box: AutoComplete after D allows all text and Enter (%s, %s)' % (keys, err))
me_autocomplete = png('me-run-autocomplete.png')
ok(keyguard.active_title(me_autocomplete) is None and screens.input_match(me_autocomplete, 'run'),
   'Me AutoComplete splits the active caption but leaves the Run fingerprint visible')
# A damaged right caption must not pass on the left caption and Open label alone.
changed = bytearray(me_autocomplete.rgb)
right_caption = (288 * me_autocomplete.w + 321) * 3
changed[right_caption:right_caption + 3] = bytes((192, 199, 200))
changed = q.Screen(me_autocomplete.w, me_autocomplete.h, bytes(changed))
ok(screens.input_match(changed, 'run') and keyguard.me_setup_window(changed) is None,
   'Me Run requires the visible right active caption while AutoComplete is open')
me_path = r'D:\E0SETUP.BAT D'
me_prefix = ['meta_l+r', 'shift+d', 'shift+semicolon', 'backslash', 'shift+e']
me_path_keys = me_prefix + ['0', *('shift+' + c for c in 'setup'), 'dot',
                            'shift+b', 'shift+a', 'shift+t', 'spc', 'shift+d']
keys, err = run_box('98-desktop.png', '98-run.png', text=me_path, guest='me',
                    after_prefix='me-run-autocomplete.png', prefix_length=4)
ok(err is None and keys == me_path_keys + ['ret'],
   'Me run_box: AutoComplete after D:\\E allows every character and Enter (%s, %s)' % (keys, err))
keys, err = run_box('98-desktop.png', '98-run.png', text=me_path, guest='me',
                    after_prefix='98-desktop.png', prefix_length=4)
ok(err and 'no longer holds the focus' in err and keys == me_prefix,
   'Me run_box: desktop during typing withholds remaining characters')
keys, err = run_box('98-desktop.png', '98-run.png', text=me_path, guest='me',
                    after_prefix='me-run-autocomplete.png', prefix_length=4, after_text='98-wizard.png')
ok(err and err.startswith('RIG:') and keys == me_path_keys,
   'Me run_box: hardware wizard after typing withholds Enter')
keys, err = run_box('98-desktop.png', '98-desktop.png')
ok(err and err.startswith('RIG:') and keys == ['meta_l+r'] * 2,
   '98 SE run_box: no Run box after either Win+R -> RIG, no text sent (%s)' % keys)
keys, err = run_box('98-rc8-setup-console.png', '98-rc8-run-missed.png',
                    before_shortcut='98-desktop.png', after_retry='98-rc8-run-open.png')
ok(err is None and keys == ['meta_l+r'] + path_keys,
   '98 SE RC8: wait for setup console to close, retry on desktop, then type only into the open Run box')
keys, err = run_box('98-desktop.png', '98-wizard.png', after_retry='98-rc8-run-open.png')
ok(err and err.startswith('RIG:') and keys == ['meta_l+r'],
   '98 SE run_box: a wizard after Win+R blocks the retry and text')
CUR['s'] = png('98-rc8-run-missed.png')
SENT.clear()
ready = keyguard.shell_ready(1, 'screen.ppm', xp=False, retry_98=True)
CUR['s'] = png('98-rc8-setup-console.png')
try:
    q.send_chord(1, 'meta_l-r')
    ok(False, '98 SE Run retry requires the desktop again at the send boundary')
except keyguard.Unconfirmed:
    ok(ready and not SENT, '98 SE Run retry requires the desktop again at the send boundary')
keys, err = run_box('98-wizard.png', '98-run.png')
ok(err and err.startswith('RIG:') and not keys, '98 SE run_box with a wizard in front: no Win+R, RIG')
keys, err = run_box('xp-run-unavailable.png', 'xp-run.png')
ok(err and err.startswith('RIG:') and not keys, 'XP error titled Run blocks Win+R')
keys, err = run_box('xp-desktop.png', 'xp-run-unavailable.png')
ok(err and err.startswith('RIG:') and keys == ['meta_l+r'], 'XP error titled Run after Win+R blocks typing')
keys, err = run_box('xp-desktop.png', 'xp-run.png', text='D', after_text='xp-run-unavailable.png')
ok(err and err.startswith('RIG:') and keys == ['meta_l+r', 'shift+d'], 'XP rechecks the Run layout before Enter')

# Replay cleanup after different failed setup attempts and focus changes.
def recover(initial, after=()):
    SENT.clear()
    CUR['s'] = initial
    remaining = iter(after)
    CUR['after_key'] = lambda k: CUR.__setitem__('s', next(remaining, CUR['s']))
    clock = Clock()
    err = None
    offset = len(keyguard.decisions())
    with patch.multiple(keyguard.time, time=clock.read, monotonic=clock.read, sleep=clock.sleep):
        try:
            keyguard.recover_xp_setup(1, 'unused.ppm', lambda m: None)
        except keyguard.Unconfirmed as e:
            err = str(e)
    CUR['after_key'] = None
    targets = [entry[3] for entry in keyguard.decisions()[offset:]]
    return list(SENT), err, targets


unavailable = png('xp-run-unavailable.png')
missing_e = png('xp-run-cannot-find-e.png')
xp_run = png('xp-run.png')
xp_desktop = png('xp-desktop.png')
keys, err, targets = recover(unavailable, (xp_run, xp_desktop))
ok(err is None and keys == ['ret', 'esc'] and targets == [
    'to XP unavailable location (dismiss XP setup error)', 'to Run (close XP Run dialog)'],
   'XP unavailable-location error: confirmed Enter, independently confirmed Escape, then clear desktop')
keys, err, targets = recover(missing_e, (xp_desktop,))
ok(err is None and keys == ['ret'] and targets == ['to XP cannot find E (dismiss XP setup error)'],
   'XP cannot-find E: confirmed Enter, then clear desktop')
keys, err, _ = recover(missing_e, (xp_run, xp_desktop))
ok(err is None and keys == ['ret', 'esc'], 'XP cannot-find E with Run left open: confirmed Enter then Escape')
keys, err, _ = recover(unavailable, (png('xp-fnh.png'),))
ok(err and err.startswith('RIG:') and keys == ['ret'], 'XP unrelated window after error dismissal blocks Escape')
keys, err, _ = recover(unavailable, (xp_run, png('xp-fnh.png')))
ok(err and err.startswith('RIG:') and keys == ['ret', 'esc'], 'XP retry requires a clear desktop after Escape')
keys, err, _ = recover(png('xp-logo-unfocused.png'))
ok(err and err.startswith('RIG:') and not keys, 'XP unfocused installation dialog is not a clear desktop')

for frame in (unavailable, missing_e):
    # Change the centre of the red error icon while retaining the known caption.
    y, _, x, _ = keyguard._band_xp(frame)
    offset = ((y + 53) * frame.w + x + 25) * 3
    wrong_shape = q.Screen(frame.w, frame.h, frame.rgb[:offset] + b'\x00\x00\x00' + frame.rgb[offset + 3:])
    keys, err, _ = recover(wrong_shape)
    ok(err and err.startswith('RIG:') and not keys, 'XP recovery rejects wrong shape with caption %r' % keyguard.active_title(frame))

# Transplant the E caption onto the unavailable-location box. The underlying
# shape is unchanged and each title is known, but this pair must be rejected.
y, _, x, _ = keyguard._band_xp(unavailable)
source_y, _, source_x, _ = keyguard._band_xp(missing_e)
pixels = bytearray(unavailable.rgb)
for row in range(25):
    start = ((y + row) * unavailable.w + x) * 3
    source = ((source_y + row) * missing_e.w + source_x) * 3
    pixels[start:start + 120] = missing_e.rgb[source:source + 120]
wrong_title = q.Screen(unavailable.w, unavailable.h, pixels)
keys, err, _ = recover(wrong_title)
ok(keyguard.active_title(wrong_title) == 'E' and err and err.startswith('RIG:') and not keys,
   'XP recovery rejects a known error shape paired with the other known title')

# Exercise setup_boot's retry loop, with real guarded Run and cleanup calls.
reading = FakeReading()
reading.p = {'family': 'nt'}
reading.shots = str(fixtures)
reading.layout = 'dvorak'
reading.start = lambda tag: object()
reading.wait_desktop = lambda *args: True
reading.wait_off = lambda proc: True
reading.result = {'steps': {}}
notes, shots, serial, submits = [], [], [], []
reading.note = notes.append
reading.shot = shots.append
SENT.clear()
CUR['s'] = xp_desktop
screens_after_submit = iter((unavailable, missing_e, xp_desktop, xp_desktop))


def setup_key(k):
    if k.startswith('meta_l+'):
        CUR['s'] = xp_run
    elif k == 'ret' and CUR['s'] is xp_run:
        submits.append(reading.layout)
        CUR['s'] = next(screens_after_submit)
        if len(submits) == 3:
            serial.extend((HELPER_RECEIPT, 'E0 SETUP OK nt'))
    elif k == 'ret' and CUR['s'] is unavailable:
        CUR['s'] = xp_run
    elif k in ('ret', 'esc'):
        CUR['s'] = xp_desktop


CUR['after_key'] = setup_key
clock = Clock()
with patch.multiple(keyguard.time, time=clock.read, monotonic=clock.read, sleep=clock.sleep), \
     patch.object(Watcher, 'cancel_fnh', return_value='no wizard open'), \
     patch.object(q, 'serial_lines', return_value=serial), patch.object(q, 'stop_qemu'):
    SetupGuest.setup_boot(reading)
CUR['after_key'] = None
ok(shots == ['setup-desktop', 'setup-try-dvorak-D', 'setup-try-dvorak-E', 'setup-done']
   and submits == ['dvorak', 'dvorak', 'qwerty', 'qwerty']
   and reading.result['steps']['guest_helper_sha256'] == HELPER_SHA256
   and notes[-2:] == ['setup: helper SHA-256 verified (layout qwerty)', 'setup: switched off'],
   'XP setup_boot retries after both confirmed errors, accepts COM1 success, and uses guarded Run for shutdown')

# 4. XP driver signing: keys only to System Properties / Driver Signing Options.
# screens after: Win+R -> Run; Enter -> System Properties; Alt+S -> Driver Signing Options;
# Enter -> System Properties; Enter -> desktop
seq = iter(['xp-run.png', 'xp-system-properties.png', 'xp-driver-signing.png', 'xp-system-properties.png',
            'xp-desktop.png'])
SENT.clear()
CUR['s'] = png('xp-desktop.png')
order = []


def advance(k):
    if k.startswith('meta_l') or k in ('ret', 'alt+s'):
        try:
            CUR['s'] = png(next(seq))
        except StopIteration:
            pass
    order.append((k, keyguard.active_title(CUR['s'])))


CUR['after_key'] = advance
err = None
try:
    FakeReading().signing_ignore()
except keyguard.Unconfirmed as e:
    err = str(e)
CUR['after_key'] = None
ok(err is None, 'XP driver signing sequence completes with every key confirmed (%s)' % (err or 'ok'))
ok('alt+s' in SENT and 'alt+i' in SENT, 'XP driver signing: Alt+S and Alt+I sent (%s)' % [k for k in SENT if len(k) > 1])

# 5. Keyguard decision log: every key that went out had a target.
bad = [d for d in keyguard.decisions() if not d[3].startswith('to ') and d[3] != 'REFUSED']
ok(not bad, 'every key decision has a confirmed target or was refused')
decisions = keyguard.decisions()
used = set()
for port, key, at in TRANSMITTED:
    guard = decisions[at - 1] if at else (None, None, None, '')
    action = guard[2]
    matching = (action == 'send_text' or action == 'console_keys' and key == 'input-send-event'
                or isinstance(action, str) and any(
                    '+'.join(q.chord_qcodes(action, layout)) == key for layout in ('qwerty', 'dvorak')))
    ok(guard[1] == port and guard[3].startswith('to ') and matching
       and (at not in used or action in ('send_text', 'console_keys')), 'decision for sent %s' % key)
    used.add(at)
print('KEYGUARD SELFTEST %s (%d failures)' % ('PASS' if not FAILS else 'FAIL', len(FAILS)))
sys.exit(1 if FAILS else 0)
