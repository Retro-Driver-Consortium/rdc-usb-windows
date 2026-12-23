"""Reading E0 on one guest: xHCI98's release installed on an overlay of an
installed Windows, and the controller, a USB keyboard, a USB mouse, a
Bulk-Only stick and a composite audio device read on a root port of
QEMU's qemu-xhci, then again after the controller is disabled, enabled,
removed and found again. See README.md.

  python run_e0.py --guest <profile> --base <image> --package <folder>
                   --work <folder> --e0cm <E0CM.EXE> [--qemu <exe>]

The base image is only ever read: the guest runs on a qcow2 overlay made
in the work folder. Everything the reading gives (the guest's serial log,
screens, the stick image and its read-back, the record) is written under
<work>/<profile>.

The method follows the release matrix from the xHCI98 3.6.0.0 snapshot
(scripts/vm-matrix/: make-start.ps1,
run-leg.ps1, lib/legvm.ps1, lib/leghost.ps1): a poller set up once from
Start, Run, one phase per cold start, the guest reporting on COM1, devices
plugged over QMP when the guest asks, a guest that cannot switch itself
off ended once its disk and screen are still, and XP's driver-signing
step. The code is written for this repository.
"""

import argparse
import faulthandler
import importlib.util
import json
import os
import random
import shutil
import subprocess
import sys
import threading
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import qemuguest as q          # noqa: E402
from rigcore import stalldump   # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))

# Installer rigs can already have the rdcu-nt screen reader loaded.
_screen_spec = importlib.util.spec_from_file_location('e0_screens', os.path.join(HERE, 'screens.py'))
screens = importlib.util.module_from_spec(_screen_spec)
_screen_spec.loader.exec_module(screens)
GUEST_DIR = os.path.join(HERE, 'guest')
HELPER_SETUP = ('E0SETUP.BAT', 'E0SETUP.CMD', 'E0SETUP.REG', 'E0SETNT.REG')
LEGACY_POLLER = ('E0POLL.BAT', 'E0POLL.CMD', 'E0RUN.VBS')
HELPER_SHA256 = '6997cc438f4a3b484c64a92d85576e2eb092344ba2adfc0d8d6da7a53bce873f'

# The guest settings, as xHCI98's launchers for these images set them
# (scripts/setup-qemu*.ps1 and their run scripts at xHCI98 3.6.0.0): the
# machine, processor, memory and display each base was installed under.
PROFILES = {
    # audio_driver='uac1': QEMU's usb-audio is plugged on 98 SE only with
    # the test set's uac1 (rdcuuac1.sys) staged for it. 98 SE's own
    # usbaudio.sys stops Windows at the first sound it plays on that device
    # (docs/issues/0019); a system sound at a key press then ends every
    # later check of the start (docs/issues/0032). With no uac1 given the
    # device is left unplugged, as usbaudio=False leaves it.
    '98se': dict(name='Windows 98 SE', family='9x', layout='qwerty', audio_driver='uac1',
                 hw=['-machine', 'pc', '-cpu', 'pentium3', '-m', '256'], vga='VGA'),
    'me': dict(name='Windows ME', family='9x', layout='qwerty',
               hw=['-machine', 'pc', '-cpu', 'pentium3', '-m', '256'], vga='VGA'),
    '2000': dict(name='Windows 2000', family='nt', layout='dvorak', watch='xp', signing_ignore=True,
                 hw=['-machine', 'pc,acpi=off', '-cpu', 'pentium3,-apic', '-m', '512',
                     '-rtc', 'base=localtime'], vga='cirrus-vga', host_poweroff=True),
    'xp': dict(name='Windows XP', family='nt', layout='dvorak', watch='xp', signing_ignore=True,
               hw=['-machine', 'pc', '-cpu', 'pentium3', '-smp', '2', '-accel', 'tcg,thread=multi',
                   '-m', '1024', '-rtc', 'base=localtime'], vga='VGA'),
    'vista': dict(name='Windows Vista', family='nt', layout='dvorak', watch='nt6', elevated='alt-c',
                  hw=['-machine', 'pc', '-cpu', 'qemu64', '-smp', '2', '-accel', 'tcg,thread=multi',
                      '-m', '2048', '-rtc', 'base=localtime'], vga='VGA'),
    '7': dict(name='Windows 7', family='nt', layout='dvorak', watch='nt6', elevated='alt-y',
              hw=['-machine', 'pc', '-cpu', 'qemu64', '-smp', '2', '-accel', 'tcg,thread=multi',
                  '-m', '2048', '-rtc', 'base=localtime'], vga='VGA'),
    # The i440FX base of Windows 10 x86 (its README: -machine pc, qemu64,
    # two processors, 3072 MB, an IDE disk, autologon).
    '10': dict(name='Windows 10', family='nt', layout='qwerty', watch='nt6', elevated='runbox',
               hw=['-machine', 'pc', '-cpu', 'qemu64', '-smp', '2', '-accel', 'tcg,thread=multi',
                   '-m', '3072', '-rtc', 'base=localtime'], vga='VGA'),
}

STALL_QUIET_S = 600
STALL_DUMP_LIMIT = 3

UAC1_FILES = ('rdcuuac1.inf', 'rdcuuac1.sys')


def uac1_folder(path):
    """The folder if it holds the test set's uac1 (its INF and image under
    the lower-case names the class build writes), else None."""
    if path and all(os.path.isfile(os.path.join(path, n)) for n in UAC1_FILES):
        return os.path.abspath(path)
    return None


def wav_sound(path):
    """What QEMU's wav back end kept of a start: (bytes after its 44-byte
    header, samples that are not 0). The header's sizes stay 0 when the
    guest switches the machine off, so the file's own length is read."""
    import array
    n = nz = 0
    try:
        with open(path, 'rb') as f:
            f.read(44)
            while True:
                b = f.read(1 << 20)
                if not b:
                    break
                n += len(b)
                s = array.array('h')
                s.frombytes(b[:len(b) // 2 * 2])
                nz += sum(1 for x in s if x)
    except OSError:
        return None
    return n, nz


# VNC uses +1, stress events use +2, and upgrade writer sampling uses +3.
CAPTURE_PORT_OFFSET = 4
PORT_SPAN = CAPTURE_PORT_OFFSET + 1
PORTS = {guest: 48720 + PORT_SPAN * slot
         for slot, guest in enumerate(('98se', 'me', '2000', 'xp', 'vista', '7', '10'))}


class Reading(object):
    answer_restart_2000 = False

    def __init__(self, a):
        self.a = a
        self.p = PROFILES[a.guest]
        self.layout = a.layout or self.p['layout']
        self.dir = os.path.join(os.path.abspath(a.work), a.guest)
        self.shots = os.path.join(self.dir, 'screens')
        self.qmp = a.port or PORTS[a.guest]
        self.vnc = self.qmp + 1 - 5900
        self.capture_port = self.qmp + CAPTURE_PORT_OFFSET
        self.qemu = a.qemu
        self.qimg = os.path.join(os.path.dirname(a.qemu), 'qemu-img.exe')
        if not os.path.exists(self.qimg):
            self.qimg = 'qemu-img'
        self.events = []
        self.boots = []
        self._stall_proc = None
        self._stall_dumps = 0
        self.tokens = {}
        self.gate_misses = []
        self.kbd_withheld = {}
        self.mouse = {}
        self.plugged = set()
        # The devices the guest asked for and the profile keeps unplugged.
        self.not_plugged = set()
        # The test set's uac1 (a folder holding rdcuuac1.inf and rdcuuac1.sys)
        # a profile with audio_driver 'uac1' stages for usb-audio.
        self.uac1 = self.find_uac1()
        self.quiet_done = False
        self.t0 = time.time()

    def find_uac1(self):
        return uac1_folder(getattr(self.a, 'uac1', None))

    def audio_left_out(self):
        """Why QEMU's usb-audio is not plugged on this profile, or None."""
        if not self.p.get('usbaudio', True):
            return ('its usbaudio.sys stops Windows at the first sound (docs/issues/0019, 0032)')
        if self.p.get('audio_driver') == 'uac1' and not self.uac1:
            return ('no test uac1 to stage for it (--uac1, or the package\'s USBDRV\\test\\uac1\\98-me), and its '
                    'usbaudio.sys stops Windows at the first sound (docs/issues/0019, 0032)')
        if self.p.get('audio_driver') == 'uac1' and self.guest_stage_failed():
            return ('the guest did not stage the test uac1 (its E0 CHECK audio-uac1-stage is not PASS), and its '
                    'usbaudio.sys stops Windows at the first sound (docs/issues/0019, 0032)')
        return None

    def guest_stage_failed(self):
        """True unless the guest has said, in some start, that staging the
        test uac1 left its INF where Windows looks (E0UAC1.BAT stages before
        the guest first asks for a device, and says nothing when it finds no
        uac1 on the medium): a device plugged without that word could be taken
        by usbaudio.sys."""
        said = [l for l in self.all_lines() if l.startswith('E0 CHECK audio-uac1-stage ')]
        return not any(l.startswith('E0 CHECK audio-uac1-stage PASS') for l in said)

    def stage_uac1(self, m):
        """The test set's uac1 onto the medium (UAC1\\), where the guest's
        E0UAC1.BAT reads it; only for a profile that binds usb-audio to it."""
        if self.p.get('audio_driver') != 'uac1' or not self.uac1:
            return
        d = os.path.join(m, 'UAC1')
        os.makedirs(d)
        for n in UAC1_FILES:
            shutil.copy(os.path.join(self.uac1, n), os.path.join(d, n))
        self.note('uac1 staged on the medium: %s' % ', '.join(
            '%s %s' % (n, q.sha256_file(os.path.join(d, n))[:16]) for n in UAC1_FILES))

    # ------------------------------------------------------------ record

    def note(self, text):
        line = '%7.0f s  %s' % (time.time() - self.t0, text)
        self.events.append(line)
        print('[%s] %s' % (self.a.guest, line), flush=True)
        with open(os.path.join(self.dir, 'host.log'), 'a') as f:
            f.write(line + '\n')

    # ------------------------------------------------------------ set-up

    require_helper = False

    def guest_helper(self):
        path = getattr(self.a, 'e0help', None)
        if not path:
            if self.require_helper:
                raise SystemExit('--e0help requires the pinned E0HELP.EXE')
            return None
        if not os.path.isfile(path) or q.sha256_file(path).lower() != HELPER_SHA256:
            raise SystemExit('%s must be the pinned E0HELP.EXE (SHA-256 %s)' % (path, HELPER_SHA256))
        return path

    def stage_guest(self, medium, helper, *, matrix=False):
        for f in os.listdir(GUEST_DIR):
            name = f.upper()
            if not name.endswith(('.BAT', '.CMD', '.VBS', '.REG')):
                continue
            if matrix and name.startswith('E0LEG'):
                continue
            if helper and name in HELPER_SETUP + LEGACY_POLLER:
                continue
            shutil.copy(os.path.join(GUEST_DIR, f), medium)
        if helper:
            for f in HELPER_SETUP:
                shutil.copy(os.path.join(GUEST_DIR, 'rig2', f), medium)
            staged = os.path.join(medium, 'E0HELP.EXE')
            shutil.copyfile(helper, staged)
            self.e0help_sha256 = q.sha256_file(staged)
            if self.e0help_sha256 != HELPER_SHA256:
                raise SystemExit('%s must be the pinned E0HELP.EXE (SHA-256 %s)' %
                                 (staged, HELPER_SHA256))

    def prepare(self):
        if os.path.exists(self.dir):
            raise SystemExit('%s exists already: a reading starts from a new folder' % self.dir)
        helper = self.guest_helper()
        os.makedirs(self.shots)
        fmt = q.image_format(self.qimg, self.a.base)
        self.disk = os.path.join(self.dir, 'disk.qcow2')
        q.new_overlay(self.qimg, self.a.base, fmt, self.disk)
        self.note('overlay %s over %s (%s)' % (self.disk, os.path.basename(self.a.base), fmt))
        # The medium: the guest scripts, E0CM.EXE, the package and the data.
        m = os.path.join(self.dir, 'medium')
        os.makedirs(os.path.join(m, 'E0DATA'))
        self.stage_guest(m, helper)
        shutil.copy(self.a.e0cm, os.path.join(m, 'E0CM.EXE'))
        shutil.copytree(self.a.package, os.path.join(m, 'PKG'))
        self.stage_uac1(m)
        rnd = random.Random()
        with open(os.path.join(m, 'E0DATA', 'RAND.BIN'), 'wb') as f:
            f.write(bytes(rnd.getrandbits(8) for _ in range(1 << 20)))
        stick_src = os.path.join(self.dir, 'stick-src')
        os.makedirs(stick_src)
        with open(os.path.join(stick_src, 'TESTDATA.BIN'), 'wb') as f:
            f.write(bytes(rnd.getrandbits(8) for _ in range(1 << 20)))
        shutil.copy(os.path.join(stick_src, 'TESTDATA.BIN'), os.path.join(m, 'E0DATA'))
        self.medium = m
        self.stick = os.path.join(self.dir, 'stick.qcow2')
        q.make_fat_image(self.qimg, stick_src, self.stick)
        self.note('medium %s; stick %s (FAT16, TESTDATA.BIN)' % (m, self.stick))

    def audiodev(self, tag):
        """usb-audio's back end: none, except where it is bound to the test
        uac1, where what reaches it is kept (the start's audio-<tag>.wav,
        QEMU's own format for the device) as evidence that a sound played
        and Windows went on."""
        if self.p.get('audio_driver') == 'uac1' and self.uac1:
            return ('wav,id=e0snd,path=%s,out.frequency=48000,out.channels=2,out.format=s16'
                    % os.path.join(self.dir, 'audio-%s.wav' % tag))
        return 'none,id=e0snd'

    def qemu_args(self, tag):
        vga = self.p['vga']
        a = list(self.p['hw'])
        a += ['-name', 'e0-' + self.a.guest, '-nic', 'none',
              '-vga', 'none', '-device', '%s,id=e0vga,addr=0x2' % vga,
              '-display', 'none', '-vnc', '127.0.0.1:%d' % self.vnc,
              '-qmp', 'tcp:127.0.0.1:%d,server=on,wait=off' % self.qmp,
              '-qmp', 'tcp:127.0.0.1:%d,server=on,wait=off' % self.capture_port,
              '-monitor', 'none', '-parallel', 'none',
              '-serial', 'file:' + os.path.join(self.dir, 'serial-%s.log' % tag),
              '-chardev', 'file,id=dbg,path=' + os.path.join(self.dir, 'debugcon-%s.log' % tag),
              '-device', 'isa-debugcon,iobase=0xe9,chardev=dbg',
              '-action', 'reboot=shutdown',
              '-audiodev', self.audiodev(tag),
              '-drive', 'if=none,id=hd0,format=qcow2,file=' + self.disk,
              '-device', 'ide-hd,drive=hd0,bus=ide.0,unit=0',
              '-drive', 'if=none,id=md0,format=raw,snapshot=on,file=fat:16:' + self.medium,
              '-device', 'ide-hd,drive=md0,bus=ide.0,unit=1',
              '-device', 'qemu-xhci,id=xh,p2=4,p3=0',
              '-boot', 'order=c']
        return a

    # ------------------------------------------------------------ boots

    def start(self, tag):
        for port in (self.qmp, self.vnc + 5900, self.capture_port):
            if not q.port_free(port):
                raise RuntimeError('port %d is in use' % port)
        self.plugged = set()
        p = q.start_qemu(self.qemu, self.qemu_args(tag), self.dir, tag, self.qmp,
                          guest=self.a.guest)
        self.note('boot %s started, pid %d' % (tag, p.pid))
        self.boots.append(tag)
        self._stall_proc = p
        self._stall_dumps = 0
        return p

    def shot(self, name, **kwargs):
        return q.shot(self.qmp, os.path.join(self.shots, name + '.png'),
                      os.path.join(self.dir, 'g.ppm'), **kwargs)

    def wait_desktop(self, proc, minimum, maximum):
        t = time.time()
        while time.time() - t < minimum:
            if proc.poll() is not None:
                return False
            time.sleep(3)
        while time.time() - t < maximum:
            if proc.poll() is not None:
                return False
            if q.settled(self.qmp, os.path.join(self.dir, 'g.ppm'), 8):
                return True
        return True

    def setup_watcher(self):
        watch_class = self.setup_watch_class or screens.ModalWatcher
        watcher = watch_class(self.qmp, self.layout, 'nt6', self.shots, self.note)
        watcher.prefix = 'setup-input-'
        watcher.n = getattr(self, 'setup_shots', 0)
        return watcher

    # Vista's Start menu has the Windows Defender balloon over its search field now and then (it comes
    # back every minute or so and fades after some seconds): those two kinds look again a few times.
    BALLOON_KINDS = ('start-search-vista', 'start-search-vista64')

    def window_input(self, watcher, kind, key, *, text=False, console=False):
        screen = watcher.capture()
        for _ in range(6 if kind in self.BALLOON_KINDS else 0):
            if screens.input_match(screen, kind):
                break
            time.sleep(4)
            screen = watcher.capture()
        if not screens.input_match(screen, kind):
            if (kind == 'run' and self.a.guest == '2000'
                    and screens.run_desktop_match(screen, 'desktop-2000', console=console)):
                self.note('Run input withheld: Windows 2000 desktop still visible after Win+R')
                watcher.keep(screen, 'run-not-open')
                return False
            watcher.unrecognised(screen)
            if ((kind in screens.SHELL_MENU_BOXES or kind == 'desktop-vista64')
                    and screens.load_captured_template(kind) is None):
                self.note('missing or invalid screen template: ' + kind)
            return False
        self.send_input(key, text=text, console=console)
        return True

    def send_input(self, key, *, text=False, console=False):
        self.sent_inputs = getattr(self, 'sent_inputs', 0) + 1
        if console:
            send = q.console_text if text else q.console_chord
            send(self.qmp, 'e0vga', key, self.layout)
        else:
            send = q.send_text if text else q.send_chord
            send(self.qmp, key, self.layout)

    def setup_input(self, watcher, kind, key, *, text=False):
        sent = self.window_input(watcher, kind, key, text=text)
        self.setup_shots = watcher.n
        return sent

    def dismiss_shell(self, screen, kind, *, console=False):
        if not screens.input_match(screen, kind):
            return False
        self.send_input('esc', console=console)
        self.note('dismissed stale ' + kind)
        return True

    SETUP_2000_MEDIA_PROMPT = 'corepin-2000-d-not-accessible'
    SETUP_2000_MEDIA_LIMIT = 3
    setup_2000_media_dismissals = 0

    @classmethod
    def setup_2000_media_error(cls, screen):
        return (screens.fixed_match(screen, cls.SETUP_2000_MEDIA_PROMPT)
                or screens.input_match(screen, 'w2k-run-media-error'))

    def dismiss_2000_media_errors(self, watcher, screen):
        while (self.setup_2000_media_dismissals < self.SETUP_2000_MEDIA_LIMIT
               and self.setup_2000_media_error(screen)):
            name = watcher.keep(screen, 'setup-media-dismissed')
            self.send_input('ret')
            self.setup_2000_media_dismissals += 1
            self.note('setup: dismissed Windows 2000 drive error (%s)' % name)
            time.sleep(3)
            screen = watcher.capture()
        return screen

    RESTART_2000_PROMPT = 'corepin-2000-restart'
    SETUP_2000_VVFAT_RESTART = 'corepin-2000-vvfat-restart'
    RESTART_2000_LIMIT = 3
    restart_2000_dismissals = 0

    def answer_2000_restart(self, watcher, prompt):
        if self.restart_2000_dismissals >= self.RESTART_2000_LIMIT:
            return False
        screen = watcher.capture()
        if not screens.fixed_match(screen, prompt):
            watcher.unrecognised(screen)
            self.note('Windows 2000 restart prompt changed before confirmation')
            return False
        name = watcher.keep(screen, 'restart-deferred')
        self.send_input('alt-n')
        watcher.unmatched = None
        self.restart_2000_dismissals += 1
        self.note('deferred Windows 2000 restart (%s)' % name)
        return True

    def defer_2000_restart(self, watcher, screen, ready, *, setup=False):
        vvfat = setup and screens.fixed_match(screen, self.SETUP_2000_VVFAT_RESTART)
        prompt = self.SETUP_2000_VVFAT_RESTART if vvfat else self.RESTART_2000_PROMPT
        if (self.restart_2000_dismissals >= self.RESTART_2000_LIMIT
                or not screens.fixed_match(screen, prompt)):
            return screen
        if not self.answer_2000_restart(watcher, prompt):
            self.note('Win+R withheld: Windows 2000 restart prompt was not confirmed')
            return None
        screen, _ = screens.settled_desktop(watcher.capture, ready, tries=3, pause=2, sleep=time.sleep)
        if vvfat:
            close_explorer = screens.fixed_match(screen, 'corepin-2000-explorer-1024')
        else:
            close_explorer = (screen is not None and not ready(screen)
                              and screens.window_match(screen, 'w2k-explorer-d') is not None)
        if close_explorer:
            name = watcher.keep(screen, 'explorer-closed')
            self.send_input('alt-f4')
            self.note('closed the D: folder window (%s)' % name)
            if vvfat:
                # The setup variant also accepts Explorer, so require the desktop after closing it.
                def ready(shot):
                    return (screens.run_desktop_match(shot, 'desktop-2000')
                            or self.setup_2000_media_error(shot))
            screen, matched = screens.settled_desktop(watcher.capture, ready, tries=3, pause=2, sleep=time.sleep)
            if vvfat and not matched:
                watcher.unrecognised(screen)
                self.gate_miss(watcher, screen, 'desktop-2000')
                self.note('Win+R withheld: no matching desktop-2000 template after closing D:')
                return None
        return screen

    def open_run(self, watcher, *, console=False, setup=False):
        kind = screens.desktop_kind(self.a.guest)
        setup = setup and not console

        def ready(screen):
            return (screens.run_desktop_match(screen, kind, console=console)
                    or (setup and screens.setup_run_variant(screen, kind)))

        screen = watcher.capture()
        if not console and kind == 'desktop-2000':
            if setup:
                screen = self.dismiss_2000_media_errors(watcher, screen)
            if screen is not None:
                screen = self.defer_2000_restart(watcher, screen, ready, setup=setup)
                if screen is None:
                    return False
            if setup:
                screen = self.dismiss_2000_media_errors(watcher, screen)
        if screen is not None and self.dismiss_shell(screen, 'run', console=console):
            time.sleep(1)
            screen = watcher.capture()
        if screen is None:
            self.note('Win+R withheld: screen capture unavailable')
            return False
        for _ in range(3):
            # Vista's Activate Windows page or restart box in front: closed by the watcher's handler, then
            # the screen is read again before any key goes out.
            if (console or ready(screen)
                    or not hasattr(watcher, 'nt6_modal') or not watcher.nt6_modal(screen)):
                break
            time.sleep(2)
            screen = watcher.capture()
            if screen is None:
                self.note('Win+R withheld: screen capture unavailable')
                return False
        if not ready(screen):
            watcher.unrecognised(screen)
            self.gate_miss(watcher, screen, kind)
            reason = 'no matching ' + kind + ' template'
            if kind == 'desktop-vista64' and screens.load_captured_template(kind) is None:
                reason += ' (missing or invalid PNG)'
            self.note('Win+R withheld: ' + reason)
            return False
        if setup and not screens.run_desktop_match(screen, kind, console=console):
            balloon = screens.SETUP_BALLOONS.get(kind)
            tag = 'setup-balloon' if balloon and screens.fixed_match(screen, balloon) else 'setup-variant'
            self.note('Win+R over a setup-only screen: %s (%s)' % (tag, watcher.keep(screen, tag)))
        self.send_input('meta_l-r', console=console)
        return True

    def gate_miss(self, watcher, screen, kind):
        """A desktop that did not match: the screen and a mask of the pixels
        that differ (red) kept beside the shots, and what they say recorded in
        the result ("gate_misses"), so a withheld input can be read."""
        try:
            ok, count, box, mask, _ = screens.tolerant_diff(screen, kind)
            names = [watcher.keep(screen, 'desktop-mismatch')]
            if mask is not None:
                names.append(watcher.keep(mask, 'desktop-diff'))
            self.__dict__.setdefault('gate_misses', []).append({'kind': kind, 'differing_pixels': count if ok else None,
                                     'box': box, 'files': names})
            self.note('desktop gate: %s differs in %s pixels, box %s (%s)' % (
                kind, count if ok else '-', box, ', '.join(names)))
        except Exception as e:
            self.note('desktop gate: mismatch not kept (%s)' % e)

    def open_shell_menu(self, watcher, desktop, menu, shortcut):
        screen = watcher.capture()
        if self.dismiss_shell(screen, menu):
            time.sleep(1)
            screen = watcher.capture()
        matched = screens.fixed_match(screen, desktop)
        if not matched and desktop in ('desktop-vista', 'desktop-81'):
            # Vista and 8.1 show a busy ring by the pointer after a dialog is closed, and balloons, for some
            # seconds on a slow emulated CPU: look a few more times for the desktop before refusing.
            screen, matched = screens.settled_desktop(
                watcher.capture, lambda shot: screens.fixed_match(shot, desktop), tries=6, pause=4,
                sleep=time.sleep)
        if matched:
            self.send_input(shortcut)
        else:
            watcher.unrecognised(screen)
            if desktop == 'desktop-vista64' and screens.load_captured_template(desktop) is None:
                self.note('missing or invalid screen template: ' + desktop)
        self.setup_shots = watcher.n
        return matched

    def open_setup_run(self, watcher):
        opened = self.open_run(watcher, setup=True)
        self.setup_shots = watcher.n
        return opened

    def answer_consent(self, consent, key):
        kind = {'alt-c': 'vista', 'alt-y': '7',
                'runbox': '10', 'winx': 'winx'}[consent]
        return self.setup_input(self.setup_watcher(), 'consent-' + kind, key)

    def type_run(self, watcher, text, *, console=False):
        # Win+R can return to an earlier Run box after interrupted typing.
        # Home and Shift+End also select the path in the classic edit field.
        for key in ('home', 'shift-end'):
            if not self.window_input(watcher, 'run', key, console=console):
                return False
            time.sleep(0.15)
        return all(self.window_input(watcher, 'run', char, text=True, console=console)
                   for char in text)

    def run_box(self, text):
        watcher = self.setup_watcher()
        if not self.open_setup_run(watcher):
            return False
        time.sleep(5)
        if not self.type_run(watcher, text):
            self.setup_shots = watcher.n
            return False
        return self.setup_input(watcher, 'run', 'ret')

    def submit_elevated_run(self, text):
        watcher = self.setup_watcher()
        if not self.type_run(watcher, 'cmd /c ' + text):
            self.setup_shots = watcher.n
            return False
        return self.setup_input(watcher, 'run', 'ctrl-shift-ret')

    def submit_admin_console(self, text):
        watcher = self.setup_watcher()
        for char in text:
            if not self.window_input(watcher, 'admin-console', char, text=True):
                self.setup_shots = watcher.n
                return False
        return self.setup_input(watcher, 'admin-console', 'ret')

    def submit_kbd_run(self, text, check, attempt):
        if not self.type_run(self.watcher, text, console=True):
            return False
        self.shot('%s-typed-%d' % (check, attempt))
        return self.window_input(self.watcher, 'run', 'ret', console=True)

    def elevated_box(self, text, consent):
        if consent == 'winx':
            if self.a.guest != '8164':
                self.note('Win+X setup unsupported on ' + self.a.guest)
                return False
            menu = screens.SHELL_MENU_TEMPLATES[self.a.guest]
            desktop = screens.desktop_kind(self.a.guest)
            # Windows 8.1: Ctrl+Shift+Enter in Run started the line at the
            # user's own integrity, so the elevated console is asked for in
            # the Win+X menu (A: Command Prompt (Admin)), the consent answered
            # (Alt+Y), the line typed into that console and the console left
            # (up to three attempts, until the set-up speaks on COM1).
            serial = os.path.join(self.dir, 'serial-setup.log')
            for attempt in range(3):
                time.sleep(60 if attempt == 0 else 10)
                watcher = self.setup_watcher()
                if not self.open_shell_menu(watcher, desktop, menu, 'meta_l-x'):
                    return False
                time.sleep(5)
                if not self.setup_input(watcher, menu, 'a'):
                    return False
                time.sleep(15)
                self.shot('setup-consent-%d' % attempt)
                if self.answer_consent(consent, 'alt-y') is False:
                    continue
                time.sleep(20)
                typed = self.submit_admin_console(text)
                if not typed:
                    # A look at the console may have been withheld after the line was sent: give the
                    # set-up a little time to speak before another attempt is made over the open console.
                    for _ in range(6):
                        if any(l.startswith('E0 SETUP') for l in q.serial_lines(serial)):
                            break
                        time.sleep(5)
                    if not any(l.startswith('E0 SETUP') for l in q.serial_lines(serial)):
                        continue
                t = time.time()
                while time.time() - t < 60:
                    time.sleep(5)
                    if any(l.startswith('E0 SETUP') for l in q.serial_lines(serial)):
                        time.sleep(2)
                        # The console is left with `exit`; a look that does not match is tried again.
                        for _ in range(3):
                            if self.submit_admin_console('exit'):
                                break
                            # part of the word may be on the line: Escape clears it before the next try
                            q.send_chord(self.qmp, 'esc', self.layout)
                            time.sleep(5)
                        return True
                self.shot('setup-console-%d' % attempt)
            return False
        if consent == 'runbox':
            # Windows 10: the line typed into Run as cmd /c and taken with
            # Ctrl+Shift+Enter; the consent answered (Alt+Y) every 15 s until
            # the set-up speaks on COM1, up to three attempts (as
            # rdcu-nt/run_rdcu.py does).
            serial = os.path.join(self.dir, 'serial-setup.log')
            for attempt in range(3):
                time.sleep(60 if attempt == 0 else 10)
                if not self.open_setup_run(self.setup_watcher()):
                    continue
                time.sleep(15)
                if not self.submit_elevated_run(text):
                    continue
                t = time.time()
                while time.time() - t < 150:
                    time.sleep(15)
                    if any(l.startswith('E0 SETUP') for l in q.serial_lines(serial)):
                        return True
                    self.shot('setup-consent-%d' % attempt)
                    self.answer_consent(consent, 'alt-y')
            return False
        if consent == 'alt-c':
            platform = self.a.guest
            if platform not in ('vista', 'vista64'):
                self.note('Vista Start-search setup unsupported on ' + platform)
                return False
            kind = screens.SHELL_MENU_TEMPLATES[platform]
        else:
            platform, kind = '7', 'start-search-7'
        watcher = self.setup_watcher()
        if not self.open_shell_menu(watcher, screens.desktop_kind(platform), kind, 'meta_l'):
            return False
        time.sleep(5)
        for char in text:
            if not self.setup_input(watcher, kind, char, text=True):
                return False
        time.sleep(3)
        if not self.setup_input(watcher, kind, 'ctrl-shift-ret'):
            return False
        time.sleep(10)
        self.shot('setup-consent')
        return self.answer_consent(consent, consent)

    def wait_off(self, proc, seconds=420):
        """Waits for the guest to switch off. A guest that cannot (2000
        under the Standard PC HAL stops at "It is now safe to turn off your
        computer") is ended once its screen and disk are still."""
        t = time.monotonic()
        cutoff = t + seconds
        last = None
        quiet = 0
        # Keep the nominal sample labels, but leave time for evidence when a
        # stress shutdown limit falls on or just after a sample.
        regs_at = []
        if self.p.get('family') == '9x':
            for at, reserve in ((60, stalldump.CAPTURE_SECONDS), (300, 12)):
                if at <= seconds:
                    regs_at.append((min(at, seconds - reserve), at))
        while time.monotonic() < cutoff:
            if proc.poll() is not None:
                return True
            wake = min(cutoff, time.monotonic() + 5)
            if regs_at:
                wake = min(wake, t + regs_at[0][0])
            time.sleep(max(0, wake - time.monotonic()))
            if proc.poll() is not None:
                return True
            if time.monotonic() >= cutoff:
                break
            if regs_at and time.monotonic() >= t + regs_at[0][0]:
                self.poweroff_regs(regs_at.pop(0)[1], deadline=cutoff)
            if self.p.get('host_poweroff') and time.monotonic() - t > 45:
                try:
                    w = [d['stats']['wr_operations'] for d in q.qmp(
                         self.qmp, 'query-blockstats', transaction_timeout=stalldump.remaining(cutoff))
                         if d.get('device') == 'hd0' or d.get('qdev', '').endswith('hd0')][0]
                except Exception:
                    w = None
                if w is not None and w == last and q.settled(
                        self.qmp, os.path.join(self.dir, 'g.ppm'), 5, deadline=cutoff):
                    quiet += 1
                else:
                    quiet = 0
                last = w
                if quiet >= 4:
                    self.shot('poweroff-%d' % len(self.boots), deadline=cutoff)
                    try:
                        q.qmp(self.qmp, 'quit', allow_error=True,
                              transaction_timeout=stalldump.remaining(cutoff))
                    except stalldump.MONITOR_ERRORS:
                        pass
                    try:
                        proc.wait(timeout=stalldump.remaining(cutoff))
                    except (TimeoutError, subprocess.TimeoutExpired):
                        return proc.poll() is not None
                    self.note('guest still after its shut down: QEMU ended by the host')
                    return True
        return proc.poll() is not None

    def exited_after_poweroff(self, proc, deadline=None):
        """Check for a clean guest-requested exit after losing QMP."""
        # The monitor can close before QEMU finishes flushing its files.
        seconds = 30
        if deadline is not None:
            seconds = min(seconds, max(0, deadline - time.monotonic()))
        try:
            return proc.wait(timeout=seconds) == 0 and 'E0 POWEROFF' in q.serial_lines(self.serial)
        except subprocess.TimeoutExpired:
            return False

    def stall_dump(self, tag, registers=None, *, deadline=None):
        """Attempt up to three numbered monitor dumps per live boot."""
        if deadline is None:
            deadline = time.monotonic() + stalldump.CAPTURE_SECONDS
        number = self.reserve_stall_dump()
        if number is not None:
            self.capture_stall_dump(tag, number, registers, deadline=deadline)

    def reserve_stall_dump(self):
        if (self._stall_dumps < STALL_DUMP_LIMIT and self._stall_proc is not None
                and self._stall_proc.poll() is None):
            self._stall_dumps += 1
            return self._stall_dumps
        return None

    def capture_stall_dump(self, tag, number, registers=None, *, deadline, proc=None, stop=None):
        port = getattr(self, 'capture_port', None)
        if port is None:
            self.note('%s: stall dump skipped: no separate monitor' % tag)
            return
        errors = stalldump.MONITOR_ERRORS

        def capture(read_registers, **monitor):
            raw = registers
            if registers is None:
                raw = read_registers(port, 'info registers',
                                     transaction_timeout=stalldump.remaining(deadline))
            name = '%s-stall-regs-%d.txt' % (tag, number)
            with open(os.path.join(self.dir, name), 'w', encoding='ascii', errors='backslashreplace') as f:
                f.write(raw)
            stalldump.dump_code(port, self.dir, tag, raw, deadline=deadline, number=number, **monitor)
            self.note('%s: stall dump captured (%s, %s-code-%d.txt)' % (tag, name, tag, number))

        try:
            if proc is None:
                capture(q.hmp)
            elif not stop.is_set():
                with q.qmp_session(port, deadline=min(deadline, time.monotonic() + 5),
                                   proc=proc) as execute:
                    def command(_port, name, args, **kwargs):
                        if stop.is_set():
                            raise TimeoutError('boot capture stopped')
                        return execute(name, args, deadline=min(deadline, time.monotonic() + 5))

                    def hmp(port, line, **kwargs):
                        return command(port, 'human-monitor-command', {'command-line': line})

                    capture(hmp, hmp=hmp, qmp=command)
        except errors as e:
            try:
                self.note('%s: stall dump failed: %s' % (tag, e))
            except errors:
                pass

    def poweroff_regs(self, after, *, deadline=None):
        """Three readings of the processor's registers, 2 s apart, kept in
        poweroff-regs-<boot>-<after>.txt, with one line each in host.log."""
        limit = time.monotonic() + stalldump.CAPTURE_SECONDS
        deadline = limit if deadline is None else min(limit, deadline)
        tag = self.boots[-1] if self.boots else 'x'
        path = os.path.join(self.dir, 'poweroff-regs-%s-%d.txt' % (tag, after))
        lines = []
        registers = None
        try:
            self.shot('poweroff-regs-%s-%d' % (tag, after),
                      deadline=min(deadline, time.monotonic() + 3))
        except (OSError, q.QmpError, ValueError) as e:
            self.note('poweroff screen not read: %s' % e)
        try:
            with open(path, 'w') as f:
                for i in range(3):
                    if i:
                        time.sleep(min(2, stalldump.remaining(deadline)))
                    text = q.hmp(self.capture_port, 'info registers',
                                 transaction_timeout=min(1, stalldump.remaining(deadline)))
                    if i == 0:
                        registers = text
                    f.write('--- reading %d\n%s\n' % (i + 1, text))
                    lines.append(q.cpu_summary(text))
        except (OSError, q.QmpError, ValueError) as e:
            lines.append('registers not read: %s' % e)
        if after == 60:
            self.stall_dump(tag, registers, deadline=deadline)
        self.note('%s: shutdown register sample (nominal %d s): %s' % (tag, after, ' / '.join(lines)))

    def open_signing_properties(self):
        return self.run_box('sysdm.cpl')

    def signing_key(self, window, key):
        q.send_chord(self.qmp, key, self.layout)

    def signing_ignore(self):
        """XP and 2000: the unsigned-driver policy set to Ignore, as the
        system default, through System Properties, Hardware, Driver Signing
        (2000's dialog has the same tab order and keys; the
        keys of xHCI98's xp-signing-ignore step, scripts/vm-matrix/lib/
        leghost.ps1 at 3.6.0.0: a policy value written by a script is not
        honoured). Without it every unsigned install raises a question
        that opens without the focus."""
        if self.open_signing_properties() is False:
            raise RuntimeError('setup: could not open System Properties through Run')
        time.sleep(15)
        self.signing_key('properties', 'ctrl-tab')
        time.sleep(2)
        self.signing_key('properties', 'ctrl-tab')
        time.sleep(3)
        self.shot('setup-sig-1')
        self.signing_key('properties', 'alt-s')
        time.sleep(6)
        self.signing_key('signing', 'alt-i')
        time.sleep(2)
        self.shot('setup-sig-2')
        self.signing_key('signing', 'ret')
        time.sleep(3)
        self.signing_key('properties', 'ret')
        time.sleep(3)
        self.shot('setup-sig-3')
        self.note('setup: driver signing set to Ignore through System Properties (screens setup-sig-1 to 3)')

    setup_watch_class = None

    def clear_error_box(self, fam):
        """Close a wrong-drive error before retrying setup on the other NT profiles."""
        if fam == '9x' or self.a.guest == '2000':
            # Windows 2000 handles captured errors and stale Run at the next Run gate.
            return
        try:
            q.send_chord(self.qmp, 'esc', self.layout)
            time.sleep(2)
        except Exception as e:
            self.note('setup: Escape between attempts not sent (%s)' % e)

    def setup_boot(self):
        """The poller onto the disk: typed into Start, Run (Vista and 7:
        into the Start menu's search, elevated), then a shut down."""
        self.setup_2000_media_dismissals = 0
        self.restart_2000_dismissals = 0
        proc = self.start('setup')
        serial = os.path.join(self.dir, 'serial-setup.log')
        try:
            fam = self.p['family']
            kind = screens.desktop_kind(self.a.guest)
            watch_class = self.setup_watch_class or screens.Watcher
            if fam == '9x':
                # The Add New Hardware wizard for the controller, which has
                # no driver yet, comes at every start: escaped.
                w = watch_class(self.qmp, self.layout, '9x', self.shots, self.note)
                w.prefix = 'setup-'
                self.track_usbd(w)
                t = time.time()
                while time.time() - t < 300:
                    time.sleep(10)
                    if time.time() - t > 40 and w.escape98():
                        continue
                    if time.time() - t > 120 and q.settled(self.qmp, os.path.join(self.dir, 'g.ppm')):
                        break
                if kind == 'desktop-98se':
                    screens.settled_desktop(w.capture, lambda shot: screens.run_desktop_match(shot, kind),
                                            sleep=time.sleep)
            else:
                self.wait_desktop(proc, 120 if self.p.get('watch') != 'nt6' else 240, 900)
                w = watch_class(self.qmp, self.layout, 'xp', self.shots, self.note)
                w.prefix = 'setup-'
                self.note('setup: ' + w.cancel_fnh())
                # Give notification balloons time to clear before the first command. A known Windows 2000
                # prompt needs a key at the Run gate, so there is no benefit in waiting for it to clear.
                screens.settled_desktop(w.capture, lambda shot: (
                    screens.run_desktop_match(shot, kind)
                    or screens.setup_run_variant(shot, kind, allow_balloon=False)
                    or (kind == 'desktop-2000' and (
                        self.setup_2000_media_error(shot) or any(screens.fixed_match(shot, prompt) for prompt in
                            (self.RESTART_2000_PROMPT, self.SETUP_2000_VVFAT_RESTART))))),
                    sleep=time.sleep)
            self.shot('setup-desktop')
            ok = False
            layouts = [self.layout] + [l for l in ('qwerty', 'dvorak') if l != self.layout]
            for lay in layouts:
                self.layout = lay
                for letter in self.p.get('letters', ('D', 'E')):
                    said = sum(l.startswith('E0 SETUP OK') for l in q.serial_lines(serial))
                    spoke = sum(l.startswith('E0 SETUP') for l in q.serial_lines(serial))
                    script = 'E0SETUP.BAT' if fam == '9x' else 'E0SETUP.CMD'
                    command = '%s:\\%s %s' % (letter, script, letter)
                    if self.p.get('elevated'):
                        sent = self.elevated_box(command, self.p['elevated'])
                    else:
                        sent = self.run_box(command)
                    if sent is False and sum(l.startswith('E0 SETUP OK') for l in q.serial_lines(serial)) > said:
                        # The command ran (the set-up spoke on COM1) though a later look at the console
                        # was withheld: the set-up is done.
                        self.note('setup: command ran on %s: (%s) though a later input was withheld' % (letter, lay))
                        ok = True
                        break
                    if sent is False:
                        self.note('setup: command withheld on %s: (%s)' % (letter, lay))
                        self.clear_error_box(fam)
                        continue
                    t = time.monotonic()
                    while time.monotonic() - t < 90:
                        # Only a line this attempt brought ends the wait: an earlier FAIL (or OK) already in
                        # the log is not its answer.
                        lines = q.serial_lines(serial)
                        if sum(l.startswith('E0 SETUP') for l in lines) > spoke:
                            break
                        time.sleep(3)
                    if any(l.startswith('E0 SETUP OK') for l in q.serial_lines(serial)):
                        ok = True
                        break
                    self.shot('setup-try-%s-%s' % (lay, letter))
                    self.clear_error_box(fam)
                if ok:
                    break
            self.shot('setup-done')
            if not ok:
                raise RuntimeError('E0SETUP did not say OK on COM1')
            self.note('setup: poller set up (layout %s)' % self.layout)
            if self.p.get('signing_ignore'):
                self.signing_ignore()
            if fam == '9x':
                command = 'rundll32.exe shell32.dll,SHExitWindowsEx 5'
            elif self.p.get('host_poweroff'):
                command = 'cscript //nologo C:\\E0\\E0OFF.VBS'
            else:
                command = 'shutdown -s -f -t 0'
            if fam != '9x' or kind == 'desktop-98se':
                # The window the poller's set-up ran in may still be closing on a slow emulated CPU:
                # look a few times for the desktop before the shut down command is typed.
                screens.settled_desktop(w.capture, lambda shot: (
                    screens.run_desktop_match(shot, kind) or screens.setup_run_variant(shot, kind)),
                    sleep=time.sleep)
            if self.run_box(command) is False:
                raise RuntimeError('shut down command withheld after the set-up')
            if not self.wait_off(proc):
                raise RuntimeError('the guest did not switch off after the set-up')
            self.note('setup: switched off')
        finally:
            q.stop_qemu(proc, self.qmp)
            stalldump.clear_pending(self.dir, 'setup')

    # ------------------------------------------------------------ devices

    def plug(self, what):
        if what in self.plugged:
            return
        if what == 'audio' and self.audio_left_out():
            self.not_plugged.add(what)
            self.note('%s not plugged on %s: %s' % (what, self.p['name'], self.audio_left_out()))
            return
        if what == 'kbd':
            args = {'driver': 'usb-kbd', 'id': 'e0kbd', 'bus': 'xh.0', 'port': '1', 'display': 'e0vga'}
        elif what == 'mouse':
            args = {'driver': 'usb-mouse', 'id': 'e0mouse', 'bus': 'xh.0', 'port': '2'}
        elif what == 'stick':
            # The node stays after an unplug (device_del does not remove
            # it), so a second plug uses it again.
            q.qmp(self.qmp, 'blockdev-add', {'node-name': 'e0stk', 'driver': 'qcow2',
                                             'file': {'driver': 'file', 'filename': self.stick}},
                  allow_error=True)
            args = {'driver': 'usb-storage', 'id': 'e0stick', 'bus': 'xh.0', 'port': '3',
                    'drive': 'e0stk', 'removable': True, 'serial': 'E0STICK0001'}
        elif what == 'audio':
            args = {'driver': 'usb-audio', 'id': 'e0audio', 'bus': 'xh.0', 'port': '4', 'audiodev': 'e0snd'}
        else:
            self.note('unknown device ' + what)
            return
        q.qmp(self.qmp, 'device_add', args)
        self.plugged.add(what)
        time.sleep(2)
        self.note('plugged %s: %s' % (what, q.hmp(self.qmp, 'info usb').strip().replace('\r\n', ' / ')))

    def unplug(self, what):
        ids = {'kbd': 'e0kbd', 'mouse': 'e0mouse', 'stick': 'e0stick', 'audio': 'e0audio'}
        q.qmp(self.qmp, 'device_del', {'id': ids[what]}, allow_error=True)
        t = time.time()
        while time.time() - t < 30 and ids[what] in q.hmp(self.qmp, 'info usb'):
            time.sleep(1)
        self.plugged.discard(what)
        self.note('unplugged %s: %s' % (what, q.hmp(self.qmp, 'info usb').strip().replace('\r\n', ' / ')))

    def type_kbd(self, check, letter):
        """A line typed into Start, Run through the USB keyboard alone: the
        keyboard is bound to the display (its 'display' property) and the
        keys are sent to that display's console, which reaches no other
        keyboard; send-key, used for every other key, reaches only the
        unbound PS/2 keyboard."""
        token = 'K%06d' % random.randrange(10 ** 6)
        self.tokens[check] = token
        script = 'E0KBD.BAT' if self.p['family'] == '9x' else 'E0KBD.CMD'
        if self.p['family'] == '9x':
            # 98 SE and ME install the keyboard through the Add New
            # Hardware wizard: the line is typed only once no dialog has
            # been on the screen for two looks in a row (at most 600 s),
            # the dialogs answered meanwhile as the leg's loop would.
            quiet = 0
            t = time.time()
            while quiet < 2 and time.time() - t < 600:
                time.sleep(8)
                try:
                    screen = q.grab(self.qmp, os.path.join(self.dir, 'g.ppm'))
                    self.watcher.check_fatal_exception(screen)
                    d = screens.dialog98(screen)
                except screens.GuestFault:
                    raise
                except Exception:
                    d = 'unknown'
                if d in ('wizard', 'copy-files', 'box'):
                    quiet = 0
                    self.watcher.look()
                else:
                    quiet += 1
        time.sleep(5)
        before = self.shot('%s-0' % check)
        if self.a.guest == '2000':
            # PS/2 handles the modal before the USB-only proof begins.
            self.defer_2000_restart(self.watcher, self.watcher.capture(),
                                    lambda shot: screens.run_desktop_match(shot, 'desktop-2000'))
        sent_any = False
        sent_before = getattr(self, 'sent_inputs', 0)
        for attempt in (1, 2):
            if not self.open_run(self.watcher, console=True):
                continue
            sent_any = True
            time.sleep(6)
            self.shot('%s-run-%d' % (check, attempt))
            command = '%s:\\%s %s' % (letter, script, token)
            if not self.submit_kbd_run(command, check, attempt):
                continue
            t = time.time()
            while time.time() - t < 60:
                if any(l == 'E0 KBD ' + token for l in q.serial_lines(self.serial)):
                    self.note('%s: token %s typed with the USB keyboard arrived (try %d)' % (check, token, attempt))
                    return
                time.sleep(3)
        if not sent_any and getattr(self, 'sent_inputs', 0) == sent_before:
            # The rig never pressed a key: no verdict on the keyboard (INCOMPLETE, rig).
            self.__dict__.setdefault('kbd_withheld', {})[check] = 'Win+R withheld on both tries (the screen was not the desktop template)'
            self.note('%s: input withheld by the rig, no key was sent (INCOMPLETE, not a keyboard failure)' % check)
            return
        self.note('%s: token %s not seen on COM1 after two tries' % (check, token))

    def move_mouse(self, check):
        """The USB mouse moved (input-send-event, relative motion: the
        guest's active pointer device takes it); QEMU's own list of mice
        says which one is active; the screen read before and after."""
        mice = q.hmp(self.qmp, 'info mice').strip()
        a = self.shot('%s-a' % check)
        # Each reading moves the other way from the one before, so the
        # pointer does not end up pressed into a corner of the screen.
        sign = -1 if len(self.mouse) % 2 else 1
        for _ in range(10):
            q.qmp(self.qmp, 'input-send-event', {'events': [
                {'type': 'rel', 'data': {'axis': 'x', 'value': 15 * sign}},
                {'type': 'rel', 'data': {'axis': 'y', 'value': 10 * sign}}]})
            time.sleep(0.15)
        time.sleep(2)
        b = self.shot('%s-b' % check)
        n, box = (q.screen_diff(a, b) if a and b else (-1, None))
        usb_active = any(l.strip().startswith('*') and 'HID Mouse' in l for l in mice.splitlines())
        self.mouse[check] = {'info_mice': mice, 'usb_mouse_active': usb_active, 'pixels_changed': n, 'box': box}
        self.note('%s: info mice [%s]; screen changed in %s pixels, box %s' % (
            check, mice.replace('\r\n', ' / '), n, box))

    # ------------------------------------------------------------ the leg

    def leg(self, make_watcher=None):
        fam = self.p['family']
        mode = '9x' if fam == '9x' else self.p['watch']
        # Eight starts; a reading that has more phases (the matrix's legs)
        # sets max_boots.
        for k in range(1, getattr(self, 'max_boots', 8) + 1):
            tag = 'b%d' % k
            self.serial = os.path.join(self.dir, 'serial-%s.log' % tag)
            self.restart_2000_dismissals = 0
            proc = self.start(tag)
            if make_watcher is not None:
                w = make_watcher(mode)
            else:
                w = screens.Watcher(self.qmp, self.layout, mode, self.shots, self.note)
            if self.a.guest == '2000' and self.answer_restart_2000:
                w.answer_windows_2000_restart = self.answer_2000_restart
            self.watcher = w
            w.prefix = tag + '-'
            if fam == '9x':
                # Asked for in turn when a copy asks for files: the
                # package's install folder, then Windows' own files.
                w.copy_dirs = self.copy_dirs_9x()
                self.track_usbd(w)
            seen = 0
            booted = phase2 = False
            w.watch_black = False
            t = time.monotonic()
            boot_cutoff = t + 1500
            leg_cutoff = t + 4 * 3600
            last_look = t - 9
            last_serial = None
            serial_stat = None
            exit_capture_deadline = None
            stop_capture = threading.Event()
            capture_worker = None
            try:
                while proc.poll() is None:
                    lines = q.serial_lines(self.serial)
                    if self._stall_dumps < STALL_DUMP_LIMIT:
                        try:
                            stat = os.stat(self.serial)
                            current = (stat.st_size, stat.st_mtime_ns)
                        except OSError:
                            current = None
                        if len(lines) > seen or current != serial_stat:
                            if booted:
                                last_serial = time.monotonic()
                            serial_stat = current
                    for l in lines[seen:]:
                        if not booted and l.startswith('E0 BOOT'):
                            last_serial = time.monotonic()
                            booted = True
                            w.watch_black = True
                        self.on_line(l, w)
                        if l.startswith('E0 PHASE 2'):
                            phase2 = True
                    seen = len(lines)
                    if 'E0 POWEROFF' in lines:
                        stop_capture.set()
                        self.wait_off(proc)
                        exit_capture_deadline = time.monotonic() + stalldump.CAPTURE_SECONDS
                        break
                    now = time.monotonic()
                    if not booted and now >= boot_cutoff:
                        exit_capture_deadline = now + stalldump.CAPTURE_SECONDS
                        self.stall_dump(tag, deadline=exit_capture_deadline)
                        self.shot('%s-noboot' % tag, deadline=exit_capture_deadline)
                        self.note('%s: no BOOT line in 1500 s' % tag)
                        break
                    if now >= leg_cutoff:
                        stop_capture.set()
                        exit_capture_deadline = now + stalldump.CAPTURE_SECONDS
                        self.stall_dump(tag, deadline=exit_capture_deadline)
                        self.note('%s: 4 h deadline' % tag)
                        break
                    if (last_serial is not None and now - last_serial >= STALL_QUIET_S
                            and (capture_worker is None or not capture_worker.is_alive())):
                        number = self.reserve_stall_dump()
                        if number is not None:
                            capture_worker = threading.Thread(
                                target=self.capture_stall_dump, args=(tag, number),
                                kwargs=dict(deadline=min(leg_cutoff, now + stalldump.CAPTURE_SECONDS),
                                            proc=proc, stop=stop_capture))
                            capture_worker.start()
                        last_serial = None
                    # 98 SE and ME: a restart question before phase 2 is
                    # Yes (the install's own restart), during phase 2 No.
                    w.restart_key = w.question_key = 'alt-n' if phase2 else 'ret'
                    if now - last_look > 8:
                        installed = self.install_seen()
                        if mode == '9x' and not installed:
                            # Before the install, 98 SE and ME raise the
                            # wizard for the controller at every start,
                            # and nothing started at logon runs under it:
                            # escaped, as xHCI98's esc-wizard98 step does.
                            # Once the poller runs, the install's own
                            # dialogs (an earlier xHCI98 replaced asks for
                            # Windows' files) are answered.
                            if not booted and now - t > 30:
                                w.escape98()
                            elif booted:
                                w.look()
                        elif mode == 'xp' and not installed:
                            # 2000 starts nothing from its Run value while
                            # the controller's Found New Hardware wizard is
                            # open: cancelled until the poller is up.
                            # Once the controller's wizard is cancelled
                            # before the install (WANT quiet), the install
                            # runs: its unsigned-driver questions are
                            # answered and the wizard XP raises for the root
                            # hub, which the install waits on, is walked.
                            if not booted and now - t > 90:
                                self.note('before the poller: ' + w.cancel_fnh(2))
                            else:
                                w.fnh = self.quiet_done
                                w.look()
                                w.fnh = True
                        else:
                            w.look()
                        last_look = time.monotonic()
                    cutoff = leg_cutoff if booted else boot_cutoff
                    time.sleep(max(0, min(2, cutoff - time.monotonic())))
            except (OSError, q.QmpError):
                if not self.exited_after_poweroff(proc):
                    raise
                self.note('%s: QMP closed during the requested power-off' % tag)
            finally:
                stop_capture.set()
                try:
                    if proc.poll() is None:
                        if exit_capture_deadline is None:
                            exit_capture_deadline = time.monotonic() + stalldump.CAPTURE_SECONDS
                        self.shot('%s-end' % tag, deadline=exit_capture_deadline)
                finally:
                    try:
                        q.stop_qemu(proc, self.qmp)
                    finally:
                        if capture_worker is not None and capture_worker.ident is not None:
                            capture_worker.join()
                    stalldump.clear_pending(self.dir, tag)
            self.note('boot %s ended (exit %s)' % (tag, proc.returncode))
            if self.ended():
                return True
        return False

    def on_line(self, l, w):
        self.note('guest: ' + l)
        parts = l.split()
        if l.startswith('E0 WANT quiet'):
            if self.p['family'] == 'nt':
                self.note('before the install: ' + w.cancel_fnh())
            self.quiet_done = True
        elif l.startswith('E0 WANT plug '):
            self.plug(parts[3])
        elif l.startswith('E0 WANT unplug '):
            self.unplug(parts[3])
        elif l.startswith('E0 WANT type '):
            self.type_kbd(parts[3], parts[4] if len(parts) > 4 else 'D')
        elif l.startswith('E0 WANT move '):
            self.move_mouse(parts[3])

    def all_lines(self):
        out = []
        for tag in self.boots:
            out += q.serial_lines(os.path.join(self.dir, 'serial-%s.log' % tag))
        return out

    def phase_seen(self, n):
        return any(l.startswith('E0 PHASE %d' % n) for l in self.all_lines())

    def ended(self):
        return any(l.startswith('E0 END') for l in self.all_lines())

    def install_seen(self):
        return any(l.startswith('E0 EXIT install') for l in self.all_lines())

    def source_path(self):
        logs = self.logs()
        for line in logs.get('setup-key', '').splitlines():
            if line.startswith('"SourcePath"='):
                v = line.split('=', 1)[1].strip().strip('"').replace('\\\\', '\\').rstrip('\\')
                return v
        return 'C:\\WINDOWS\\OPTIONS\\CABS'

    # ------------------------------------------------------------ logs

    def logs(self):
        """Every LOG-BEGIN ... LOG-END block of every boot, by name (a name
        seen twice keeps both, the later under name#2)."""
        out = {}
        for tag in self.boots:
            try:
                with open(os.path.join(self.dir, 'serial-%s.log' % tag), 'rb') as f:
                    text = f.read().decode('latin-1')
            except OSError:
                continue
            cur = None
            buf = []
            for raw in text.split('\n'):
                line = raw.rstrip('\r')
                if line.startswith('E0 LOG-BEGIN '):
                    cur = line.split(' ', 2)[2].strip()
                    buf = []
                elif line.startswith('E0 LOG-END ') and cur:
                    name = cur
                    i = 2
                    while name in out:
                        name = '%s#%d' % (cur, i)
                        i += 1
                    out[name] = '\n'.join(buf)
                    cur = None
                elif cur is not None:
                    buf.append(line.replace('\x00', ''))
        return out

    def copy_dirs_9x(self):
        return [r'C:\RDCUSB', r'C:\XHCI98', r'C:\RDCUUAC1', r'C:\WINDOWS\SYSTEM32\DRIVERS',
                r'C:\WINDOWS\SYSTEM', self.source_path(), r'C:\WINDOWS\OPTIONS\CABS']

    def track_usbd(self, watcher):
        watcher.watch_usbd = True
        watchers = self.__dict__.setdefault('usbd_watchers', [])
        if all(tracked is not watcher for tracked in watchers):
            watchers.append(watcher)

    def usbd_record(self, lines):
        prefix = 'E0 USBD BEFORE '
        existed = next((line[len(prefix):] for line in lines
                        if line in (prefix + 'yes', prefix + 'no')), 'unknown')
        prompt, events = 'none', []
        for watcher in getattr(self, 'usbd_watchers', ()):
            if watcher.usbd_prompt != 'none':
                prompt = watcher.usbd_prompt
                events.extend(watcher.usbd_copy_events)
        return {'usbd_existed_before_prompt': existed,
                'usbd_prompt': prompt, 'usbd_copy_events': events}

    def audio_record(self):
        """What the record says of the audio device's driver: the driver
        the reading staged for it (None where it staged none) and each
        start's capture."""
        return {'audio_driver': 'uac1' if self.p.get('audio_driver') == 'uac1' and self.uac1 else None,
                'audio_capture': self.audio_capture()}

    def audio_capture(self):
        """Each start's audio-<tag>.wav: its bytes and its samples that are
        not 0 ({} when no start kept one)."""
        out = {}
        for tag in self.boots:
            s = wav_sound(os.path.join(self.dir, 'audio-%s.wav' % tag))
            if s is not None:
                out[tag] = {'bytes': s[0], 'nonzero_samples': s[1]}
        return out

    def finish(self):
        logs = self.logs()
        d = os.path.join(self.dir, 'logs')
        os.makedirs(d, exist_ok=True)
        for k, v in logs.items():
            with open(os.path.join(d, k.replace('#', '_') + '.txt'), 'w', encoding='latin-1') as f:
                f.write(v)
        # The stick read back on the host: each file the guest wrote, its
        # SHA-256 against the medium's RAND.BIN.
        want = q.sha256_file(os.path.join(self.medium, 'E0DATA', 'RAND.BIN'))
        back = {}
        for n in ('RAND1.BIN', 'RAND2.BIN', 'RAND3.BIN'):
            try:
                b = q.fat_read_file(self.qimg, self.stick, n, self.dir)
            except Exception as e:
                b = None
                self.note('stick read-back of %s failed: %s' % (n, e))
            if b is None:
                back[n] = None
            else:
                import hashlib
                back[n] = hashlib.sha256(b).hexdigest()
        rec = {
            'guest': self.a.guest, 'system': self.p['name'], 'base': os.path.basename(self.a.base),
            'qemu': q.qemu_version(self.qemu), 'package': os.path.abspath(self.a.package),
            'boots': self.boots, 'layout': self.layout, 'seconds': round(time.time() - self.t0),
            'lines': [l for l in self.all_lines()],
            'kbd_tokens': self.tokens, 'mouse': self.mouse,
            'kbd_withheld': self.kbd_withheld, 'gate_misses': self.gate_misses,
            'not_plugged': sorted(self.not_plugged),
            'rand_sha256': want, 'stick_readback_sha256': back,
            'qemu_args': self.qemu_args('<tag>'),
        }
        if hasattr(self, 'e0help_sha256'):
            rec['e0help_sha256'] = self.e0help_sha256
        rec.update(self.audio_record())
        rec.update(self.usbd_record(rec['lines']))
        rec['copy_skips'] = [line for watcher in getattr(self, 'usbd_watchers', ())
                             for line in watcher.copy_skips]
        with open(os.path.join(self.dir, 'result.json'), 'w') as f:
            json.dump(rec, f, indent=1)
        self.note('record written: %s' % os.path.join(self.dir, 'result.json'))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--guest', required=True, choices=sorted(PROFILES))
    ap.add_argument('--base', required=True, help='the installed system image, only read')
    ap.add_argument('--package', required=True, help="xHCI98's release folder (INSTALL.BAT at its top)")
    ap.add_argument('--work', required=True, help='the working folder; <work>/<guest> must not exist')
    ap.add_argument('--e0cm', required=True, help='E0CM.EXE, built by build-e0cm.cmd')
    ap.add_argument('--e0help', help='pinned E0HELP.EXE for the Win32 logon helper')
    ap.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    ap.add_argument('--layout', choices=('qwerty', 'dvorak'), help="the guest's keyboard layout, if not the profile's")
    ap.add_argument('--port', type=int, help='QMP port (VNC on the next one)')
    ap.add_argument('--uac1', help="a folder holding the test set's rdcuuac1.inf and rdcuuac1.sys, staged "
                                   'for usb-audio on 98 SE (else usb-audio is left unplugged there)')
    a = ap.parse_args()
    if not os.path.exists(os.path.join(a.package, 'INSTALL.BAT')):
        raise SystemExit('no INSTALL.BAT in ' + a.package)
    r = Reading(a)
    r.prepare()
    # A stalled host loop leaves its stack in the reading's folder.
    stacks = open(os.path.join(r.dir, 'stacks.txt'), 'w')
    faulthandler.dump_traceback_later(900, repeat=True, file=stacks)
    ok = False
    fault = None
    try:
        r.setup_boot()
        ok = r.leg()
    except screens.GuestFault as e:
        fault = e
    except Exception as e:
        r.note('stopped: %s' % e)
    finally:
        r.finish()
    if fault is not None:
        r.note(str(fault))
        return 1
    r.note('reading %s' % ('ended (E0 END seen)' if ok else 'did not reach its end'))
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
