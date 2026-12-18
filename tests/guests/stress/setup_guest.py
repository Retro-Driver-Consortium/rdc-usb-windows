"""Guest setup with confirmation before every dialog action."""
import os
import time

from guest_stage import HELPER_RECEIPT, HELPER_SHA256
from guarded import Watcher
import keyguard
import qemuguest as q


class SetupGuest:
    def run_box(self, text):
        """Open Start, Run and confirm it separately before typing and Enter."""
        scratch = os.path.join(self.dir, 'keyguard.ppm')
        xp = self.a.guest == 'xp'
        identify = keyguard.active_title
        if xp:
            identify = keyguard.xp_setup_window
        elif self.a.guest == 'me':
            identify = keyguard.me_setup_window
        check_fault = None
        if self.a.guest in ('98se', 'me'):
            watcher = Watcher(self.qmp, self.layout, '9x', self.shots, self.note)
            watcher.prefix = 'run-box-'
            check_fault = watcher.check_fatal_exception
        t = time.time()
        while not keyguard.shell_ready(self.qmp, scratch, xp=xp, check_fault=check_fault):
            if time.time() - t > 30:
                self.shot('runbox-not-ready')
                raise keyguard.Unconfirmed('RIG: Run box for %r: a window or dialog holds the focus; '
                                           'Win+R not sent' % text)
            time.sleep(3)
        q.send_chord(self.qmp, 'meta_l-r', self.layout)
        what = 'typing %r into the Run box' % text
        try:
            keyguard.require(self.qmp, scratch, 'Run', what, wait=15, log=self.note, identify=identify)
        except keyguard.Unconfirmed:
            if self.a.guest != '98se' or not keyguard.shell_ready(
                    self.qmp, scratch, xp=False, retry_98=True, check_fault=check_fault):
                raise
            self.note('keyguard: verified 98 SE desktop after Run did not open; retrying Win+R once')
            q.send_chord(self.qmp, 'meta_l-r', self.layout)
            keyguard.require(self.qmp, scratch, 'Run', what, wait=15, log=self.note, identify=identify)
        q.send_text(self.qmp, text, self.layout)
        time.sleep(1)
        keyguard.require(self.qmp, scratch, 'Run', 'Enter in the Run box (%r)' % text,
                         wait=5, log=self.note, identify=identify)
        q.send_chord(self.qmp, 'ret')

    def signing_ignore(self):
        """XP and 2000: the unsigned-driver policy set to Ignore, as the
        system default, through System Properties, Hardware, Driver Signing
        (2000's dialog has the same tab order and keys; the
        keys of xHCI98's xp-signing-ignore step, scripts/vm-matrix/lib/
        leghost.ps1 at 3.6.0.0: a policy value written by a script is not
        honoured). Without it every unsigned install raises a question
        that opens without the focus."""
        scratch = os.path.join(self.dir, 'keyguard.ppm')
        sp, dso = 'System Properties', 'Driver Signing Options'

        def need(title, what, wait=5):
            keyguard.require(self.qmp, scratch, title, 'driver signing: ' + what, wait=wait, log=self.note)
        self.run_box('sysdm.cpl')
        need(sp, 'Ctrl+Tab 1', wait=30)
        q.send_chord(self.qmp, 'ctrl-tab')
        time.sleep(2)
        need(sp, 'Ctrl+Tab 2')
        q.send_chord(self.qmp, 'ctrl-tab')
        time.sleep(3)
        self.shot('setup-sig-1')
        need(sp, 'Alt+S (Driver Signing)')
        q.send_chord(self.qmp, 'alt-s', self.layout)
        time.sleep(6)
        need(dso, 'Alt+I (Ignore)', wait=10)
        q.send_chord(self.qmp, 'alt-i', self.layout)
        time.sleep(2)
        self.shot('setup-sig-2')
        need(dso, 'Enter (OK)')
        q.send_chord(self.qmp, 'ret')
        time.sleep(3)
        need(sp, 'Enter (OK)', wait=10)
        q.send_chord(self.qmp, 'ret')
        time.sleep(3)
        self.shot('setup-sig-3')
        self.note('setup: driver signing set to Ignore through System Properties (screens setup-sig-1 to 3)')

    def setup_boot(self, observe_stop=False):
        """The helper onto the disk: typed into Start, Run (Vista and 7:
        into the Start menu's search, elevated), then a shut down."""
        proc = self.start('setup')
        serial = os.path.join(self.dir, 'serial-setup.log')
        scratch = os.path.join(self.dir, 'g.ppm')

        def check_stop():
            if observe_stop and proc.poll() is None and self.xp_stop(None, scratch, proc, phase='setup'):
                raise RuntimeError('XP stop page during setup')

        try:
            fam = self.p['family']
            if fam == '9x':
                # The Add New Hardware wizard for the controller, which has
                # no driver yet, comes at every start: escaped.
                w = Watcher(self.qmp, self.layout, '9x', self.shots, self.note)
                w.prefix = 'setup-'
                t = time.time()
                while time.time() - t < 300:
                    time.sleep(10)
                    if time.time() - t > 40 and w.escape98():
                        continue
                    if time.time() - t > 120 and q.settled(self.qmp, os.path.join(self.dir, 'g.ppm')):
                        break
            else:
                self.wait_desktop(proc, 120 if self.p.get('watch') != 'nt6' else 240, 900)
                check_stop()
                w = Watcher(self.qmp, self.layout, 'xp', self.shots, self.note)
                w.prefix = 'setup-'
                self.note('setup: ' + w.cancel_fnh())
            self.shot('setup-desktop')
            ok = False
            layouts = [self.layout] + [l for l in ('qwerty', 'dvorak') if l != self.layout]
            for lay in layouts:
                self.layout = lay
                for letter in ('D', 'E'):
                    script = 'E0SETUP.BAT' if fam == '9x' else 'E0SETUP.CMD'
                    start = len(q.serial_lines(serial, ''))
                    if self.p.get('elevated'):
                        self.elevated_box('%s:\\%s %s' % (letter, script, letter), self.p['elevated'])
                    else:
                        self.run_box('%s:\\%s %s' % (letter, script, letter))
                    t = time.time()
                    while time.time() - t < 90:
                        check_stop()
                        if any(l.startswith('E0 SETUP') for l in q.serial_lines(serial, '')[start:]):
                            break
                        time.sleep(3)
                    lines = q.serial_lines(serial, '')[start:]
                    if any(l.startswith('E0 SETUP OK') for l in lines):
                        if HELPER_RECEIPT not in lines:
                            raise RuntimeError('Guest E0HELP.EXE SHA-256 receipt differs or is missing')
                        self.result['steps']['guest_helper_sha256'] = HELPER_SHA256
                        ok = True
                        break
                    self.shot('setup-try-%s-%s' % (lay, letter))
                    if self.a.guest == 'xp':
                        keyguard.recover_xp_setup(self.qmp, os.path.join(self.dir, 'keyguard.ppm'), self.note)
                if ok:
                    break
            self.shot('setup-done')
            if not ok:
                raise RuntimeError('E0SETUP did not say OK on COM1')
            self.note('setup: helper SHA-256 verified (layout %s)' % self.layout)
            if self.p.get('signing_ignore'):
                self.signing_ignore()
            if fam == '9x':
                self.run_box('rundll32.exe shell32.dll,SHExitWindowsEx 5')
            elif self.p.get('host_poweroff'):
                self.run_box('cscript //nologo C:\\E0\\E0OFF.VBS')
            else:
                self.run_box('shutdown -s -f -t 0')
            if observe_stop:
                if self.shutdown(proc):
                    raise RuntimeError('XP stop page while setup shut down')
            elif not self.wait_off(proc):
                raise RuntimeError('the guest did not switch off after the set-up')
            self.note('setup: switched off')
        except keyguard.StopSeen as seen:
            if not observe_stop:
                raise
            self.xp_stop(None, scratch, proc, first=seen.screen, phase='setup')
            raise RuntimeError('XP stop page during setup') from None
        finally:
            try:
                if observe_stop:
                    self.last_look(None, scratch, proc, 'setup')
            finally:
                q.stop_qemu(proc, self.qmp)
