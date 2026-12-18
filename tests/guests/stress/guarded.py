"""Title-confirmed answers layered on the shared guest screen classifiers."""
import os
import time

import keyguard
import qemuguest as q
from rig98 import rig98_plan
from run_e0 import screens


UNCONFIRMED_LOOKS = 3
WIZARD_98 = 'Add New Hardware Wizard'
FNH_TITLE = 'Found New Hardware Wizard'
LOGO_TITLES = ('Hardware Installation', 'Software Installation')
TRANSIENT_TITLES = ('New Hardware Found',)
TITLES_9X = {
    'wizard': WIZARD_98,
    'copy-files': 'Copying Files...',
    'hard-disk-full': 'Hard Disk is Full',
    'insert-disk': 'Insert Disk',
    'insert-disk-copy': 'Insert Disk',
    'restart': 'System Settings Change',
}
# Explorer's menu and Address label, relative to the active caption. The
# drive letter and directory contents vary. Neither region includes them.
EXPLORER_98_BOXES = ((8, 21, 130, 15), (8, 90, 46, 15))
EXPLORER_98_HASH = '2313dbaa7e320ca53cb9977df3d7026cee17f81e888261e3abd12b2b92b3dc4c'
FNH_PAGES = ('xp-fnh-internet', 'xp-fnh-next', 'xp-fnh-finish')


def dialog98(s):
    kind = screens.dialog98(s, recognize_restart=True, recognize_insert_disk=True)
    if kind == 'copy-files':
        title = keyguard.active_title(s)
        if title == TITLES_9X['hard-disk-full']:
            return 'hard-disk-full'
        if title != TITLES_9X[kind]:
            y, x, _ = screens.titlebar(s)
            if screens.patch_matches(s, x, y, EXPLORER_98_BOXES, EXPLORER_98_HASH):
                return 'other'
    return kind


def fnh_page(s):
    if keyguard.active_title(s) == FNH_TITLE:
        for page in FNH_PAGES:
            if screens.window_match(s, page) is not None:
                return page
    return None


class Watcher(screens.Watcher):
    def __init__(self, port, layout, mode, shots, log, any_size_logo=False):
        super().__init__(port, layout, mode, shots, log, any_size_logo)
        self.unconfirmed_digest = None
        self.unconfirmed_n = 0
        self.grab_errors = 0

    def confirm(self, titles, what, wait=0.0):
        """arm one key for the active window when its title is one of titles."""
        return keyguard.confirm(self.port, self.scratch, titles, what, wait, self.log)

    def require(self, titles, what, wait=0.0):
        """confirm() or end the leg as RIG."""
        return keyguard.require(self.port, self.scratch, titles, what, wait, self.log)

    def focus(self, titles, what):
        return (self.confirm(titles, what) or
                keyguard.switch_window(self.port, self.scratch, titles, what, self.log))

    def unconfirmed(self, s, kind):
        """a recognised dialog not confirmed by its title: no key.
        Raises RIG once the same screen has stayed UNCONFIRMED_LOOKS looks."""
        title = keyguard.active_title(s)
        if title in TRANSIENT_TITLES:
            # 98 SE's 'New Hardware Found' box closes by itself: wait, no key, no count.
            self.log('keyguard: %s with active title %r (closes by itself): no key' % (kind, title))
            return
        dig = s.digest()
        self.unconfirmed_n = self.unconfirmed_n + 1 if dig == self.unconfirmed_digest else 1
        self.unconfirmed_digest = dig
        name = self.keep(s, 'unconfirmed-' + kind)
        self.log('keyguard: %s on screen, active title %r not confirmed: no key (%s, look %d)'
                 % (kind, title, name, self.unconfirmed_n))
        if self.unconfirmed_n >= UNCONFIRMED_LOOKS:
            raise keyguard.Unconfirmed('RIG: %s stayed on screen with active title %r, which the keyguard does '
                                       'not confirm; no key sent (%s)' % (kind, title, name))

    def grab_dialog(self, context, *, retry=False):
        try:
            screen = q.grab(self.port, self.scratch)
            if screen is None:
                raise ValueError('no screen returned')
        except (OSError, ValueError, q.QmpError) as exc:
            self.grab_errors += 1
            if not retry or self.grab_errors >= UNCONFIRMED_LOOKS:
                raise keyguard.Unconfirmed(f'RIG: could not read the screen for {context}') from exc
            return None
        self.grab_errors = 0
        return screen

    def look(self):
        """For XP and 2000, return True when a dialog action was attempted."""
        s = self.grab_dialog('the dialog observer', retry=True)
        if s is None:
            return
        if self.mode == '9x':
            self.look9x(s)
        elif self.mode == 'xp':
            if screens.xp_boot(s):
                # XP's own screen saver, after ten minutes with no key, is
                # the same flag on black, moved about the screen: a Shift
                # ends it and leaves a boot screen as it was. Only a flag
                # still there after the Shift is a restart, which the
                # caller reads in self.boot and ends its start.
                # a pointer move, not a key, ends the screen saver.
                q.hmp(self.port, 'mouse_move 5 5')
                time.sleep(3)
                s = self.grab_dialog('the XP boot screen recheck')
                if screens.xp_boot(s):
                    self.boot = True
                    return
                self.log('xp screen saver ended by a pointer move')
            return self.lookxp(s)

    def look9x(self, s):
        self.check_fatal_exception(s)
        if screens.blue_message(s):
            # The system's own text-mode message: the blinking cursor keeps
            # two looks from being identical, so the digest test below
            # never fires. It is answered with Escape at the second look
            # in a row that shows the same message, the cursor's cell
            # masked.
            self.same = 0       # a message between two looks of a dialog
            self.last = None    # breaks their staying the same
            if self.blue_last is not None and screens.same_but_cursor(self.blue_last, s):
                self.blue_last = None
                name = self.keep(s, 'message')
                # a text-mode system message has no title to confirm: no key, RIG.
                raise keyguard.Unconfirmed('RIG: 9x text-mode system message on screen (%s); no key sent' % name)
            else:
                self.blue_last = s
            return
        self.blue_last = None
        d = dialog98(s)
        if d not in TITLES_9X and d != 'box':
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
        title = TITLES_9X.get(d)
        if d == 'box':
            title = 'Insert Disk'   # the only box whose answer (Enter = OK) is known
        if not self.confirm(title, '9x %s' % d):
            self.unconfirmed(s, d)
            self.same = 0
            self.last = None
            return
        self.unconfirmed_n = 0
        name = self.keep(s, d)
        if d == 'restart':
            key = self.restart_key
            # The monitor may close before it acknowledges the key.
            self.restart_requested = key == 'ret'
            q.send_chord(self.port, key, self.layout)
            self.log('9x restart: %s (%s)' % (key, name))
        elif d == 'hard-disk-full':
            q.send_chord(self.port, 'esc')
            self.log('9x hard-disk-full: esc')
            record = getattr(self, 'evidence', None)
            if record is not None:
                record('hard-disk-full-dismissed', screenshot='screens/' + name, key='esc')
        elif d in ('copy-files', 'insert-disk-copy'):
            # Each folder of copy_dirs is offered once, in turn; a file
            # none of them holds is skipped (Skip File, Alt+S) from then on,
            # and the record says so.
            dirs = self.copy_dirs or [r'C:\WINDOWS\OPTIONS\CABS']
            t = self.setup_media_dir if d == 'insert-disk-copy' else None
            if t is None and self.copy_typed < len(dirs):
                t = dirs[self.copy_typed]
                self.copy_typed += 1
            if t is not None:
                # the title is confirmed again before every key of the sequence.
                q.send_chord(self.port, 'home')
                self.require(title, '9x %s: shift-end' % d, wait=3)
                q.send_chord(self.port, 'shift-end')
                self.require(title, '9x %s: typing %s' % (d, t), wait=3)
                q.send_text(self.port, t, self.layout)
                self.require(title, '9x %s: Enter' % d, wait=3)
                q.send_chord(self.port, 'ret')
                self.log('9x %s: typed %s (%s)' % (d, t, name))
            else:
                q.send_chord(self.port, 'alt-s', self.layout)
                self.log('9x %s: Skip File (%s)' % (d, name))
        elif d == 'box':
            # only a box confirmed as Insert Disk gets a key (Enter = OK);
            # the old alternating Yes/No answer to unknown questions is gone.
            q.send_chord(self.port, 'ret')
            self.log('9x box (Insert Disk): Enter (%s)' % name)
        else:
            q.send_chord(self.port, 'ret')
            self.log('9x %s: Enter (%s)' % (d, name))
        self.same = 0
        self.last = None
        time.sleep(3)

    def lookxp(self, s):
        k = screens.xp_logo(s, self.any_size_logo)
        if k == 'logo':
            name = self.keep(s, 'logo')
            if self.any_size_logo:
                # Software Installation and Hardware Installation share
                # the warning triangle and Continue Anyway accelerator.
                # Enter can choose STOP Installation on either box.
                if not self.focus(LOGO_TITLES, 'xp logo: Continue Anyway'):
                    self.unconfirmed(s, 'logo')
                    return True
                q.send_chord(self.port, 'alt-c', self.layout)
                self.log('xp logo question at %dx%d: Continue Anyway (Alt+C, %s)' % (s.w, s.h, name))
                time.sleep(4)
                for _ in range(3):
                    try:
                        current = q.grab(self.port, self.scratch)
                    except Exception:
                        return True
                    if screens.xp_logo(current, True) != 'logo':
                        break
                    if current.digest() != s.digest():
                        # Another signing dialog may have opened in its place.
                        name = self.keep(current, 'logo')
                    s = current
                    if not self.focus(LOGO_TITLES, 'xp logo retry'):
                        self.unconfirmed(current, 'logo')
                        continue
                    q.send_chord(self.port, 'alt-c', self.layout)
                    self.log('xp logo question still visible: retried Continue Anyway (Alt+C, %s)' % name)
                    time.sleep(4)
                return True
            # The box can open without the focus (its title bar pale):
            # Alt+Tab brings it forward. Then Continue Anyway by its
            # accelerator; where that leaves the box, Shift+Tab moves the
            # focus one control back from STOP Installation and Enter
            # presses the one reached, until the box is gone.
            if not self.focus(LOGO_TITLES, 'xp logo: Continue Anyway'):
                self.unconfirmed(s, 'logo')
                return True
            q.send_chord(self.port, 'alt-c', self.layout)
            time.sleep(4)
            keys = 'alt-c'
            for _ in range(3):
                if screens.xp_logo(q.grab(self.port, self.scratch)) != 'logo':
                    break
                self.require(LOGO_TITLES, 'xp logo: Shift+Tab', wait=3)
                q.send_chord(self.port, 'shift-tab')
                time.sleep(1)
                self.require(LOGO_TITLES, 'xp logo: Enter', wait=3)
                q.send_chord(self.port, 'ret')
                keys += ', shift-tab, ret'
                time.sleep(4)
            self.log('xp logo question: Continue Anyway (%s; keys %s)' % (name, keys))
            return True
        if k == 'sig2k':
            name = self.keep(s, 'sig2k')
            # 2000 only; no title reference, so no key (RIG if it stays).
            self.log('2000 box with the teal picture (%s): no title reference, no key' % name)
            self.unconfirmed(s, 'sig2k')
            return True
        if self.fnh and self.cancel_xp_fnh_no_driver(s):
            return True
        if self.fnh and screens.fnh_navy(s) >= 20:
            dig = s.digest()
            if dig != self.last:
                self.last = dig
                return
            self.last = None
            self.walk_fnh(s)

    def cancel_xp_fnh_no_driver(self, s):
        if not self.any_size_logo or not screens.xp_fnh_no_driver(s):
            return False
        # The active title strip and the page must still be visible when
        # we send Escape. A dialog that took focus meanwhile gets no key.
        s = self.grab_dialog('the no-driver dialog recheck')
        if not screens.xp_fnh_no_driver(s) or screens.xp_logo_triangle(s):
            self.log('Found New Hardware no-driver page lost focus or closed before Escape')
            return True
        name = self.keep(s, 'fnh-no-driver')
        if not self.confirm(FNH_TITLE, 'Found New Hardware no-driver page: Escape'):
            self.unconfirmed(s, 'fnh-no-driver')
            return True
        q.send_chord(self.port, 'esc')
        self.log('Found New Hardware offers an Internet search: Escape sent (%s)' % name)
        return True

    def walk_fnh(self, s):
        """Walk the active XP wizard through its recognized pages."""
        def strip(screen):
            if x1 > screen.w or y1 > screen.h:
                return ()
            return tuple(screen.px(x, y) for y in range(y0, y1) for x in range(x0, x1, 2))

        def identify(screen):
            if strip(screen) == ref:
                return fnh_page(screen)
            return None

        def send(page, key):
            if not keyguard.confirm(self.port, self.scratch, page,
                                    'Found New Hardware wizard: ' + key,
                                    log=self.log, identify=identify):
                return False
            q.send_chord(self.port, key, self.layout)
            return True

        name = self.keep(s, 'fnh')
        if keyguard.active_title(s) != FNH_TITLE:
            if self.focus(FNH_TITLE, 'Found New Hardware wizard'):
                s = self.grab_dialog('the Found New Hardware focus recheck')
        pt = self.fnh_title(s)
        if pt is None:
            self.unconfirmed(s, 'fnh')
            return
        # Keep the initial caption strip as a reference throughout this walk.
        x0, x1 = pt[0], min(s.w, pt[0] + 150)
        y0, y1 = max(0, pt[1] - 22), max(0, pt[1] - 6)
        ref = strip(s)
        reds = sorted(r for r, g, b in ref if min(r, g, b) <= 200)
        page = fnh_page(s)
        if page is None or not reds or reds[len(reds) // 2] >= 60:
            self.unconfirmed(s, 'fnh')
            return
        self.unconfirmed_n = 0
        if page == 'xp-fnh-internet':
            if not send(page, 'alt-t'):
                return
            time.sleep(1)
            page = identify(self.grab_dialog('the Found New Hardware page after Alt+T'))
            if page is None:
                return
        if not send(page, 'ret'):
            return
        enters = 1
        for _ in range(6):
            # A different device can open its welcome page as soon as
            # Finish closes this wizard, with the privacy link focused.
            if page == 'xp-fnh-finish':
                break
            time.sleep(10)
            s2 = self.grab_dialog('the next Found New Hardware wizard page')
            if screens.xp_logo(s2, self.any_size_logo):
                self.lookxp(s2)
                continue
            if self.cancel_xp_fnh_no_driver(s2):
                break
            page = identify(s2)
            if page not in ('xp-fnh-next', 'xp-fnh-finish'):
                break
            self.keep(s2, 'fnh-page')
            if not send(page, 'ret'):
                break
            enters += 1
        self.log('Found New Hardware wizard: %d Enter presses sent (%s)' % (enters, name))
        time.sleep(3)

    def escape98(self):
        """98 SE and ME: the Add New Hardware wizard the controller raises
        at every start while it has no driver, escaped when it is on the
        screen (xHCI98's esc-wizard98 step). Returns True when a key was
        sent."""
        s = self.grab_dialog('9x wizard Escape', retry=True)
        if s is None:
            return False
        self.check_fatal_exception(s)
        kind = screens.dialog98(s, recognize_insert_disk=True)
        if kind not in ('wizard', 'insert-disk', 'box'):
            return False
        # 'box' is a shape fallback. Its caption must still say Insert Disk.
        title = WIZARD_98 if kind == 'wizard' else TITLES_9X['insert-disk']
        if not self.confirm(title, '9x wizard: Escape'):
            # e.g. the transient 'New Hardware Found' box: no key.
            self.unconfirmed(s, 'esc98')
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
            s = self.grab_dialog('the Found New Hardware wizard', retry=True)
            if s is None:
                time.sleep(3)
                continue
            if self.any_size_logo and screens.xp_logo_triangle(s):
                return 'signing dialog visible (%d wizard Escape attempts)' % done
            if self.cancel_xp_fnh_no_driver(s):
                done += 1
                time.sleep(6)
                continue
            if screens.fnh_navy(s) < 20:
                return 'no wizard open (%d cancelled)' % done
            self.keep(s, 'fnh-cancel')
            if self.confirm(FNH_TITLE, 'Found New Hardware wizard: Escape'):
                q.send_chord(self.port, 'esc')
                time.sleep(6)
            s = self.grab_dialog('the Found New Hardware Escape recheck')
            if screens.fnh_navy(s) >= 20:
                focused = self.focus(FNH_TITLE, 'Found New Hardware wizard: Escape')
                if self.any_size_logo:
                    s = self.grab_dialog('the Found New Hardware focus recheck')
                    if screens.xp_logo_triangle(s):
                        return 'signing dialog visible after Alt+Tab'
                    if screens.fnh_navy(s) < 20:
                        continue
                if focused and self.confirm(FNH_TITLE, 'Found New Hardware wizard: Escape'):
                    q.send_chord(self.port, 'esc')
                else:
                    self.unconfirmed(s, 'fnh-cancel')
                time.sleep(6)
            done += 1
        s = self.grab_dialog('the final Found New Hardware wizard recheck')
        if self.any_size_logo and screens.xp_logo_triangle(s):
            return 'signing dialog visible (%d wizard Escape attempts)' % done
        if screens.fnh_navy(s) < 20 and not (self.any_size_logo and screens.xp_fnh_no_driver(s)):
            return 'no wizard open (%d cancelled)' % done
        raise keyguard.Unconfirmed('RIG: Found New Hardware wizard still open after %d tries' % tries)


class Wizard98(Watcher):
    def __init__(self, port, layout, shots, note, tag, copy_dirs):
        super().__init__(port, layout, '9x', shots, note)
        self.walk = 'controller' if tag in ('bind', 'bind-retry') else None
        self.restart_key = 'ret' if self.walk else 'alt-n'
        self.restarted = False
        # The controller wizard can block startup before COM1 reports the
        # ISO. This fixture has C: (Windows), D: (stage) and E: (ISO).
        # The staged RDC driver file is requested before Windows' USBD.SYS.
        self.copy_dirs = list(copy_dirs)
        self.copy_dirs.insert(1, '')
        self.set_cd_drive('E')

    def set_cd_drive(self, letter):
        folder = letter + r':\WIN98'
        if folder != self.setup_media_dir:
            self.copy_typed = min(self.copy_typed, 1)
        self.copy_dirs[1] = self.setup_media_dir = folder

    def look9x(self, screen):
        if keyguard.text_mode(screen):
            return super().look9x(screen)
        kind = dialog98(screen)
        self.check_stuck(screen, kind)
        if kind == 'restart' and self.restart_key == 'ret' and self.last == screen.digest():
            self.restarted = True
        if self.walk and kind == 'wizard':
            bar = screens.titlebar(screen)
            if rig98_plan.first_page('98se', screen.px, bar) == 'other':
                digest = screen.digest()
                if self.last != digest:
                    self.last = digest
                    return
                name = self.keep(screen, self.walk)
                self.log('9x %s wizard: selecting source (%s)' % (self.walk, name))
                if self.walk == 'controller':
                    steps = rig98_plan.DRIVER_STEPS['98se'][:-1]
                else:
                    steps = rig98_plan.HID_STEPS['98se'][:-2]
                for kind, value, delay in steps:
                    # each step's key or text only after the active title is
                    # confirmed as the wizard; otherwise the leg ends as RIG (keyguard).
                    self.require(WIZARD_98, '9x %s wizard step %s %s' % (self.walk, kind, value), wait=15)
                    if kind == 't':
                        q.send_text(self.port, getattr(self, 'controller_driver_dir', r'C:\RDCUSB'), self.layout)
                    else:
                        q.send_chord(self.port, value, self.layout)
                    time.sleep(delay)
                self.walk = None
                self.last = None
                self.same = 0
                return
        super().look9x(screen)

    def check_stuck(self, screen, kind):
        if kind not in TITLES_9X and kind != 'box':
            self.stuck = None
            return
        digest = screen.digest()
        now = time.monotonic()
        previous = getattr(self, 'stuck', None)
        if previous is None or previous[0] != digest:
            self.stuck = (digest, now)
        elif now - previous[1] > 60:
            self.keep(screen, 'stuck')
            raise RuntimeError('Wizard page unchanged for 60 s: ' + kind)
