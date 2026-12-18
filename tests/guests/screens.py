"""What a guest's screen shows, by a few pixels, and the keys that answer
it: the dialogs an unattended reading meets on Windows 98 SE and ME (the
Add New Hardware wizard, its file copy, the restart question), on 2000
and XP (the unsigned-driver question, the Found New Hardware wizard) and
on Vista and 7 (the unsigned-driver question).

The original pixel readings are xHCI98's (scripts/vm-matrix/lib/leghost.ps1 at
xHCI98 3.6.0.0:
Get-Leg98DialogOf, Invoke-LegXpLogoAnswer, Invoke-LegXpFnhPage,
Get-LegNavyCount and the red band of Invoke-LegNt6UnsignedAnswer), carried
over to Python with the same points and colours.
"""

import hashlib
import os
import re
import shutil
import tempfile
import time

import qemuguest as q
from rig98 import rig98_plan


def navy(c):
    return c[0] < 40 and c[1] < 40 and c[2] > 120


def dim(c):
    return 120 <= c[0] <= 150 and 120 <= c[1] <= 150 and 125 <= c[2] <= 160


def title_colour(c):
    """The active title colour: navy, or the blue of its gradient."""
    return c[0] < 60 and c[2] > 100 and c[2] > c[1]


def face_colour(c):
    """The grey face of a 98 SE or ME dialog: (192,192,192) in the palette,
    a few steps off in QEMU's screen."""
    return min(c) >= 170 and max(c) <= 225 and max(c) - min(c) <= 24


def titlebar(s, min_width=100):
    """The topmost active title bar on a 98 SE or ME screen: (y, x0, x1),
    the first row holding a run of at least min_width pixels of the active
    title colour (navy, or the blue of its gradient) with a window frame
    above it, or None. A run whose row above is mostly of the title colour
    too (a desktop painted navy or blue, which is of that colour row after
    row) is no title bar: it has no frame above it. The search starts at
    the second row, so a title bar needs one row above it."""
    for y in range(1, s.h - 40):
        x = 0
        while x < s.w:
            if not title_colour(s.px(x, y)):
                x += 1
                continue
            a = x
            while x < s.w and title_colour(s.px(x, y)):
                x += 1
            b = x - 1
            if b - a + 1 >= min_width:
                above = sum(1 for xx in range(a, b + 1) if title_colour(s.px(xx, y - 1)))
                if above * 5 < b - a + 1:
                    return y, a, b
    return None


FACE_SHARE_MIN = 0.35


def face_share(s, y0, x0, x1):
    """The share of a 4-pixel grid under a title bar (rows 20 to 140 below
    it) that is a dialog's grey face. The wizard, the file copy and the
    boxes are mostly grey; a console window (black) and Explorer (white)
    are not."""
    n = m = 0
    for y in range(y0 + 20, min(s.h, y0 + 140), 4):
        for x in range(x0, x1 + 1, 4):
            m += 1
            if face_colour(s.px(x, y)):
                n += 1
    return float(n) / m if m else 0.0


def white_field(s, y0, x0, x1):
    """Whether the window under a title bar holds a white edit field (a run
    of 120 white pixels in its next 200 rows): the "Copy files from" box."""
    for y in range(y0 + 20, min(s.h, y0 + 220)):
        run = 0
        for x in range(x0, x1 + 1):
            c = s.px(x, y)
            if c[0] > 245 and c[1] > 245 and c[2] > 245:
                run += 1
                if run >= 120:
                    return True
            else:
                run = 0
    return False


# The Insert Disk title on 98 SE, measured from the active title bar.
INSERT_DISK_REGION = (1, 13, 4, 75)
INSERT_DISK_TITLE = '63551cbf98563ca1b14fa9e33bdce36a67954572d1301121c7d305c9b6155250'


def insert_disk_copy_field(s, y, x0, x1):
    """Find the white rows above and below the path in a 9x source dialog."""
    upper, lower = y + 166, y + 180
    # The lower sample is followed by two more white rows in both dialogs.
    top, bottom = upper - 1, lower + 3
    if x0 < 2 or x1 + 2 >= s.w or bottom >= s.h:
        return False
    # The raised frame starts at the title and ends above any background
    # controls. Its left highlight and right shadow must reach the field.
    if not all(min(s.px(x0 - 2, yy)) > 245 and dim(s.px(x1 + 2, yy))
               for yy in range(y, bottom + 1)):
        return False
    # The ks.sys and usbd.sys combo boxes start at different columns.
    run = 0
    for x in range(x0, x1 + 1):
        if (min(s.px(x, upper)) > 245 and min(s.px(x, lower)) > 245
                and min(s.px(x, top)) <= 245 and min(s.px(x, bottom)) <= 245):
            run += 1
            if run >= 120:
                return True
        else:
            run = 0
    return False


def copy_titlebar(s):
    bar = titlebar(s)
    if bar is None:
        return None
    y, left, right = bar
    # Title text and the pointer can split the blue run. Recover the
    # window edges from the raised frame on either side of the title.
    rows = (y, y + 9, y + 17)
    left = next((x + 2 for x in range(left - 2, -1, -1)
                 if all(min(s.px(x, row)) > 245 and face_colour(s.px(x + 1, row))
                        for row in rows)), left)
    right = next((x - 2 for x in range(right + 2, s.w - 1)
                  if all(dim(s.px(x, row)) and max(s.px(x + 1, row)) == 0
                         for row in rows)), right)
    return y, left, right


def dialog98(s, recognize_restart=False, recognize_insert_disk=False):
    """What a 98 SE or ME screen shows in front: 'wizard' (an active window
    at least 420 pixels wide: the Add New Hardware wizard), 'copy-files'
    (a smaller one with a white edit field), 'box' (a smaller one without:
    Insert Disk, or a question such as System Settings Change), 'other'
    (no active title bar with a frame above it, or no grey face under it: a
    navy desktop, a console window) or 'unknown'. The fixed points xHCI98 read on
    its q35 screens do not hold on these images, whose windows sit
    elsewhere; the title bar is looked for instead. The watcher asks for
    'restart', 'insert-disk' and 'insert-disk-copy' for the matching dialogs."""
    if s is None:
        return 'unknown'
    t = titlebar(s)
    if t is None:
        return 'other'
    y, x0, x1 = t
    if y > s.h - 60:
        return 'other'
    # A dialog has a grey face under its title bar; a console window
    # (black, or white at its edges) or Explorer is no dialog, and no key
    # is sent to it.
    if face_share(s, y, x0, x1) < FACE_SHARE_MIN:
        return 'other'
    # The white field search can see the wizard behind these prompts.
    if recognize_restart and rig98_plan.is_restart_box(s.px, t):
        return 'restart'
    if (recognize_insert_disk and x1 - x0 >= INSERT_DISK_REGION[3]
            and rig98_plan.region_hash(s.px, y, x0, INSERT_DISK_REGION) == INSERT_DISK_TITLE):
        if insert_disk_copy_field(s, y, x0, x1):
            return 'insert-disk-copy'
        return 'insert-disk'
    white = white_field(s, y, x0, x1)
    # The wizard's picture panel fills its left part with teal; the file
    # copy's "Copy files from" box, which can be as wide as the wizard,
    # has none there.
    if white and teal_left(s, y, x0, x1) < 1500:
        return 'copy-files'
    if x1 - x0 + 1 >= 420:
        return 'wizard'
    if white:
        return 'copy-files'
    return 'box'


def legacy_dialog98(s):
    kind = dialog98(s, recognize_restart=True, recognize_insert_disk=True)
    if kind == 'copy-files':
        bar = copy_titlebar(s)
        if bar is None:
            return 'other'
        if insert_disk_copy_field(s, *bar):
            return kind
        # The exact source layouts also identify the path field in
        # captures cropped at the right edge of the frame.
        if bar[2] + 2 < s.w or not any(
                window_match(s, template) is not None
                for template in ('9x-copying-files', '9x-usbd-copy')):
            return 'other'
    return kind


def teal_left(s, y0, x0, x1):
    """Teal points on a 3-pixel grid in the left part of the window under
    a title bar (150 pixels across, 240 down)."""
    n = 0
    for y in range(y0 + 20, min(s.h, y0 + 260), 3):
        for x in range(x0 + 5, min(x1, x0 + 150), 3):
            c = s.px(x, y)
            if c[0] < 100 and c[1] > 100 and c[2] > 100 and abs(c[1] - c[2]) < 20:
                n += 1
    return n


def blue_message(s):
    """A screen of the system's text-mode messages ("Disk Write Error ...
    Press any key to continue"): 80 by 25 characters of 9 by 16 pixels (720
    by 400), at least 60 per cent of an 8-pixel grid the message's blue,
    and a grey band (the message's title or a box)."""
    if s is None or (s.w, s.h) != (720, 400):
        return False
    n = m = grey = 0
    for y in range(4, s.h, 8):
        for x in range(4, s.w, 8):
            c = s.px(x, y)
            m += 1
            if c[0] < 40 and c[1] < 40 and c[2] > 120:
                n += 1
            elif min(c) >= 150 and max(c) <= 200 and max(c) - min(c) <= 10:
                grey += 1       # the text mode's light grey, 168,168,168 in QEMU
    return n * 10 >= m * 6 and grey >= 10


def same_but_cursor(a, b):
    """Whether two text-mode screens differ in at most one character cell
    (9 by 16 pixels), the blinking cursor's. A message on screen shows
    the same at every look but for that cell."""
    if a is None or b is None or (a.w, a.h) != (b.w, b.h):
        return False
    if a.rgb == b.rgb:
        return True
    cells = set()
    row = a.w * 3
    for y in range(a.h):
        ra = a.rgb[y * row:(y + 1) * row]
        rb = b.rgb[y * row:(y + 1) * row]
        if ra == rb:
            continue
        for x in range(a.w):
            if ra[x * 3:x * 3 + 3] != rb[x * 3:x * 3 + 3]:
                cells.add((x // 9, y // 16))
                if len(cells) > 1:
                    return False
    return True


def grid(s, step, pred):
    n = 0
    for y in range(8, s.h, step):
        for x in range(8, s.w, step):
            if pred(s.px(x, y)):
                n += 1
    return n


def xp_yellow(c):
    return c[0] > 220 and c[1] > 180 and c[2] < 50


def xp_logo_triangle(s):
    # Read from the EHCI rig's own XP RTM captures, run
    # wininst-ehcibox-xprtm-ich9-r5, screens/b1-w002-logo.png.
    # The signing icon's narrow tip and wider base distinguish it from
    # Found New Hardware's yellow question mark.
    for y in range(2, s.h - 20, 4):
        for x in range(10, s.w - 10, 4):
            if (xp_yellow(s.px(x, y)) and
                    xp_yellow(s.px(x - 10, y + 20)) and xp_yellow(s.px(x + 10, y + 20)) and
                    not xp_yellow(s.px(x - 6, y)) and not xp_yellow(s.px(x + 6, y))):
                return True
    return False


def xp_fnh_no_driver(s):
    """XP Luna's active no-local-driver page, which offers an Internet search."""
    if s is None:
        return False
    # Read from wininst-ehcibox-xprtm-alone-r5, screens/b1-w002-logo.png
    # and screens/b2-w002-logo.png. XP's Luna wizard has a white header,
    # blue wizard icon and yellow question mark. Search wherever all
    # the sampled points fit, including at the screen edges.
    for y in range(96, s.h - 5):
        for x in range(s.w - 440):
            if (xp_yellow(s.px(x, y)) and xp_yellow(s.px(x + 9, y + 5))
                    and s.px(x + 10, y - 43) == (255, 255, 255)
                    and s.px(x + 340, y - 43) == (255, 255, 255)
                    and s.px(x + 440, y - 56) == (0, 0, 255)
                    and sum(title_colour(s.px(x + dx, y - 96))
                            for dx in range(124, 177, 4)) >= 10):
                return True
    return False


def xp_logo(s, any_size=False):
    """'logo' for XP's "has not passed Windows Logo testing" box, 'sig2k'
    for 2000's "Digital Signature Not Found", '' for neither. any_size
    finds XP's box by the shape of its warning triangle at any resolution."""
    if s is None:
        return ''
    if any_size:
        if xp_logo_triangle(s):
            return 'logo'
    elif s.w == 1024 and s.h == 768:
        if all(xp_yellow(s.px(x, y)) for x, y in ((343, 275), (338, 280), (348, 280))):
            return 'logo'
    teal = grid(s, 8, lambda c: c[0] <= 10 and 120 <= c[1] <= 135 and 120 <= c[2] <= 135)
    if teal >= 100:
        return 'sig2k'
    return ''


def xp_boot(s):
    """True for XP's boot screen: almost all black, with the four-colour
    flag's yellow block on it. A console window's black leaves the rest
    of the screen visible, and a dialog covers much of it, so neither
    passes. XP's last screen ("It is now safe to turn off your computer",
    poweroff_screen) has the flag on black too, and is not the boot
    screen. XP's own screen saver draws the same flag on black, so a
    watcher sends a Shift before it takes this screen for a restart."""
    if s is None:
        return False
    black = yellow = total = 0
    for y in range(2, s.h, 4):
        for x in range(2, s.w, 4):
            total += 1
            c = s.px(x, y)
            if c[0] == 0 and c[1] == 0 and c[2] == 0:
                black += 1
            elif c[0] > 220 and c[1] > 180 and c[2] < 50:
                yellow += 1
    return (total > 0 and black * 20 >= total * 17 and yellow >= 15
            and not poweroff_screen(s))


# XP's "It is now safe to turn off your computer.", as its Standard PC HAL
# draws it under the Windows flag: 213 by 11 pixels of white on black, each
# row a 213-bit number in hex, one bit a pixel, the leftmost pixel its
# highest bit. Read from
# the EHCI rig's own captures of XP's last screen at 640x480 (four
# captures, from two smoke runs, the same pixel for pixel; the message
# at x 215 to 427, y 282 to 292). It is the only shutdown message kept:
# no capture of 2000's last screen, nor of 98 SE's or ME's, was kept, so
# none of those is recognised.
XP_SAFE_W = 213
XP_SAFE_ROWS = (
    '000100000000000030000000000000019800000000000000000000',
    '1d0000000000000040010002000000022000000000000000004000',
    '090000000000000040010002000000022000000000000000004000',
    '0bc11c0f1c49038ef383ce07a25f8077f8447225838e7b8f22f396',
    '09012008a2490401444111022264408a20288a2604514448a24458',
    '09013008a255060f47c111022244408a20288a2404114448a247d0',
    '09010c08a2550191440111022244408a20288a2404114448a24410',
    '09010408a2220091444111022244408a20108a2404514448a24451',
    '1cc138089c22070f4380ce019e444072201071e4038e444f1e3391',
    '000000000000000000000000000000000010000000000008000000',
    '000000000000000000000000000000000020000000000008000000',
)


def _lit_bands(s):
    """The bands of rows holding any pixel that is not black (a channel
    of 40 or more), as (first row, last row) pairs."""
    bands = []
    top = None
    row = s.w * 3
    for y in range(s.h):
        if max(s.rgb[y * row:(y + 1) * row]) >= 40:
            if top is None:
                top = y
        elif top is not None:
            bands.append((top, y - 1))
            top = None
    if top is not None:
        bands.append((top, s.h - 1))
    return bands


def _band_matches(s, y0, rows, width):
    """Whether the band of rows from y0 holds the message: its lit pixels
    span exactly the message's width, each pixel of the message's bits is
    white (every channel 200 or more) and each other one dark (every
    channel below 40)."""
    x0 = None
    for y in range(y0, y0 + len(rows)):
        for x in range(s.w):
            if max(s.px(x, y)) >= 40:
                if x0 is None or x < x0:
                    x0 = x
                break
    if x0 is None or x0 + width > s.w:
        return False
    for i, hexrow in enumerate(rows):
        bits = int(hexrow, 16)
        y = y0 + i
        for x in range(s.w):
            c = s.px(x, y)
            if x0 <= x < x0 + width:
                on = (bits >> (width - 1 - (x - x0))) & 1
            else:
                on = 0
            if on and min(c) < 200:
                return False
            if not on and max(c) >= 40:
                return False
    return True


def poweroff_screen(s):
    """XP's last screen under the Standard PC HAL, "It is now safe to turn
    off your computer.": a band of lit rows exactly as high as the message
    (XP_SAFE_ROWS) whose pixels are the message's, pixel for pixel, white
    on black, wherever on the screen the band sits. Any other screen is
    not it: a blank black screen, a cursor, a desktop, XP's boot screen,
    a halt or stop message, or any other line of text, which has other
    pixels. A shutdown message not kept as a capture (2000's, 98 SE's,
    ME's) is not recognised either, so the host never ends such a guest."""
    if s is None:
        return False
    for top, bottom in _lit_bands(s):
        if bottom - top + 1 == len(XP_SAFE_ROWS) and _band_matches(s, top, XP_SAFE_ROWS, XP_SAFE_W):
            return True
    return False


def fnh_navy(s):
    """Points of a 16-pixel grid that are pure navy: the Found New Hardware
    wizard's left panel on 2000 and XP."""
    if s is None:
        return -1
    return grid(s, 16, lambda c: c[0] == 0 and c[1] == 0 and 128 <= c[2] <= 132)


def nt6_red(s):
    """Points of an 8-pixel grid in the red band of Vista's and 7's
    "Windows can't verify the publisher of this driver software"."""
    if s is None:
        return 0
    return grid(s, 8, lambda c: c[0] >= 170 and c[1] <= 50 and c[2] <= 50)


def parse_fault_registers(text):
    """Return the hex fields from HMP's x86 register listing."""
    return dict(re.findall(
        r'(?<!\S)(EAX|EBX|ECX|EDX|ESI|EDI|EBP|ESP|EIP|CR3)[ \t]*=[ \t]*'
        r'([0-9a-fA-F]+)(?!\S)', text))


BLACK_SCREEN_SECONDS = 300


class Watcher(object):
    """Looks at the screen now and then and answers what it knows.
    mode: '9x', 'xp' (2000 and XP) or 'nt6'. log(line) records each act."""

    def __init__(self, port, layout, mode, shots, log, any_size_logo=False,
                 require_ready_wizard=False, input_sender=None, *, clock=time.monotonic):
        self.port, self.layout, self.mode, self.shots, self.log = port, layout, mode, shots, log
        # XP's unsigned-driver box found at any screen size, not only
        # 1024x768 (the caller's guest runs at another size).
        self.any_size_logo = any_size_logo
        self.require_ready_wizard = require_ready_wizard
        self.input_sender = input_sender
        self.waiting_wizard = None
        self.scratch = os.path.join(shots, 'watch.ppm')
        self.last = None
        self.same = 0
        self.copy_dirs = []
        self.copy_typed = 0
        self.copy_prompt = None
        self.copy_skip_sent = False
        self.copy_looks = 0
        self.copy_path_submissions = {}
        self.copy_skips = []
        self.watch_usbd = False
        self.usbd_copy_attempts = 0
        self.usbd_unmatched = 0
        self.usbd_copy_events = []
        self.usbd_prompt = 'none'
        self.usbd_pending_path = None
        self.usbd_skipped_retry = False
        self.setup_media_dir = None
        self.boot = False
        self.question_key = 'ret'
        self.restart_key = 'ret'
        self.restart_requested = False
        self.fnh = True
        self.n = 0
        self.prefix = ''
        self.box_turn = 0
        self.blue_last = None
        self.guest_fault = None
        self.clock = clock
        self.watch_black = False
        self.black_since = None

    def keep(self, s, what):
        self.n += 1
        p = os.path.join(self.shots, '%sw%03d-%s.png' % (self.prefix, self.n, what))
        try:
            q.write_png(p, s)
        except Exception:
            pass
        return os.path.basename(p)

    unmatched = None
    fnh_escapes = 0

    def unrecognised(self, s):
        if s is None:
            return
        digest = s.digest()
        if digest != self.unmatched:
            self.unmatched = digest
            self.log('modal not recognised (%s)' % self.keep(s, 'modal-not-recognised'))

    def capture(self):
        try:
            return q.grab(self.port, self.scratch)
        except (OSError, q.QmpError, ValueError, IndexError):
            return None

    def check_black_screen(self, s):
        if self.guest_fault is not None:
            raise self.guest_fault
        if (not self.watch_black or self.mode != '9x' or self.restart_requested
                or s is None or not s.rgb or s.rgb.count(0) != len(s.rgb)):
            self.black_since = None
            return
        now = self.clock()
        if self.black_since is None:
            self.black_since = now
        elif now - self.black_since >= BLACK_SCREEN_SECONDS:
            # Send two separate updates so the guest sees the pointer move.
            try:
                for dx in (1, -1):
                    q.qmp(self.port, 'input-send-event', {'events': [
                        {'type': 'rel', 'data': {'axis': 'x', 'value': dx}}]})
            except (OSError, q.QmpError) as e:
                self.log('black-screen wake probe failed, window restarted: %s' % e)
                self.black_since = None
                return
            time.sleep(2)
            s = self.capture()
            if s is None or not s.rgb or s.rgb.count(0) != len(s.rgb):
                self.log('black-screen wake probe: %s, window restarted'
                         % ('no capture' if s is None or not s.rgb else 'screen visible'))
                self.black_since = None
                return
            name = self.keep(s, 'black-screen')
            self.guest_fault = GuestFault(
                'GUEST-BLACK-SCREEN black for %d s (%s)' % (BLACK_SCREEN_SECONDS, name))
            raise self.guest_fault

    def look(self):
        """For XP and 2000, return True when a dialog action was attempted."""
        try:
            s = q.grab(self.port, self.scratch)
        except Exception:
            s = None
        self.check_black_screen(s)
        if s is None:
            return
        if self.mode == '9x':
            self.look9x(s)
        elif self.mode == 'xp':
            if xp_boot(s):
                # XP's own screen saver, after ten minutes with no key, is
                # the same flag on black, moved about the screen: a Shift
                # ends it and leaves a boot screen as it was. Only a flag
                # still there after the Shift is a restart, which the
                # caller reads in self.boot and ends its start.
                q.send_chord(self.port, 'shift')
                time.sleep(3)
                try:
                    s = q.grab(self.port, self.scratch)
                except Exception:
                    return
                if xp_boot(s):
                    self.boot = True
                    return
                self.log('xp screen saver ended by a Shift')
            return self.lookxp(s)
        else:
            self.looknt6(s)

    def clear_9x_history(self):
        self.same = 0
        self.last = None

    def wait_for_wizard(self, s):
        self.clear_9x_history()
        digest = s.digest()
        if digest == self.waiting_wizard:
            return
        name = self.prefix + 'wizard-wait.png'
        q.write_png(os.path.join(self.shots, name), s)
        self.waiting_wizard = digest
        self.log('9x wizard: waiting for an enabled default button (%s)' % name)

    def send_9x(self, name, send, value, *args):
        """Pass the frame and input label to the sender before the callable and its arguments."""
        if self.input_sender is None:
            send(self.port, value, *args)
        else:
            self.input_sender(name, value, send, self.port, value, *args)

    def save_fault_registers(self):
        try:
            name = self.prefix + 'fault-regs.txt'
            # Copy-back can take the entire shots folder.
            with tempfile.TemporaryDirectory(prefix='9x-fault-') as scratch:
                ram = os.path.join(scratch, self.prefix + 'fault-ram.bin')
                try:
                    with open(os.path.join(self.shots, name), 'w', encoding='utf-8', newline='') as out:
                        def capture(command):
                            out.write(command + '\n')
                            answer = None
                            try:
                                answer = q.hmp(self.port, command)
                                response = str(answer)
                            except Exception as exc:
                                response = 'FAILED %r' % exc
                            out.write(response)
                            if not response.endswith('\n'):
                                out.write('\n')
                            return answer if isinstance(answer, str) else ''

                        registers = parse_fault_registers(capture('info registers'))
                        for command, register in (('x/256xw', 'ESP'), ('x/32xw', 'EDI'),
                                                  ('x/32xw', 'ESI'), ('x/32xw', 'EBX'),
                                                  ('x/16xb', 'EIP')):
                            address = registers.get(register)
                            if address is None:
                                out.write('SKIPPED %s: could not parse %s\n' % (command, register))
                            else:
                                capture('%s 0x%s' % (command, address))

                        capture('pmemsave 0 268435456 "%s"' % ram.replace('\\', '/'))
                    self.log('fault registers saved (%s)' % name)
                finally:
                    if os.path.isfile(ram):
                        size, digest = 'size unavailable', 'unavailable'
                        try:
                            try:
                                size = '%d bytes' % os.path.getsize(ram)
                            except OSError as exc:
                                size = 'size failed %r' % exc
                            try:
                                digest = q.sha256_file(ram)
                            except OSError as exc:
                                digest = 'failed %r' % exc
                        finally:
                            try:
                                os.unlink(ram)
                                deletion = 'deleted'
                            except OSError as exc:
                                deletion = 'delete failed %r' % exc
                            self.log('%s: %s, SHA-256 %s, %s' %
                                     (os.path.basename(ram), size, digest, deletion))
        except Exception:
            # Register capture must not prevent Enter or mask the guest fault.
            return

    def check_fatal_exception(self, s):
        if self.guest_fault is not None:
            raise self.guest_fault
        fault = fatal_exception98(s)
        if fault is None:
            return
        code, address = fault
        self.guest_fault = GuestFault('GUEST-FAULT %s %s' % (code, address))
        self.keep(s, 'fatal-exception')
        self.log('FATAL-EXCEPTION %s at %s' % (code, address))
        self.save_fault_registers()
        try:
            q.send_chord(self.port, 'ret', self.layout)
        except Exception as exc:
            raise self.guest_fault from exc
        raise self.guest_fault

    def observe_usbd_prompt(self, s, kind):
        desktop = (kind is None
                   and (self.usbd_copy_attempts > 0 or self.usbd_prompt in ('answered', 'skipped'))
                   and run_desktop_match(s, 'desktop-98se', console=True))
        if kind == 'usbd-copy':
            if self.usbd_skipped_retry and not usbd_copy_retry(s):
                # The initial form can replace the skipped path-error form directly.
                self.usbd_copy_attempts = 0
                self.usbd_skipped_retry = False
            if self.usbd_pending_path is not None:
                # Record the path error when its message is visible.
                event = ('rejected' if usbd_copy_retry(s)
                         else 'prompt still visible after')
                self.usbd_copy_events.append(event + ' ' + self.usbd_pending_path)
                self.usbd_pending_path = None
                self.usbd_prompt = 'seen'
            elif self.usbd_copy_attempts == 0 and self.usbd_prompt != 'seen':
                self.usbd_copy_events.append('seen')
                self.usbd_prompt = 'seen'
        elif (self.usbd_pending_path is not None
              or (self.usbd_prompt == 'skipped' and self.usbd_copy_attempts > 0)) and (
                kind in ('wizard', 'copy-files', 'restart') or desktop):
            if self.usbd_pending_path is not None:
                self.usbd_copy_events.append('accepted ' + self.usbd_pending_path)
                self.usbd_pending_path = None
                self.usbd_prompt = 'answered'
            self.usbd_copy_attempts = 0
            self.usbd_skipped_retry = False
            self.last = None
        return desktop

    def answer_usbd_prompt(self, s):
        attempt = self.usbd_copy_attempts
        if not attempt and self.last != s.digest():
            self.last = s.digest()
            return
        self.last = None
        dirs = self.copy_dirs or [r'C:\WINDOWS\OPTIONS\CABS']
        paths = list(dict.fromkeys(([self.setup_media_dir] if self.setup_media_dir else []) + list(dirs)))
        if attempt < len(paths):
            path = paths[attempt]
            if self.type_copy_path(s, 'usbd-copy', path):
                self.usbd_copy_attempts += 1
                self.usbd_copy_events.append('typed ' + path)
                self.usbd_pending_path = path
                self.usbd_prompt = 'typed'
        elif attempt == len(paths):
            self.unmatched = None
            name = self.keep(s, 'usbd-copy')
            q.send_chord(self.port, 'alt-s', self.layout)
            self.usbd_copy_attempts += 1
            self.usbd_copy_events.append('skipped')
            self.usbd_prompt = 'skipped'
            self.usbd_skipped_retry = usbd_copy_retry(s)
            self.record_copy_skip('usbd.sys', name)
            self.log('USBD-SKIP: usbd.sys not found in any folder offered (%s); Skip File sent; '
                     'class drivers that need the system usbd.sys may fail (%s)'
                     % (', '.join(paths), name))
        time.sleep(3)

    def record_copy_skip(self, filename, capture):
        line = 'COPY-SKIP: %s (%s)' % (filename, capture)
        self.copy_skips.append(line)
        self.log(line)

    def type_copy_path(self, s, kind, path):
        name = self.keep(s, kind)
        for key in ('home', 'shift-end', *path, 'ret'):
            live = self.capture()
            live_kind = modal98(live)
            if live_kind == 'fatal-exception':
                self.check_fatal_exception(live)
            if live_kind != kind:
                self.unrecognised(live)
                return False
            if len(key) == 1:
                q.send_text(self.port, key, self.layout)
            else:
                q.send_chord(self.port, key)
                time.sleep(0.12)
        self.log('9x %s: typed %s (%s)' % (kind, path, name))
        return True

    def observe_copy_prompt(self, s, kind, *, count=True):
        if kind == 'insert-disk':
            # The disk notice can interrupt a retry without changing the source.
            return
        if kind not in COPY_DIALOG_KINDS:
            if self.copy_prompt is not None:
                self.clear_copy_prompt()
            return

        template, source = copy_prompt_fingerprint(s, kind)
        filename = COPY_PROMPT_FILES.get(source)
        key = filename or source or ('message', copy_message_digest(s))
        prompt = (template or kind, key)
        if self.copy_prompt is not None and self.copy_prompt != prompt:
            self.clear_copy_prompt()
            self.same = 0
            self.last = None
        self.copy_prompt = prompt
        if count:
            self.copy_looks += 1
            if self.copy_looks >= COPY_PROMPT_LIMIT:
                raise GuestFault('COPY-PROMPT-STUCK: %s unresolved after %d looks'
                                 % (filename or 'copy prompt (file unknown)', self.copy_looks))

    def clear_copy_prompt(self):
        self.copy_looks = self.copy_typed = 0
        self.copy_prompt = None
        self.copy_skip_sent = False

    def copy_paths(self, kind):
        dirs = self.copy_dirs or [r'C:\WINDOWS\OPTIONS\CABS']
        # Generic legacy copy dialogs keep the package folder order.
        if (self.copy_prompt is not None and self.setup_media_dir
                and (self.copy_prompt[0] in ('9x-copying-files', '9x-usbd-copy')
                     or kind == 'insert-disk-copy')):
            dirs = [self.setup_media_dir, *dirs]
        return list(dict.fromkeys(dirs))

    def copy_file(self, s, kind):
        if self.copy_skip_sent:
            return
        _, key = self.copy_prompt
        paths = self.copy_paths(kind)
        filename = key if key in COPY_PROMPT_FILES.values() else None
        if self.copy_typed < len(paths):
            # Redraws can reset the folder sequence. Budget ten matrix
            # cycles, plus ten for its duplicated media entry.
            limit = 10 * len(paths) + 10
            submitted = self.copy_path_submissions.get(key, 0)
            if submitted >= limit:
                raise GuestFault('COPY-PROMPT-STUCK: %s unresolved after %d path submissions'
                                 % (filename or 'copy prompt (file unknown)', submitted))
            if self.submit_ordinary_copy_path(s, kind, paths[self.copy_typed]):
                self.copy_typed += 1
                self.copy_path_submissions[key] = submitted + 1
            return
        name = self.keep(s, kind)
        require_copy_skip(filename, paths, name)
        self.unmatched = None
        self.send_9x(name, q.send_chord, 'alt-s', self.layout)
        self.copy_skip_sent = True
        self.record_copy_skip(filename, name)

    def submit_ordinary_copy_path(self, s, kind, path):
        name = self.keep(s, kind)
        self.send_9x(name, q.send_chord, 'home')
        self.send_9x(name, q.send_chord, 'shift-end')
        self.send_9x(name, q.send_text, path, self.layout)
        self.send_9x(name, q.send_chord, 'ret')
        self.log('9x %s: typed %s (%s)' % (kind, path, name))
        return True

    def look9x(self, s):
        self.check_fatal_exception(s)
        if self.watch_usbd:
            if self.usbd_copy_attempts > 0:
                kind = modal98(s)
            else:
                source = (window_match(s, '9x-usbd-copy') is not None
                          or usbd_copy_message(s, window_match(s, '9x-copying-files')))
                kind = 'usbd-copy' if source else None
            if self.observe_usbd_prompt(s, kind):
                self.observe_copy_prompt(s, None)
                self.same = 0
                self.last = None
                self.usbd_unmatched = 0
                return
            if kind == 'usbd-copy':
                self.observe_copy_prompt(s, kind)
                self.answer_usbd_prompt(s)
                return
        if blue_message(s):
            self.observe_copy_prompt(s, None)
            # The system's own text-mode message: the blinking cursor keeps
            # two looks from being identical, so the digest test below
            # never fires. It is answered with Escape at the second look
            # in a row that shows the same message, the cursor's cell
            # masked.
            self.same = 0       # a message between two looks of a dialog
            self.last = None    # breaks their staying the same
            if self.blue_last is not None and same_but_cursor(self.blue_last, s):
                self.blue_last = None
                name = self.keep(s, 'message')
                q.send_chord(self.port, 'esc')
                self.log('9x message: Escape (%s)' % name)
                time.sleep(3)
            else:
                self.blue_last = s
            return
        self.blue_last = None
        d = legacy_dialog98(s)
        self.observe_copy_prompt(s, d)
        if d not in ('wizard', 'copy-files', 'box', 'restart', 'insert-disk', 'insert-disk-copy'):
            self.same = 0
            self.last = None
            return
        if self.require_ready_wizard and d == 'wizard' and not ready_wizard98(s):
            self.wait_for_wizard(s)
            return
        self.waiting_wizard = None
        dig = s.digest()
        if dig == self.last:
            self.same += 1
        else:
            self.same = 0
        self.last = dig
        if self.same < 1:
            return      # act only on a screen that stayed the same
        if d in COPY_DIALOG_KINDS:
            self.copy_file(s, d)
        elif d == 'restart':
            name = self.keep(s, d)
            key = self.restart_key
            # The monitor may close before it acknowledges the key.
            self.restart_requested = key == 'ret'
            self.send_9x(name, q.send_chord, key, self.layout)
            self.log('9x restart: %s (%s)' % (key, name))
        elif d == 'box':
            name = self.keep(s, d)
            # A question takes the phase's answer (Yes before the reading's
            # own phase, No during it); Insert Disk has no such key and
            # takes Enter, so a box still there at the next look gets
            # Enter, and the two alternate.
            self.box_turn += 1
            k = self.question_key if self.box_turn % 2 else 'ret'
            self.send_9x(name, q.send_chord, k, self.layout)
            self.log('9x box: %s (%s)' % (k, name))
        else:
            name = self.keep(s, d)
            self.send_9x(name, q.send_chord, 'ret')
            self.log('9x %s: Enter (%s)' % (d, name))
        self.same = 0
        self.last = None
        time.sleep(3)

    def lookxp(self, s):
        k = xp_logo(s, self.any_size_logo)
        if k == 'logo':
            name = self.keep(s, 'logo')
            if self.any_size_logo:
                # Software Installation and Hardware Installation share
                # the warning triangle and Continue Anyway accelerator.
                # Enter can choose STOP Installation on either box.
                q.send_chord(self.port, 'alt-c', self.layout)
                self.log('xp logo question at %dx%d: Continue Anyway (Alt+C, %s)' % (s.w, s.h, name))
                time.sleep(4)
                for _ in range(3):
                    try:
                        current = q.grab(self.port, self.scratch)
                    except Exception:
                        return True
                    if xp_logo(current, True) != 'logo':
                        break
                    if current.digest() != s.digest():
                        # Another signing dialog may have opened in its place.
                        name = self.keep(current, 'logo')
                    s = current
                    q.send_chord(self.port, 'alt-tab')
                    time.sleep(2)
                    q.send_chord(self.port, 'alt-c', self.layout)
                    self.log('xp logo question still visible: retried Continue Anyway (Alt+C, %s)' % name)
                    time.sleep(4)
                return True
            # The box can open without the focus (its title bar pale):
            # Alt+Tab brings it forward. Then Continue Anyway by its
            # accelerator; where that leaves the box, Shift+Tab moves the
            # focus one control back from STOP Installation and Enter
            # presses the one reached, until the box is gone.
            t = s.px(400, 227)
            if t[0] > 50:
                q.send_chord(self.port, 'alt-tab')
                time.sleep(3)
            q.send_chord(self.port, 'alt-c', self.layout)
            time.sleep(4)
            keys = 'alt-c'
            for _ in range(3):
                if xp_logo(q.grab(self.port, self.scratch)) != 'logo':
                    break
                q.send_chord(self.port, 'shift-tab')
                time.sleep(1)
                q.send_chord(self.port, 'ret')
                keys += ', shift-tab, ret'
                time.sleep(4)
            self.log('xp logo question: Continue Anyway (%s; keys %s)' % (name, keys))
            return True
        if k == 'sig2k':
            name = self.keep(s, 'sig2k')
            q.send_chord(self.port, 'ret')
            self.log('2000 box with the teal picture (Digital Signature Not Found: Yes, '
                     'or Unsafe Removal of Device: OK): Enter (%s)' % name)
            time.sleep(3)
            return True
        if self.fnh and self.cancel_xp_fnh_no_driver(s):
            return True
        if self.fnh and fnh_navy(s) >= 20:
            dig = s.digest()
            if dig != self.last:
                self.last = dig
                return
            self.last = None
            self.walk_fnh(s)

    def cancel_xp_fnh_no_driver(self, s):
        if not self.any_size_logo or not xp_fnh_no_driver(s):
            return False
        # The active title strip and the page must still be visible when
        # we send Escape. A dialog that took focus meanwhile gets no key.
        try:
            s = q.grab(self.port, self.scratch)
        except Exception:
            return True
        if not xp_fnh_no_driver(s) or xp_logo_triangle(s):
            self.log('Found New Hardware no-driver page lost focus or closed before Escape')
            return True
        name = self.keep(s, 'fnh-no-driver')
        q.send_chord(self.port, 'esc')
        self.log('Found New Hardware offers an Internet search: Escape sent (%s)' % name)
        return True

    def fnh_title(self, s):
        """The Found New Hardware wizard's navy panel: its topmost navy
        point on an 8-pixel grid (x, y), or None. xHCI98's
        Invoke-LegXpFnhPage reads the title bar above it."""
        for y in range(8, s.h, 8):
            for x in range(8, s.w, 8):
                c = s.px(x, y)
                if c[0] == 0 and c[1] == 0 and 128 <= c[2] <= 132:
                    return (x, y)
        return None

    def walk_fnh(self, s):
        """Walks the Found New Hardware wizard (2000, XP) to its end, as
        xHCI98's walk-fnh step does: Alt+T ("No, not this time", XP), then
        Enter on each page, the default button (Next, then Finish).
        Keys go only to the wizard: its title bar, a strip of it read on
        the first page just above the navy panel, must be active (dark
        blue: XP's (0,84,227), the dark end of 2000's gradient; an inactive
        one is pale or grey), and Alt+Tab brings it forward when it is not;
        before each later Enter that strip must still read the same, or the
        wizard is gone or behind another window and nothing is sent."""
        name = self.keep(s, 'fnh')
        pt = self.fnh_title(s)
        if pt is None:
            return
        x0, x1 = max(0, pt[0]), min(s.w, pt[0] + 150)
        y0, y1 = max(0, pt[1] - 22), max(0, pt[1] - 6)

        def strip(scr):
            return [scr.px(x, y) for y in range(y0, y1) for x in range(x0, x1, 2)]

        def active(st):
            reds = sorted(c[0] for c in st if not (c[0] > 200 and c[1] > 200 and c[2] > 200))
            return bool(reds) and reds[len(reds) // 2] < 60

        ref = strip(s)
        if not active(ref):
            q.send_chord(self.port, 'alt-tab')
            time.sleep(3)
            s = q.grab(self.port, self.scratch)
            ref = strip(s)
            if not active(ref):
                self.log('Found New Hardware wizard not brought forward; no key sent (%s)' % name)
                return
        q.send_chord(self.port, 'alt-t', self.layout)
        time.sleep(1)
        q.send_chord(self.port, 'ret')
        pages = 1
        for _ in range(6):
            time.sleep(10)
            s2 = q.grab(self.port, self.scratch)
            if xp_logo(s2, self.any_size_logo):
                self.lookxp(s2)
                continue
            if self.cancel_xp_fnh_no_driver(s2):
                break
            if strip(s2) != ref:
                break
            self.keep(s2, 'fnh-page')
            q.send_chord(self.port, 'ret')
            pages += 1
        self.log('Found New Hardware wizard walked: Alt+T, Enter on %d pages (%s)' % (pages, name))
        time.sleep(3)

    def looknt6(self, s):
        if nt6_red(s) >= 100:
            name = self.keep(s, 'unsigned')
            # "Install this driver software anyway": the box opens without
            # the focus; a click needs none. The pointer, not yet moved at
            # the install, rests at the middle of the screen, on that
            # choice of the centred box (xHCI98's reading).
            q.hmp(self.port, 'mouse_button 1')
            time.sleep(0.3)
            q.hmp(self.port, 'mouse_button 0')
            self.log('nt6 unsigned question: clicked at the pointer (%s)' % name)
            time.sleep(5)

    def escape98(self, allow_restart=False):
        """98 SE and ME: the Add New Hardware wizard the controller raises
        at every start while it has no driver, escaped when it is on the
        screen (xHCI98's esc-wizard98 step). An opted-in phase can answer
        a recognized restart question with its restart key. Returns True
        when a key was sent."""
        try:
            s = q.grab(self.port, self.scratch)
        except Exception:
            return False
        self.check_fatal_exception(s)
        if self.watch_usbd:
            modal = modal98(s)
            if self.observe_usbd_prompt(s, modal) or modal == 'usbd-copy':
                return False
        kind = dialog98(s, recognize_restart=allow_restart)
        if kind == 'restart':
            self.look9x(s)
            return self.restart_requested
        if allow_restart:
            self.last = None
            self.same = 0
        if kind not in ('wizard', 'box'):
            return False
        name = self.keep(s, 'esc98')
        q.send_chord(self.port, 'esc')
        self.log('9x wizard escaped (%s)' % name)
        time.sleep(3)
        return True

    def cancel_fnh(self, tries=8):
        """2000 and XP: the Found New Hardware wizard for the controller,
        while it has no driver, cancelled (Escape; Alt+Tab first when the
        wizard does not have the focus). Returns what was done."""
        done = 0
        for _ in range(tries):
            try:
                s = q.grab(self.port, self.scratch)
            except Exception:
                time.sleep(3)
                continue
            if self.any_size_logo and xp_logo_triangle(s):
                return 'signing dialog visible (%d wizard Escape attempts)' % done
            if self.cancel_xp_fnh_no_driver(s):
                done += 1
                time.sleep(6)
                continue
            if fnh_navy(s) < 20:
                return 'no wizard open (%d cancelled)' % done
            self.keep(s, 'fnh-cancel')
            q.send_chord(self.port, 'esc')
            time.sleep(6)
            s = q.grab(self.port, self.scratch)
            if fnh_navy(s) >= 20:
                q.send_chord(self.port, 'alt-tab')
                time.sleep(3)
                if self.any_size_logo:
                    s = q.grab(self.port, self.scratch)
                    if xp_logo_triangle(s):
                        return 'signing dialog visible after Alt+Tab'
                    if fnh_navy(s) < 20:
                        continue
                q.send_chord(self.port, 'esc')
                time.sleep(6)
            done += 1
        return 'wizard still open after %d tries' % tries


# Exact RGB fingerprints of the named screen regions. For a window,
# the first crop locates the dialog and the remaining crops are relative
# to it. The active caption/decoration is part of the fingerprint.
WINDOW_TEMPLATES = {
    # The D: folder window of Windows 2000 (its title text, active), at any place on the screen.
    'w2k-explorer-d': (
        ((25, 9), 'ffffffffffffffffffffffffffffff10287308246bffffffffffffffffffffffffffffff',
         ((22, 5, 110, 14),),
         '8bedeeb3b23ffbffc6175ec057c0f7819a399eb97515d0d6813dae0cef3d2cca'),
    ),
    'nt6-fnh-idle': (
        # Vista's Found New Hardware dialog for the USB controller ("Windows needs to install driver
        # software for your Universal Serial Bus (USB) Controller") while it does not have the focus
        # (the close button grey): the Windows Defender balloon or a taskbar click took it. Located by
        # a run of its heading text, hashed over the Cancel button, the heading, the close button and the
        # left part of the "Ask me again later" row; the glass title bar, which shows the wallpaper,
        # and the pointer are left out, so the dialog may stand anywhere over any wallpaper. The click
        # lands where the PS/2 pointer rests (the screen centre), which looknt6 holds to that row.
        # screen-templates/fnh-vista-idle-800.png (at 165,80) and fnh-vista-dark-800.png (at 165,95)
        ((20, 43), 'ffffffffffffffffffffebd47232999bd5fffffffffffffffffffffffff1ba7799009fe3',
         ((385, 313, 58, 28), (17, 38, 425, 45), (417, 10, 26, 15), (18, 182, 150, 56)),
         '173e1295a18b6a604e98d66a8127f65546115445c543c61e8e109d5f4fe14c52'),
    ),
    'nt6-activation': (
        # Vista's "Activate Windows now" page (an unactivated base past its grace period raises it at the
        # logon): the heading and the sentence under it, which stand over any wallpaper. The PS/2 pointer
        # rests at the screen centre, on its "Activate later" row, and a click there closes it.
        # rh-r30 relgate guest rg30 install vista-x86 screens/ckbd-0.png (window at 85,28)
        ((147, 88), 'ffebd47232afbaebffffffe39b32999bd5ffffffffffd5c20077d4ba9f9972bcf1',
         ((45, 70, 200, 40), (45, 138, 330, 40), (547, 509, 66, 22)),
         '856680d121515f29557a44bb64bc425b22e6f67340c27f3a60055c0f64e1506d'),
    ),
    'nt6-scanfix': (
        # Vista's own "Do you want to scan and fix <volume>?" box for a stick pulled out mid-copy by the rig:
        # Escape closes it (Continue without scanning). The heading's first words and the second choice.
        # rh-r44 screens/b2-w046-desktop-mismatch.png (window at 170,124)
        ((113, 51), 'ffffffffd5c20077d4eafff1ba77afbaebffffebd47232c2d4fff1ba77999bd5ff',
         ((55, 30, 235, 28), (55, 215, 250, 28)),
         '0bb0abb985f499c61cfe3bdb327ec1d89d0995ba1f65bf6bb33176f5d7a7b5d1'),
    ),
    'nt6-restart': (
        # Vista's "You must restart your computer to apply these changes" box after a driver install: Escape
        # is Restart Later. rh-r30 screens/b2-w142-modal-not-recognised.png (window at 210,172)
        ((261, 49), 'ffffe39b32990077d4eaffffffffffffd5c20032c2d4fffffffff1ba779972bcf1',
         ((17, 30, 340, 60), (17, 88, 270, 30), (251, 133, 95, 22)),
         'b6d0405001a19b502ade8e2c1afcccd02d8ba954a6ef094804bef15058b151a4'),
    ),
    'nt6-fnh': (
        # The same dialog with the focus (the close button red): Escape is its Cancel.
        # screen-templates/fnh-vista-800.png (at 165,80)
        ((20, 43), 'ffffffffffffffffffffebd47232999bd5fffffffffffffffffffffffff1ba7799009fe3',
         ((385, 313, 58, 28), (17, 38, 425, 45), (417, 10, 26, 15)),
         '01935109c5df011cdc66766fef2941e84dc522c822d46d76005446e4ad06cbd2'),
    ),
    '9x-wizard': (
        # sleepkeep/98se/sk-fix98r3-98se-matrix/screens/setup-w001-wizard.png
        ((144, 9), '0000a80000a80000a8ffffffffffffffffffffffffffffff0000a80000a80000a80000a8',
         ((0, 0, 159, 12),),
         '0f0553fdb9141c214586d99bb3c717107eaee124cf4ae319b0a086a357af97c0'),
        # buildclean/pfw98/fixtures/me-w001-wizard.png
        ((140, 10), 'ffffff0000a8ffffffffffff0000a80000a80000a8ffffffffffffffffffffffffffffff',
         ((0, 0, 154, 13),),
         '003fe35b235c05fdd07bc02bd98c7e7e7d74f9225bceaf1ae44d0118c35f9526'),
    ),
    '9x-usbd-copy': (
        # rigcore/corpus/rig11-98se-w012-source.png. Leave the path text and caret out.
        ((56, 9), '0000a8ffffffffffffffffff0000a80000a80000a80000a80000a80000a80000a80000a8',
         ((0, 0, 438, 166), (0, 166, 72, 17), (299, 166, 139, 17), (0, 183, 438, 14)),
         '50195179c214cf9b8c18c6bd629940da94030e8fb429324a345cb6310e39d1c3'),
        # rigcore/corpus/rig12-98se-w008-source-again.png: the same prompt after OK on a path with no
        # file ("Setup could not find a file on the specified path").
        ((56, 9), '0000a8ffffffffffffffffff0000a80000a80000a80000a80000a80000a80000a80000a8',
         ((0, 0, 438, 166), (0, 166, 72, 17), (299, 166, 139, 17), (0, 183, 438, 14)),
         'c2ceb14e8c02a595df94386722b5877786038b852b70ed8a6377c90ab98902b2'),
    ),
    '9x-insert-copy': (
        # decisions/x4p/runs/decisions.x4y-98se-xhci98/98se/screens/b4-w007-insert-disk-copy.png
        ((60, 11), 'ffffff0000a80000a80000a80000a80000a80000a80000a80000a80000a80000a80000a8',
         ((0, 0, 79, 14), (57, 144, 76, 16)),
         '2094e6b4aeeb59ac3110933fe11dfd3e5c41dce2553764f6e89cb574979b1a2c'),
    ),
    '9x-unsafe-removal': (
        # Windows Me: Unsafe Removal of Device, OK button focused (install gate me, matrix/me/screens/b2-w084).
        ((6, 10), 'ffffff0000a80000a80000a8ffffffffffff0000a80000a8ffffffffffffffffff0000a8',
         ((0, 0, 425, 20), (0, 22, 425, 125)),
         '3affa45962f3361492bc3ca4bfafa53b412302c4b8b3ec610903132f9b727544'),
    ),
    '9x-insert': (
        # sleepkeep/98se/sk-fix98r3-98se-matrix/screens/b2-w016-insert-disk.png
        ((56, 9), '0000a80000a8ffffffffffff0000a80000a80000a80000a80000a80000a80000a80000a8',
         ((0, 0, 76, 12), (55, 32, 139, 13)),
         '6d99bafdc123f7872f448931c32f041f89b27d3e7b9c76551354d58afed773ae'),
    ),
    'w2k-run-media-error': (
        # The active E: error over an inactive Run box after a setup fallback.
        ((36, 5), '214184213c8429418421418429418421418429458c29418429458c29458429498c294584',
         ((0, 0, 245, 126),),
         'd154f1f1128a54b58f0f1b0cb2762a48ffeba80f959def93694234e00adf4b42'),
    ),
    'run': (
        # auditfix/rigT/keyguard-fixtures/98-run.png
        ((20, 12), 'ffffffffffff0000a80000a80000a80000a80000a80000a80000a80000a80000a80000a8',
         ((0, 0, 68, 16), (4, 81, 46, 16)),
         '540e1debbcea5289bd6b491c799b315ec4e6826c5d6f643642f987906dea3fd3'),
        # auditfix/rigT/keyguard-fixtures/xp-run.png
        ((4, 11), '0a1883036bfb69a7fef8f9fdf8f8fb085fea066cfcf1f6feffffff8188bf9dc5fdffffff',
         ((0, 0, 62, 16), (6, 88, 40, 14)),
         '3155c90e2afba18986e4386b49c30f899eca883992f719f3f0c5f8489603e06d'),
        # x98regress/results/x98r2-2k/screens/x31ring-kbd-run-1.png
        ((20, 11), '103073ffffffffffff18307b18307318347b18307b18347b18347b21347b18347b21387b',
         ((0, 0, 50, 17), (8, 82, 39, 12)),
         '3ddd36160a8f2f2512765da5a368d7b7eb5c51785c44fc38787e4730cc4e31ff'),
        # plat1b/remote/me/screens/kbd-run-1.png
        ((20, 11), '0000a80000a8ffffffffffff0000a80000a80000a80000a80000a80000a80000a80000a8',
         ((0, 0, 50, 15), (6, 82, 39, 15)),
         'ddc73371d33766026d526845833d43bbb0fdd36e56b0c5d9c4ba31116d9be972'),
        # x98regress/results/x98r2-w7/screens/x31ring-kbd-run-1.png
        ((4, 13), 'e5f1fed6e8fd5198ef81b1f07aa9ed75a3e96f9ce56a96e27299e11d59cce6f1feb8c2ce',
         ((0, 0, 59, 21), (8, 94, 43, 17), (364, 2, 31, 20)),
         'a88e1b7d14f17b6b844bab9b43abd81d6771bfc9200c33fbadfa6d41a8a90f4a'),
        # treeread/results/treeread-tree-vista-r2/screens/kbd-first-run-1.png
        ((4, 13), 'e5f1fed6e8fd5198ef81b1f07aa9ed75a3e96f9ce56a96e27299e11d59cce6f1feb8c2ce',
         ((0, 0, 59, 17), (8, 96, 43, 17), (365, -1, 33, 17)),
         '0b0d9da7ed49627331b40cee04738155117e84dac37f8f57ffe8f5ef044481ca'),
        # rh-r45 screens/b3-w007 (screen-templates/run-81-dropdown-1024.png): 8.1's Run box while its path list is open (the
        # caption goes inactive): the Open label and the OK, Cancel and Browse row only. The window at (10,512).
        ((156, 169), '0000003585ccededededededededa95f003585ccededededededcc853500005fa9',
         ((15, 100, 35, 20), (116, 160, 290, 32)),
         '86d2a804ca4891297de2493161dad3a571f552a1c8d82923f45de54a3427c23c'),
        # rh-r32 screens/b2-w040 (screen-templates/run-vista-dropdown-800.png): Vista's Run box while its path
        # list is open (the list has the focus, so the close button is grey): the caption and the Open label only.
        ((4, 13), 'e5f1fed6e8fd5198ef81b1f07aa9ed75a3e96f9ce56a96e27299e11d59cce6f1feb8c2ce',
         ((0, 0, 59, 17), (8, 96, 43, 17)),
         '169b2e409b87b1c9fa8de179a70c08c697927f585c7c3f970c3618db2ed07f5a'),
        # win-next15/readings/xp64-release/screens/kbd-run-1.png
        ((4, 17), 'ffffff0a1883036bfb69a7fef8f9fdf8f8fb085fea066cfcf1f6feffffff8188bf9dc5fd',
         ((0, 0, 62, 22), (7, 87, 37, 12)),
         'f370afbee50f77c9b90921e9f5a6620dc5a93174da32453f91a7eb4a3a1e2bae'),
        # os-gaps/tbnet/results/osgaps-sk-e1-w10x86-r2/screens/setup-run-0.png
        ((4, 18), '7cbae178b9e273b8e36fb7e46ab6e565b4e560b3e65bb2e757b0e75cb8f482bbe6f8f8f8',
         ((0, 0, 53, 24), (2, 99, 37, 17), (364, 1, 23, 22)),
         '16e5a2dbfbb08c31a78ea15e7dec796b9e8e18b23ed3b900c8c7bd14a2d32958'),
        # os-gaps/rdcu/results/osgaps-sk-rdcu-81-p5/screens/kbd-run-1.png
        ((24, 19), '28474ad2c869f0c85573282828282828283fb3b14a50283fb3c869f0c85f944728739869',
         ((0, 0, 54, 23), (-161, 99, 31, 15), (196, 0, 36, 19)),
         '0f4ac65e3cdfbf319a84a2dd0544e8cc6abda7579fcaa9100e32f0349ba6ff6a'),
    ),
    'admin-console': (
        # os-gaps/rdcu/results/osgaps-sk-rdcu-81-p5/screens/setup-cmd.png
        ((200, 10), 'f0c869b3632828283494b169f0c869d27f3428282828474ad2c869f0c85f944728286355',
         ((0, 0, 233, 22), (400, -4, 45, 21)),
         '62dec9f221bd7d9efe53685aa5339322ba0d41e005fc846ca3de438e2d2f3254'),
    ),
    'properties': (
        # auditfix/rigT/cand/af5/stage/runs/auditfix-T-af5.auditfix.xp-hub-quick/xp/screens/setup-sig-1.png
        ((0, 14), '0265f90368fa0663f00945c50a18830932a80956d90671fe0772fd0774fe8fc0feffffff',
         ((0, 0, 144, 17),),
         '104fb135b91086880a833294c1dce51c8dc209375a45e37994ab41f95745e8bc'),
        # x98regress/results/x98r2-2k/screens/setup-sig-1.png
        ((88, 10), '314d8c314d94314d8cffffffffffff315194ffffffffffff31518c39519431518c395594',
         ((0, 0, 112, 16),),
         'e68f07ce9eccb2746b8c7c83134c9aad4eab34dadd14d4d5b63dd16358acf1ca'),
    ),
    'properties-hardware': (
        # auditfix/rigT/cand/af5/stage/runs/auditfix-T-af5.auditfix.xp-hub-quick/xp/screens/setup-sig-1.png
        ((0, 14), '0265f90368fa0663f00945c50a18830932a80956d90671fe0772fd0774fe8fc0feffffff',
         ((0, 0, 144, 17), (103, 272, 93, 18)),
         '9a1775733a925a645561225051c6c1a97ab65ede0c62633cfad152587646eed7'),
        # x98regress/results/x98r2-2k/screens/setup-sig-1.png
        ((88, 10), '314d8c314d94314d8cffffffffffff315194ffffffffffff31518c39519431518c395594',
         ((0, 0, 112, 16), (97, 251, 99, 17)),
         '883cb2362969d379a8f848e261ecdb6900086099a7dd23711b323541fd244a09'),
    ),
    'signing': (
        # auditfix/rigT/cand/af5/stage/runs/auditfix-T-af5.auditfix.xp-hub-quick/xp/screens/setup-sig-2.png
        ((20, 12), '0164f90060f9d1e1fcffffffd2d4e80a1883045bf2bdd6fdffffffbfc3dfb2cffdf8fafe',
         ((0, 0, 156, 19),),
         '693e1fa28eab945606e4919d3586e502c3a2d7405fa8cff6baccba9a0d361b2f'),
        # x98regress/results/x98r2-2k/screens/setup-sig-2.png
        ((60, 4), '29418429458c294584ffffffffffff29498c29458431498c29498431498c29498c314d8c',
         ((0, 0, 147, 16),),
         'fe5c56d99c29dbdf7c73a8b3ed56ad03a0ee7f2808e221843f05217742a48c32'),
    ),
    '9x-copying-files': (
        # screen-templates/copying-files-98se.png (b2-w024). Match the
        # active title, source label and top edge of the combo box.
        # The filename, message and editable path are outside the match.
        ((48, 9), '0000a80000a80000a80000a8ffffffffffff0000a80000a80000a80000a80000a8ffffff',
         ((0, 0, 91, 15), (59, 145, 76, 15), (60, 164, 211, 2)),
         'ce1a4652bbc38b1c85b93d73983f0266e41dad1465602e7134fc23638f20b09b'),
    ),
    '9x-copy': (
        # sleepkeep/98se/sk-fix98r3-98se-matrix/screens/b2-w017-copy-files.png
        ((104, 9), 'ffffff0000a8ffffffffffff0000a80000a8ffffffffffff0000a80000a8ffffffffffff',
         ((0, 0, 117, 11), (54, 143, 81, 15)),
         'fc0a19874755d67a40cd406739531f286d9b99d0fc661fdfeb14815c5ef2ec15'),
    ),
    'xp-logo': (
        # auditfix/rigT/keyguard-fixtures/xp-hardware-installation.png
        ((100, 10), '9bc2fcf8f9fcb5bad90164f9d1ddf6ffffffc8dbfbd1dff9ffffff9ea4ce055deea7c9fc',
         ((0, 0, 182, 13), (66, 39, 269, 17)),
         '282b654d7976693d5c4e8eaea924f0aec082f3675cb3f1676b3005aef9560a0e'),
        # auditfix/rigT/keyguard-fixtures/xp-software-installation.png
        ((0, 12), '0160f50265f90368fa0663f00945c50a18830932a80956d90671fe0772fd0774fe0954d3',
         ((0, 0, 160, 13),),
         '62b2f7841d24af1028abf6227e95c3af05952df3c32d88ca4ae78b2b284fc7a8'),
    ),
    'xp-fnh': (
        # auditfix/rigT/keyguard-fixtures/xp-fnh.png
        ((164, 8), '0452e20058ebffffffffffffaaafd49db3e80930ad0055ead0dffbffffffb5c3ea0a1883',
         ((0, 0, 198, 12),),
         '0460751284ebb958bd83e5f28de524f39c149abcfa34cd6015641fa032267281'),
        # newrigs/results/newrigs-uas-2000-xhci-r2/screens/setup-w001-fnh-cancel.png
        ((152, 3), '395994425d9c39599cffffffffffff425d9c42599c425d9c395d9c425d9c425d9c425d9c',
         ((0, 0, 170, 16),),
         'ab07f884447f800104d202672f7f0dad72af15aa2f035319d2f256e11a959cdf'),
    ),
    'xp-fnh-internet': (
        # auditfix/rigT/keyguard-fixtures/xp-fnh.png
        ((164, 8), '0452e20058ebffffffffffffaaafd49db3e80930ad0055ead0dffbffffffb5c3ea0a1883',
         ((0, 0, 198, 12), (163, 167, 284, 29)),
         'ad6999bdcfa8f005c8e6370873e13e8a50a94d26a887d4121463b7eef6f93e35'),
    ),
    'w2k-fnh-page': (
        # newrigs/results/newrigs-uas-2000-xhci-r2/screens/b2-w001-fnh.png
        ((152, 3), '395994425d9c39599cffffffffffff425d9c42599c425d9c395d9c425d9c425d9c425d9c',
         ((0, 0, 170, 16), (164, 29, 257, 46)),
         '08b388633bee0bd268399b5f451659d01d04658afccd5582341416261bf0924e'),
        # newrigs/results/newrigs-uas-2000-xhci-r2/screens/b2-w002-fnh-page.png
        ((152, 3), '395994425d9c39599cffffffffffff425d9c42599c425d9c395d9c425d9c425d9c425d9c',
         ((0, 0, 170, 16), (14, 24, 223, 20)),
         '7c76b568b1ea4a43e06b85e93070c1012bbfe004d0bdb94a30cfe85cdac14cd5'),
        # newrigs/results/newrigs-uas-2000-xhci-r2/screens/b2-w003-fnh-page.png
        ((152, 3), '395994425d9c39599cffffffffffff425d9c42599c425d9c395d9c425d9c425d9c425d9c',
         ((0, 0, 170, 16), (14, 24, 201, 20)),
         '3b1aa71ed31008c35a26b50633a548ece8bf8eafed7ae513c7c861577aedf8b4'),
        # newrigs/results/newrigs-uas-2000-xhci-r2/screens/b2-w004-fnh-page.png
        ((152, 3), '395994425d9c39599cffffffffffff425d9c42599c425d9c395d9c425d9c425d9c425d9c',
         ((0, 0, 170, 16), (14, 24, 230, 20)),
         '794894c34104c5bcc39b627118ef0c1ee9caa3338ee71a4fa4f3fd7894db932d'),
        # newrigs/results/newrigs-uas-2000-xhci-r2/screens/b2-w005-fnh-page.png
        ((152, 3), '395994425d9c39599cffffffffffff425d9c42599c425d9c395d9c425d9c425d9c425d9c',
         ((0, 0, 170, 16), (164, 29, 257, 46)),
         '9664d00471dd4a46cf9811e5a7130b147119f508381a5ac6711c9ecbc8d4d79f'),
    ),
    'xp-fnh-next': (
        # auditfix/rigT/cand/af5/stage/runs/auditfix-T-af5.auditfix.xp-hub-report/xp/screens/install-w003-fnh-page.png
        ((164, 7), '0452e20058ebffffffffffffaaafd49db3e80930ad0055ead0dffbffffffb5c3ea0a1883',
         ((0, 0, 192, 14), (170, 228, 161, 18)),
         '7bc1474c20d074e0332b23014d0edcfc2b283ad54a64f33ad29a1faf351689ce'),
    ),
    'xp-fnh-finish': (
        # auditfix/rigT/cand/af5/stage/runs/auditfix-T-af5.auditfix.xp-hub-report/xp/screens/install-w004-fnh-page.png
        ((164, 7), '0452e20058ebffffffffffffaaafd49db3e80930ad0055ead0dffbffffffb5c3ea0a1883',
         ((0, 0, 192, 14), (166, 29, 253, 47)),
         '11aae61b78245db77a7c2c54c4779d9973fe15ad774b22576f373217994ddaaf'),
    ),
    'xp-fnh-no-driver': (
        # pkgset/guest/g8/runs/pkgset-guest8-final.pkgset.l5/xp/screens/install-a-w004-fnh-no-driver.png
        ((108, 7), 'c9cce30452e2c7dafaffffffaaafd40937b50058eb0932ad8188bfffffffe9eef90452e2',
         ((0, 0, 193, 18), (16, 30, 417, 16)),
         'b7ade717199cf6a13ea71dbf320653efd6c5261eb9ad885b32a54d02111b8dee'),
    ),
    'sig2k': (
        # nvme34t/cxA-runs/nvme34t-a-w2k-ship/screens/install-w002-sig2k.png
        ((92, 9), '314d8c31498c314d94314d8cffffff314d8c315194314d8c315194ffffff39519431518c',
         ((0, 0, 189, 13),),
         '4bf23fc25a419bc987c62972e95ab2ca3d27673f2476fff794ce619d23535eb3'),
    ),
    'unsafe-removal': (
        # win-next8/remote/a/2000/screens/b2-w001-sig2k.png
        ((168, 10), '5a7db5637dbd637db56382bd637db56382bd6382b56382bd6382b56b82bd6382bd6386bd',
         ((0, 0, 191, 13),),
         'ebf7b6bb7ff7e11ff4bbb3e1546270dbc66207e52fa9c897a43be3341ab59abb'),
    ),
    'unsigned': (
        # x98regress/results/x98r2-w7/screens/b1-w001-unsigned.png
        ((356, 17), 'd99bd4ffeabae10072edeaeaed7200da72baf9ffd4e70072edeafff39b00db0100db009b',
         ((0, 0, 399, 22), (411, -27, 30, 14), (24, 140, 172, 23)),
         '2436b72c319f39ba5e8713a37fb5a8f921ac5c08f780e658141d8e0a30cc1f68'),
        # os-gaps/tbnet/results/osgaps-sk-e1-vista-r3/screens/b1-w001-unsigned.png
        ((364, 16), 'd99bd4ffeabae10072edeaeaed7200da72baf9ffd4e70072edeafff39b00db0100db009b',
         ((0, 0, 407, 22), (422, -28, 27, 13), (31, 141, 172, 21)),
         'ef1a801cf18745addeb9c84d2586315b977f2d87e1368bf978f929df55312a71'),
        # os-gaps/tbnet/results/osgaps-sk-e1-w10x86-r2/screens/b1-w001-unsigned.png
        ((356, 16), 'ffdb90e0003aeddbdbed3a00da3a90f9ffb6e7003aeddbfff26600db0100db0066f3ffff',
         ((0, 0, 397, 25), (-56, -39, 7, 7), (3, 145, 197, 24)),
         'c1b8861e753ebd61e34262dfa7514925124b8f41616a10aca939a4434f2a6e1f'),
    ),
    'consent-vista': (
        # os-gaps/tbnet/results/osgaps-sk-e1-vista-r3/screens/setup-consent.png
        ((36, 9), 'ffffffd49b009bd4ffffffeaba7272baead49b72baeaffeaba729bd4eaba7272baeaffff',
         ((0, 0, 173, 29), (-48, -66, 325, 23), (299, -96, 33, 18)),
         '8c84624316cb03d877716e593bbe5e8d58bb5d41e199da042be9ecd118faa4f8'),
    ),
    'consent-7': (
        # os-gaps/tbnet/results/osgaps-sk-e1-w7/screens/setup-consent.png
        ((36, 13), 'd49b009bd4ffffffeaba7272baead49b72baeaffeaba729bd4eaba7272baeaffffffffff',
         ((0, 0, 176, 20), (-150, -62, 372, 46), (216, -90, 34, 21)),
         'df16845c5b88a8735fb704c588fe68db980d541ddbb4f1feac2f8831d694e3c7'),
    ),
    'consent-10': (
        # os-gaps/tbnet/results/osgaps-sk-e1-w10x86-r2/screens/setup-consent-0-0.png
        ((24, 6), '1e1e1e1c1c1c1b1b1b1a1a1a1717171111110e0e0e0d0d0d0c0c0c060606010101000000',
         ((0, 0, 298, 25), (-2, -121, 140, 18), (-1, -90, 368, 52)),
         '8df43f2c917cef31f5477c5b213dde2c3be68fd59a7839224f8958626e74420c'),
    ),
    'consent-winx': (
        # os-gaps/rdcu/results/osgaps-sk-rdcu-81-p5/screens/setup-consent.png
        ((68, 7), 'ffffffffdb903a003a90dbffffffb6660000003a90dbffffffb6660000003a90dbffffff',
         ((0, 0, 180, 18), (-150, -66, 373, 41), (219, -105, 34, 25)),
         '5693fbb22c70b94d3b43274280f32340e3ece1ce8e496fd35d5cfb5b3e2f65c1'),
    ),
}

DESKTOP_98SE_BOXES = ((0, 0, 640, 458), (0, 458, 582, 19), (634, 458, 6, 19), (0, 477, 640, 3))
DESKTOP_2000_800_BOXES = ((0, 0, 800, 570), (0, 570, 730, 28), (795, 570, 5, 28), (0, 598, 800, 2))
# Keep the taskbar and tray frame, except where the keyboard indicator shifts
# the left tray edge (928,744)-(953,766) and the clock text changes (955,751)-(1011,761).
DESKTOP_2000_R22_BOXES = ((0, 0, 1024, 744), (0, 744, 928, 22), (953, 744, 71, 7),
                        (953, 751, 2, 10), (1011, 751, 13, 10), (953, 761, 71, 5), (0, 766, 1024, 2))
# The USB tray starts farther left when the removal icon appears.
DESKTOP_2000_USB_TRAY = (703, 576, 798, 598)
# The media contents and free-space count can change between builds.
# Keep the Explorer frame, desktop, task button and pane divider.
SETUP_2000_EXPLORER_BOXES = (
    (0, 0, 800, 208), (0, 208, 114, 361), (786, 208, 14, 361),
    (0, 569, 727, 31), (114, 542, 306, 2), (420, 542, 348, 2), (299, 378, 17, 160),
)

FIXED_TEMPLATES = {
    # Match the entire desktop with only the taskbar clock area omitted.
    # sleepkeep/98se/sk-fix98r3-98se-matrix/screens/setup-desktop.png
    'desktop-98se': ((640, 480), DESKTOP_98SE_BOXES,
        '9cc768dfc59c49b85abb2fe1e18b72fb0212fbe6225afb1e12dc00680079a88e'),
    # plat1b/remote/me/screens/setup-desktop.png
    'desktop-me': ((640, 480),
        ((0, 0, 640, 458), (0, 458, 577, 19), (634, 458, 6, 19), (0, 477, 640, 3)),
        'd73622feab46e6aedf5431a32441e376c037aeaa5af71a88c655c0a215a18443'),
    # treeread/res/treeread-tree-vista/screens/mouse-before-a.png
    'desktop-vista': ((800, 600),
        ((0, 0, 800, 571), (0, 571, 730, 27), (796, 571, 4, 27), (0, 598, 800, 2)),
        'cd796072ed22d93d260e0209904995eded7ede2096549d706b8b082748637886'),
    # wininst/WSB2-stage/runs/final.wininst.wsb2-w7-xhci-bot/reading/7/screens/setup-desktop.png
    'desktop-7': ((800, 600),
        ((0, 0, 800, 563), (0, 563, 722, 36), (785, 563, 15, 36), (0, 599, 800, 1)),
        '2134f73254b9e7573426d8a6e058564e764ca9035b882e4704a16655e2ab5bba'),
    # x98gaps: the x98sim 7 x64 base (xhci98 t28pre) desktop without the notification balloon: the wallpaper,
    # the lower left and the Start button and quick launch only. Action Center and driver balloons alike.
    'desktop-7-x98': ((800, 600),
        ((0, 0, 800, 480), (0, 480, 170, 83), (0, 563, 172, 36)),
        '4c8811522d63e998c71388461f0847822faef0fef93af21b890ab5f540a81d36'),
    # os-gaps/rdcu/results/final.os-gaps.rdcu-81/screens/setup-desktop.png
    'desktop-81': ((1024, 768),
        ((0, 0, 1024, 730), (0, 730, 947, 37), (1016, 730, 8, 37), (0, 767, 1024, 1)),
        '72e6e7e41d0eb30d76ad866922bdebcfbd2c1557313ffd697879edfeb1366e42'),
    # Vista's desktop with the Windows Defender balloon ("Check your antispyware software status") up, which
    # it stays for minutes on a slow emulated CPU, and the pointer at rest at the screen centre: the whole
    # picture above the taskbar, balloon and pointer included, the taskbar left of the tray, the bottom
    # line. fixed_match takes it for the desktop kind 'desktop-vista'.
    # screen-templates/desktop-vista-balloon-800.png
    'desktop-vista-balloon': ((800, 600),
        ((0, 0, 800, 571), (0, 571, 560, 27), (0, 598, 800, 2)),
        '45378921e985a471a09f2b31eb821a18af2ef8af66e52889cfa055b2012ae59f'),
    # Vista's desktop with nothing over it but the pointer at rest at the screen centre (the balloon gone):
    # screen-templates/desktop-vista-clear-800.png. fixed_match takes it for 'desktop-vista' as well.
    'desktop-vista-clear': ((800, 600),
        ((0, 0, 800, 571), (0, 571, 560, 27), (0, 598, 800, 2)),
        '8825d39a148935caaf329d5e301f1d718ecb37c70f44b07fc93b478df2342b07'),
    # Vista's desktop once it has gone black (an unactivated Vista blacks the wallpaper after its grace
    # period and writes "This copy of Windows is not genuine" at the lower right), with or without the
    # Windows Defender balloon: the wallpaper area above the balloon's top edge, the taskbar left of the
    # tray, the bottom line; the watermark and the balloon band are left out.
    # screen-templates/desktop-vista-dark-800.png. fixed_match takes it for 'desktop-vista' as well.
    'desktop-vista-dark': ((800, 600),
        ((0, 0, 800, 488), (0, 571, 560, 27), (0, 598, 800, 2)),
        '7a0e7223349cc52607369473ccbc84fe75b74c933c9813e7a17afea3cf72b864'),
    # The same desktop with the Action Center balloon ("View messages in Action Center") raised over the lower
    # right: the whole desktop but the balloon's own box (x 575 to 905, y 660 to 730), the taskbar left of
    # the tray and the bottom line. The two pinned icons (x 60 to 160) are left out: their pixels differ by
    # one colour step from one boot to the next. It matches the desktop kind only through fixed_match.
    # screen-templates/toast-81-1024.png
    'desktop-81-toast': ((1024, 768),
        ((0, 0, 1024, 660), (0, 660, 575, 70), (905, 660, 119, 70), (0, 730, 60, 37), (160, 730, 400, 37),
         (0, 767, 1024, 1), (575, 660, 330, 70)),
        'f8d58e9b24fb36d79c2d56bf14d39e1fafdd238c02f45090a61fb4a0d718f7d7'),
    # The same without the balloon (screen-templates/desktop-81-clear-1024.png): the balloon's box then
    # holds the clear desktop. A frame matches only with the balloon or with nothing in that box.
    'desktop-81-clear': ((1024, 768),
        ((0, 0, 1024, 660), (0, 660, 575, 70), (905, 660, 119, 70), (0, 730, 60, 37), (160, 730, 400, 37),
         (0, 767, 1024, 1), (575, 660, 330, 70)),
        '461f620079b753781ddc31587cb5c14a414b391a2004e95742687e148e7edef9'),
    # Start closes on loss of focus. Match the search-field frame and
    # adjacent controls at the taskbar, leaving room for text and the icon.
    # wininst/WSB2-stage/runs/final.wininst.wsb2-w7-xhci-bot/reading/7/screens/setup-search-dvorak-D.png
    'start-search-7': ((800, 600),
        ((16, 516, 8, 26), (24, 516, 216, 4), (24, 537, 216, 5),
         (236, 520, 9, 17), (264, 515, 100, 28), (9, 543, 392, 7)),
        'a8e8a887cc21245ad7f76420ad9525b88890b68a15b7df035b3e35550fe5967b'),
    # x98regress/results/x98r2-2k/screens/x31ring-kbd-0.png
    'desktop-2000': ((1024, 768),
        ((0, 0, 1024, 738), (0, 738, 935, 28), (1020, 738, 4, 28), (0, 766, 1024, 2)),
        'dedbee6207b8f524d13b071e2f3beb4c8a90029f9b2b1e957fdbb0f0414bf882'),
    # uasfast3-read-p0-r22-2000-power, b2-w004 and b2-w009.
    'desktop-2000-r22-busy': ((1024, 768), DESKTOP_2000_R22_BOXES,
        '2b53448365c356d970dc6a8e7878d9caf1febb20bd836982c55d877eac3b8341'),
    'desktop-2000-r22': ((1024, 768), DESKTOP_2000_R22_BOXES,
        '636d9fe28bdb98cfeff3e4727c564690b0b06f64ac8a2ac19183b7837c3d2da6'),
    # plat1b/remote/xp/screens/kbd-0.png and setup-desktop.png (with the balloon).
    'desktop-xp': ((1024, 768),
        ((0, 0, 1024, 737), (0, 737, 972, 29), (1020, 737, 4, 29), (0, 766, 1024, 2)),
        'ab36fd80b08e80f6f8ba9b262515835d89e511801610550013e6855b67163717'),
    # uasfast3-read-p0-r20-xp-standby, b2-w013. QXL resizes Bliss and moves the
    # desktop icons at 800x600. Hash all pixels except the keyboard indicator
    # (672,578)-(688,593) and clock text (741,581)-(787,589), half-open.
    'desktop-xp-qxl': ((800, 600),
        ((0, 0, 800, 578), (0, 578, 672, 15), (688, 578, 112, 3),
         (688, 581, 53, 8), (787, 581, 13, 8), (688, 589, 112, 4), (0, 593, 800, 7)),
        'b3c5a83fa761309c5f546cf8fb5b3e0eebd6b5228cc52ad21ef096c61d388c98'),
    'desktop-xp-setup': ((1024, 768),
        ((0, 0, 1024, 737), (0, 737, 972, 29), (1020, 737, 4, 29), (0, 766, 1024, 2)),
        'cd86dfb740270e04441f2835d7a58185cae844164bf02005433b9df53ab649bf'),
    # os-gaps/tbnet/results/osgaps-sk-e1-xp64-r2/screens/setup-desktop.png
    # x98gaps: the winxp-base desktop of the x98sim legs (xhci98 t28pre base), the wallpaper, the taskbar left
    # of the keyboard indicator and the bottom edge only, so the Found New Hardware balloon (bottom right,
    # below y 668) and the tray do not count. -a: with the balloon's frames, -b: after it is gone.
    'desktop-xp-x98a': ((1024, 768),
        ((0, 0, 1024, 660), (0, 737, 890, 29), (0, 766, 1024, 2)),
        '5ab9e4ec09ab713198e554a9d6be7543deace54815aa4c5c0b9a2517f9c11ae7'),
    'desktop-xp-x98b': ((1024, 768),
        ((0, 0, 1024, 660), (0, 737, 890, 29), (0, 766, 1024, 2)),
        '3e1bb4b848ce83c16e9b73c47a857e48a8fa9471c52dbe3eb72b30ed2149210c'),
    'desktop-xp64': ((1280, 800),
        ((0, 0, 1280, 765), (0, 765, 1227, 33), (1275, 765, 5, 33), (0, 798, 1280, 2)),
        'c67ecc2be243617ab683b4ea879ca13165d24b2b99d9a85f3d7f54539e31a26f'),
    # Corepin setup variants. Keep the balloon pixels in both XP hashes.
    'corepin-xp-balloon': ((1024, 768),
        ((0, 0, 1024, 737), (0, 737, 972, 29), (1020, 737, 4, 29), (0, 766, 1024, 2)),
        '2a2e1490c276b9f7eb9e7ec73c013cb47a9b1c1bb2f2d321c45fbbf4fa9b2751'),
    'corepin-xp64-balloon': ((1280, 800),
        ((0, 0, 1280, 765), (0, 765, 1227, 33), (1275, 765, 5, 33), (0, 798, 1280, 2)),
        'e37cf1fed193dba906a419f1890ae1b3bca8e4e9e61b56f08cc46c49443b9e3d'),
    # Same desktop with the tray and keyboard indicator in their clear state.
    'corepin-xp-clear': ((1024, 768),
        ((0, 0, 1024, 737), (0, 737, 875, 31), (1013, 737, 11, 31)),
        'c9fe32650a5b245a5caa44a2b51b04feda8d8165b6e2dcba0653d3f7f640e40e'),
    'corepin-xp64-clear': ((1280, 800), ((0, 0, 1280, 770), (0, 770, 1135, 30)),
        'a2f564ab3cc049a90eb876aba95cb2c08e4935fd0594a62923c486891a100b8e'),
    'corepin-2000-restart': ((800, 600), SETUP_2000_EXPLORER_BOXES + ((166, 237, 476, 140),),
        'ddcfffd7ceaab46613ff08d9e27f20fb94d9229de2892f550003d186cfff956a'),
    # The restart prompt alone (its title, message and buttons), whatever window the guest has open under it:
    # the D: folder window can sit at another place than the captured one. Digest the same on
    # rigcore/corpus/rig6-2000-restart.png and on a set-up screen with the window 22 px higher and to the left.
    'corepin-2000-restart-dialog': ((800, 600), ((170, 240, 466, 16), (226, 268, 410, 24), (326, 338, 160, 26)),
        '0b931b268f9b3f78ad41ef32a8d0e4589947d693c5e724482827e0202546d195'),
    # rigcore/corpus/uasfast3-2000-restart-over-explorer.png.b64.
    # Keep the entire prompt, the visible Explorer chrome and VVFAT label.
    # As with the clear Explorer template, leave out variable file and usage pixels.
    'corepin-2000-vvfat-restart': ((1024, 768),
        ((0, 0, 1024, 212), (0, 212, 310, 110), (742, 212, 282, 110),
         (0, 322, 126, 198), (126, 322, 72, 28), (198, 322, 633, 139), (831, 322, 193, 139),
         (250, 461, 60, 59), (742, 461, 282, 169), (0, 520, 310, 110),
         (0, 630, 114, 21), (607, 630, 417, 21),
         (0, 651, 1024, 87), (0, 738, 927, 28), (1020, 738, 4, 28), (0, 766, 1024, 2)),
        'ebe0228ffe6656dc29458ff84f96a61eb189d1208f183f6b0da1fe0d6f7e0d50'),
    # rig10-2000-b4-w007.png: the same active prompt over the plain desktop.
    'corepin-2000-restart-desktop': ((800, 600),
        ((0, 0, 800, 576), (0, 576, 703, 22), (798, 576, 2, 22), (0, 598, 800, 2)),
        'a2ee066387314256e64b7c202212f782fe4529cdedd651837de18907b3234c98'),
    # uasfast3-read-p0-r22-2000-power, b1-w008. Match the active dialog and desktop.
    'corepin-2000-restart-desktop-1024': ((1024, 768), DESKTOP_2000_R22_BOXES,
        '8eac5a64807e82c3e586a9e31572f32fa1f5d450055ab907fc3c40d628b67409'),
    'corepin-2000-explorer': ((800, 600), SETUP_2000_EXPLORER_BOXES + ((299, 260, 17, 112),),
        'aca9b51bec55e1af13773b4811f9c34761d3f40294749e7f623497003dd6c690'),
    # rigcore/corpus/uasfast3-2000-vvfat.png: the active D: setup medium at 1024x768.
    # Keep the caption, address, volume label and surrounding desktop.
    # The file pane, disk usage, status counts and tray can vary.
    'corepin-2000-explorer-1024': ((1024, 768),
        ((0, 0, 1024, 212),
         (0, 212, 310, 138), (0, 350, 126, 170), (250, 350, 60, 170),
         (0, 520, 310, 110), (742, 212, 282, 418),
         (0, 630, 114, 21), (607, 630, 417, 21),
         (0, 651, 1024, 87), (0, 738, 927, 28), (1020, 738, 4, 28),
         (0, 766, 1024, 2)),
        '151cd4e4b05e64812296b4b1b6f75b44f39a588c9e21f3772880643c8d22dac5'),
    # rigcore/corpus/rig7-2000-d-not-accessible.png: match the message and the surrounding desktop.
    'corepin-2000-d-not-accessible': ((800, 600), DESKTOP_2000_800_BOXES,
        'f873b9052c96e7bc07e28820cbab0475ba8bf7c9d6ad4fc38ac72af1349f691a'),
    # The same stale shell error at 1024x768, with the tray and clock outside the digest.
    'corepin-2000-d-not-accessible-1024': ((1024, 768),
        ((0, 0, 1024, 738), (0, 738, 935, 28), (1020, 738, 4, 28), (0, 766, 1024, 2)),
        '483843ac02b9f191f304142a72ca7f46ff36980eb72d7a0110f52836a3d8e461'),
    # vdulayout/rig/runs/vdulayout-2000-old-local/2000/screens/setup-desktop.png
    'desktop-2000-800': ((800, 600), DESKTOP_2000_800_BOXES,
        'd36db13c14ba66225d86448e7054c5e58a7bda0566a28eca7edc925f79cf1b13'),
    # win-next15/readings/xp64-release/screens/kbd-0.png
    'desktop-xp64-bare': ((1280, 800),
        ((0, 0, 1280, 765), (0, 765, 1227, 33), (1275, 765, 5, 33), (0, 798, 1280, 2)),
        'cb44e9d30391cba749fcc939067decc19f449e6081dfc23a8e1ef929b40e8107'),
    # os-gaps/tbnet/results/osgaps-sk-e1-w7x64-rq-rq-rq/screens/setup-desktop.png
    'desktop-764': ((800, 600),
        ((0, 0, 800, 563), (0, 563, 722, 36), (785, 563, 15, 36), (0, 599, 800, 1)),
        'c01a3fd8bd259b1a4f40097bc855d11e4b3d69836eb58895916c1a0ac5f476e8'),
    # sweepfix/rigs/G7/power-runs/sf-g7-standby-10-keep/10/screens/setup-desktop.png
    'desktop-10': ((1024, 768),
        ((0, 0, 1024, 727), (0, 727, 908, 40), (976, 727, 48, 40), (0, 767, 1024, 1)),
        'e2b98cc38aaed7843b4405aff419b6513541ae8f4742b24e7b42dee88af626f7'),
    # pkgset/guest/g5/runs/pkgset-guest5-bake.pkgset.g5/1064pc/screens/setup-desktop.png
    'desktop-1064pc': ((1024, 768),
        ((0, 0, 1024, 727), (0, 727, 908, 40), (976, 727, 48, 40), (0, 767, 1024, 1)),
        '602725daaf8cd3ed2f8d5bfd5ac76702b178c0be27dee07eb469dbb4b0c02568'),
    # sleepkeep/98se/sk-fix98-98se-matrix/screens/kbd-0.png
    'desktop-98se-poller': ((640, 480), DESKTOP_98SE_BOXES,
        '28aaddc45bc25b199431f62f588efea31200789c8eefa2da9f7132bde228cc8d'),
    # Control 98 SE poller with the extra tray icons, and after reboot
    # with a focused poller button. Both omit the same clock as stock.
    'desktop-98se-poller-tray': ((640, 480), DESKTOP_98SE_BOXES,
        '611457b05dabcbe78b0a322d16f48e1e0ba1a93ffbbcb439b83445d1061182b8'),
    'desktop-98se-poller-focused': ((640, 480), DESKTOP_98SE_BOXES,
        'e275e36615e8339ca46dd415b2951fbb3f5fdf6b4859ab06a594064979e09a51'),

    # sleepkeep/98se/sk-fix98r3-98se-matrix/screens/b2-w030-bluemsg.png
    'disk-write-error': ((720, 400), ((279, 176, 162, 16), (243, 258, 224, 13)),
        'dfa74bbb6fc01f4e170a504d0c8972a97222bd59838ba96e395a27acdb4f301c'),
    # sleepkeep/98se/sk-fix98r3-98se-matrix/screens/b2-w028-bluemsg.png
    'disk-read-error': ((720, 400), ((216, 176, 259, 16), (189, 258, 348, 10)),
        '241b14273be4b3c9193d1527d1ea2243f55ebdc3985d52a3710dcdca5fecff70'),
    # os-gaps/tbnet/results/osgaps-sk-e1-w7x64-rq-rq-rq/screens/bootmenu-1.png
    'advanced-boot-options': ((1024, 768), ((350, 12, 330, 24), (33, 105, 552, 23)),
        '53f5996185c8b993a70e675e44b792bbc2d6a298a2dc150e55bde6d392ef82c4'),
    # os-gaps/tbnet/results/osgaps-sk-e1-w7x64-rq-rq-rq/screens/bootmenu-1-chosen.png
    'start-windows-normally': ((1024, 768), ((32, 579, 312, 30),),
        '511e7a7feb795094d3b49c069abdbfcba0e7795816e16341160be5eadf528765'),
}


def patch_matches(s, x, y, boxes, digest):
    h = hashlib.sha256()
    stride = s.w * 3
    for dx, dy, width, height in boxes:
        left, top = x + dx, y + dy
        if left < 0 or top < 0 or left + width > s.w or top + height > s.h:
            return False
        start = top * stride + left * 3
        for row in range(start, start + height * stride, stride):
            h.update(s.rgb[row:row + width * 3])
    return h.hexdigest() == digest


def window_match(s, kind, *, start=0):
    """Find an exact active-window template at any on-screen position."""
    if s is None:
        return None
    for (dx, dy), anchor, boxes, digest in WINDOW_TEMPLATES.get(kind, ())[start:]:
        needle = bytes.fromhex(anchor)
        offset = s.rgb.find(needle)
        while offset >= 0:
            y, col = divmod(offset, s.w * 3)
            if col % 3 == 0 and col + len(needle) <= s.w * 3:
                x, top = col // 3 - dx, y - dy
                if patch_matches(s, x, top, boxes, digest):
                    return x, top
            offset = s.rgb.find(needle, offset + 1)
    return None


def desktop_kind(guest):
    return 'desktop-' + {'8164': '81'}.get(guest, guest)


# mekbd. On ME an installed RDC driver leaves the desktop a pointer and a tray icon different from the
# captured one, and the exact-pixels gate then withheld every Win+R. The desktop-me reference PNG is the captured
# desktop (checked against FIXED_TEMPLATES['desktop-me'] on loading). A screen matches when it differs from the
# reference only (a) in the ignored boxes (the taskbar right of the quick-launch icons, the first icon's label, the
# reference's own pointer) and (b) in ONE box no
# larger than a pointer (TOLERANT_POINTER). A dialog, a wizard or a balloon is far larger and never matches.
# All boxes below are half-open. Keep the Start button, quick launch and
# window-button strip outside the notification area.
TRAY_98SE = (553, 456, 638, 478)
# The NUSB desktop can carry the speaker and removable-device tray icons.
TRAY_98SE_NUSB = (535, 456, 638, 478)
ICONS_98SE = (
    ((20, 1, 54, 35), (3, 37, 72, 54)),       # My Computer
    ((20, 76, 54, 110), (0, 112, 75, 128)),   # My Documents
    ((20, 151, 54, 185), (16, 187, 59, 216)), # Internet Explorer
    ((20, 226, 54, 260), (6, 262, 69, 279)),  # Recycle Bin
    ((20, 301, 54, 335), (7, 337, 67, 364)),  # Setup MSN
    ((20, 376, 54, 410), (15, 412, 61, 439)), # Online Services
)
ICONS_2000 = (
    ((20, 1, 54, 35), (0, 37, 75, 54)),       # My Documents
    ((20, 76, 54, 110), (2, 112, 71, 129)),   # My Computer
    ((20, 151, 54, 185), (6, 187, 69, 215)),  # My Network Places
    ((20, 226, 54, 260), (7, 262, 66, 278)),  # Recycle Bin
    ((20, 301, 54, 335), (14, 337, 59, 366)), # Internet Explorer
    ((20, 376, 54, 410), (5, 412, 68, 439)),  # Connect to the Internet
)
DESKTOP_ICONS = {
    'desktop-98se': ICONS_98SE,
    'desktop-98se-blue': ICONS_98SE,
    'desktop-98se-nusb': ICONS_98SE + (((520, 61, 556, 96), (506, 97, 572, 112)),),
    'desktop-2000': ICONS_2000,
    'desktop-2000-800': ICONS_2000,
    'desktop-xp': (((21, 1, 57, 36), (3, 37, 75, 54)),),   # My Computer
    'desktop-xp64': (((19, 1, 55, 36), (1, 37, 73, 54)),),
}

POLLER_DESKTOPS_98SE = ('desktop-98se-poller-tray', 'desktop-98se-poller-focused')
# Pinned full desktop captures and their pointer's original box.
CLASSIC_DESKTOPS = {
    # kind: (size, corpus file, SHA-256, pointer box, tray box)
    'desktop-98se': ((640, 480), '98se-setup-desktop',
        '4ee3186fb4b5d357ff6b3ae7225285fa56942480b544db50c4ab9aeba91d1e36',
        (320, 240, 331, 259), TRAY_98SE),
    'desktop-98se-nusb': ((640, 480), 'rig6-98se-icon',
        '27c13d0e6259959ea36bd64a7aadc33f67325941435875ed15ea58a23c0cb878',
        (320, 240, 331, 259), TRAY_98SE_NUSB),
    'desktop-98se-blue': ((640, 480), 'rig9-98se-blue',
        '4e617126ed01dad15b7ca1db3dc58f45b2d7f6cc1f229c02a790208820561f8e',
        (320, 240, 331, 259), TRAY_98SE),
    'desktop-2000': ((1024, 768), '2000-desktop',
        '56b68d2b65b4c50d0153cc2244ca883f71fd6cf52297e38846b7b0601c65a7d9',
        (512, 383, 529, 408), (949, 744, 1022, 766)),
    'desktop-2000-800': ((800, 600), 'rig9-2000-focus',
        '67719c016265aefb786087c16cea92b4b19f4830d1fc2cc3effd1dfddae4d52e',
        (400, 299, 417, 324), DESKTOP_2000_USB_TRAY),
}
TOLERANT_DESKTOPS = {
    # kind: (the captured pointer's box left, top, right, bottom, painted over with the desktop colour in the
    # reference; ignored boxes: the focus state of the first icon's label (My Documents), the taskbar right of the
    # quick-launch icons (the poller's console button, the tray))
    'desktop-me': ((312, 236, 348, 276), ((0, 36, 76, 56), (174, 455, 640, 480))),
    **{kind: ((320, 240, 331, 259), ((582, 458, 634, 477),))
       for kind in POLLER_DESKTOPS_98SE},
    **{kind: (pointer, (tray,)) for kind, (_, _, _, pointer, tray) in CLASSIC_DESKTOPS.items()},
}
POINTER_COLOURS = (bytes((0, 0, 0)), bytes((255, 255, 255)))
TOLERANT_POINTER = (32, 32)
_TOLERANT_REFERENCE = {}


# The Luna tray begins at the separator right of the keyboard indicator.
# The wallpaper donor restores the area under each captured arrow.
XP_USB_DESKTOPS = {
    # kind: (size, tray box, desktop capture, cursor box origin,
    #        wallpaper donor, donor origin)
    'desktop-xp': ((1024, 768), (932, 739, 1024, 767),
                   ('rig8-xp-b2-w010', '75ecf69a175ddb89b37ed61af53dfae66643d15d07e51220eff7acea76e55bfd'), (512, 383),
                   ('rig8-xp-b2-w042', 'e03b5e522a63d6a03ae507b35f367312341a0381d6a31418919d31faf57d15a0'), (512, 383)),
    'desktop-xp64': ((1280, 800), (1188, 771, 1280, 799),
                     ('rig8-xp64-b2-w007', '80b5eaf5556b713d1165f184de1e5df45bef51e9a10fdc3bd12938b0b5672217'), (640, 399),
                     ('rig8-xp64-wallpaper', 'd7132f62bac5f30aabd0390b50b3290a9a1f86f8ccebc1aaa1fb08ca563755f4'), (0, 0)),
}
RIG_CORPUS = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'rigcore', 'corpus')

# The XP arrow and drop shadow, from the captured pointers over four
# different wallpaper patches. The rows start one pixel above the
# hotspot. WW is opaque white. Hex gives the amount of wallpaper
# retained when compositing black (00 opaque, ff transparent).
XP_ARROW_ROWS = (
    'fffefdfcfdfeffffffffffffffffffffff',
    '00fcf8f4f6fafeffffffffffffffffffff',
    '0000f0e6e8f0fafeffffffffffffffffff',
    '00WW00d8d6e0f0fafeffffffffffffffff',
    '00WWWW00c6cde0f0fafeffffffffffffff',
    '00WWWWWW00bdcde0f0fafeffffffffffff',
    '00WWWWWWWW00bdcde0f0fafeffffffffff',
    '00WWWWWWWWWW00bdcde0f0fafeffffffff',
    '00WWWWWWWWWWWW00bdcde0f0fafeffffff',
    '00WWWWWWWWWWWWWW00bdcde0f0fafeffff',
    '00WWWWWWWWWWWWWWWW00bdcde0f0fafeff',
    '00WWWWWWWWWWWWWWWWWW00bdcde0f0fafe',
    '00WWWWWWWWWWWW0000000000c5d6e8f6fd',
    '00WWWWWW00WWWW00aeb1b7c1cbd8e6f4fc',
    '00WWWW0000WWWW00b1b4becfdde8f0f8fd',
    '00WW00cabc00WWWW00b6c0d5e8f4f9fcfe',
    '0000e5cec600WWWW00b9bdd0e7f7feffff',
    '00f7e9d8d6df00WWWW00b9c6ddf1fcffff',
    'fff9f0e6e8f000WWWW00b9bdd0e7f7feff',
    'fffcf8f4f6fafd00WWWW00b9c6ddf1fcff',
    'fffefdfcfdfeff00WWWW00bac0d5ecfaff',
    'fffffffffffffffe0000d3c5c7d8edfaff',
    'fffffffffffffffffcf3e4d8d8e4f3fcff',
    'fffffffffffffffffefaf3ededf3fafeff',
    'fffffffffffffffffffefcfafafcfeffff',
)
XP_ARROW_WIDTH = len(XP_ARROW_ROWS[0]) // 2
XP_ARROW_PIXELS = tuple(
    (x, y, None if pair == 'WW' else int(pair, 16))
    for y, row in enumerate(XP_ARROW_ROWS, -1)
    for x in range(XP_ARROW_WIDTH)
    for pair in (row[x * 2:x * 2 + 2],)
    if pair != 'ff'
)


def corpus_desktop(name, digest):
    try:
        with open(os.path.join(RIG_CORPUS, name + '.png'), 'rb') as stream:
            png = stream.read()
        if hashlib.sha256(png).hexdigest() == digest:
            return q.decode_rig_png(png)
    except (OSError, ValueError):
        pass
    return None


def xp_usb_reference(kind):
    size, _, capture, (left, top), donor, (dx, dy) = XP_USB_DESKTOPS[kind]
    ref, patch = corpus_desktop(*capture), corpus_desktop(*donor)
    if ref is None or patch is None:
        return None
    height = len(XP_ARROW_ROWS)
    if (ref.w, ref.h) != size or dx + XP_ARROW_WIDTH > patch.w or dy + height > patch.h:
        return None
    pixels = bytearray(ref.rgb)
    width = XP_ARROW_WIDTH * 3
    for row in range(height):
        dest = ((top + row) * ref.w + left) * 3
        start = ((dy + row) * patch.w + dx) * 3
        pixels[dest:dest + width] = patch.rgb[start:start + width]
    return q.Screen(ref.w, ref.h, bytes(pixels))


def xp_arrow_match(s, kind, count, box):
    """Match one arrow and its shadow over the exact reference wallpaper."""
    ref = tolerant_reference(kind)
    wallpaper_bottom = FIXED_TEMPLATES[kind][1][0][3]
    ignored = desktop_ignored_boxes(kind)
    x0, y0, x1, y1 = box
    # The shadow starts a row above the hotspot, which must be on the wallpaper.
    first_y = max(0, y1 - (len(XP_ARROW_ROWS) - 2))
    for y in range(first_y, min(y0 + 2, wallpaper_bottom)):
        for x in range(max(0, x1 - XP_ARROW_WIDTH + 1), x0 + 1):
            if s.px(x, y) != (0, 0, 0):
                continue
            covered = 0
            for dx, dy, factor in XP_ARROW_PIXELS:
                xx, yy = x + dx, y + dy
                if xx >= s.w or yy < 0 or yy >= s.h:
                    continue
                if any(l <= xx < r and t <= yy < b for l, t, r, b in ignored):
                    continue
                background = ref.px(xx, yy)
                colour = ((255, 255, 255) if factor is None else
                          tuple((channel * factor + 127) // 255 for channel in background))
                if s.px(xx, yy) != colour:
                    break
                covered += colour != background
            else:
                if covered == count:
                    return True
    return False


def tolerant_reference(kind):
    if kind in _TOLERANT_REFERENCE:
        return _TOLERANT_REFERENCE[kind]
    if kind in XP_USB_DESKTOPS:
        ref = xp_usb_reference(kind)
        _TOLERANT_REFERENCE[kind] = ref
        return ref
    ref = None
    if kind not in TOLERANT_DESKTOPS:
        _TOLERANT_REFERENCE[kind] = None
        return None
    if kind in CLASSIC_DESKTOPS:
        size, name, digest, _, _ = CLASSIC_DESKTOPS[kind]
        ref = corpus_desktop(name, digest)
        if ref is not None and (ref.w, ref.h) != size:
            ref = None
    else:
        template = FIXED_TEMPLATES.get(kind)
        try:
            ref = q.read_rig_png(os.path.join(TEMPLATE_DIR, kind + '.png'))
        except (OSError, ValueError):
            ref = None
        if ref is not None and (template is None or (ref.w, ref.h) != template[0]
                                or not patch_matches(ref, 0, 0, template[1], template[2])):
            ref = None
    if ref is not None:
        # The reference without its own pointer, so a pointer anywhere is one change.
        left, top, right, bottom = TOLERANT_DESKTOPS[kind][0]
        grey = ref.rgb[(top * ref.w + left - 8) * 3:(top * ref.w + left - 8) * 3 + 3]
        pixels = bytearray(ref.rgb)
        for y in range(top, bottom):
            pixels[(y * ref.w + left) * 3:(y * ref.w + right) * 3] = grey * (right - left)
        if kind in ('desktop-2000', 'desktop-2000-800'):
            # The captured 2000 shadow uses a different quantization from Luna.
            _WIN2000_ARROWS[kind] = tuple(
                (x - left, y - top, ref.px(x, y))
                for y in range(top, bottom) for x in range(left, right)
                if ref.px(x, y) != tuple(grey))
        ref = q.Screen(ref.w, ref.h, bytes(pixels))
    _TOLERANT_REFERENCE[kind] = ref
    return ref


_WIN2000_ARROWS = {}


def desktop_ignored_boxes(kind):
    tray = ((XP_USB_DESKTOPS[kind][1],) if kind in XP_USB_DESKTOPS
            else TOLERANT_DESKTOPS[kind][1])
    return tray + tuple(box for pair in DESKTOP_ICONS.get(kind, ()) for box in pair)


def icon_edges_present(s, ref, box, dx, dy):
    left, top, right, bottom = box
    edges = visible = 0
    for y in range(top, bottom - dy):
        for x in range(left, right - dx):
            a, b = ref.px(x, y), ref.px(x + dx, y + dy)
            delta = tuple(first - second for first, second in zip(a, b))
            channel = max(range(3), key=lambda i: abs(delta[i]))
            if abs(delta[channel]) >= 96:
                edges += 1
                current = s.px(x, y)[channel] - s.px(x + dx, y + dy)[channel]
                visible += (current >= 24 if delta[channel] > 0 else current <= -24)
    return edges > 0 and visible * 4 >= edges


def desktop_icons_present(s, ref, kind):
    # Selection may tint a graphic, but its contrasting edges and the
    # white strokes of its label survive. Check both so an icon which
    # has only partly repainted cannot pass inside an ignored box.
    for graphic, label in DESKTOP_ICONS.get(kind, ()):
        if all(s.rgb[start:end] == ref.rgb[start:end]
               for l, t, r, b in (graphic, label)
               for y in range(t, b)
               for start, end in [((s.w * y + l) * 3, (s.w * y + r) * 3)]):
            continue
        l, t, r, b = label
        if not all(icon_edges_present(s, ref, graphic, dx, dy) for dx, dy in ((1, 0), (0, 1))):
            return False
        ink = tuple((x, y) for y in range(t, b) for x in range(l, r)
                    if ref.px(x, y) == (255, 255, 255))
        if not ink or 3 * sum(s.px(x, y) == (255, 255, 255) for x, y in ink) < 2 * len(ink):
            return False
    return True


def tolerant_diff(s, kind):
    """(reference present, pixels outside the allowances that differ, their
    bounding box or None, the mask as a Screen, how many of those pixels are
    neither pure black nor pure white). The mask is grey where the screen
    equals the reference, red where it differs, blue where ignored."""
    ref = tolerant_reference(kind)
    if ref is None or s is None or (s.w, s.h) != (ref.w, ref.h) or len(s.rgb) != len(ref.rgb):
        return False, -1, None, None, 0
    ignored = desktop_ignored_boxes(kind)
    grey, blue, red = bytes((96, 96, 96)), bytes((48, 48, 208)), bytes((255, 0, 0))
    mask = bytearray(grey * (s.w * s.h))
    count, x0, y0, x1, y1 = 0, s.w, s.h, -1, -1
    other = 0
    row = s.w * 3
    for y in range(s.h):
        a = s.rgb[y * row:(y + 1) * row]
        b = ref.rgb[y * row:(y + 1) * row]
        if a == b:
            continue
        for x in range(s.w):
            i = x * 3
            if a[i:i + 3] == b[i:i + 3]:
                continue
            o = (y * s.w + x) * 3
            if any(l <= x < r and t <= y < b2 for l, t, r, b2 in ignored):
                mask[o:o + 3] = blue
                continue
            mask[o:o + 3] = red
            count += 1
            if a[i:i + 3] not in POINTER_COLOURS:
                other += 1
            x0, y0, x1, y1 = min(x0, x), min(y0, y), max(x1, x), max(y1, y)
    return True, count, ((x0, y0, x1, y1) if count else None), q.Screen(s.w, s.h, bytes(mask)), other


def tolerant_match(s, kind):
    if s is None or (kind not in TOLERANT_DESKTOPS and kind not in XP_USB_DESKTOPS):
        return False
    if kind == 'desktop-98se-nusb' and not any(
            patch_matches(s, 0, 0, ((535, 456, 18, 22),), digest)
            for digest in (
                # The pinned NUSB desktop and the smoke r2 rescan tray.
                'c093a1738dd8ffd19987efc0c03387a5f771fcce68e4d629a0af081afe2b9f94',
                '49ae7a89e6dbf23d17ba69f2ed328583d26a2dd8563290ad829c8cb70a2d9a6d',
            )):
        return False
    ok, count, box, mask, other = tolerant_diff(s, kind)
    if not ok or not desktop_icons_present(s, tolerant_reference(kind), kind):
        return False
    if count == 0:
        return True
    if kind in XP_USB_DESKTOPS:
        return xp_arrow_match(s, kind, count, box)
    if kind in _WIN2000_ARROWS:
        return classic_arrow_match(s, count, box, mask, _WIN2000_ARROWS[kind], (17, 25))
    if kind == 'desktop-98se-nusb' and other == 0 and classic_arrow_match(
            s, count, box, mask, NUSB_HOURGLASS_PIXELS, (13, 22)):
        return True
    if kind in CLASSIC_DESKTOPS or kind in POLLER_DESKTOPS_98SE:
        return other == 0 and classic_arrow_match(s, count, box, mask, POLLER_ARROW_PIXELS, (11, 19))
    # A pointer is black and white only and no larger than 32 by 32; a title bar, a message box or a balloon is not.
    return (other == 0 and box[2] - box[0] + 1 <= TOLERANT_POINTER[0]
            and box[3] - box[1] + 1 <= TOLERANT_POINTER[1])


# The 98 SE arrow from the reference frames: black, white and transparent.
POLLER_ARROW_ROWS = (
    'b..........', 'bb.........', 'bwb........', 'bwwb.......', 'bwwwb......',
    'bwwwwb.....', 'bwwwwwb....', 'bwwwwwwb...', 'bwwwwwwwb..', 'bwwwwwwwwb.',
    'bwwwwwbbbbb', 'bwwbwwb....', 'bwb.bwwb...', 'bb..bwwb...', 'b....bwwb..',
    '.....bwwb..', '......bwwb.', '......bwwb.', '.......bb..',
)
NUSB_HOURGLASS_ROWS = (
    'bbbbbbbbbbbbb', 'bbwwwwwwwwwbb', 'bbbbbbbbbbbbb', '.bwwwwwwwwwb.',
    '.bwwwwwwwwwb.', '.bwwbwbwbwwb.', '.bwwwbwbwwwb.', '.bbwwwbwwwbb.',
    '..bbwwwwwbb..', '...bbwbwbb...', '....bbwbb....', '....bbwbb....',
    '...bbwwwbb...', '..bbwwbwwbb..', '.bbwwwwwwwbb.', '.bwwwwbwwwwb.',
    '.bwwwbwbwwwb.', '.bwwbwbwbwwb.', '.bwbwbwbwbwb.', 'bbbbbbbbbbbbb',
    'bbwwwwwwwwwbb', 'bbbbbbbbbbbbb',
)


def cursor_pixels(rows):
    return tuple((x, y, (0, 0, 0) if c == 'b' else (255, 255, 255))
                 for y, row in enumerate(rows)
                 for x, c in enumerate(row) if c != '.')


POLLER_ARROW_PIXELS = cursor_pixels(POLLER_ARROW_ROWS)
NUSB_HOURGLASS_PIXELS = cursor_pixels(NUSB_HOURGLASS_ROWS)


def classic_arrow_match(s, count, box, mask, pixels, size):
    """Every changed pixel must be covered by the same authentic cursor."""
    x0, y0, x1, y1 = box
    width, height = size
    for y in range(max(0, y1 - height + 1), y0 + 1):
        for x in range(max(0, x1 - width + 1), x0 + 1):
            covered = 0
            for dx, dy, colour in pixels:
                xx, yy = x + dx, y + dy
                if xx >= s.w or yy >= s.h:
                    continue
                change = mask.px(xx, yy)
                if change == (48, 48, 208):
                    continue
                if s.px(xx, yy) != colour:
                    break
                covered += change == (255, 0, 0)
            else:
                if covered == count:
                    return True
    return False


def settled_desktop(capture, match, tries=12, pause=5, sleep=time.sleep):
    """The screen once `match` holds, looking again a few times first: a console window the guest has just
    been told to close, or a balloon, can still be up on a slow (emulated) CPU. Returns (screen, matched);
    the last screen when nothing matched in `tries` looks."""
    screen = capture()
    for _ in range(tries):
        if screen is not None and match(screen):
            return screen, True
        sleep(pause)
        screen = capture()
    return screen, screen is not None and bool(match(screen))


def run_desktop_match(s, kind, *, console=False):
    if fixed_match(s, kind):
        return True
    if kind == 'desktop-2000' and s is not None and (s.w, s.h) == (800, 600):
        kind = 'desktop-2000-800'
        return fixed_match(s, kind) or tolerant_match(s, kind)
    if tolerant_match(s, kind):
        return True
    if kind == 'desktop-98se' and any(tolerant_match(s, name)
                                     for name in ('desktop-98se-nusb', 'desktop-98se-blue')):
        return True
    if kind == 'desktop-xp' and fixed_match(s, 'desktop-xp-qxl'):
        return True
    variant = {
        'desktop-xp': 'desktop-xp-setup',
        'desktop-xp64': 'desktop-xp64-bare',
        'desktop-764': 'desktop-7',
    }.get(kind)
    if console and kind == 'desktop-98se':
        return (fixed_match(s, 'desktop-98se-poller')
                or any(tolerant_match(s, name) for name in POLLER_DESKTOPS_98SE))
    if X98SIM_DESKTOPS and kind == 'desktop-764' and fixed_match(s, 'desktop-7-x98'):
        return True
    if X98SIM_DESKTOPS and kind == 'desktop-xp' and (fixed_match(s, 'desktop-xp-x98a') or fixed_match(s, 'desktop-xp-x98b')):
        return True
    return variant is not None and fixed_match(s, variant)


SETUP_RUN_VARIANTS = {
    'desktop-2000': ('corepin-2000-explorer', 'corepin-2000-explorer-1024'),
    'desktop-xp': ('corepin-xp-clear',),
    'desktop-xp64': ('corepin-xp64-clear',),
}
SETUP_BALLOONS = {
    'desktop-xp': 'corepin-xp-balloon',
    'desktop-xp64': 'corepin-xp64-balloon',
}


def setup_run_variant(s, kind, *, allow_balloon=True):
    return (any(fixed_match(s, variant) for variant in SETUP_RUN_VARIANTS.get(kind, ()))
            or (allow_balloon and kind in SETUP_BALLOONS and fixed_match(s, SETUP_BALLOONS[kind])))


SHELL_MENU_TEMPLATES = {
    'vista': 'start-search-vista',
    'vista64': 'start-search-vista64',
    '8164': 'winx-menu-8164',
}
TEMPLATE_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'screen-templates')
SWEETLOW_DESKTOP = 'desktop-98se-sl'
SWEETLOW_SIZE = (640, 480)
# Record 0184. The reference alone does not open the input gate.
SWEETLOW_REFERENCE = '0fab93b1e482131d632b977921202cc3e4459759be46730c69754e1897dc0f8a'
CAPTURED_DESKTOPS = ('desktop-vista64', SWEETLOW_DESKTOP)

# Left, distance from the screen bottom to the top, width, height.
# Vista: the controls to the right of the editable field. Win+X: the
# menu body above the taskbar and away from the pointer's resting spot.
MENU_IGNORED_PIXEL = bytes((255, 0, 255))
SHELL_MENU_BOXES = {
    'start-search-vista': (262, 91, 112, 49),
    'start-search-vista64': (262, 91, 112, 49),
    'winx-menu-8164': (10, 220, 151, 166),
}


def captured_patch(s, kind):
    if kind == SWEETLOW_DESKTOP:
        if (s.w, s.h) != SWEETLOW_SIZE:
            raise ValueError('SweetLow capture must be 640 by 480')
        pixels = bytearray(s.rgb)
        for x, y, width, height in ((312, 232, 32, 32), (560, 454, 80, 26)):
            for row in range(y, y + height):
                start = (row * s.w + x) * 3
                pixels[start:start + width * 3] = bytes(width * 3)
        return q.Screen(s.w, s.h, pixels)
    if kind == 'desktop-vista64':
        # Keep the full desktop dimensions, blanking the taskbar clock.
        if s.w < 640 or s.h < 480:
            raise ValueError('desktop capture is too small')
        pixels = bytearray(s.rgb)
        stride = s.w * 3
        for row in range(s.h - 32, s.h):
            end = (row + 1) * stride
            pixels[end - 80 * 3:end] = bytes(80 * 3)
        return q.Screen(s.w, s.h, pixels)
    x, bottom, width, height = SHELL_MENU_BOXES[kind]
    if s.w < x + width or s.h < bottom:
        raise ValueError('screen is too small for ' + kind)
    stride = s.w * 3
    start = (s.h - bottom) * stride + x * 3
    rgb = b''.join(s.rgb[row:row + width * 3]
                   for row in range(start, start + height * stride, stride))
    return q.Screen(width, height, rgb)


def menu_pixels(patch):
    return {i: bytes(patch.rgb[i:i + 3]) for i in range(0, len(patch.rgb), 3)
            if patch.rgb[i:i + 3] != MENU_IGNORED_PIXEL}


def usable_menu(pixels):
    return len(pixels) >= 256 and len(set(pixels.values())) >= 8


def load_captured_template(kind):
    path = os.path.join(TEMPLATE_DIR, kind + '.png')
    try:
        template = q.read_rig_png(path)
    except (OSError, ValueError):
        return None
    if kind in SHELL_MENU_BOXES:
        if (template.w, template.h) != SHELL_MENU_BOXES[kind][2:] or not usable_menu(menu_pixels(template)):
            return None
    if kind == SWEETLOW_DESKTOP:
        if ((template.w, template.h) != SWEETLOW_SIZE or template.digest() != SWEETLOW_REFERENCE):
            return None
    return template


def captured_match(s, kind):
    if s is None:
        return False
    expected = load_captured_template(kind)
    if expected is None:
        return False
    try:
        actual = captured_patch(s, kind)
    except ValueError:
        return False
    if (actual.w, actual.h) != (expected.w, expected.h):
        return False
    if kind in SHELL_MENU_BOXES:
        return all(actual.rgb[i:i + 3] == rgb for i, rgb in menu_pixels(expected).items())
    return actual.rgb == expected.rgb

# Window-relative RGB patches from the native 98 SE bind reading.
# Next has a default border with either focus. Only focused Finish was read.
WIZARD98_DEFAULT_BUTTONS = (
    'aa9b7683778fb1a62d159e224b2080db13acd8720ca2ebec4c90cb6d01cbfa12',  # Next, focused
    'b29396ba6dda148167897614ae704075c7dca60b764cb60809d8e138ce743a35',  # Next, default
    '9b65a78de5e7ee0ce20f405a61bebf263fce998b3623b7cefe0d00f92c956bcb',  # Finish, focused
)


def ready_wizard98(s):
    """Confirm the front wizard has a painted panel and a safe Enter target."""
    title = titlebar(s)
    at = window_match(s, '9x-wizard')
    if title is None or at != (title[1] + 2, title[0] + 3):
        return False
    x, y = at
    # A modal finishing a file copy can leave an active title above a
    # partially repainted body. Require the whole illustration and an
    # ordinary Cancel button alongside the enabled default button.
    if not patch_matches(s, x, y, ((12, 27, 120, 228), (350, 281, 75, 23)),
                         'b02577270f5ad4455170e74bfe932e1602a03f8d93372b5a58f6ae61ddd6b2df'):
        return False
    if not any(patch_matches(s, x, y, ((265, 281, 75, 23),), digest)
               for digest in WIZARD98_DEFAULT_BUTTONS):
        return False
    # The painted text spans several rows in the captured pages. A stray
    # black pixel in the otherwise blank panel cannot establish readiness.
    text_rows = sum(
        sum(s.px(col, row) == (0, 0, 0) for col in range(x + 149, x + 421)) >= 8
        for row in range(y + 27, y + 67))
    return text_rows >= 4


# The x98sim guests only (the balloon-free desktops below mask whole regions): their runner turns it on.
X98SIM_DESKTOPS = False


_DESKTOP81_REFERENCE = {}


def desktop81_dither_match(s):
    """8.1's clear desktop, or with the Action Center balloon, when the wallpaper's own dithering differs from
    the capture by a colour step and a pointer rests anywhere (rh-r36: 165 pixels one step off; rh-r40 and
    rh-r49: the pointer where the mouse reading left it, with the balloon): every pixel of the template's boxes
    within 3 per channel of its capture but for two pointer-sized boxes (the capture's pointer and the screen's).
    A window is far more than that and never matches."""
    if s is None or (s.w, s.h) != (1024, 768):
        return False
    for kind, name in (('desktop-81-clear', 'desktop-81-clear-1024.png'), ('desktop-81-toast', 'toast-81-1024.png')):
        if kind not in _DESKTOP81_REFERENCE:
            template = FIXED_TEMPLATES[kind]
            try:
                ref = q.read_rig_png(os.path.join(TEMPLATE_DIR, name))
            except (OSError, ValueError):
                ref = None
            if ref is not None and ((ref.w, ref.h) != (1024, 768) or not patch_matches(ref, 0, 0, template[1], template[2])):
                ref = None
            _DESKTOP81_REFERENCE[kind] = ref
        ref = _DESKTOP81_REFERENCE[kind]
        if ref is None:
            continue
        off = []
        for x0, y0, width, height in FIXED_TEMPLATES[kind][1]:
            for y in range(y0, y0 + height):
                a = s.rgb[(y * 1024 + x0) * 3:(y * 1024 + x0 + width) * 3]
                b = ref.rgb[(y * 1024 + x0) * 3:(y * 1024 + x0 + width) * 3]
                if a == b:
                    continue
                for i in range(width):
                    if any(abs(a[i * 3 + k] - b[i * 3 + k]) > 3 for k in range(3)):
                        off.append((x0 + i, y))
        if len(off) > 800:
            continue        # two pointers are about 500 pixels; a changed taskbar or a window is more
        groups = 0
        while off and groups <= 2:
            gx, gy = off[0]
            off = [p for p in off if not (gx <= p[0] < gx + TOLERANT_POINTER[0] and gy <= p[1] < gy + TOLERANT_POINTER[1])]
            groups += 1
        if groups <= 2:
            return True
    return False


_DESKTOP_VISTA_REFERENCE = {}


def desktop_vista_dither_match(s):
    """Vista's clear or dark desktop when its wallpaper dither and the Start orb's glow differ from the capture,
    and a pointer rests anywhere (rh-r41: 106 wallpaper pixels two steps off and the orb in another state; rh-r48:
    the pointer where the mouse reading left it): every pixel of the template's boxes within 3 per channel of the
    reference except the Start orb's box and two pointer-sized boxes. A window or a balloon is far more than that
    and never matches."""
    if s is None or (s.w, s.h) != (800, 600):
        return False
    for kind, name in (('desktop-vista-clear', 'desktop-vista-clear-800.png'),
                       ('desktop-vista-dark', 'desktop-vista-dark-800.png')):
        if kind not in _DESKTOP_VISTA_REFERENCE:
            template = FIXED_TEMPLATES[kind]
            try:
                ref = q.read_rig_png(os.path.join(TEMPLATE_DIR, name))
            except (OSError, ValueError):
                ref = None
            if ref is not None and ((ref.w, ref.h) != (800, 600) or not patch_matches(ref, 0, 0, template[1], template[2])):
                ref = None
            _DESKTOP_VISTA_REFERENCE[kind] = ref
        ref = _DESKTOP_VISTA_REFERENCE[kind]
        if ref is None:
            continue
        off = []
        for x0, y0, width, height in FIXED_TEMPLATES[kind][1]:
            for y in range(y0, y0 + height):
                a = s.rgb[(y * 800 + x0) * 3:(y * 800 + x0 + width) * 3]
                b = ref.rgb[(y * 800 + x0) * 3:(y * 800 + x0 + width) * 3]
                if a == b:
                    continue
                for i in range(width):
                    if 8 <= x0 + i < 56 and y >= 560:
                        continue        # the Start orb
                    if any(abs(a[i * 3 + k] - b[i * 3 + k]) > 3 for k in range(3)):
                        off.append((x0 + i, y))
        # up to two pointer-sized boxes: the capture's own pointer and the screen's
        if len(off) > 800:
            continue        # two pointers are about 500 pixels; a changed taskbar or a window is more
        groups = 0
        while off and groups <= 2:
            gx, gy = off[0]
            off = [p for p in off if not (gx <= p[0] < gx + TOLERANT_POINTER[0] and gy <= p[1] < gy + TOLERANT_POINTER[1])]
            groups += 1
        if groups <= 2:
            return True
    return False


# Desktops read from a capture (screen-templates/<file>) where the exact boxes of FIXED_TEMPLATES never settled:
# the tray and a notification balloon change from boot to boot. kind: (file, size, ignored boxes: the tray and
# the balloon's place). Everything else within 3 steps per channel of the capture, but for up to two
# pointer-sized boxes (the capture's own pointer and the screen's).
REFERENCE_DESKTOPS = {
    'desktop-764': ('desktop-764-ref-800.png', (800, 600), ((176, 498, 470, 66), (560, 563, 240, 37))),
    'desktop-1064pc': ('desktop-1064pc-ref-1024.png', (1024, 768), ((740, 727, 284, 41), (820, 672, 204, 55))),
}
_REFERENCE_DESKTOP = {}


def reference_desktop_match(s, kind):
    name, size, ignored = REFERENCE_DESKTOPS[kind]
    if s is None or (s.w, s.h) != size:
        return False
    if kind not in _REFERENCE_DESKTOP:
        try:
            ref = q.read_rig_png(os.path.join(TEMPLATE_DIR, name))
        except (OSError, ValueError):
            ref = None
        if ref is not None and (ref.w, ref.h) != size:
            ref = None
        _REFERENCE_DESKTOP[kind] = ref
    ref = _REFERENCE_DESKTOP[kind]
    if ref is None:
        return False
    w, h = size
    stride = w * 3
    off = []
    for y in range(h):
        a = s.rgb[y * stride:(y + 1) * stride]
        b = ref.rgb[y * stride:(y + 1) * stride]
        if a == b:
            continue
        for x in range(w):
            if any(abs(a[x * 3 + k] - b[x * 3 + k]) > 3 for k in range(3)):
                if any(bx <= x < bx + bw and by <= y < by + bh for bx, by, bw, bh in ignored):
                    continue
                off.append((x, y))
    groups = 0
    while off:
        x0, y0 = off[0]
        off = [p for p in off if not (x0 <= p[0] < x0 + 32 and y0 <= p[1] < y0 + 32)]
        groups += 1
        if groups > 2:
            return False
    return True


def fixed_match(s, kind):
    if kind in CAPTURED_DESKTOPS or kind in SHELL_MENU_BOXES:
        return captured_match(s, kind)
    if X98SIM_DESKTOPS and kind == 'desktop-7' and fixed_match(s, 'desktop-7-x98'):
        return True
    template = FIXED_TEMPLATES.get(kind)
    if s is None or template is None:
        return False
    size, boxes, digest = template
    if (s.w, s.h) == size and patch_matches(s, 0, 0, boxes, digest):
        return True
    if kind == 'corepin-2000-d-not-accessible':
        return fixed_match(s, 'corepin-2000-d-not-accessible-1024')
    if kind == 'corepin-2000-restart':
        return (fixed_match(s, 'corepin-2000-restart-desktop')
                or fixed_match(s, 'corepin-2000-restart-dialog')
                or fixed_match(s, 'corepin-2000-restart-desktop-1024'))
    if kind == 'desktop-2000' and fixed_match(s, 'desktop-2000-r22'):
        return True
    if kind == 'desktop-81':
        return (fixed_match(s, 'desktop-81-toast') or fixed_match(s, 'desktop-81-clear')
                or desktop81_dither_match(s))
    if kind in REFERENCE_DESKTOPS and reference_desktop_match(s, kind):
        return True
    if kind == 'desktop-vista':
        return (fixed_match(s, 'desktop-vista-balloon') or fixed_match(s, 'desktop-vista-clear')
                or fixed_match(s, 'desktop-vista-dark') or desktop_vista_dither_match(s))
    return False


def input_match(s, kind):
    if kind in FIXED_TEMPLATES or kind in CAPTURED_DESKTOPS or kind in SHELL_MENU_BOXES:
        return fixed_match(s, kind)
    return window_match(s, kind) is not None


DISK_ERRORS_9X = ('disk-write-error', 'disk-read-error')

# Each layout has a fixed tail and a head with its allowed vertical shifts.
# The digit row moves with the head. The cursor lies outside the boxes.
EXCEPTION_HEAD_SHIFTS = (-32, -16, 0, 16)
# The head boxes leave out the centred title: it names the program or
# virtual machine that was current ("Windows", or a DOS program such as
# E0POLL), so the exception screen is matched whatever it says.
FATAL_EXCEPTION_9X = (
    (((45, 224, 486, 16), (243, 288, 225, 16)),
     'ff829b8fd3e335e0a6ab5200b8c4d6be74abb645280535747232fcd3193ccce9',
     ((45, 176, 162, 16), (225, 176, 153, 16)),
     '6b18414955cc4de9406ef223cfb5315f1b507fa889b0328c544199652225a745',
     EXCEPTION_HEAD_SHIFTS, 11, (23, 42, 47), True),
    (((45, 272, 63, 16), (243, 304, 225, 16)),
     '8f745d36e8dde0d9a0cb1c388b0398c7674a7e8fa6dc46fc05a1b36b6ec768a0',
     ((45, 160, 315, 16), (45, 192, 324, 16)),
     'b7a8b68a391a27232853ec7a44a020a95b7dbb71e8d3c88ee87d137179461ce8',
     (0,), 17, (12, 17, 24), True),
    # Shared "An exception" layout. The VxD details and both addresses
    # lie outside the title, first-line phrases and keyboard prompt boxes.
    (((45, 224, 351, 16), (45, 240, 414, 16), (243, 288, 225, 16)),
     '60576c3316e8e8fd5f6d4ef4320d32a252c8c027d38c9e25c529cd006fd1edab',
     ((45, 160, 108, 16), (189, 160, 135, 16)),
     '9a5103a621bdfe8e8d38fbca218175e8db1a4bfc6a4ddaba89f7750df5c41b60',
     EXCEPTION_HEAD_SHIFTS, 10, (18, 37, 42), False),
)


# One SHA-256 prefix per hexadecimal glyph in the QEMU VGA font. The
# eight glyph columns give one byte per raster row; the ninth is blank.
VGA_HEX = {bytes.fromhex(digest): digit for digit, digest in zip('0123456789ABCDEF', (
    '6a33d571dbfd5cc0',
    '285d11a4d9afb9ff',
    '5b1d52202a812516',
    '57a8a535edb9e755',
    'e82b8790ac3b81e8',
    '51475db1b75758f7',
    '7bf094390862a7e0',
    '936bb7afbcb28632',
    'b8591164f87ab315',
    '2d122d2cb635cd32',
    'db27b0922ad8e568',
    'd1aba32fa0512c31',
    '75cb7e7609d6fb15',
    '02ca12bdec738a86',
    '66b6c39b7cd8ac8c',
    'efbf88dd789850ac',
))}


def vga_hex(s, row, column, length):
    digits = []
    for col in range(column, column + length):
        x = col * 9
        ys = range(row * 16, (row + 1) * 16)
        if any(s.px(x + 8, y)[0] >= 150 for y in ys):
            return None
        bitmap = bytes(sum((s.px(x + bit, y)[0] >= 150) << (7 - bit)
                           for bit in range(8)) for y in ys)
        digit = VGA_HEX.get(hashlib.sha256(bitmap).digest()[:8])
        if digit is None:
            return None
        digits.append(digit)
    return ''.join(digits)


def fatal_exception98(s):
    """Return (code, address) for a matching 9x exception screen."""
    if s is None or (s.w, s.h) != (720, 400):
        return None
    for (tail_boxes, tail_digest, head_boxes, head_digest,
         shifts, row, columns, partial_address) in FATAL_EXCEPTION_9X:
        if not patch_matches(s, 0, 0, tail_boxes, tail_digest):
            continue
        dy = next((dy for dy in shifts if patch_matches(s, 0, dy, head_boxes, head_digest)), None)
        if dy is None:
            continue
        if not blue_message(s) or any(fixed_match(s, kind) for kind in DISK_ERRORS_9X):
            return None
        code, segment, offset = (vga_hex(s, row + dy // 16, col, length)
                                 for col, length in zip(columns, (2, 4, 8)))
        if not partial_address and (segment is None or offset is None):
            return code or '??', '?'
        return code or '??', (segment or '????') + ':' + (offset or '????????')
    return None


COPY_PROMPT_LIMIT = USBD_UNMATCHED_LIMIT = 40
COPY_DIALOG_KINDS = ('copy-files', 'insert-disk-copy')

# Fingerprints of the first message line. Recognising a filename alone
# does not permit skipping it.
COPY_PROMPT_FILES = {
    '0394ce2cf3d5101ed2347783a5733e51c056688835719f5e972413c8198c84ef': 'usbd.sys',
    '0615c17f6d9b49c059ebd2299a3dc876700696e399da15e04027be64b193aa07': 'rdcumidi.sys',
    '18ae8b4a73352f7a17f9bda122e9ad010f1d1b35a7475d272dec1765dbb3e28f': 'ax88179_178a.sys',
    '2105e8776c1085863b552bb0d89c976684a6da7a33737f160d90b811b644738b': 'rdcuxhci.sys',
    '26af94aafa8e91767672dbbcaf91d558a503935480d5e497764f5818f5368895': 'vfwwdm.drv',
    '29c8b411b0ee13d2f6b3fa3d71e4c566d60596af0b4a612cc40b6de11db9dd56': 'uhcd.sys',
    '2a39b03ab773f879ba99955d409aae899a5fca12d161d90b7bd7f6958900ba50': 'ax88179_178a.sys',
    '308a579843241b1a9ad019e05b4d2aa3058c29c3379f2f11662cfebb79ceb007': 'usbntmap.sys',
    '322d4c395bb533cbc32a0bb0b1148a112d46e2e5a8556e40136f5c03f89824ae': 'nvmewvsd.vxd',
    '3715bf61d08741063628d616af2b4393d1fa34fd0435f077bf67329f5a40c094': 'rdcuvdu.sys',
    '372c4c1713d449aee27447ddbd12b04f8b585ae0e24ea82b0ba87d2ea9f69ff3': 'rtump62x.sys',
    '38465bd0d3aff1bb5cc07c5cc15ef57953a08d9d09ddf47af6e374573cd2cc78': 'ks.cat',
    '3adc6c9947b22dc0a962300b6cbabeaac2893bddc7939035fffff8d720444f6b': 'usbtree.exe',
    '3be0b50726cfe1ed2e582090f1e9cd66da834fb707d50261b0dc4efe9cb12252': 'fw_2870.bin',
    '3dfef172a87622840a4104e834047c2aa94a37f8fa97ed359e1aa24c4674a0c6': 'kstvtune.ax',
    '3f359dc89059845037897c7184f1d184a30ddf395d87e55d2b8f9d8fcf470114': 'swmidi.sys',
    '420837ec0227e8fa638db9aab315cf4691c86b7bc97973feb7d67b609cf4175e': 'rtump62x.sys',
    '460697bdb2c783a6015f1f7ba3f6d8165b6ad78e0ceb2c7856286a0dc0522428': 'wkwltest.sys',
    '47d28510859b79c228f30025d2aaea1b9d94d53520277cc755474c3c2368b43d': 'wkwltest.sys',
    '49f9fdbd10fef4563d385684e4140ffea845c449310a7b03dc2425cf95fbbb4a': 'rtump62x.sys',
    '4a8e997218bc196ccd31c4fa4c3ba168303512bd78db1619c5c0a9f3a4365510': 'rdcuvdu.sys',
    '55874ac9c7f963911afb54369d5b4764d4996194f16c735587d83d8b4bee99a5': 'rtux86xp.sys',
    '57471adb203460695e7421cd286544955d851b91e5e3044a899a45642abcce0c': 'e1g60i32.sys',
    '5785e18dc457864505fce5c835df5b2e4b907afc9bd54847677e664fca252c12': 'wkwltest.sys',
    '70dd8be39db991640751fc21fceca0c0457102cc7ca0472ee841bcb91eeb1ccd': 'ax88179.sys',
    '74e86f85e880efee36be56d34b48f5053cbb47c0cd1bea2d7b8c68e04769309b': 'usbstor.sys',
    '7e05fa92fa99c796b3e3c27d79f96a55a7d655045b2e2fd916c246ca4e5e107a': 'xhci98.sys',
    '82da76d39cfeaf6885808bccd07b8a97454c5d49eb752ab5dd3fb84cb8eef7b5': 'e1g60i32.sys',
    '83a64d243fbb810ed50e5c3eb835c4a3fdba46cba8932df865b661ce81e8c436': 'ks.sys',
    '84f7e657c9ded8a36a3f50e77657a00e65fd94a664a0f741a3fbc8c5218155b3': 'usbui.dll',
    '898e916bb775eb6c11b60fe91e33a805d73a1905087b38ecd505d3d8a156e4b3': 'nvment9x.mpd',
    '8d94479e38fdbed146ebec7c027d2a23122810695007d8eaa10c72145ae5ec13': 'kstvtune.ax',
    '8f3387781a6ad6934e5493e0153ba455e02efd442d6f2c38366c6bf07743c049': 'ksxbar.ax',
    '8fb632edd8a99283b6ac5c73b3cfb9f0b61d58ba1c9b038064db4a06c6fb49b5': 'usbhub.sys',
    '9024973081f7fd7dc3b275774d1c84e5e05ba20b224b7bc6b1685e2f2cff22aa': 'nvmew9x.mpd',
    '94f17cc4d2101710f1f4588551178650173ffe08e1cac332b9cfda2b3a7e530f': 'rtux86xp.sys',
    '95aecc43813ec3b8e65dc7e1ebad212bdc0c196b8afc5447646ae1e05a613c68': 'rdcucm.sys',
    '9a0d341a82f5cfac6556b0f23fd82af34b951050eb5aeaec8c10c92df46974a0': 'e1g60i32.sys',
    '9afcc4d75e424548d4ce1fcae1374a935df911109d13f7a235dfe6f5820128f9': 'e1g60i32.sys',
    'a2d4c5a2a59771419a4e69c0daef16d2c9d3b5b1630bbea970cdfb09c98363e3': 'kswdmcap.ax',
    'a4fbd470f4ed7b32650af36fad581e2c5984158e3390282668ec67ca2771af42': 'rdcucm.sys',
    'a9c250241ba8cd931b1db1f76faab3f1e873b2d2833cf83bde2b8987706d2163': 'rdcucm.sys',
    'ac7bf1dfc482980d97a99694118737cf9592d3ab06cf5195acae9094c036ed94': 'rtux86xp.sys',
    'ad413989f02f26251187c874af6e8833d50f19dfa1d31512fb08375e369f1be6': 'fw_2870.bin',
    'aef2d886e1697ad8b7b8b9abae46b11ac06da8ccecf0ef10b88a01f20e47c137': 'kswdmcap.ax',
    'b385ea07add3a9ccfa09588db3feeac9a5694dfc9cb63faa92e002406777502c': 'hidclass.sys',
    'b413d1be89716ce4d178b04b8373f896375149af268f09cd97a5940e78fd4597': 'isapnp.vxd',
    'b5331f8289b7a6b2c17f421c4c0dfe4870601a36f7569e79887acd8803d3b6a1': 'nvmew9x.mpd',
    'b5a395770e0069324f068377c030a0889999becdd566af05c986ecbdb47cdbe5': 'netw4k32.cat',
    'bfa560d159df547c5b90456d9658c417141bfa3f79fe450f292b045d64883945': 'pcimp.pci',
    'c190180c63bb44541dd08f8f46bbe3eef040a5590e0e1d0d32ce66fbc41ae7d5': 'ks.sys',
    'c4b880290293a147a27075dcea1628abddd2e222b52cd268b55fe3316ab1c802': 'nvmew9x.mpd',
    'ccf413bc49660910c6589643f3722bf53d3aadeea6d98aeae4dfee87ddf4955c': 'rdcuuac1.sys',
    'dd0166299a8b3d7e248869d1164c4bbd5769aa773b55b4670a63249483481650': 'rdcuxhci.sys',
    'dffb0762c082be798bc1cefe2dc08e3e6b28ac75996f423dd026c858149b245a': 'usbd.sys',
    'e91ff42b1790535b0458069fc8b505099d639f39218cef74eccd78305fb917ba': 'rdcuehci.sys',
    'f2f3c63c340857b438a6b6f9c010accd2fd4059a8d5684658e21c47de18f10e9': 'hidclass.sys',
    'f35134180dbf8883c595d1f6c05381a71c99034e776b6b50a19b0e76a3023c39': 'rdcumidi.sys',
    'fe49429e15ff781062130f3b48cc2d6cd90a481f1ac245c44d24655f2e4bd0a9': 'hidclass.sys',
}
COPY_SKIP_FILES = {
    'hidclass.sys', 'isapnp.vxd', 'ks.sys', 'kstvtune.ax', 'kswdmcap.ax', 'ksxbar.ax',
    'pcimp.pci', 'swmidi.sys', 'uhcd.sys', 'usbd.sys', 'usbhub.sys', 'usbui.dll', 'vfwwdm.drv',
}


def copy_message_hash(s, origin):
    x, y = origin
    return rig98_plan.region_hash(s.px, y, x, (30, 42, 60, 281))


def copy_prompt_fingerprint(s, kind):
    templates = (('9x-insert-copy',) if kind == 'insert-disk-copy'
                 else ('9x-usbd-copy', '9x-copy', '9x-copying-files'))
    for template in templates:
        origin = window_match(s, template)
        if origin is not None:
            return template, copy_message_hash(s, origin)
    return None, None


def copy_message_digest(s):
    # The legacy classifier can find dialogs absent from the exact templates.
    # Keep the title and filename row stable across changes to the instructions and path.
    bar = copy_titlebar(s)
    if bar is None:
        # Sample the message area of a centred source dialog when its
        # title cannot be located.
        x, y = max(0, (s.w - 375) // 2), max(0, (s.h - 202) // 2)
        top = min(y + 33, s.h - 1)
        boxes = ((x, top, min(375, s.w), min(13, s.h - top)),)
    else:
        y, left, right = bar
        width = right - left + 1
        boxes = ((left, y, width, 18), (left, y + 30, width, 13))
    digest = hashlib.sha256()
    for x, y, width, height in boxes:
        left, right = max(0, x), min(s.w, x + width)
        if left >= right:
            continue
        for row in range(max(0, y), min(s.h, y + height)):
            start = (row * s.w + left) * 3
            digest.update(s.rgb[start:start + (right - left) * 3])
    return digest.hexdigest()


def usbd_copy_message(s, origin):
    return origin is not None and COPY_PROMPT_FILES.get(copy_message_hash(s, origin)) == 'usbd.sys'


def usbd_copy_retry(s):
    if window_match(s, '9x-usbd-copy', start=1) is not None:
        return True
    origin = window_match(s, '9x-copying-files')
    if not usbd_copy_message(s, origin):
        return False
    x, y = origin
    # Both error instructions begin with "Setup" in the same position.
    # The rest of the sentence can vary, including where it wraps.
    return (rig98_plan.region_hash(s.px, y, x, (76, 86, 61, 85))
            == '87e6a090a8eef0a460d187e245bd3781b428684b0ba597f71b2f61e461aa2a85')


class GuestFault(RuntimeError):
    """The guest screen shows a condition that stops the reading."""


def require_copy_skip(filename, paths, capture):
    if filename not in COPY_SKIP_FILES:
        raise GuestFault('COPY-PROMPT-SKIP-REFUSED: %s after offering %s (%s)'
                         % (filename or 'file unknown', ', '.join(paths), capture))


def modal98(s):
    for kind in DISK_ERRORS_9X:
        if fixed_match(s, kind):
            return kind
    if fatal_exception98(s) is not None:
        return 'fatal-exception'
    for template, kind in (('9x-usbd-copy', 'usbd-copy'),
                           ('9x-insert-copy', 'insert-disk-copy'),
                           ('9x-copy', 'copy-files'), ('9x-copying-files', 'copy-files'),
                           ('9x-insert', 'insert-disk'),
                           ('9x-unsafe-removal', 'unsafe-removal'),
                           ('9x-wizard', 'wizard')):
        origin = window_match(s, template)
        if origin is not None:
            if template == '9x-copying-files' and usbd_copy_message(s, origin):
                return 'usbd-copy'
            return kind
    if s is not None and rig98_plan.is_restart_box(s.px, titlebar(s)):
        return 'restart'
    return None


# The "Ask me again later" row of Vista's Found New Hardware box with the pointer on it (left part, as
# the idle template holds it; the same in the focused and the dark-wallpaper captures): the click that
# closes a box that takes no Escape lands only on a frame that shows it.
FNH_HOVER_ROW = (((18, 182, 150, 56),),
                 '6a05eea0d24565a9fb8d60462f84a30c3b841b53a99c3f10140d903b86674132')


class ModalWatcher(Watcher):
    """Power and matrix input authorized by a fresh, specific screen match."""

    usbd_copy_looks = 0
    answer_windows_2000_restart = None

    def look(self):
        s = self.capture()
        self.check_black_screen(s)
        if s is not None:
            return {'9x': self.look9x, 'xp': self.lookxp,
                    'nt6': self.looknt6}[self.mode](s)

    def answer(self, s, kind, key):
        self.unmatched = None
        name = self.keep(s, kind)
        q.send_chord(self.port, key, self.layout)
        self.log('%s: %s (%s)' % (kind, key, name))

    def look9x(self, s):
        kind = modal98(s)
        if kind == 'fatal-exception':
            self.check_fatal_exception(s)
        if self.observe_copy_prompts(s, kind):
            self.last = None
            return
        if kind == 'usbd-copy':
            self.usbd_unmatched = 0
            self.usbd_copy_looks += 1
            if self.usbd_copy_looks >= COPY_PROMPT_LIMIT:
                raise GuestFault('USBD-PROMPT-STUCK: usbd.sys copy prompt still visible after %d looks (%s)'
                                 % (self.usbd_copy_looks, '; '.join(self.usbd_copy_events)))
            self.answer_usbd_prompt(s)
            return
        if kind is None:
            self.last = None
            self.unrecognised(s)
            # Keep the unmatched-look limit even if the edit was interrupted
            # before a path could be submitted.
            if self.usbd_copy_looks:
                self.usbd_unmatched += 1
                if self.usbd_unmatched >= USBD_UNMATCHED_LIMIT:
                    raise GuestFault('USBD-PROMPT-STUCK: %d consecutive looks without a recognised '
                                     'screen after the usbd.sys prompt (%s)'
                                     % (self.usbd_unmatched, '; '.join(self.usbd_copy_events)))
            return
        self.usbd_unmatched = 0
        # Reuse the setup watcher cadence for windowed dialogs. The
        # system's text-mode errors can have a blinking cursor.
        if kind not in DISK_ERRORS_9X:
            digest = s.digest()
            if self.last != digest:
                self.last = digest
                return
        self.last = None
        if kind in COPY_DIALOG_KINDS:
            self.copy_file(s, kind)
        elif kind == 'restart':
            self.restart_requested = self.restart_key == 'ret'
            self.answer(s, kind, self.restart_key)
        else:
            key = 'esc' if kind in DISK_ERRORS_9X else 'ret'
            self.answer(s, kind, key)
        time.sleep(3)

    def observe_copy_prompts(self, s, kind, *, count=True):
        usbd_attempts = self.usbd_copy_attempts
        desktop = self.observe_usbd_prompt(s, kind)
        if self.usbd_copy_attempts == 0 and (usbd_attempts or kind not in (None, 'usbd-copy')):
            self.usbd_copy_looks = 0
        if kind is None and self.copy_looks and not desktop:
            desktop = (run_desktop_match(s, 'desktop-98se', console=True)
                       or run_desktop_match(s, 'desktop-me'))
        if desktop:
            self.usbd_unmatched = 0
        self.observe_copy_prompt(s, kind, count=count)
        return desktop

    def submit_ordinary_copy_path(self, s, kind, path):
        return self.type_copy_path(s, kind, path)

    def escape98(self, allow_restart=False):
        s = self.capture()
        kind = modal98(s)
        if kind == 'fatal-exception':
            self.check_fatal_exception(s)
        if kind == 'restart' and allow_restart:
            self.look9x(s)
            return self.restart_requested
        if self.observe_copy_prompts(s, kind, count=False):
            self.last = None
            return False
        if kind in (*COPY_DIALOG_KINDS, 'usbd-copy'):
            return False
        if kind != 'wizard':
            self.unrecognised(s)
            return False
        self.answer(s, kind, 'esc')
        time.sleep(3)
        return True

    def lookxp(self, s):
        actions = [('xp-logo', 'alt-c'), ('sig2k', 'ret'), ('unsafe-removal', 'ret')]
        if self.fnh:
            actions.extend([('xp-fnh-no-driver', 'esc'), ('xp-fnh-internet', 'alt-t'),
                            ('xp-fnh-next', 'ret'), ('xp-fnh-finish', 'ret'),
                            ('w2k-fnh-page', 'ret')])
        for kind, key in actions:
            if window_match(s, kind) is not None:
                self.answer(s, kind, key)
                time.sleep(3)
                if kind == 'xp-fnh-internet':
                    live = self.capture()
                    if window_match(live, kind) is not None:
                        self.answer(live, kind, 'ret')
                    else:
                        self.unrecognised(live)
                self.fnh_pointer_moves = 0
                return True
        if self.fnh and window_match(s, 'xp-fnh') is not None:
            # A Found New Hardware wizard whose page is not read: the templates are exact, and the mouse
            # check leaves the pointer over the wizard text. The pointer goes to the right of the wizard
            # (the next look reads the page), a few times at most.
            if self.fnh_pointer_moves < 3:
                self.fnh_pointer_moves += 1
                # After the controller was removed the active mouse is the USB one (info mice: the star),
                # which no guest driver serves, so relative events leave the pointer where it was (xp-r5:
                # three tries, the same pixels). The PS/2 mouse is made the active one for the moves and the
                # USB mouse is made active again after them.
                active, ps2 = None, None
                try:
                    for line in q.hmp(self.port, 'info mice').splitlines():
                        m = re.search(r'Mouse #(\d+): (.*)', line)
                        if m is None:
                            continue
                        if line.lstrip().startswith('*'):
                            active = m.group(1)
                        if 'PS/2' in m.group(2):
                            ps2 = m.group(1)
                    if ps2 is not None and active != ps2:
                        q.hmp(self.port, 'mouse_set ' + ps2)
                except Exception as error:
                    self.log('xp-fnh: mouse switch failed (%s)' % error)
                for _ in range(10):
                    q.qmp(self.port, 'input-send-event', {'events': [
                        {'type': 'rel', 'data': {'axis': 'x', 'value': 35}},
                        {'type': 'rel', 'data': {'axis': 'y', 'value': -17}}]})
                    time.sleep(0.1)
                if active is not None and ps2 is not None and active != ps2:
                    try:
                        q.hmp(self.port, 'mouse_set ' + active)
                    except Exception as error:
                        self.log('xp-fnh: mouse switch back failed (%s)' % error)
                self.log('xp-fnh: wizard page not read, pointer moved aside (%s)' % self.keep(s, 'fnh-pointer'))
                return False
        if self.watch_2000_shell(s):
            return False
        if fixed_match(s, 'desktop-xp-qxl'):
            self.unmatched = None
        else:
            self.unrecognised(s)
        return False

    fnh_pointer_moves = 0

    def watch_2000_shell(self, s):
        if self.answer_windows_2000_restart is None:
            return False
        prompt = 'corepin-2000-restart-desktop-1024'
        if fixed_match(s, prompt):
            self.answer_windows_2000_restart(self, prompt)
            return True
        if (fixed_match(s, 'desktop-2000-r22') or fixed_match(s, 'desktop-2000-r22-busy')
                or (s is not None and (s.w, s.h) == (800, 600)
                    and run_desktop_match(s, 'desktop-2000'))):
            self.unmatched = None
            return True
        return False

    def cancel_fnh(self, tries=8):
        done = 0
        for _ in range(tries):
            s = self.capture()
            if self.nt6_fnh(s):  # the setup boot names every NT guest 'xp', so the mode is no guide
                done += 1
                time.sleep(3)
                continue
            if not any(window_match(s, kind) is not None
                       for kind in ('xp-fnh', 'xp-fnh-no-driver')):
                if not self.watch_2000_shell(s):
                    self.unrecognised(s)
                break
            self.answer(s, 'fnh-cancel', 'esc')
            done += 1
            time.sleep(6)
        return 'Found New Hardware Escape attempts: %d' % done

    def nt6_fnh(self, s):
        """Vista's Found New Hardware box for the controller: close it without installing anything.
        True when a key or a click went out; the install that follows binds the driver. A box that
        stays is read again on the next look. Each action is taken on a second look, after which the
        key or click goes out before the screenshot is written."""
        if window_match(s, 'nt6-fnh') is not None:
            # Escape is its Cancel.
            again = self.capture()
            if window_match(again, 'nt6-fnh') is None:
                self.unrecognised(again)
                return False
            self.unmatched = None
            at = window_match(again, 'nt6-fnh')
            if (self.fnh_escapes >= 2 and at[0] + 18 <= again.w // 2 < at[0] + 437
                    and at[1] + 182 <= again.h // 2 < at[1] + 238
                    and patch_matches(again, at[0], at[1], *FNH_HOVER_ROW)):
                # Escape did not close it twice (the box shows but takes no key): the pointer rests on the
                # "Ask me again later" row, a click on which closes the box without installing.
                q.hmp(self.port, 'mouse_button 1')
                time.sleep(0.3)
                q.hmp(self.port, 'mouse_button 0')
                self.fnh_escapes = 0
                self.log('nt6-fnh: Escape did not close it, Ask me again later clicked at the pointer (%s)'
                         % self.keep(again, 'nt6-fnh'))
                time.sleep(3)
                return True
            self.fnh_escapes += 1
            q.send_chord(self.port, 'esc', self.layout)
            self.log('nt6-fnh: esc (%s)' % self.keep(again, 'nt6-fnh'))
            time.sleep(3)
            return True
        if window_match(s, 'nt6-fnh-idle') is not None:
            # No focus, so no key reaches it. The PS/2 pointer rests at screen centre, which is on the
            # dialog's "Ask me again later" row when the dialog is centred (the template holds that row
            # with the pointer on it): a click needs no focus and closes the box without installing.
            again = self.capture()
            idle = window_match(again, 'nt6-fnh-idle')
            if idle is None or not (idle[0] + 18 <= again.w // 2 < idle[0] + 437
                                    and idle[1] + 182 <= again.h // 2 < idle[1] + 238):
                self.unrecognised(again)
                return False
            self.unmatched = None
            q.hmp(self.port, 'mouse_button 1')
            time.sleep(0.3)
            q.hmp(self.port, 'mouse_button 0')
            self.log('nt6-fnh-idle: Ask me again later clicked at the pointer (%s)' % self.keep(again, 'nt6-fnh-idle'))
            time.sleep(3)
            return True
        self.fnh_escapes = 0
        return False

    def nt6_modal(self, s):
        """Vista's Activate Windows page (click Activate later at the pointer) and its restart question
        (Escape, Restart Later), each acted on at a second look of the same window."""
        for kind in ('nt6-activation', 'nt6-scanfix', 'nt6-restart'):
            at = window_match(s, kind)
            if at is None:
                continue
            again = self.capture()
            if window_match(again, kind) != at:
                self.unrecognised(again)
                return False
            self.unmatched = None
            if kind == 'nt6-activation':
                if not (at[0] + 45 <= again.w // 2 < at[0] + 483 and at[1] + 252 <= again.h // 2 < at[1] + 297):
                    self.unrecognised(again)
                    return False
                name = self.keep(again, kind)
                q.hmp(self.port, 'mouse_button 1')
                time.sleep(0.3)
                q.hmp(self.port, 'mouse_button 0')
                self.log('nt6-activation: Activate later clicked at the pointer (%s)' % name)
            else:
                name = self.keep(again, kind)
                q.send_chord(self.port, 'esc', self.layout)
                self.log('%s: Escape (%s)' % (kind, name))
            time.sleep(3)
            return True
        return False

    def looknt6(self, s):
        at = window_match(s, 'unsigned')
        if at is None and self.nt6_fnh(s):
            return
        if at is None and self.nt6_modal(s):
            return
        if at is None and (fixed_match(s, 'desktop-81-toast') or fixed_match(s, 'desktop-81-clear')):
            # 8.1's balloon is over the desktop: the input gate accepts that desktop as it is.
            if self.unmatched != 'toast':
                self.unmatched = 'toast'
                self.log('nt6: Action Center balloon over the desktop (%s)' % self.keep(s, 'toast'))
            return
        if at is None:
            self.unrecognised(s)
            return
        # On the install start the PS/2 pointer is at screen centre.
        # The matched Install choice must cover that point.
        x, y = at
        if not (x <= s.w // 2 < x + 400 and y + 126 <= s.h // 2 < y + 172):
            self.unrecognised(s)
            return
        self.unmatched = None
        name = self.keep(s, 'unsigned')
        q.hmp(self.port, 'mouse_button 1')
        time.sleep(0.3)
        q.hmp(self.port, 'mouse_button 0')
        self.log('nt6 unsigned question: Install anyway (%s)' % name)
        time.sleep(5)
