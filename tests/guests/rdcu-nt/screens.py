"""What a guest's screen shows, by a few pixels, and the keys that answer
it: the dialogs an unattended reading meets on Windows 98 SE and ME (the
Add New Hardware wizard, its file copy, the restart question), on 2000
and XP (the unsigned-driver question, the Found New Hardware wizard) and
on Vista and 7 (the unsigned-driver question).

The pixel readings are xHCI98's (scripts/vm-matrix/lib/leghost.ps1 at
xHCI98 3.6.0.0:
Get-Leg98DialogOf, Invoke-LegXpLogoAnswer, Invoke-LegXpFnhPage,
Get-LegNavyCount and the red band of Invoke-LegNt6UnsignedAnswer), carried
over to Python with the same points and colours.
"""

import os
import shutil
import time

import qemuguest as q


def navy(c):
    return c[0] < 40 and c[1] < 40 and c[2] > 120


def dim(c):
    return 120 <= c[0] <= 150 and 120 <= c[1] <= 150 and 125 <= c[2] <= 160


def titlebar(s):
    """The topmost active title bar on a 98 SE or ME screen: (y, x0, x1),
    the first row holding a run of at least 100 pixels of the active
    title colour (navy, or the blue of its gradient), or None."""
    for y in range(0, s.h - 40):
        run = 0
        for x in range(s.w):
            c = s.px(x, y)
            if c[0] < 60 and c[2] > 100 and c[2] > c[1]:
                run += 1
                if run >= 100:
                    x1 = x
                    while x1 + 1 < s.w:
                        d = s.px(x1 + 1, y)
                        if not (d[0] < 60 and d[2] > 100 and d[2] > d[1]):
                            break
                        x1 += 1
                    return y, x - run + 1, x1
            else:
                run = 0
    return None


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


def dialog98(s):
    """What a 98 SE or ME screen shows in front: 'wizard' (an active window
    at least 420 pixels wide: the Add New Hardware wizard), 'copy-files'
    (a smaller one with a white edit field), 'box' (a smaller one without:
    Insert Disk, or a question such as System Settings Change), 'other'
    (no active title bar or a mostly black client area) or 'unknown'.
    The fixed points xHCI98 read on its q35 screens do not hold on
    these images, whose windows sit elsewhere; the title bar is looked
    for instead."""
    if s is None:
        return 'unknown'
    t = titlebar(s)
    if t is None:
        return 'other'
    y, x0, x1 = t
    if y > s.h - 60:
        return 'other'
    # A DOS console can have a white font field in its toolbar. Sample
    # below the title and toolbar, inset from the sides of the window.
    xs = range(x0 + 8, x1 - 7, 8)
    ys = range(y + 40, min(s.h, y + 120), 8)
    black = sum(s.px(x, row) == (0, 0, 0) for row in ys for x in xs)
    if black > 0.7 * len(xs) * len(ys):
        return 'other'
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


def grid(s, step, pred):
    n = 0
    for y in range(8, s.h, step):
        for x in range(8, s.w, step):
            if pred(s.px(x, y)):
                n += 1
    return n


def xp_logo(s):
    """'logo' for XP's "has not passed Windows Logo testing" box, 'sig2k'
    for 2000's "Digital Signature Not Found", '' for neither."""
    if s is None:
        return ''
    if s.w == 1024 and s.h == 768:
        if all((lambda c: c[0] > 220 and c[1] > 180 and c[2] < 50)(s.px(x, y))
               for x, y in ((343, 275), (338, 280), (348, 280))):
            return 'logo'
    teal = grid(s, 8, lambda c: c[0] <= 10 and 120 <= c[1] <= 135 and 120 <= c[2] <= 135)
    if teal >= 100:
        return 'sig2k'
    return ''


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


BLACK_AFTER = 60      # seconds of an all-black screen before a Shift is sent


class Watcher(object):
    """Looks at the screen now and then and answers what it knows.
    mode: '9x', 'xp' (2000 and XP) or 'nt6'. log(line) records each act."""

    def __init__(self, port, layout, mode, shots, log):
        self.port, self.layout, self.mode, self.shots, self.log = port, layout, mode, shots, log
        self.scratch = os.path.join(shots, 'watch.ppm')
        self.last = None
        self.same = 0
        self.copy_dirs = []
        self.copy_typed = 0
        self.question_key = 'ret'
        self.fnh = True
        self.n = 0
        self.prefix = ''
        self.box_turn = 0
        self.black_since = None
        self.woken = 0

    def keep(self, s, what):
        self.n += 1
        p = os.path.join(self.shots, '%sw%03d-%s.png' % (self.prefix, self.n, what))
        try:
            q.write_png(p, s)
        except Exception:
            pass
        return os.path.basename(p)

    def look(self):
        try:
            s = q.grab(self.port, self.scratch)
        except Exception:
            return
        s = self.wake(s)
        if self.mode == '9x':
            self.look9x(s)
        elif self.mode == 'xp':
            self.lookxp(s)
        else:
            self.looknt6(s)

    def wake(self, s):
        """A safety net for a display the guest has switched off (its power
        settings; a prompt then waits unseen): a screen that is all black
        for BLACK_AFTER seconds gets a Shift press, which does nothing but
        wake a display, and is looked at again; each press is logged.
        Returns the screen to go on with."""
        if any(s.rgb):
            self.black_since = None
            return s
        now = time.time()
        if self.black_since is None:
            self.black_since = now
            return s
        if now - self.black_since < BLACK_AFTER:
            return s
        self.black_since = now
        self.woken += 1
        q.send_chord(self.port, 'shift', self.layout)
        time.sleep(2)
        try:
            s2 = q.grab(self.port, self.scratch)
        except Exception:
            return s
        self.log('screen black for %d s: Shift sent (wake %d); the next dump is %s' % (
            BLACK_AFTER, self.woken, 'still black' if not any(s2.rgb) else 'not black'))
        return s2

    def look9x(self, s):
        d = dialog98(s)
        if d not in ('wizard', 'copy-files', 'box'):
            self.same = 0
            self.last = None
            return
        dig = s.digest()
        if dig == self.last:
            self.same += 1
        else:
            self.same = 0
        self.last = dig
        if self.same < 1:
            return      # act only on a screen that stayed the same
        name = self.keep(s, d)
        if d == 'copy-files':
            # Each folder of copy_dirs is offered once, in turn; a file
            # none of them holds is skipped (Skip File, Alt+S) from then on,
            # and the record says so.
            dirs = self.copy_dirs or [r'C:\WINDOWS\OPTIONS\CABS']
            if self.copy_typed < len(dirs):
                t = dirs[self.copy_typed]
                self.copy_typed += 1
                q.send_chord(self.port, 'home')
                q.send_chord(self.port, 'shift-end')
                q.send_text(self.port, t, self.layout)
                q.send_chord(self.port, 'ret')
                self.log('9x copy-files: typed %s (%s)' % (t, name))
            else:
                q.send_chord(self.port, 'alt-s', self.layout)
                self.log('9x copy-files: Skip File (%s)' % name)
        elif d == 'box':
            # A question takes the phase's answer (Yes before the reading's
            # own phase, No during it); Insert Disk has no such key and
            # takes Enter, so a box still there at the next look gets
            # Enter, and the two alternate.
            self.box_turn += 1
            k = self.question_key if self.box_turn % 2 else 'ret'
            q.send_chord(self.port, k, self.layout)
            self.log('9x box: %s (%s)' % (k, name))
        else:
            q.send_chord(self.port, 'ret')
            self.log('9x %s: Enter (%s)' % (d, name))
        self.same = 0
        self.last = None
        time.sleep(3)

    def lookxp(self, s):
        k = xp_logo(s)
        if k == 'logo':
            name = self.keep(s, 'logo')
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
            return
        if k == 'sig2k':
            name = self.keep(s, 'sig2k')
            q.send_chord(self.port, 'ret')
            self.log('2000 Digital Signature Not Found: Yes (%s)' % name)
            time.sleep(3)
            return
        if self.fnh and fnh_navy(s) >= 20:
            dig = s.digest()
            if dig != self.last:
                self.last = dig
                return
            self.last = None
            self.walk_fnh(s)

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
            if xp_logo(s2):
                self.lookxp(s2)
                continue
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

    def escape98(self):
        """98 SE and ME: the Add New Hardware wizard the controller raises
        at every start while it has no driver, escaped when it is on the
        screen (xHCI98's esc-wizard98 step). Returns True when a key was
        sent."""
        try:
            s = q.grab(self.port, self.scratch)
        except Exception:
            return False
        if dialog98(s) not in ('wizard', 'box'):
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
            if fnh_navy(s) < 20:
                return 'no wizard open (%d cancelled)' % done
            self.keep(s, 'fnh-cancel')
            q.send_chord(self.port, 'esc')
            time.sleep(6)
            s = q.grab(self.port, self.scratch)
            if fnh_navy(s) >= 20:
                q.send_chord(self.port, 'alt-tab')
                time.sleep(3)
                q.send_chord(self.port, 'esc')
                time.sleep(6)
            done += 1
        return 'wizard still open after %d tries' % tries
