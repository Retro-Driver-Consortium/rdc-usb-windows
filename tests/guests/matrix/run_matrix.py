"""The Phase 2 and Phase 3 exit matrix (README.md): this project's package
installed on an overlay of each installed Windows (RDCUINST for release,
RDCUDEV update for QEMU on NT),
and read on QEMU's qemu-xhci: on root ports a HID keyboard and mouse, a
Bulk-Only stick and a composite audio device, a copy to the stick cut by
an unplug, and Device Manager's disable, enable, remove and rescan of the
controller; behind a hub the same devices, the hub's own entry, its and
the controller's property pages, the stick moved from the hub to a root
port; and a cold start with the hub and its devices already plugged.

  python run_matrix.py all --bases <file> --package <folder> --e0cm <exe>
                           --work <folder> [--guests a,b] [--jobs 3]
  python run_matrix.py one --guest <profile> --base <image> --package <folder>
                           --e0cm <exe> --work <folder> --port N [--cdrom iso]
  python run_matrix.py again --guest <profile> --base <image> --package <folder>
                             --e0cm <exe> --work <folder> --port N [--cdrom iso]
  python run_matrix.py summary --work <folder>

  one, again and all also take the legs (README.md, "The legs"):
      [--legs all|a,b,...] [--legs-only] [--flavour release|qemu]
      [--rdcudev <bin>] [--ftdi <folder>] [--dbgview <exe>] [--ctllen <folder>]

  one and again also take the control reading (README.md, "The control
  reading"): [--xhci98 <xHCI98's release folder>] puts that driver on the
  controller in place of this project's, every other step the same.

--package is tests/guests/installer/make_pkg.py's folder. --e0cm is
E0CM.EXE (tests/guests/build-e0cm.cmd). --bases names a text file of
"<profile> <image> [<cdrom>]" lines, so that no image path is written
here. "all" runs "one" for each profile as a process of its own, at most
--jobs at once, each on its own ports, then "summary".

The boots, logon bootstrap, dialogs and record are
tests/guests/run_e0.py's, imported, not copied; the guest's phases are
this folder's guest\\MLEG.CMD and guest\\MLEG.BAT, put on the medium under
the E0LEG names selected by the logon bootstrap.
"""

import argparse
import hashlib
import json
import os
import random
import re
import shutil
import ssl
import struct
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..'))
import qemuguest as q      # noqa: E402
import run_e0              # noqa: E402
import evaluate_e0 as EV   # noqa: E402
import legs as L           # noqa: E402
from rigcore import tree_report  # noqa: E402

E0_GUEST = run_e0.GUEST_DIR
M_GUEST = os.path.join(HERE, 'guest')

# 98 SE without NUSB: xHCI98's image of 98 SE with SweetLow's USB 2.0 stack
# in NUSB's place. The machine is 98 SE's.
run_e0.PROFILES['98se-sl'] = dict(run_e0.PROFILES['98se'], name='Windows 98 SE (no NUSB)')

# The 64-bit systems, with the machines their bases were installed under:
# Vista and 7 x64 as tests/guests/rdcu-nt/run_rdcu.py's PROFILES (xHCI98's
# images, which open Windows Boot Manager's menu or Advanced Boot Options
# at every start: walked by the matrix boot watcher), XP x64 and 10 x64 as
# tests/guests/installer/inst_run.py's (10 x64: the i440FX base).
_NT6_X64 = ['-machine', 'pc', '-cpu', 'qemu64', '-smp', '2', '-accel', 'tcg,thread=multi',
            '-m', '2048', '-rtc', 'base=localtime']
run_e0.PROFILES['vista64'] = dict(name='Windows Vista x64', family='nt', layout='dvorak', watch='nt6',
                                  elevated='alt-c', arch='amd64', boot_menu=True, hw=_NT6_X64, vga='VGA')
run_e0.PROFILES['764'] = dict(name='Windows 7 x64', family='nt', layout='dvorak', watch='nt6',
                              elevated='alt-y', arch='amd64', boot_menu=True, hw=_NT6_X64, vga='VGA')
run_e0.PROFILES['xp64'] = dict(name='Windows XP x64', family='nt', layout='dvorak', watch='xp',
                               signing_ignore=True, arch='amd64',
                               hw=['-machine', 'pc', '-cpu', 'qemu64', '-smp', '2', '-accel', 'tcg,thread=multi',
                                   '-m', '2048', '-rtc', 'base=localtime'], vga='VGA')
# 10 x64 takes the set-up line in the Run box, as run_e0's 10 does
# ('runbox'): its Start menu search sends a typed path to the web search
# instead of running it.
run_e0.PROFILES['1064pc'] = dict(name='Windows 10 x64 (i440FX base)', family='nt', layout='qwerty', watch='nt6',
                                 elevated='runbox', arch='amd64',
                                 hw=['-machine', 'pc', '-accel', 'tcg,thread=multi', '-cpu', 'qemu64', '-smp', '2',
                                     '-m', '4096', '-rtc', 'base=localtime'], vga='VGA')

# 8.1 x64 (Windows 8.1 with Update): a base installed as the 10 x64 one was,
# on the i440FX machine with an IDE disk, 4096 MB and autologon; it takes
# the set-up line in an elevated console from the Win+X menu: Ctrl+Shift+Enter
# in the Run box started it at the user's own integrity there, and the
# set-up's scheduled task was refused.
run_e0.PROFILES['8164'] = dict(name='Windows 8.1 x64 (i440FX base)', family='nt', layout='qwerty', watch='nt6',
                               elevated='winx', arch='amd64',
                               hw=['-machine', 'pc', '-accel', 'tcg,thread=multi', '-cpu', 'qemu64', '-smp', '2',
                                   '-m', '4096', '-rtc', 'base=localtime'], vga='VGA')

ORDER = ['98se', '98se-sl', 'me', '2000', 'xp', 'vista', '7', '10', 'xp64', 'vista64', '764', '1064pc', '8164']


# The devices the guest asks for by name. Root ports 1 to 4 of qemu-xhci
# (p2=4,p3=0: USB 2.0 ports only); behind the hub on port 1 its ports 1.1
# to 1.4. QEMU's usb-hub is a full-speed (USB 1.1) hub: this QEMU has no
# USB 2.0 hub model.
DEVICES = {
    'kbd': ('usb-kbd', 'e0kbd', '1'),
    'mouse': ('usb-mouse', 'e0mouse', '2'),
    'stick': ('usb-storage', 'e0stick', '3'),
    'audio': ('usb-audio', 'e0audio', '4'),
    'hub': ('usb-hub', 'mhub', '1'),
    'hkbd': ('usb-kbd', 'e0kbd', '1.1'),
    'hmouse': ('usb-mouse', 'e0mouse', '1.2'),
    'hstick': ('usb-storage', 'e0stick', '1.3'),
    'haudio': ('usb-audio', 'e0audio', '1.4'),
    # The legs' devices: QEMU's usb-serial (an FTDI FT232, 0403:6001) with
    # its output to a file of the start (the ftdi leg); usb-ccid (08E6:4433)
    # on root port 3 and on the UHCI controller the cancel leg's start adds.
    'serial': ('usb-serial', 'e0ser', '3'),
    'ccid': ('usb-ccid', 'e0ccid', '3'),
    'uccid': ('usb-ccid', 'e0uccid', '1'),
}

BIG_MIB = 32
FIXTURE_EXIT = 3
PENDING_INSTALL_CHECK = 'E0 CHECK fixture-pending-install FAIL'


def stage_signing_certificate(medium):
    """Make the NT 5.x fallback from the public certificate on this medium."""
    cert = os.path.join(medium, 'PKG', 'rdcutest.cer')
    if os.path.isfile(os.path.join(medium, 'X98.TXT')):
        cert = os.path.join(medium, 'X98', 'nt-x64', 'xhci98-test.cer')
    if not os.path.isfile(cert):
        return
    with open(cert, 'rb') as f:
        der = f.read()
    pem = der.removeprefix(b'\xef\xbb\xbf').strip()
    if pem.startswith(b'-----BEGIN CERTIFICATE-----'):
        der = ssl.PEM_cert_to_DER_cert(pem.decode('ascii'))
    thumbprint = hashlib.sha1(der).digest()
    # CryptoAPI serialized certificate properties (design record 0259).
    blob = b''.join(struct.pack('<III', prop, 1, len(data)) + data
                    for prop, data in ((3, thumbprint), (0x20, der)))
    lines = [','.join('%02x' % byte for byte in blob[i:i + 24])
             for i in range(0, len(blob), 24)]
    value = '"Blob"=hex:' + ',\\\r\n  '.join(lines)
    key = r'HKEY_LOCAL_MACHINE\SOFTWARE\Microsoft\SystemCertificates'
    with open(os.path.join(medium, 'E0DATA', 'CERT.REG'), 'w', encoding='ascii', newline='') as f:
        f.write('REGEDIT4\r\n\r\n')
        for store in ('Root', 'TrustedPublisher'):
            f.write('[%s\\%s\\Certificates\\%s]\r\n%s\r\n\r\n'
                    % (key, store, thumbprint.hex().upper(), value))


def dev_args(name, stick_node):
    drv, did, port = DEVICES[name]
    a = {'driver': drv, 'id': did, 'bus': 'uh.0' if name == 'uccid' else 'xh.0', 'port': port}
    if drv == 'usb-kbd':
        a['display'] = 'e0vga'
    elif drv == 'usb-storage':
        a.update({'drive': stick_node, 'removable': True, 'serial': 'E0STICK0001'})
    elif drv == 'usb-audio':
        a['audiodev'] = 'e0snd'
    elif drv == 'usb-serial':
        a['chardev'] = 'e0serc'
    return a


class Watch(run_e0.screens.ModalWatcher):
    """run_e0's watcher with two of its settings held: the folders a copy
    prompt is offered (run_e0's leg sets xHCI98's), and the answer to a
    restart question once the install has run (run_e0's leg answers Yes
    outside its phase 2; every phase after the install here takes No, so
    that no restart ends a phase)."""
    dirs = None
    installed = False
    menu = None
    source_prompt_turns = 0

    def keep(self, s, what):
        if what == 'insert-disk-copy':
            self.source_prompt_turns += 1
        return super().keep(s, what)

    def look(self):
        # 64-bit Vista and 7 (xHCI98's images): the boot menu at a start is
        # walked first.
        if Watch.menu is not None and Watch.menu():
            return
        return super().look()

    @property
    def copy_dirs(self):
        return self._dirs

    @copy_dirs.setter
    def copy_dirs(self, v):
        self._dirs = list(Watch.dirs) if Watch.dirs else v

    # Derived rigs still override this property. ModalWatcher leaves
    # generic questions unanswered until their specific dialog matches.
    @property
    def question_key(self):
        return 'alt-n' if Watch.installed else self._qk

    @question_key.setter
    def question_key(self, v):
        self._qk = v

    @property
    def restart_key(self):
        return 'alt-n' if Watch.installed else self._restart_key

    @restart_key.setter
    def restart_key(self, v):
        self._restart_key = v



class PendingInstall(RuntimeError):
    """The guest stopped before cycling the controller."""


class Matrix(run_e0.Reading):
    watch_class = Watch
    setup_watch_class = run_e0.screens.ModalWatcher

    def __init__(self, a):
        super().__init__(a)
        self.cold_hub = False
        self.plan = []
        self.cur_leg = None
        self.ct_segments = {}
        self.cd_drive = None
        self.fixture_failure = None
        self.post_rescan_source_turns = None

    def find_uac1(self):
        # The package's own copy of the test set's uac1 (make_pkg.py:
        # USBDRV\test\uac1\98-me), the one the installer copies for testing.
        return run_e0.uac1_folder(os.path.join(self.a.package, 'USBDRV', 'test', 'uac1', '98-me'))

    def have(self):
        a = self.a
        h = set(x for x in ('ftdi', 'dbgview', 'ctllen', 'rdcudev') if getattr(a, x, None))
        if getattr(a, 'flavour', 'release') == 'qemu':
            h.add('qemu')
        return h

    def install_tool(self):
        """Check the QEMU install route before making an overlay."""
        if self.a.flavour != 'qemu' or getattr(self.a, 'xhci98', None):
            return None
        if self.p['family'] == '9x':
            raise ValueError('qemu installation on 98 SE/ME needs a Have Disk route; '
                             'RDCUDEV update supports NT only')
        if not self.a.rdcudev:
            raise ValueError('--flavour qemu needs --rdcudev folder')
        tool = os.path.join(self.a.rdcudev, self.p.get('arch', 'x86'), 'RDCUDEV.EXE')
        if not os.path.isfile(tool):
            raise ValueError('QEMU install tool not found: ' + tool)
        family = 'nt-x64' if self.p.get('arch') == 'amd64' else 'nt-x86'
        inf = os.path.join(self.a.package, family, 'rdcuxhci.inf')
        if not os.path.isfile(inf):
            raise ValueError('QEMU install INF not found: ' + inf)
        return tool

    def prepare_install(self, m):
        tool = self.install_tool()
        if tool is None:
            return
        shutil.copy(tool, os.path.join(m, 'RDCUDEV.EXE'))
        family = 'nt-x64' if self.p.get('arch') == 'amd64' else 'nt-x86'
        # 2000 uses the same Have Disk route as the NT reading rig.
        # Other profiles use one forced update for the install and rebind.
        operation = 'havedisk' if self.a.guest == '2000' else 'update'
        text = ('@echo off\r\n'
                '"%%~dp0RDCUDEV.EXE" %s "%%~dp0PKG\\%s\\rdcuxhci.inf" '
                '"PCI\\VEN_1B36&DEV_000D"\r\n'
                'exit /b %%ERRORLEVEL%%\r\n') % (operation, family)
        with open(os.path.join(m, 'QINSTALL.CMD'), 'wb') as f:
            f.write(text.encode('ascii'))
        with open(os.path.join(m, 'QEMU.TXT'), 'wb') as f:
            f.write(b'qemu\r\n')

    def prepare_legs(self, m):
        """The legs onto the medium (E0DATA\\LEGS.TXT, the .REG files, the
        tone, the tools), and legs.json beside the reading, which "again"
        reads back."""
        a = self.a
        if a.rdcudev:
            arch = self.p.get('arch', 'x86')
            shutil.copy(os.path.join(a.rdcudev, arch, 'RDCUDEV.EXE'), os.path.join(m, 'RDCUDEV.EXE'))
        if self.p.get('arch') == 'amd64':
            for need in ('rdcutest.cer', 'nt-x64'):
                if not os.path.exists(os.path.join(a.package, need)):
                    self.note('the package has no %s (make_pkg.py --signed): the 64-bit install cannot load' % need)
            if not a.rdcudev:
                self.note('no --rdcudev: on 64-bit Windows the 32-bit E0CM.EXE disable, enable and remove are refused')
        if not a.legs:
            return
        plan, skipped = L.select(a.legs, a.guest, self.have())
        self.plan = plan
        for n, why in skipped:
            self.note('leg %s left out: %s' % (n, why))
        d = os.path.join(m, 'E0DATA')
        with open(os.path.join(d, 'LEGS.TXT'), 'w', newline='') as f:
            f.write(L.legs_txt(plan))
        with open(os.path.join(d, 'LRESET.REG'), 'w', newline='') as f:
            f.write(L.reset_reg())
        for leg in plan:
            t = L.leg_reg(leg['name'], a.guest)
            if t:
                with open(os.path.join(d, 'L-%s.REG' % leg['name']), 'w', newline='') as f:
                    f.write(t)
            if leg['kind'] == 'inject':
                with open(os.path.join(d, 'F-%s.REG' % leg['name']), 'w', newline='') as f:
                    f.write(L.fire_reg(leg['name']))
            if leg['kind'] == 'audio':
                L.tone_wav(os.path.join(d, 'TONE.WAV'))
            if leg['kind'] == 'ftdi':
                shutil.copytree(a.ftdi, os.path.join(m, 'FTDI'))
            if leg['kind'] == 'dbgview':
                os.makedirs(os.path.join(m, 'DBGV'))
                shutil.copy(a.dbgview, os.path.join(m, 'DBGV', 'Dbgview.exe'))
            if leg['kind'] == 'cancel':
                os.makedirs(os.path.join(m, 'CTL'))
                for f in ('ctllen.sys', 'ctllen.inf'):
                    shutil.copy(os.path.join(a.ctllen, f), os.path.join(m, 'CTL', f))
        if a.legs_only:
            with open(os.path.join(d, 'LEGSONLY.ON'), 'w') as f:
                f.write('x\r\n')
        with open(os.path.join(self.dir, 'legs.json'), 'w') as f:
            json.dump({'plan': plan, 'skipped': skipped, 'legs_only': bool(a.legs_only)}, f, indent=1)
        self.note('legs: %s%s' % (' '.join(l['name'] for l in plan) or 'none',
                                  ' (phases 2 to 4 left out)' if a.legs_only else ''))

    def load_legs(self):
        try:
            with open(os.path.join(self.dir, 'legs.json')) as f:
                self.plan = json.load(f).get('plan', [])
        except (OSError, ValueError):
            self.plan = []

    def leg_boots(self):
        """Each leg begun, by the start it ran in."""
        return leg_boots(self.dir, self.boots)

    def armed_leg(self):
        """The leg the guest armed at its last start and has not begun:
        this start runs it, and its devices are made for it."""
        armed = None
        for l in self.all_lines():
            m = re.match(r'E0 LEG (\S+) (armed|begin)', l)
            if m:
                armed = m.group(1) if m.group(2) == 'armed' else None
        for leg in self.plan:
            if leg['name'] == armed:
                return leg
        return None

    def signing_key(self, window, key):
        if key == 'alt-s':
            window = 'properties-hardware'
        if not self.setup_input(self.setup_watcher(), window, key):
            raise RuntimeError('setup: expected %s before %s' % (window, key))

    def boot_menu(self):
        screens = run_e0.screens
        scratch = os.path.join(self.dir, 'g.ppm')
        acted = False
        for _ in range(16):
            try:
                screen = q.grab(self.qmp, scratch)
            except (OSError, q.QmpError, ValueError):
                return acted
            if not screens.fixed_match(screen, 'advanced-boot-options'):
                return acted
            if screens.fixed_match(screen, 'start-windows-normally'):
                self.shot('bootmenu-chosen')
                q.send_chord(self.qmp, 'ret')
                time.sleep(5)
                return True
            q.send_chord(self.qmp, 'down')
            acted = True
            time.sleep(0.8)
        self.shot('bootmenu-unrecognised')
        self.note('modal not recognised (bootmenu-unrecognised.png)')
        return acted

    def wait_desktop(self, proc, minimum, maximum):
        if not self.p.get('boot_menu'):
            return super().wait_desktop(proc, minimum, maximum)
        t = time.time()
        while time.time() - t < maximum:
            if proc.poll() is not None:
                return False
            if self.boot_menu():
                continue
            if time.time() - t > minimum and q.settled(self.qmp, os.path.join(self.dir, 'g.ppm'), 8):
                return True
            time.sleep(3)
        return True

    def prepare(self):
        if os.path.exists(self.dir):
            raise SystemExit('%s exists already: a reading starts from a new folder' % self.dir)
        helper = self.guest_helper()
        self.install_tool()
        os.makedirs(self.shots)
        fmt = q.image_format(self.qimg, self.a.base)
        self.disk = os.path.join(self.dir, 'disk.qcow2')
        q.new_overlay(self.qimg, self.a.base, fmt, self.disk)
        self.note('overlay over %s (%s)' % (os.path.basename(self.a.base), fmt))
        if helper and self.a.guest == 'xp64':
            # The Win32 helper would launch a WOW64 cmd.exe. XP x64 has
            # no Sysnative alias to recover the native certificate tools.
            self.note('XP x64: using native script logon bootstrap for machine certificate stores')
            helper = None
        m = os.path.join(self.dir, 'medium')
        os.makedirs(os.path.join(m, 'E0DATA'))
        self.stage_guest(m, helper, matrix=True)
        for f in os.listdir(M_GUEST):
            shutil.copy(os.path.join(M_GUEST, f), m)
        shutil.move(os.path.join(m, 'MLEG.CMD'), os.path.join(m, 'E0LEG.CMD'))
        shutil.move(os.path.join(m, 'MLEG.BAT'), os.path.join(m, 'E0LEG.BAT'))
        shutil.copy(self.a.e0cm, os.path.join(m, 'E0CM.EXE'))
        shutil.copytree(self.a.package, os.path.join(m, 'PKG'))
        if getattr(self.a, 'xhci98', None):
            # The control reading: the guest scripts run xHCI98's console
            # installer from X98 where X98.TXT is (MLEG.CMD, MLEG.BAT).
            shutil.copytree(self.a.xhci98, os.path.join(m, 'X98'))
            with open(os.path.join(m, 'X98.TXT'), 'w') as f:
                f.write('x\r\n')
            self.note('control reading: xHCI98 from %s in place of this project\'s driver' % self.a.xhci98)
        if self.p['family'] == 'nt':
            stage_signing_certificate(m)
        self.stage_uac1(m)
        rnd = random.Random()
        with open(os.path.join(m, 'E0DATA', 'RAND.BIN'), 'wb') as f:
            f.write(bytes(rnd.getrandbits(8) for _ in range(1 << 20)))
        with open(os.path.join(m, 'E0DATA', 'BIG.BIN'), 'wb') as f:
            for _ in range(BIG_MIB):
                f.write(os.urandom(1 << 20))
        src = os.path.join(self.dir, 'stick-src')
        os.makedirs(src)
        with open(os.path.join(src, 'TESTDATA.BIN'), 'wb') as f:
            f.write(bytes(rnd.getrandbits(8) for _ in range(1 << 20)))
        shutil.copy(os.path.join(src, 'TESTDATA.BIN'), os.path.join(m, 'E0DATA'))
        self.prepare_install(m)
        self.prepare_legs(m)
        self.medium = m
        if getattr(self.a, 'uas_copy', False):
            from install import uas_copy
            uas_copy.prepare(self, 'E0DATA')
        self.stick = os.path.join(self.dir, 'stick.qcow2')
        q.make_fat_image(self.qimg, src, self.stick)
        self.pkg = {}
        if helper:
            self.pkg['E0HELP.EXE'] = q.sha256_file(os.path.join(m, 'E0HELP.EXE'))
        for root, _, files in os.walk(os.path.join(m, 'PKG')):
            for f in files:
                p = os.path.join(root, f)
                self.pkg[os.path.relpath(p, m).replace(os.sep, '/')] = q.sha256_file(p)
        self.note('medium and stick made; package %d files' % len(self.pkg))

    def qemu_args(self, tag):
        a = super().qemu_args(tag)
        a[a.index('-name') + 1] = 'mx-' + self.a.guest
        if getattr(self.a, 'uas_copy', False) and self.cold_hub:
            index = a.index('qemu-xhci,id=xh,p2=4,p3=0')
            a[index] = 'qemu-xhci,id=xh,p2=4,p3=4'
        leg = self.cur_leg
        if leg and leg['kind'] == 'audio':
            # What reaches usb-audio's output, in the format it takes,
            # kept as a file of the start.
            i = a.index('none,id=e0snd')
            a[i] = ('wav,id=e0snd,path=%s,out.frequency=48000,out.channels=2,out.format=s16'
                    % os.path.join(self.dir, 'audio-%s.wav' % tag))
        if leg and leg['kind'] == 'ftdi':
            a += ['-chardev', 'file,id=e0serc,path=' + os.path.join(self.dir, 'usbser-%s.log' % tag)]
        if leg and leg['kind'] == 'cancel':
            # Windows' own UHCI driver beside this project's: the cancel
            # program read once on each.
            a += ['-device', 'piix3-usb-uhci,id=uh']
        if self.a.cdrom:
            a += ['-drive', 'if=none,id=cd0,media=cdrom,readonly=on,file=' + self.a.cdrom,
                  '-device', 'ide-cd,drive=cd0,bus=ide.1,unit=0']
        if self.cold_hub and self.p['family'] != '9x':
            # The last start: the hub and its devices there before Windows
            # starts, so the driver meets the hub's first report at boot.
            a += ['-blockdev', 'node-name=e0stk,driver=qcow2,file.driver=file,file.filename=' + self.stick]
            for n in ('hub', 'hkbd', 'hmouse', 'hstick'):
                d = dev_args(n, 'e0stk')
                a += ['-device', ','.join([d.pop('driver')] + ['%s=%s' % (k, ('on' if v is True else v))
                                                             for k, v in d.items()])]
        return a

    def start(self, tag):
        self.cold_hub = self.phase_seen(3) and not self.phase_seen(4)
        Watch.installed = self.install_seen()
        self.cur_leg = self.armed_leg()
        if self.cur_leg:
            self.note('this start runs the leg %s (%s)' % (self.cur_leg['name'], self.cur_leg['kind']))
        p = super().start(tag)
        if self.cold_hub and self.p['family'] == '9x':
            # 98 SE and ME: the devices plugged over QMP 10 s after QEMU
            # starts, when SeaBIOS has passed and Windows has not yet
            # loaded the driver. With them on the command line SeaBIOS
            # stopped in system management mode before the display came up
            # (ME's disk, five starts of five); with smm=off as well it went
            # on, but Windows then started no MS-DOS box ("CONAGENT must be
            # run in MS-DOS mode"), so the poller did not run.
            time.sleep(10)
            for n in ('hub', 'hkbd', 'hmouse', 'hstick'):
                self.plug(n)
            self.note('this start has the hub with keyboard, mouse and stick plugged 10 s after power-on, '
                      'before Windows loads the driver')
        elif self.cold_hub:
            self.plugged = set(['hub', 'hkbd', 'hmouse', 'hstick'])
            self.note('this start has the hub with keyboard, mouse and stick plugged from power-on')
        with open(os.path.join(self.dir, 'pids.txt'), 'a') as f:
            f.write('%d\n' % p.pid)
        return p

    def setup_dialog(self, watcher, kind, screen):
        watcher.look9x(screen)

    def setup_screen(self, watcher):
        screens = run_e0.screens
        scratch = os.path.join(self.dir, 'g.ppm')
        kind = screens.desktop_kind(self.a.guest)
        if kind == 'desktop-98se':
            # Capture again if the desktop is between repaints. Let known
            # setup windows reach their handlers on the first look.
            def ready(shot):
                return screens.run_desktop_match(shot, kind)

            screen, _ = screens.settled_desktop(
                lambda: q.grab(self.qmp, scratch),
                lambda shot: ready(shot) or screens.input_match(shot, 'run') or screens.modal98(shot),
                tries=1, pause=2, sleep=time.sleep)
            if ready(screen):
                return 'desktop'
        else:
            screen = q.grab(self.qmp, scratch)
            if screens.fixed_match(screen, kind):
                return 'desktop'
        if self.dismiss_shell(screen, 'run'):
            return 'run'
        kind = screens.modal98(screen)
        self.setup_dialog(watcher, kind, screen)
        return kind or 'other'

    def setup_poller(self, proc, watcher, serial, deadline):
        """Return True after E0SETUP, or False at an accepted wizard restart."""
        next_try = time.monotonic() + 90
        desktop_since = None
        letters = ('D', 'E', 'D', 'E')
        attempts = 0
        serial_start = 0
        screen = 'unavailable'
        while True:
            lines = q.serial_lines(serial, prefix='')
            code = proc.poll()
            if code is not None:
                if code == 0 and watcher.restart_requested:
                    return False
                failure = 'QEMU ended during the 9x setup (exit %s)' % code
                break
            if attempts and any(line.split()[:3] == ['E0', 'SETUP', 'OK']
                                for line in lines[serial_start:]):
                return True
            if time.monotonic() >= deadline:
                failure = ('E0SETUP did not say OK on COM1' if attempts else
                           '9x setup desktop did not become ready')
                self.shot('setup-timeout')
                break
            try:
                screen = self.setup_screen(watcher)
            except (OSError, q.QmpError, ValueError, IndexError) as err:
                screen = 'unavailable (%s)' % err
            now = time.monotonic()
            if screen == 'desktop':
                if desktop_since is None:
                    desktop_since = now
                # A splash or a desktop between wizard pages is not ready.
                if (now - desktop_since >= 40 and next_try <= now < deadline
                        and attempts < len(letters)):
                    watcher.restart_requested = False
                    letter = letters[attempts]
                    if not attempts:
                        self.shot('setup-desktop')
                        serial_start = len(lines)
                        deadline = now + 600
                    attempts += 1
                    self.note('setup: starting E0SETUP on %s: (try %d)' % (letter, attempts))
                    try:
                        sent = self.run_box('%s:\\E0SETUP.BAT %s' % (letter, letter))
                        if sent is False:
                            self.note('setup: Run command withheld')
                    except (OSError, q.QmpError) as err:
                        self.note('setup: Run input interrupted: %s' % err)
                    next_try = time.monotonic() + 120
            else:
                desktop_since = None
            time.sleep(8)
        last_line = lines[-1] if lines else '(none)'
        raise RuntimeError('%s; last screen: %s; last COM1 line: %s' %
                           (failure, screen, last_line))

    def setup_exit(self):
        return 'rundll32.exe shell32.dll,SHExitWindowsEx 5'

    def setup_boot(self):
        if self.p['family'] != '9x':
            return super().setup_boot()
        # The 9x bases can hang at the logo after an in-process reset.
        # QEMU exits at the reset; keep the overlay and continue cold.
        deadline = time.monotonic() + 900
        for tag in ('setup', 'setup-r1', 'setup-r2'):
            if self.setup_start(tag, deadline):
                return
            if time.monotonic() >= deadline:
                raise RuntimeError('9x setup deadline expired at the wizard restart')
        raise RuntimeError('9x setup exceeded two wizard restarts')

    def setup_start(self, tag, deadline):
        proc = self.start(tag)
        serial = os.path.join(self.dir, 'serial-%s.log' % tag)
        try:
            w = run_e0.screens.ModalWatcher(self.qmp, self.layout, '9x', self.shots, self.note)
            w.prefix = tag + '-'
            self.track_usbd(w)
            w.question_key = getattr(self, 'setup_question_key', 'ret')
            w.restart_key = getattr(self, 'setup_restart_key', 'ret')
            w.copy_dirs = self.copy_dirs()
            w.setup_media_dir = self.cd_source
            if not self.setup_poller(proc, w, serial, deadline):
                self.note('%s: QEMU exited at the wizard restart' % tag)
                return False
            self.note('setup: poller set up')
            # On ME the keys of one such Run command were lost once.
            exit_setup = self.setup_exit()
            for attempt in range(3):
                if self.run_box(exit_setup) is False:
                    self.note('setup: shut down command withheld (try %d)' % (attempt + 1))
                    time.sleep(5)
                    continue
                if self.wait_off(proc, 150):
                    break
                self.shot('setup-off-%d' % attempt)
                self.note('setup: still on 150 s after the shut down was typed (try %d)' % (attempt + 1))
            code = proc.poll()
            if code is None:
                raise RuntimeError('the guest did not switch off after the set-up')
            if code != 0:
                raise RuntimeError('QEMU ended after the 9x setup (exit %s)' % code)
            self.note('setup: switched off')
            return True
        finally:
            q.stop_qemu(proc, self.qmp)

    @property
    def cd_source(self):
        if self.a.guest in ('98se', '98se-sl') and getattr(self.a, 'cdrom', None):
            # The IDE CD follows the matrix payload at D: on the recorded base.
            return (self.cd_drive or 'E') + r':\WIN98'
        return None

    def copy_dirs(self):
        # Ordinary copy prompts still get the staged driver directories.
        source = self.cd_source
        media = [source] * 2 if source else []
        return (media + [r'C:\RDCUSB', r'C:\RDCUUAC1', self.source_path()]) * 10

    def make_watcher(self, mode):
        Watch.dirs = self.copy_dirs() if mode == '9x' else None
        w = self.watch_class(self.qmp, self.layout, mode, self.shots, self.note)
        if mode == '9x' and self.cd_source:
            w.setup_media_dir = self.cd_source
        return w

    def leg(self):
        Watch.menu = self.boot_menu if self.p.get('boot_menu') else None
        # Phases 1 to 4 take four starts, the 64-bit signing start one
        # more, each leg one, the start that arms the first leg one; two
        # spare.
        self.max_boots = 8 + len(self.plan) + 2
        return super().leg(self.make_watcher)

    def source_path(self):
        return r'C:\WINDOWS\OPTIONS\CABS'

    def boots_this_run(self):
        first = getattr(self, 'first_boot_index', 0)
        return self.boots[first:]

    def debugcon_size(self):
        try:
            return os.path.getsize(os.path.join(self.dir, 'debugcon-%s.log' % self.boots[-1]))
        except (OSError, IndexError):
            return 0

    def ct_text(self, start):
        path = os.path.join(self.dir, 'debugcon-%s.log' % self.boots[-1])
        try:
            with open(path, 'rb') as f:
                f.seek(start)
                return f.read().decode('latin-1')
        except OSError:
            return ''

    @staticmethod
    def ct_state(text):
        """Where the cancel program of one stretch of the trace stands, its
        lines read in order: 'waiting' while its last IN waits for the
        unplug, 'ended' once the program has ended (CT END or CT STUCK),
        else None."""
        state = None
        for line in text.splitlines():
            i = line.find('CT ')
            if i < 0:
                continue
            line = line[i:].strip()
            if line in ('CT END', 'CT STUCK'):
                return 'ended:' + line
            if re.match(r'CT CANCEL unplug-bulk pipe=\S+ waiting$', line):
                state = 'waiting'
            elif line.startswith('CT CANCEL unplug-bulk '):
                state = None
        return state

    def ct_ready(self, start, seconds=240):
        """The cancel leg: waits until the program on the reader plugged at
        `start` (a byte offset of the start's trace) leaves its last IN
        for the unplug, or ends; says which."""
        t = time.time()
        while time.time() - t < seconds:
            st = self.ct_state(self.ct_text(start))
            if st == 'waiting':
                return 'while unplug-bulk waited'
            if st:
                return 'after %s, before unplug-bulk waited' % st[6:]
            time.sleep(2)
        return 'after %d s with unplug-bulk not waiting' % seconds

    def ct_done(self, start, seconds=260):
        """After the unplug: waits for the program's end (its last IN
        ended by the unplug, or cancelled at the remove after its own wait
        and 10 s more); says what was seen."""
        t = time.time()
        while time.time() - t < seconds:
            st = self.ct_state(self.ct_text(start))
            if st and st.startswith('ended:'):
                return st[6:]
            time.sleep(2)
        return 'no CT END in %d s' % seconds

    def plug(self, what):
        if what not in DEVICES:
            self.note('unknown device ' + what)
            return
        if what in self.plugged:
            return
        if DEVICES[what][0] == 'usb-audio' and self.audio_left_out():
            # The profile's own reason (run_e0.PROFILES, docs/issues/0019, 0032).
            self.not_plugged.add(what)
            self.note('%s not plugged on %s: %s' % (what, self.p['name'], self.audio_left_out()))
            return
        if what in ('ccid', 'uccid'):
            segs = self.ct_segments.setdefault(self.boots[-1], {})
            segs[what] = [self.debugcon_size(), None, '']
        if DEVICES[what][0] == 'usb-storage':
            q.qmp(self.qmp, 'blockdev-add', {'node-name': 'e0stk', 'driver': 'qcow2',
                                             'file': {'driver': 'file', 'filename': self.stick}},
                  allow_error=True)
        r = q.qmp(self.qmp, 'device_add', dev_args(what, 'e0stk'), allow_error=True)
        self.plugged.add(what)
        time.sleep(2)
        self.note('plugged %s (%s): %s' % (what, r, q.hmp(self.qmp, 'info usb').strip().replace('\r\n', ' / ')))

    def unplug(self, what):
        if what not in DEVICES:
            self.note('unknown device ' + what)
            return
        did = DEVICES[what][1]
        seg = self.ct_segments.get(self.boots[-1] if self.boots else None, {}).get(what)
        if seg is not None and what in self.plugged:
            seg[2] = self.ct_ready(seg[0])
            self.note('%s unplugged %s' % (what, seg[2]))
        q.qmp(self.qmp, 'device_del', {'id': did}, allow_error=True)
        t = time.time()
        while time.time() - t < 30 and did in q.hmp(self.qmp, 'info usb'):
            time.sleep(1)
        if seg is not None:
            # A reader on which the program never began has no end to wait
            # for.
            if 'CT BEGIN' in self.ct_text(seg[0]):
                seg[2] += '; then ' + self.ct_done(seg[0])
            else:
                seg[2] += '; no CT BEGIN'
            seg[1] = self.debugcon_size()
        self.plugged.discard(what)
        self.note('unplugged %s: %s' % (what, q.hmp(self.qmp, 'info usb').strip().replace('\r\n', ' / ')))

    def on_line(self, l, w):
        if getattr(self.a, 'uas_copy', False) and l == 'E0 WANT install-uas':
            from install import uas_copy
            uas_copy.attach(self)
            return
        cd = re.fullmatch(r'E0 CD ([D-M])', l)
        if cd and self.cd_source and self.cd_drive is None:
            # A later drive can hold a copy of the same CABs.
            old_source = self.cd_source
            self.cd_drive = cd[1]
            w.setup_media_dir = self.cd_source
            w.copy_dirs[:] = [w.setup_media_dir if d == old_source else d for d in w.copy_dirs]
        if l == 'E0 NOTE audio-setup post-rescan waiting':
            self.post_rescan_source_turns = w.source_prompt_turns
        pending = 'E0 NOTE audio-setup post-rescan pending '
        if l.startswith(pending):
            name = w.prefix + 'pending-install'
            screen = self.shot(name)
            w.check_fatal_exception(screen)
            baseline = self.post_rescan_source_turns
            if (baseline is not None and w.source_prompt_turns - baseline >= 2
                    and run_e0.screens.dialog98(screen, recognize_insert_disk=True) == 'insert-disk-copy'):
                self.fixture_failure = '%s (source prompt in %s.png)' % (l[len(pending):], name)
                self.note('fixture failure: ' + self.fixture_failure)
        if l == PENDING_INSTALL_CHECK or l.startswith(PENDING_INSTALL_CHECK + ' '):
            name = w.prefix + 'pending-install'
            saved = self.shot(name)
            self.note('guest: ' + l)
            raise PendingInstall('pending device setup: %s' %
                                 (name + '.png' if saved else 'screen capture failed'))
        if l.startswith('E0 WANT shot '):
            # A screen dump the guest asks for by name (a property sheet's
            # tab, MLEG.CMD's :props).
            self.note('guest: ' + l)
            name = re.sub(r'[^A-Za-z0-9_-]', '', l.split()[3])
            self.shot(name)
            self.note('screen %s kept' % name)
            return
        if l.startswith('E0 WANT unplug ') and len(l.split()) > 3 and l.split()[3] in DEVICES:
            self.note('guest: ' + l)
            self.unplug(l.split()[3])
            return
        super().on_line(l, w)

    def finish(self):
        p = os.path.join(self.dir, 'result.json')
        # The record before this run's (an again start's): read before
        # run_e0's finish writes over it. Keep that snapshot for retries
        # so this attempt is merged into the earlier starts only once.
        if not hasattr(self, '_previous_result'):
            try:
                with open(p) as f:
                    self._previous_result = json.load(f)
            except (OSError, ValueError):
                self._previous_result = {}
        prev = self._previous_result
        super().finish()
        try:
            with open(p) as f:
                rec = json.load(f)
        except Exception:
            rec = {}
        for k in ('kbd_tokens', 'mouse'):
            merged = dict(prev.get(k) or {})
            merged.update(rec.get(k) or {})
            rec[k] = merged
        held = dict(prev.get('kbd_withheld') or {})
        for k in (rec.get('kbd_tokens') or {}):
            held.pop(k, None)  # this run read the check again
        held.update(rec.get('kbd_withheld') or {})
        rec['kbd_withheld'] = held
        rec['gate_misses'] = list(prev.get('gate_misses') or []) + list(rec.get('gate_misses') or [])
        rec['not_plugged'] = sorted(set(prev.get('not_plugged') or []) | set(rec.get('not_plugged') or []))
        rec['usbd_copy_events'] = (list(prev.get('usbd_copy_events') or [])
                                   + list(rec.get('usbd_copy_events') or []))
        rec['copy_skips'] = list(prev.get('copy_skips') or []) + list(rec.get('copy_skips') or [])
        if rec.get('usbd_prompt', 'none') == 'none':
            rec['usbd_prompt'] = prev.get('usbd_prompt', 'none')
        if rec.get('usbd_existed_before_prompt', 'unknown') == 'unknown':
            rec['usbd_existed_before_prompt'] = prev.get('usbd_existed_before_prompt', 'unknown')
        attempts = list(prev.get('attempts') or [])
        if not attempts and prev:
            attempts.append({'kind': 'one', 'boots': prev.get('boots'), 'seconds': prev.get('seconds'),
                             'qemu_args': prev.get('qemu_args')})
        attempts.append({'kind': getattr(self, 'attempt_kind', 'one'), 'boots': self.boots_this_run(),
                         'seconds': round(time.time() - self.t0), 'argv': sys.argv[1:],
                         'qemu_args': self.qemu_args('<tag>'), 'ended': self.ended()})
        rec['attempts'] = attempts
        rec['seconds'] = sum(x.get('seconds') or 0 for x in attempts)
        want = q.sha256_file(os.path.join(self.medium, 'E0DATA', 'RAND.BIN'))
        back = {}
        for n in ['RAND1.BIN', 'RAND2.BIN', 'RAND3.BIN', 'RAND4.BIN', 'RAND5.BIN', 'RAND6.BIN',
                  'RAND7.BIN', 'RAND8.BIN'] + ['L%s.BIN' % l['nn'] for l in self.plan]:
            try:
                b = q.fat_read_file(self.qimg, self.stick, n, self.dir)
            except Exception as e:
                b = None
                self.note('stick read-back of %s failed: %s' % (n, e))
            import hashlib
            back[n] = None if b is None else hashlib.sha256(b).hexdigest()
        rec.update({'driver': 'xhci98' if getattr(self.a, 'xhci98', None) else 'rdcu',
                    'profile': self.a.guest, 'base': os.path.basename(self.a.base),
                    'cdrom': os.path.basename(self.a.cdrom) if self.a.cdrom else None,
                    'package_files': self.pkg, 'rand_sha256': want, 'stick_readback_sha256': back,
                    'qemu_args': self.qemu_args('<tag>'), 'legs': self.plan,
                    'leg_boots': self.leg_boots(),
                    'ct_segments': dict(prev.get('ct_segments') or {}, **self.ct_segments)})
        if getattr(self.a, 'uas_copy', False):
            from install import uas_copy
            rec['uas_copy'] = uas_copy.readback(self)
        failure = self.fixture_failure or fixture_failure(prev)
        if failure:
            rec['fixture_failure'] = failure
        with open(p, 'w') as f:
            json.dump(rec, f, indent=1)
        # The raw stick image converted for the read-back is large.
        for f in os.listdir(self.dir):
            if f.endswith('.raw'):
                os.remove(os.path.join(self.dir, f))


def leg_boots(d, boots):
    out = {}
    for tag in boots:
        for l in q.serial_lines(os.path.join(d, 'serial-%s.log' % tag)):
            m = re.match(r'E0 LEG (\S+) begin', l)
            if m:
                out[m.group(1)] = tag
    return out


# ---------------------------------------------------------------- summary

ITEMS = [
    ('install', 'Install (RDCUINST /yes or QEMU RDCUDEV update)'),
    ('driver', 'Controller and root hub started after a cold start'),
    ('kbd', 'Keyboard, root port'), ('mouse', 'Mouse, root port'),
    ('stick', 'Stick, root port (write, read, host read-back)'),
    ('audio', 'Composite audio device, root port'),
    ('cancel', 'Copy cut by an unplug; the stick after it'),
    ('disable', 'Disable'), ('enable', 'Enable: stick, keyboard, mouse'),
    ('remove', 'Remove'), ('rescan', 'Rescan: stick, keyboard, mouse'),
    ('hub', 'Hub: its own entry, id and problem'),
    ('hubdev', 'Behind the hub: keyboard, mouse, stick, audio'),
    ('move', 'Stick moved from the hub to a root port: entry kept'),
    ('iface', 'USB device interface registered'),
    ('ifhub', 'USB hub interface registered'),
    ('ifhc', 'USB host controller interface registered'),
    ('names', 'Device names'),
    ('props', 'Property pages (screens)'),
    ('bind', 'Controller on rdcuxhci at the hub start, after a reinstall, at the cold start'),
    ('cold', 'Cold start with the hub and devices plugged'),
    ('notes', 'The driver log notes plat.facts and plat.wdm (the USB Tree report)'),
]


def tree_lines(logs, name):
    out = []
    for line in logs.get(name, '').splitlines():
        parts = [p.strip() for p in line.split('|')]
        if len(parts) >= 5:
            out.append(parts)
    return out


def find(tree, pat):
    return [t for t in tree if re.search(pat, t[3], re.I)]


def problem(t):
    m = re.search(r'problem=(\S+)', t[2])
    return m.group(1) if m else '?'


def evaluate(d):
    with open(os.path.join(d, 'result.json')) as f:
        rec = json.load(f)
    logs = {}
    ld = os.path.join(d, 'logs')
    if os.path.isdir(ld):
        for f in os.listdir(ld):
            with open(os.path.join(ld, f), encoding='latin-1') as h:
                logs[f[:-4]] = h.read()
    lines = rec.get('lines', [])
    checks = {}
    for l in lines:
        m = re.match(r'E0 CHECK (\S+) (PASS|FAIL)(.*)', l)
        if m:
            checks[m.group(1)] = (m.group(2), m.group(3).strip())
    exits = {}
    for l in lines:
        m = re.match(r'E0 EXIT (\S+) (\S+)', l)
        if m:
            exits[m.group(1)] = m.group(2)
    notes = [l for l in lines if l.startswith('E0 NOTE')]
    back = rec.get('stick_readback_sha256', {})
    want = rec.get('rand_sha256')

    withheld = rec.get('kbd_withheld') or {}

    def c(k):
        if k in withheld:
            return 'INCOMPLETE (rig: input withheld)'
        return checks.get(k, ('-', ''))[0]

    def host(n):
        v = back.get(n)
        return 'host=' + ('-' if v is None else ('equal' if v == want else 'DIFFERS'))

    def stick(k, n):
        return '%s/%s %s' % (c(k + '-write'), c(k + '-read'), host(n))

    res = {}
    cert_prefix = 'E0 EXIT signing-cert '
    cert_exit = next((line[len(cert_prefix):] for line in reversed(lines)
                      if line.startswith(cert_prefix)), None)
    if cert_exit is not None:
        res['signing_cert'] = 'store exits (Root, TrustedPublisher) %s' % cert_exit
    elif 'E0 PHASE 0 signing' in lines:
        res['signing_cert'] = 'no certificate result reported'
    res['install'] = 'exit %s' % exits.get('install', '-')
    t = tree_lines(logs, 'tree-start')
    ctl = find(t, r'VEN_1B36&DEV_000D')
    rh = find(t, r'RDCUXHCI_ROOT_HUB')
    res['driver'] = 'controller %s, root hub %s' % (
        ','.join('problem=' + problem(x) for x in ctl) or 'absent',
        ','.join('problem=' + problem(x) for x in rh) or 'absent')
    res['kbd'] = c('kbd')
    mouse = rec.get('mouse', {})

    def mv(k):
        m = mouse.get(k)
        if not m:
            return '-'
        return '%s px' % m.get('pixels_changed')
    res['mouse'] = mv('mouse')
    res['stick'] = stick('stick', 'RAND1.BIN')
    td = tree_lines(logs, EV.audio_tree_name(rec, logs))
    au = find(td, r'VID_46F4&PID_0002|USB\\VID_46F4&PID_0002')
    if not au:
        au = [x for x in td if 'audio' in x[4].lower()]
    skipped = set(rec.get('not_plugged') or [])
    res['audio'] = '; '.join('%s problem=%s' % (x[4], problem(x)) for x in au) or (
        'not plugged (docs/issues/0019)' if 'audio' in skipped else 'not in tree')
    if au:
        # Which audio driver the names say bound, and where the reading
        # staged the test uac1 for it, whether that is what bound.
        drv = EV.audio_drivers([(0, None, None, x[3], x[4]) for x in au])
        res['audio'] += '; driver: ' + EV.audio_driver_text(drv)
        if rec.get('audio_driver') == 'uac1' and drv != ['uac1']:
            res['audio'] += ' (the test uac1 was staged and not every audio function bound to it)'
        if 'audio-uac1-file' in checks:
            res['audio'] += '; rdcuuac1.sys in SYSTEM32\\DRIVERS %s' % checks['audio-uac1-file'][0]
        cap = rec.get('audio_capture') or {}
        if cap:
            res['audio'] += '; capture ' + ', '.join('%s %d samples not 0' % (k, v.get('nonzero_samples', 0))
                                                     for k, v in sorted(cap.items()))
    res['cancel'] = 'cut copy: %s; after: %s' % (
        next((l.split(' ', 3)[3] for l in notes if l.startswith('E0 NOTE big-copy')), '-'),
        stick('stick-cancel', 'RAND2.BIN'))
    res['disable'] = 'exit %s' % (exits.get('cm-disable', '-'))
    if 'cm-disable-nostick' in exits:
        res['disable'] += ', no stick %s' % exits['cm-disable-nostick']
    if 'cm-disable-nohid' in exits:
        res['disable'] += ', no HID %s' % exits['cm-disable-nohid']
    res['enable'] = 'exit %s; %s; kbd %s; mouse %s' % (
        exits.get('cm-enable', '-'), stick('stick-enable', 'RAND3.BIN'), c('kbd-enable'), mv('mouse-enable'))
    res['remove'] = 'exit %s' % exits.get('cm-remove', '-')
    res['rescan'] = 'exit %s; %s; kbd %s; mouse %s' % (
        exits.get('cm-rescan', '-'), stick('stick-rescan', 'RAND4.BIN'), c('kbd-rescan'), mv('mouse-rescan'))
    if (os.path.basename(os.path.normpath(d)) in ('8164', '1064pc') and 'FAIL' in res['rescan']
            and 'reinstall-rescan' not in exits):
        # 8.1 and 10 carry their own xHCI driver: after a remove and rescan the controller is on it again
        # (docs/using/troubleshooting.md, issue 0030); Setup /xhci puts this package's driver back.
        res['rescan'] += ' (8.1 and 10: returns to the inbox USBXHCI, recover with Setup /xhci)'
    th = tree_lines(logs, 'tree-hub')
    hub = find(th, r'VID_0409&PID_55AA')
    hubc = find(th, r'RDCUXHCI_HUB')
    res['hub'] = '; '.join('%s "%s" problem=%s' % (x[3], x[4], problem(x)) for x in hub) or 'not in tree'
    res['hubdev'] = 'kbd %s; mouse %s; stick %s; audio %s' % (
        c('hkbd'), mv('hmouse'), stick('hstick', 'RAND5.BIN'),
        ','.join('problem=' + problem(x) for x in find(th, r'VID_46F4&PID_0002')) or (
            'not plugged' if 'haudio' in skipped else '-'))
    hau = find(th, r'VID_46F4&PID_0002')
    if hau:
        res['hubdev'] += ' (driver: %s)' % EV.audio_driver_text(
            EV.audio_drivers([(0, None, None, x[3], x[4]) for x in hau]))
    tm = tree_lines(logs, 'tree-moved')
    s_before = sorted(set(x[3] for x in find(th, r'^USB\\VID_46F4&PID_0001')))
    s_after = sorted(set(x[3] for x in find(tm, r'^USB\\VID_46F4&PID_0001')))
    res['move'] = 'before %s, after %s; %s' % (s_before or '-', s_after or '-', stick('stick-moved', 'RAND6.BIN'))
    iface = logs.get('iface-hub', '')
    res['iface'] = '%d entries name a USB instance' % len(re.findall(r'##\?#USB#', iface, re.I))
    for k in ('ifhub', 'ifhc'):
        t = logs.get(k + '-hub', '')
        res[k] = '; '.join(sorted(set(m.upper() for m in re.findall(r'##\?#((?:USB|PCI)#[^#]+)#', t, re.I)))) or '-'
    res['names'] = '; '.join(sorted(set('%s' % x[4] for x in th if x[3].upper().startswith(('USB\\', 'HID\\', 'USBSTOR\\')))))
    res['props'] = ', '.join(sorted(set(l.split()[3] for l in lines if l.startswith('E0 WANT shot props-')))) or '-'
    res['bind'] = 'hub start %s; reinstall %s (exit %s); cold start %s' % (
        c('bind-boot3'), c('bind-reinstall'), exits.get('reinstall', '-'), c('bind-cold'))
    if 'reinstall-rescan' in exits:
        # 8.1 and 10: the return to the inbox USBXHCI after the rescan is expected; the package is put back at once
        res['bind'] = 'after the rescan: inbox %s, reinstall exit %s, back on rdcuxhci %s; ' % (
            c('rescan-inbox'), exits.get('reinstall-rescan', '-'),
            c('bind-reinstall-rescan')) + res['bind']
    res['cold'] = 'kbd %s; stick %s' % (c('ckbd'), stick('stick-cold', 'RAND7.BIN'))
    # The notes as the report's "RDC USB driver log" holds them, at the
    # start of phase 2 and at the cold start; every value seen is listed.
    nt = []
    for k in ('start', 'cold'):
        r = logs.get('report-' + k)
        if r is None:
            nt.append('%s: no report' % k)
            continue
        r = tree_report.xhci_log_text(r)
        v = ['%s=%s' % (n, ','.join(sorted(set(re.findall(r'\b' + n.replace('.', r'\.') + r'=([0-9A-Fa-f]{8})\b', r)))) or '-')
             for n in ('plat.facts', 'plat.wdm')]
        nt.append('%s (exit %s): %s' % (k, exits.get('report-' + k, '-'), ' '.join(v)))
    res['notes'] = '; '.join(nt)
    res['end'] = 'END seen' if any(l.startswith('E0 END') for l in lines) else 'did not reach END'
    failure = fixture_failure(rec)
    if failure:
        res['fixture_failure'] = failure
    res['hub_class_ids'] = [x[3] for x in hubc]
    res['legs'] = evaluate_legs(d, rec, checks, exits, logs, host)
    return rec, res


def _read(path):
    try:
        with open(path, 'rb') as f:
            return f.read().decode('latin-1')
    except OSError:
        return None


def evaluate_legs(d, rec, checks, exits, logs, host):
    """One line a leg: what its start's records show (README.md, "The
    legs", what each leg reads)."""
    out = {}
    boots = rec.get('leg_boots') or {}
    for leg in rec.get('legs') or []:
        n, kind = leg['name'], leg['kind']
        tag = boots.get(n)
        if tag is None:
            out[n] = 'not begun'
            continue
        dbg = _read(os.path.join(d, 'debugcon-%s.log' % tag)) or ''
        mine = sorted((k, v) for k, v in checks.items() if k == n or k.startswith(n + '-'))
        held = rec.get('kbd_withheld') or {}
        parts = ['%s %s%s' % (k[len(n) + 1:] or 'check', v[0], (' ' + v[1]) if v[0] == 'FAIL' and v[1] else '')
                 if k not in held else '%s INCOMPLETE (rig: input withheld)' % (k[len(n) + 1:] or 'check')
                 for k, v in mine]
        parts += ['%s exit %s' % (k[len(n) + 1:], v) for k, v in sorted(exits.items()) if k.startswith(n + '-')]
        if kind in ('dev', 'dbgview', 'inject'):
            parts.append('stick L%s.BIN %s' % (leg['nn'], host('L%s.BIN' % leg['nn'])))
        if kind == 'dev':
            parts.append('start: ' + L.say_start(L.start_records(dbg)))
        elif kind == 'audio':
            w = os.path.join(d, 'audio-%s.wav' % tag)
            if os.path.exists(w):
                try:
                    a = L.analyse_wav(w)
                    parts.append('capture %s s, sound %s s, %d Hz tone %s s: %s' % (
                        a['seconds'], a['sound_s'], L.TONE_HZ, a['tone_s'], 'heard' if a['heard'] else 'NOT HEARD'))
                except Exception as e:
                    parts.append('capture unreadable: %s' % e)
            else:
                parts.append('no capture')
            parts.append('player: ' + ' '.join(logs.get(n + '-play', '').split())[:80])
        elif kind == 'ftdi':
            tok = None
            for l in rec.get('lines', []):
                m = re.match(r'E0 NOTE %s token (\S+) to (\S+)' % re.escape(n), l)
                if m:
                    tok = m.group(1)
            out_text = _read(os.path.join(d, 'usbser-%s.log' % tag)) or ''
            if tok is None:
                parts.append('no token written')
            else:
                parts.append('token %s %s' % (tok, 'arrived' if ('E0SER ' + tok) in out_text else 'NOT ARRIVED'))
        elif kind == 'cancel':
            parts.append(L.say_cancel(L.cancel_runs(dbg, (rec.get('ct_segments') or {}).get(tag))))
        elif kind == 'dbgview':
            t = logs.get(n + '-log')
            if t is None:
                parts.append('DebugView file not read (the guest reported the log missing)')
            else:
                parts.append('DebugView file %d lines, %d naming rdcu' % (
                    len(t.splitlines()), sum(1 for x in t.splitlines() if 'rdcu' in x.lower())))
        if kind == 'inject':
            inj = [x.strip() for x in dbg.splitlines() if 'inject' in x.lower()]
            parts.append('%d trace lines name the injection%s' % (len(inj), (': ' + inj[0][:100]) if inj else ''))
        out[n] = '; '.join(parts)
    return out


def summary(work):
    out = {}
    text = []
    for name in sorted(os.listdir(work)):
        d = os.path.join(work, name)
        if not os.path.exists(os.path.join(d, 'result.json')):
            continue
        try:
            rec, res = evaluate(d)
        except Exception as e:
            res = {'error': str(e)}
            rec = {}
        out[name] = res
        text.append('== %s (%s, %s s): %s' % (name, rec.get('system'), rec.get('seconds'), res.get('end')))
        if res.get('fixture_failure'):
            text.append('  Fixture failure: ' + res['fixture_failure'])
        if 'signing_cert' in res:
            text.append('  Test certificate: ' + res['signing_cert'])
        for k, title in ITEMS:
            text.append('  %-58s %s' % (title, res.get(k, '-')))
        for k, v in (res.get('legs') or {}).items():
            text.append('  %-58s %s' % ('Leg %s (task %s)' % (k, L.LEGS.get(k, {}).get('task', '?')), v))
    with open(os.path.join(work, 'matrix.json'), 'w') as f:
        json.dump(out, f, indent=1)
    with open(os.path.join(work, 'matrix.txt'), 'w') as f:
        f.write('\n'.join(text) + '\n')
    print('\n'.join(text))


# ---------------------------------------------------------------- main

def fixture_failure(rec):
    if rec.get('fixture_failure'):
        return rec['fixture_failure']
    # Earlier payloads stopped before the cycle and recorded a guest check.
    for line in rec.get('lines', []):
        if line == PENDING_INSTALL_CHECK or line.startswith(PENDING_INSTALL_CHECK + ' '):
            return line[len(PENDING_INSTALL_CHECK):].strip() or 'pending device setup'
    return None


def verdict(r, ok, pending_install_stop=False):
    """Exit 0 for a completed pass, 1 for an incomplete reading, 2 for a
    completed reading with failed checks, or 3 for a fixture-only failure."""
    try:
        with open(os.path.join(r.dir, 'result.json')) as f:
            rec = json.load(f)
    except (OSError, ValueError):
        rec = {}
    failure = fixture_failure(rec)
    if failure:
        r.note('reading fixture failure: ' + failure)
    r.note('reading %s' % ('ended (E0 END seen)' if ok else 'did not reach its end'))
    held = rec.get('kbd_withheld') or {}
    fails = [m[1] for line in rec.get('lines', [])
             if (m := re.match(r'E0 CHECK (\S+) FAIL(?: |$)', line))
             and m[1] != 'fixture-pending-install' and m[1] not in held]
    if held:
        r.note('%d keyboard check(s) INCOMPLETE (rig: input withheld, no key sent): %s' % (
            len(held), ' / '.join(sorted(held))))
    want = rec.get('rand_sha256')
    back = rec.get('stick_readback_sha256') or {}
    if want:
        fails.extend('%s host checksum' % name for name, actual in back.items()
                     if actual and actual != want)
    if fails:
        code = 2 if ok else 1
        r.note('%d check(s) FAIL, exit %d: %s' % (len(fails), code, ' / '.join(fails[:12])))
        return code
    if failure and (ok or pending_install_stop):
        return FIXTURE_EXIT
    if not ok or held:
        return 1
    return 0


def one(a):
    r = Matrix(a)
    r.prepare()
    ok = False
    pending_install_stop = False
    fault = None
    try:
        r.setup_boot()
        ok = r.leg()
    except run_e0.screens.GuestFault as e:
        fault = e
    except Exception as e:
        pending_install_stop = isinstance(e, PendingInstall)
        r.note('stopped: %s' % e)
    finally:
        r.finish()
    if fault is not None:
        r.note(str(fault))
        return 1
    return verdict(r, ok, pending_install_stop)


def again(a):
    """One more start of a reading that stopped before its end, its
    folder kept: the guest's markers choose the phase, and the record is
    written again with every start's lines."""
    r = Matrix(a)
    if not os.path.isdir(r.dir):
        raise SystemExit('%s does not exist' % r.dir)
    r.disk = os.path.join(r.dir, 'disk.qcow2')
    r.medium = os.path.join(r.dir, 'medium')
    r.stick = os.path.join(r.dir, 'stick.qcow2')
    r.load_legs()
    Watch.menu = r.boot_menu if r.p.get('boot_menu') else None
    r.pkg = {}
    for root, _, files in os.walk(os.path.join(r.medium, 'PKG')):
        for f in files:
            p = os.path.join(root, f)
            r.pkg[os.path.relpath(p, r.medium).replace(os.sep, '/')] = q.sha256_file(p)
    logs = [f for f in os.listdir(r.dir) if f.startswith('serial-') and f.endswith('.log')]
    logs.sort(key=lambda f: os.path.getmtime(os.path.join(r.dir, f)))
    r.boots = [f[len('serial-'):-len('.log')] for f in logs]
    r.first_boot_index = len(r.boots)
    r.attempt_kind = 'again'
    tag = 'c%d' % (1 + sum(1 for t in r.boots if t.startswith('c')))
    r.note('again: start %s after %s' % (tag, ', '.join(r.boots)))
    r.serial = os.path.join(r.dir, 'serial-%s.log' % tag)
    proc = r.start(tag)
    mode = '9x' if r.p['family'] == '9x' else r.p['watch']
    w = r.make_watcher(mode)
    w.prefix = tag + '-'
    r.watcher = w
    if mode == '9x':
        r.track_usbd(w)
    seen = 0
    booted = False
    w.watch_black = False
    t = time.time()
    last = 0
    pending_install_stop = False
    fault = None
    try:
        while proc.poll() is None:
            lines = q.serial_lines(r.serial)
            for l in lines[seen:]:
                if l.startswith('E0 BOOT'):
                    booted = True
                    w.watch_black = True
                r.on_line(l, w)
            seen = len(lines)
            if any(l.startswith('E0 POWEROFF') for l in lines):
                r.wait_off(proc)
                break
            if time.time() - last > 8:
                w.look()
                last = time.time()
            if not booted and time.time() - t > 1500:
                r.shot('%s-noboot' % tag)
                r.note('%s: no BOOT line in 1500 s' % tag)
                break
            if time.time() - t > a.deadline:
                # The evidence before QEMU is ended: the screen and what
                # the guest said last.
                r.shot('%s-deadline' % tag)
                r.note('%s: %d s deadline; last guest lines: %s' % (tag, a.deadline, ' / '.join(lines[-5:])))
                break
            time.sleep(2)
    except run_e0.screens.GuestFault as e:
        fault = e
    except PendingInstall as e:
        pending_install_stop = True
        r.note('stopped: %s' % e)
    finally:
        if proc.poll() is None:
            r.shot('%s-end' % tag)
        q.stop_qemu(proc, r.qmp)
        r.note('again: start %s ended (exit %s)' % (tag, proc.returncode))
        r.finish()
    if fault is not None:
        r.note(str(fault))
        return 1
    return verdict(r, r.ended(), pending_install_stop)


def leg_argv(a):
    """The leg arguments of "all", passed on to each "one"."""
    out = []
    if a.legs:
        out += ['--legs', a.legs]
    if a.legs_only:
        out.append('--legs-only')
    out += ['--flavour', a.flavour]
    for k in ('rdcudev', 'ftdi', 'dbgview', 'ctllen'):
        if getattr(a, k):
            out += ['--' + k, getattr(a, k)]
    return out


def add_leg_args(p, skip=()):
    """The leg arguments Matrix.prepare_legs reads. Every "one" parser of a
    rig built on Matrix adds them; a rig that already has an option of the
    same name passes it in skip and keeps its own."""
    opts = (
        ('--legs', dict(help='the legs after phase 4 (README.md, "The legs"): all, or names with commas')),
        ('--legs-only', dict(action='store_true', help='phase 1, then the legs: phases 2 to 4 left out')),
        ('--flavour', dict(choices=('release', 'qemu'), default='release',
                           help="the package's flavour; the inject legs need qemu (default release)")),
        ('--rdcudev', dict(help="tests/guests/rdcu-nt's build folder (x86 and amd64 RDCUDEV.EXE)")),
        ('--ftdi', dict(help="FTDI's driver folder (ftdibus.inf, ftdiport.inf and their files)")),
        ('--dbgview', dict(help="DebugView's Dbgview.exe")),
        ('--ctllen', dict(help="build-ctllen.cmd's output folder (ctllen.sys, ctllen.inf)")),
    )
    for name, kw in opts:
        if name not in skip:
            p.add_argument(name, **kw)


def run_all(a):
    bases = {}
    with open(a.bases) as f:
        for line in f:
            parts = line.split()
            if parts and not parts[0].startswith('#'):
                bases[parts[0]] = parts[1:]
    names = [g for g in (a.guests.split(',') if a.guests else ORDER) if g in bases]
    os.makedirs(a.work, exist_ok=True)
    waiting = list(names)
    running = {}
    exits = {}
    port0 = a.port
    slots = list(range(a.jobs))
    while waiting or running:
        while waiting and slots:
            g = waiting.pop(0)
            s = slots.pop(0)
            port = port0 + run_e0.PORT_SPAN * s
            cmd = [sys.executable, os.path.abspath(__file__), 'one', '--guest', g, '--base', bases[g][0],
                   '--package', a.package, '--e0cm', a.e0cm, '--work', a.work, '--port', str(port),
                   '--qemu', a.qemu] + leg_argv(a)
            if getattr(a, 'e0help', None):
                cmd += ['--e0help', a.e0help]
            if len(bases[g]) > 1:
                cmd += ['--cdrom', bases[g][1]]
            log = open(os.path.join(a.work, 'run-%s.log' % g), 'w')
            running[g] = (subprocess.Popen(cmd, stdout=log, stderr=subprocess.STDOUT), s, log)
            print('started %s on ports %d' % (g, port), flush=True)
        time.sleep(20)
        for g in list(running):
            p, s, log = running[g]
            if p.poll() is not None:
                log.close()
                slots.append(s)
                del running[g]
                exits[g] = p.returncode
                print('%s ended, exit %s' % (g, p.returncode), flush=True)
    summary(a.work)
    fixtures = []
    bad = []
    for g in names:
        d = os.path.join(a.work, g)
        rec = {}
        try:
            with open(os.path.join(d, 'result.json')) as f:
                rec = json.load(f)
        except (OSError, ValueError):
            pass
        if exits.get(g) == FIXTURE_EXIT or fixture_failure(rec):
            fixtures.append(g)
        if exits.get(g) == FIXTURE_EXIT:
            continue
        ended = any(l.startswith('E0 END') for l in rec.get('lines', []))
        if exits.get(g) != 0 or not ended:
            bad.append(g)
    if fixtures:
        print('fixture failures: %s' % ', '.join(fixtures), flush=True)
    missing = [g for g in (a.guests.split(',') if a.guests else ORDER) if g not in bases]
    if missing:
        print('no base named for: %s' % ', '.join(missing), flush=True)
    if bad or missing:
        if bad:
            print('failed or incomplete readings: %s' % ', '.join(bad), flush=True)
        return 1
    return FIXTURE_EXIT if fixtures else 0


def check_package(folder):
    """Stops before any guest starts when --package is not make_pkg.py's
    folder: the legs run the installer from PKG/tools/rdcuinst and the
    driver from PKG/nt-x86 and PKG/98-me. scripts/make-packages.ps1's
    out/pkg has one folder per flavour and no RDCUINST.EXE."""
    need = ('tools/rdcuinst/RDCUINST.EXE', 'nt-x86/rdcuxhci.inf', 'nt-x86/rdcuxhci.sys',
            '98-me/rdcuxhci.inf', '98-me/rdcuxhci.sys', 'PACKAGE.TXT')
    gone = [n for n in need if not os.path.isfile(os.path.join(folder, *n.split('/')))]
    if gone:
        raise SystemExit("%s is not tests/guests/installer/make_pkg.py's folder: no %s"
                         % (folder, ', '.join(gone)))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    qemu = shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64'
    o = sub.add_parser('one')
    o.add_argument('--guest', required=True, choices=ORDER)
    o.add_argument('--base', required=True)
    o.add_argument('--package', required=True)
    o.add_argument('--e0cm', required=True)
    o.add_argument('--e0help', help='pinned E0HELP.EXE for the Win32 logon helper')
    o.add_argument('--work', required=True)
    o.add_argument('--port', type=int, required=True)
    o.add_argument('--cdrom')
    o.add_argument('--qemu', default=qemu)
    o.add_argument('--layout', choices=('qwerty', 'dvorak'))
    o.add_argument('--xhci98', help="the control reading: xHCI98's release folder (INSTALL.BAT at its top)")
    add_leg_args(o)
    o.add_argument('--uas-copy', action='store_true', help='install-gate SuperSpeed copy on Windows Me')
    al = sub.add_parser('all')
    al.add_argument('--bases', required=True)
    al.add_argument('--package', required=True)
    al.add_argument('--e0cm', required=True)
    al.add_argument('--e0help', help='pinned E0HELP.EXE for the Win32 logon helper')
    al.add_argument('--work', required=True)
    al.add_argument('--guests')
    al.add_argument('--jobs', type=int, default=3, choices=(1, 2, 3),
                    help='readings at once, 1 to 3 (default 3)')
    al.add_argument('--port', type=int, default=48900)
    al.add_argument('--qemu', default=qemu)
    add_leg_args(al)
    g = sub.add_parser('again')
    g.add_argument('--guest', required=True, choices=ORDER)
    g.add_argument('--base', required=True)
    g.add_argument('--package', required=True)
    g.add_argument('--e0cm', required=True)
    g.add_argument('--work', required=True)
    g.add_argument('--port', type=int, required=True)
    g.add_argument('--cdrom')
    g.add_argument('--qemu', default=qemu)
    g.add_argument('--layout', choices=('qwerty', 'dvorak'))
    g.add_argument('--xhci98', help="the control reading: xHCI98's release folder (INSTALL.BAT at its top)")
    g.add_argument('--deadline', type=int, default=3600,
                   help='seconds after which the start is ended, BOOT seen or not (default 3600)')
    add_leg_args(g)
    s = sub.add_parser('summary')
    s.add_argument('--work', required=True)
    a = ap.parse_args()
    if a.cmd in ('one', 'again', 'all'):
        check_package(a.package)
    if getattr(a, 'xhci98', None) and not os.path.isfile(os.path.join(a.xhci98, 'INSTALL.BAT')):
        raise SystemExit('no INSTALL.BAT in ' + a.xhci98)
    if a.cmd == 'one':
        return one(a)
    if a.cmd == 'again':
        return again(a)
    if a.cmd == 'all':
        return run_all(a)
    summary(a.work)
    return 0


if __name__ == '__main__':
    sys.exit(main())
