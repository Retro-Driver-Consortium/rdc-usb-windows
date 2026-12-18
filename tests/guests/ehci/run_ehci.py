"""The rdcuehci readings on Windows 2000 SP3 and Windows XP (README.md):
a qcow2 overlay of an installed image, QEMU started headless with QMP,
an ICH9 set (ich9-usb-ehci1 with ich9-usb-uhci1 to 3 as its companions), a
full-speed keyboard on a companion's port and a high-speed stick on the
EHCI, this project's driver installed from rdcuehci.inf on the medium,
and the reading judged by ehci_eval.py: the controller and its root hub,
the companions' devices as they were, the keyboard's token, the stick
written and read back, and the image's own log.

  python run_ehci.py one --guest 2000|xp --base IMAGE --package FOLDER
                         --tool FOLDER --work FOLDER --port N
                         [--qemu EXE] [--layout qwerty|dvorak]
                         [--flavour qemu|release] [--device stick|uas] [--uas-pkg DIR]
                         [--fail-start] [--tree RDCUTR32.EXE]
  python run_ehci.py check --dir FOLDER

--package is a package's folder with nt-x86\\rdcuehci.inf and
rdcuehci.sys (scripts\\make-packages.ps1's out\\pkg\\<flavour>), or that
family folder itself; --tool holds RDCUDEV.EXE (tests/guests/rdcu-nt's
build-rdcudev.cmd output, x86) or x86\\RDCUDEV.EXE within it. --flavour
names the package's flavour; the qemu flavour writes the driver's log to
port 0xE9, which the release flavour does not (the log checks are then
not read).

The base image is only read; everything else is written under
<work>/<guest>. The method, the machine and the host's answers are
tests/guests' (run_e0.py and screens.py): the same machine for each
system, a medium made by QEMU's vvfat driver over a folder, a stick made
from a folder by qemu-img, COM1 to a file, port 0xE9 to another, the
keyboard bound to the display so that keys sent to that console reach the
USB keyboard alone, and the dialogs the host knows answered as they come.

The reading takes two starts, each cold (-action reboot=shutdown: a
restart ends QEMU and the host starts again):

  b1  install: RDCUDEV havedisk of PKG\\RDCUEHCI.INF on the EHCI,
      then the tree, the controller, the root hub and the service
  b2  read: the tree, the controllers, the keyboard's token, the stick
      written and read, the shutdown

Exit: 0 every required check passed, 2 the reading ended and a required
check failed or was not read, 1 it did not end, 4 a file is missing or an
argument is not taken.
"""

import argparse
import hashlib
import json
import os
import random
import re
import shutil
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..'))
import qemuguest as q      # noqa: E402
import screens             # noqa: E402
import ehci_eval as E      # noqa: E402
from rigcore import sfr    # noqa: E402

GUEST = os.path.join(HERE, 'guest')

# The machine each base was installed under: run_e0.py's 2000 and xp
# profiles (tests/guests/README.md). XP's Standard PC HAL stops at "It is
# now safe to turn off your computer", so QEMU does not end by itself; the
# host ends it once that message is read on the screen
# (screens.poweroff_screen, from the rig's own captures) and the disk is
# still, which is how the switch-off is seen. No capture of 2000's last
# screen was kept, so the host never ends a 2000 guest: a 2000 start is
# seen off only when QEMU ends by itself with exit 0. The accelerator is TCG, as the
# earlier readings of this driver were.
PROFILES = {
    '2000': dict(name='Windows 2000 SP3',
                 hw=['-machine', 'pc,acpi=off', '-cpu', 'pentium3,-apic', '-m', '512',
                     '-rtc', 'base=localtime'],
                 vga='cirrus-vga', layout='dvorak', host_poweroff=True),
    'xp': dict(name='Windows XP',
               hw=['-machine', 'pc', '-cpu', 'pentium3', '-smp', '1', '-m', '1024',
                   '-rtc', 'base=localtime'],
               vga='VGA', layout='dvorak', host_poweroff=True),
}
ORDER = ['2000', 'xp']

# The starts a phase may use: a start that ends before the guest has switched
# off is tried again from cold (--starts changes it).
STARTS = 3

# QEMU's ICH9 set: the EHCI at 00:1d.7 and its three UHCI companions at
# 00:1d.0 to 00:1d.2, the companions' ports routed from the EHCI's (vm9x.py
# and docs/testing/rdcuhcd-ehci-ohci.md).
ICH9 = ['-device', 'ich9-usb-ehci1,id=ehci,addr=1d.7,multifunction=on',
        '-device', 'ich9-usb-uhci1,masterbus=ehci.0,firstport=0,addr=1d.0,multifunction=on',
        '-device', 'ich9-usb-uhci2,masterbus=ehci.0,firstport=2,addr=1d.1,multifunction=on',
        '-device', 'ich9-usb-uhci3,masterbus=ehci.0,firstport=4,addr=1d.2,multifunction=on']

# The devices, present from power-on at every start: the keyboard on port
# 1 at full speed, which the companions' own driver serves, and the stick
# on port 3 at high speed, which the EHCI serves. QEMU's HID devices are
# high speed by default, so the keyboard alone takes usb_version=1; its
# usb-storage is a USB 2.0 device already and has no usb_version property
# (QEMU 11.1.0 refuses one), and on the EHCI it runs at high speed.
DEVICES = ['-device', 'usb-kbd,id=ehkbd,bus=ehci.0,port=1,display=ehvga,usb_version=1',
           '-device', 'usb-storage,id=ehstick,bus=ehci.0,port=3,drive=st0,removable=on,'
                       'serial=EHSTICK0001']


class Rig(object):
    def __init__(self, a):
        self.a = a
        self.p = PROFILES[a.guest]
        self.layout = a.layout or self.p['layout']
        self.dir = os.path.join(os.path.abspath(a.work), a.guest)
        self.shots = os.path.join(self.dir, 'screens')
        self.qmp = a.port
        self.vnc = a.port + 1 - 5900
        self.qemu = a.qemu
        self.qimg = os.path.join(os.path.dirname(a.qemu), 'qemu-img.exe')
        if not os.path.exists(self.qimg):
            self.qimg = 'qemu-img'
        self.boots = []
        self.read_boots = []
        self.offs = {}
        self.exits = {}
        self.tokens = []
        self.t0 = time.time()

    # ------------------------------------------------------------ record

    def note(self, text):
        line = '%7.0f s  %s' % (time.time() - self.t0, text)
        print('[%s] %s' % (self.a.guest, line), flush=True)
        with open(os.path.join(self.dir, 'host.log'), 'a') as f:
            f.write(line + '\n')

    def shot(self, name):
        return q.shot(self.qmp, os.path.join(self.shots, name + '.png'),
                      os.path.join(self.dir, 'g.ppm'))

    # ------------------------------------------------------------ set-up

    def prepare(self):
        if os.path.exists(self.dir):
            raise SystemExit('%s exists already: a reading starts from a new folder' % self.dir)
        pkg = family(self.a.package)
        tool = rdcudev(self.a.tool)
        uas = uas_files(self.a.uas_pkg) if self.a.device == 'uas' else []
        os.makedirs(self.shots)
        fmt = q.image_format(self.qimg, self.a.base)
        self.disk = os.path.join(self.dir, 'disk.qcow2')
        q.new_overlay(self.qimg, self.a.base, fmt, self.disk)
        self.note('overlay %s over %s (%s)' % (self.disk, os.path.basename(self.a.base), fmt))
        m = os.path.join(self.dir, 'medium')
        os.makedirs(os.path.join(m, 'PKG'))
        os.makedirs(os.path.join(m, 'RDATA'))
        for f in os.listdir(GUEST):
            shutil.copy(os.path.join(GUEST, f), m)
        shutil.copy(tool, os.path.join(m, 'RDCUDEV.EXE'))
        for f in os.listdir(pkg):
            # Files only: a release package's nt-x86 also holds the connection manager's folder, which this
            # reading does not install.
            if os.path.isfile(os.path.join(pkg, f)):
                shutil.copy(os.path.join(pkg, f), os.path.join(m, 'PKG', f))
        for path in uas:
            shutil.copy(path, os.path.join(m, 'PKG', os.path.basename(path)))
        if self.a.tree:
            # The Tree for the settings or failed-start reading.
            shutil.copy(self.a.tree, os.path.join(m, 'RDCUTR32.EXE'))
        rnd = random.Random()
        copy_bytes = getattr(self.a, 'copy_mib', 1) << 20
        with open(os.path.join(m, 'RDATA', 'RAND.BIN'), 'wb') as f:
            f.write(rnd.randbytes(copy_bytes))
        src = os.path.join(self.dir, 'stick-src')
        os.makedirs(src)
        with open(os.path.join(src, 'TESTDATA.BIN'), 'wb') as f:
            f.write(rnd.randbytes(copy_bytes))
        shutil.copy(os.path.join(src, 'TESTDATA.BIN'), os.path.join(m, 'RDATA'))
        if self.a.fail_start:
            open(os.path.join(m, 'FAILSTART.TXT'), 'wb').close()
        if getattr(self.a, 'poll_only', False):
            open(os.path.join(m, 'POLL.TAG'), 'wb').close()
        self.medium = m
        self.stick = os.path.join(self.dir, 'stick.qcow2')
        q.make_fat_image(self.qimg, src, self.stick)
        self.pkg = {}
        for f in sorted(os.listdir(os.path.join(m, 'PKG'))):
            self.pkg[f] = q.sha256_file(os.path.join(m, 'PKG', f))
        if self.a.tree:
            # the Tree that was read, as the Windows 95 runner names it
            self.pkg['tree:RDCUTR32.EXE'] = q.sha256_file(os.path.join(m, 'RDCUTR32.EXE'))
        self.note('medium %s; stick %s (FAT16, TESTDATA.BIN); package %s' % (m, self.stick, self.pkg))

    def qemu_args(self, tag):
        a = list(self.p['hw'])
        a += ['-name', 'ehci-' + self.a.guest, '-nic', 'none',
              '-vga', 'none', '-device', '%s,id=ehvga,addr=0x2' % self.p['vga'],
              '-display', 'none', '-vnc', '127.0.0.1:%d' % self.vnc,
              '-qmp', 'tcp:127.0.0.1:%d,server=on,wait=off' % self.qmp,
              '-monitor', 'none', '-parallel', 'none',
              '-serial', 'file:' + os.path.join(self.dir, 'serial-%s.log' % tag),
              '-chardev', 'file,id=dbg,path=' + os.path.join(self.dir, 'debugcon-%s.log' % tag),
              '-device', 'isa-debugcon,iobase=0xe9,chardev=dbg',
              '-action', 'reboot=shutdown',
              '-drive', 'if=none,id=hd0,format=qcow2,file=' + self.disk,
              '-device', 'ide-hd,drive=hd0,bus=ide.0,unit=0',
              '-drive', 'if=none,id=md0,format=raw,snapshot=on,file=fat:16:' + self.medium,
              '-device', 'ide-hd,drive=md0,bus=ide.0,unit=1',
              '-drive', 'if=none,id=st0,format=qcow2,file=' + self.stick]
        devices = DEVICES if self.a.device == 'stick' else DEVICES[:2] + [
            '-device', 'usb-uas,id=ehuas,bus=ehci.0,port=3,serial=EHUAS0001',
            '-device', 'scsi-hd,bus=ehuas.0,scsi-id=0,lun=0,drive=st0']
        a += ICH9 + devices + ['-boot', 'order=c']
        if getattr(self.a, 'msd_trace', False):
            a += q.msd_trace_args(self.dir, tag)
        return a

    def start(self, tag):
        for port in (self.qmp, self.vnc + 5900):
            if not q.port_free(port):
                raise RuntimeError('port %d is in use' % port)
        # guest None: the accelerator is the profile's own, TCG for both.
        p = q.start_qemu(self.qemu, self.qemu_args(tag), self.dir, tag, self.qmp, guest=None)
        self.note('boot %s started, pid %d' % (tag, p.pid))
        self.boots.append(tag)
        return p

    # ------------------------------------------------------------ the guest

    def run_box(self, text):
        q.send_chord(self.qmp, 'esc')
        time.sleep(2)
        q.send_chord(self.qmp, 'meta_l-r', self.layout)
        time.sleep(5)
        q.send_text(self.qmp, text, self.layout)
        time.sleep(1)
        q.send_chord(self.qmp, 'ret')

    def desktop(self, proc, tag, minimum=120, limit=1200):
        """Waits for a still screen after at least `minimum` seconds (a
        boot's own splash is still too), then, on 2000, Enter once for the
        logon box (Administrator, no password) or the base's first-start
        message; a Restart it gives ends QEMU and the next attempt starts
        again."""
        t = time.monotonic()
        scratch = os.path.join(self.dir, 'g.ppm')
        while time.monotonic() - t < limit:
            if proc.poll() is not None:
                return False
            if time.monotonic() - t < minimum:
                # Leave the CPU to QEMU during the base's timing-sensitive boot.
                time.sleep(2)
            elif q.settled(self.qmp, scratch, 8):
                break
            else:
                time.sleep(2)
        else:
            self.shot(tag + '-noscreen')
            self.note('%s: no still screen in %d s' % (tag, limit))
            return False
        if proc.poll() is not None:
            return False
        if self.a.guest == '2000':
            # Restarting from the known base error ends QEMU. Give it time
            # to exit without mistaking the unchanged error screen for a desktop.
            restart = self.enter_logon(tag)
            t = time.monotonic()
            while time.monotonic() - t < (30 if restart else 240):
                if proc.poll() is not None:
                    return False
                if not restart and q.settled(self.qmp, scratch, 8):
                    break
                time.sleep(2)
            else:
                self.shot(tag + '-noscreen')
                return False
        if proc.poll() is not None:
            return False
        self.shot(tag + '-desktop')
        return True

    def enter_logon(self, tag):
        self.shot(tag + '-logon')
        q.send_chord(self.qmp, 'ret')
        self.note('%s: Enter sent for the logon box or the base\'s first-start message' % tag)

    def start_phase(self, phase):
        """The guest script typed into Start, Run: the medium's letter
        (D, then E) and both layouts tried until the phase says it runs."""
        layouts = [self.layout] + [l for l in ('qwerty', 'dvorak') if l != self.layout]
        for lay in layouts:
            self.layout = lay
            for letter in ('D', 'E'):
                self.run_box('%s:\\EHLEG.CMD %s %s' % (letter, letter, phase) + (' uas' if self.a.device == 'uas' else ''))
                t = time.time()
                while time.time() - t < 60:
                    if any(l.startswith('EH PHASE ' + phase) for l in q.serial_lines(self.serial, 'EH ')):
                        self.note('%s: guest script on %s:, layout %s' % (phase, letter, lay))
                        return True
                    time.sleep(3)
                self.shot('run-%s-%s-%s' % (phase, letter, lay))
            self.note('%s: no EH PHASE line with layout %s' % (phase, lay))
        return False

    def type_kbd(self, token):
        """The token typed into Start, Run through the USB keyboard alone
        (the keyboard is bound to the display, so the console's keys reach
        no other), the medium's letter and both layouts tried."""
        self.note('kbd: typing token %s through the USB keyboard' % token)
        layouts = [self.layout] + [l for l in ('qwerty', 'dvorak') if l != self.layout]
        for lay in layouts:
            for letter in ('D', 'E'):
                q.console_chord(self.qmp, 'ehvga', 'esc', lay)
                time.sleep(2)
                q.console_chord(self.qmp, 'ehvga', 'meta_l-r', lay)
                time.sleep(6)
                self.shot('kbd-run-%s-%s' % (letter, lay))
                q.console_text(self.qmp, 'ehvga', '%s:\\EHKBD.CMD %s' % (letter, token), lay)
                time.sleep(1)
                q.console_chord(self.qmp, 'ehvga', 'ret', lay)
                t = time.time()
                while time.time() - t < 60:
                    if any(l.startswith('EH CHECK kbd ') for l in q.serial_lines(self.serial, 'EH ')):
                        self.note('kbd: the guest saw the token')
                        return True
                    time.sleep(3)
                self.shot('kbd-after-%s-%s' % (letter, lay))
        self.note('kbd: the token did not arrive')
        return False

    def on_line(self, l):
        self.note('guest: ' + l)
        if l.startswith('EH WANT kbd'):
            token = 'K%06d' % random.randrange(10 ** 6)
            self.tokens.append(token)
            self.type_kbd(token)

    def wait_off(self, proc, seconds=420):
        """Waits for the guest to switch off: QEMU ends by itself with exit 0, or XP's
        Standard PC HAL shows "It is now safe to turn off your computer"
        (screens.poweroff_screen reads the message itself) with the disk
        still, and the host ends QEMU. A guest that hangs on any other
        still screen, text or not, is not off, and the wait times out."""
        t = time.time()
        last = None
        quiet = 0
        while time.time() - t < seconds:
            if proc.poll() is not None:
                # QEMU ended by itself: off only on exit 0, the guest's own
                # switch-off; a crash (any other code) is not.
                return E.clean_exit(proc.poll())
            time.sleep(5)
            if self.p.get('host_poweroff') and time.time() - t > 60:
                try:
                    w = [d['stats']['wr_operations'] for d in q.qmp(self.qmp, 'query-blockstats')
                         if d.get('device') == 'hd0'][0]
                except Exception:
                    w = None
                if w is not None and w == last and q.settled(self.qmp, os.path.join(self.dir, 'g.ppm'), 5):
                    try:
                        off_screen = screens.poweroff_screen(q.grab(self.qmp, os.path.join(self.dir, 'g.ppm')))
                    except Exception:
                        off_screen = False
                    quiet = E.host_poweroff_step(quiet, True, True, off_screen)
                else:
                    quiet = E.host_poweroff_step(quiet, False, False, False)
                last = w
                if quiet >= 4:
                    self.shot('poweroff-%s' % self.boots[-1])
                    if proc.poll() is not None:
                        # QEMU ended by itself during the capture: its
                        # own code decides, not the host's stop.
                        return E.clean_exit(proc.poll())
                    self.host_off = True
                    q.stop_qemu(proc, self.qmp)
                    self.note('guest still after its shut down: QEMU ended by the host')
                    return True
        return E.clean_exit(proc.poll())

    # ------------------------------------------------------------ one start

    def attempt(self, tag, phase):
        """One cold start: the desktop, the Found New Hardware wizard
        cancelled (and later ones walked), the guest script run, the guest
        answered as it asks, the shutdown. Returns True when the guest said
        END and POWEROFF in this start and was seen to switch off; the
        lines alone are the request, not the switch-off."""
        self.serial = os.path.join(self.dir, 'serial-%s.log' % tag)
        if phase in ('read', 'failstart'):
            self.read_boots.append(tag)
        proc = self.start(tag)
        w = screens.Watcher(self.qmp, self.layout, 'xp', self.shots, self.note,
                            any_size_logo=(self.a.guest == 'xp'))
        w.prefix = tag + '-'
        seen = 0
        ok = False
        self.host_off = False
        try:
            if not self.desktop(proc, tag):
                if proc.poll() is None:
                    self.shot(tag + '-nodetop')
                    self.note('%s: the desktop was not reached' % tag)
                return False
            self.note('%s: cancel the controller\'s Found New Hardware wizard: %s' % (tag, w.cancel_fnh(4)))
            # A later wizard (the root hub's, after the install) is walked
            # with its defaults; the unsigned-driver questions are answered
            # by the same watcher. XP's box is the Hardware Installation
            # warning, and the base runs at 640x480, so the watcher is told
            # to find it at any size (screens.xp_logo).
            w.fnh = True
            if not self.start_phase(phase):
                self.shot(tag + '-nophase')
                return False
            # The watcher answers in the layout the phase was found to run
            # in: made before it, it held the start's first guess, and a
            # Continue Anyway given as Alt+C in the other layout reached no
            # button, so the install waited on its box (issue 0033).
            w.layout = self.layout
            t = time.time()
            last_look = 0
            while proc.poll() is None:
                lines = q.serial_lines(self.serial, 'EH ')
                for l in lines[seen:]:
                    self.on_line(l)
                seen = len(lines)
                if any(l.startswith('EH POWEROFF') for l in lines):
                    break
                if time.time() - last_look > 8:
                    try:
                        w.look()
                    except (OSError, q.QmpError):
                        if proc.poll() is None:
                            raise
                        # Shutdown can close QMP during a wizard capture.
                        break
                    last_look = time.time()
                    if w.boot:
                        # The guest restarted mid-phase (a driver install
                        # that reboots it): this start cannot reach its
                        # end, so it ends here and attempts() tries a cold
                        # start.
                        self.note('%s: the guest restarted (its boot screen), the phase ends' % tag)
                        break
                if time.time() - t > 1800:
                    self.shot(tag + '-deadline')
                    self.note('%s: 1800 s after the phase started' % tag)
                    break
                time.sleep(2)
            # The guest can finish while the watcher is inside QMP.
            lines = q.serial_lines(self.serial, 'EH ')
            for l in lines[seen:]:
                self.note('guest: ' + l)
            poweroff = any(l.startswith('EH POWEROFF') for l in lines)
            # QEMU that ended by itself counts as the switch-off only on
            # exit 0; a crash after POWEROFF is not a shutdown seen.
            qemu_ended = E.clean_exit(proc.poll())
            if proc.poll() is not None and not qemu_ended:
                self.note('%s: QEMU ended with exit %s, not a switch-off' % (tag, proc.poll()))
            waited = False
            if not qemu_ended and not w.boot:
                waited = self.wait_off(proc)
            off = E.switched_off(poweroff, qemu_ended, w.boot, waited)
            self.offs[tag] = off
            ok = poweroff and off
        finally:
            # The start's end as the record keeps it (qemu_exits): QEMU's
            # own exit code where it ended by itself, a crash included, at
            # whatever point of the start; 'host' where the host ended it
            # (at the safe-to-power-off screen, or at the start's end). The
            # state is read again after the last capture, just before the
            # stop: a QEMU that ended during the capture keeps its code.
            if proc.poll() is None:
                self.shot(tag + '-end')
            code = proc.poll()
            self.exits[tag] = 'host' if (self.host_off or code is None) else code
            q.stop_qemu(proc, self.qmp)
            self.note('boot %s ended (exit %s)' % (tag, proc.returncode))
        return ok

    def all_lines(self):
        out = []
        for tag in self.boots:
            out += q.serial_lines(os.path.join(self.dir, 'serial-%s.log' % tag), 'EH ')
        return out

    # ------------------------------------------------------------ the reading

    def run(self):
        try:
            self.prepare()
        except SystemExit as e:
            print(str(e))
            return 4
        except Exception as e:
            print('prepare: %s' % e)
            return 4
        install = self.attempts('b1', 'install')
        self.note('install: %s' % ('ended' if install else 'did not end'))
        if install:
            phase = 'failstart' if self.a.fail_start else 'read'
            read = self.attempts('b2', phase)
            self.note('%s: %s' % (phase, 'ended' if read else 'did not end'))
        return self.finish()

    def attempts(self, tag, phase):
        """The start, repeated under a new tag when QEMU ends before the
        guest has switched off (a restart, as 2000's first-start message
        gives when its Restart is pressed)."""
        names = start_names(tag, getattr(self.a, 'starts', STARTS))
        uas_restarted = False
        for name in names:
            self.note('%s: start %s' % (phase, name))
            if self.attempt(name, phase):
                lines = q.serial_lines(self.serial, 'EH ') if (
                    phase == 'read' and getattr(self.a, 'device', 'stick') == 'uas') else []
                if E.parse_exits(lines).get('uas-havedisk') == 3:
                    if uas_restarted:
                        self.note('uas: restart still needed after the extra cold start')
                        return False
                    uas_restarted = True
                    # One extra start even when --starts was exhausted.
                    if name == names[-1]:
                        names.append(tag + '-uas')
                    self.note('uas: restart needed; repeat read from cold once')
                    continue
                return True
        return False

    # ------------------------------------------------------------ the record

    def logs(self, boots):
        """Every EH LOG-BEGIN ... EH LOG-END block of every start, by name
        (a name seen twice keeps both, the later under name#2)."""
        out = {}
        for tag in boots:
            try:
                with open(os.path.join(self.dir, 'serial-%s.log' % tag), 'rb') as f:
                    text = f.read().decode('latin-1').replace('\x00', '')
            except OSError:
                continue
            cur = None
            buf = []
            for raw in text.split('\n'):
                line = raw.rstrip('\r')
                if line.startswith('EH LOG-BEGIN '):
                    cur = line.split(' ', 2)[2].strip()
                    buf = []
                elif line.startswith('EH LOG-END ') and cur:
                    name = cur
                    i = 2
                    while name in out:
                        name = '%s#%d' % (cur, i)
                        i += 1
                    out[name] = '\n'.join(buf)
                    cur = None
                elif cur is not None:
                    buf.append(line)
        return out

    def readback(self):
        try:
            b = q.fat_read_file(self.qimg, self.stick, E.STICK_FILE, self.dir)
        except Exception as e:
            self.note('stick read-back failed: %s' % e)
            return None
        return None if b is None else hashlib.sha256(b).hexdigest()

    def finish(self):
        serial = self.all_lines()
        debug = {}
        for tag in self.boots:
            try:
                with open(os.path.join(self.dir, 'debugcon-%s.log' % tag), 'rb') as f:
                    debug[tag] = f.read().decode('latin-1')
            except OSError:
                debug[tag] = ''
        back = None if self.a.fail_start else self.readback()
        want = q.sha256_file(os.path.join(self.medium, 'RDATA', 'RAND.BIN'))
        read_boot = self.read_boots[-1] if self.read_boots else None
        read_lines = q.serial_lines(os.path.join(self.dir, 'serial-%s.log' % read_boot), 'EH ') if read_boot else []
        # Failed-start evidence must come from one read attempt.
        log_boots = ([b for b in self.boots if b not in self.read_boots or b == read_boot]
                     if self.a.fail_start else self.boots)
        rec = {
            'profile': self.a.guest,
            'device': self.a.device,
            'flavour': self.a.flavour,
            'tree': bool(self.a.tree),
            'poll_only': getattr(self.a, 'poll_only', False),
            'base': os.path.basename(self.a.base),
            'boots': self.boots,
            'package_files': self.pkg,
            'rand_sha256': want,
            'readback': {E.STICK_FILE: back},
            'tokens': self.tokens,
            'lines': serial,
            'read_lines': read_lines,
            'read_boot': read_boot,
            'shutdowns': dict(self.offs),
            'qemu_exits': dict(self.exits),
            'logs': self.logs(log_boots),
            'debugcon': debug,
            'qemu_args': self.qemu_args('<tag>'),
            'layout': self.layout,
        }
        if self.a.fail_start:
            rec['fail_start'] = True
            rec['sfr_version'] = sfr.repo_version(os.path.join(HERE, '..', '..', '..'))
        res = E.evaluate(rec)
        rec['checks'] = res
        rec['verdict'] = E.verdict(res)
        with open(os.path.join(self.dir, 'result.json'), 'w') as f:
            json.dump(rec, f, indent=1)
        text = E.summary(res) + '\n'
        with open(os.path.join(self.dir, 'summary.txt'), 'w') as f:
            f.write(text)
        print('\n' + text, flush=True)
        self.note('reading %s' % ('ended (EH END seen)' if any(l == 'EH END' for l in serial)
                                  else 'did not reach its end'))
        return E.verdict(res)


def start_names(tag, count):
    """The names of a phase's starts: the tag, then the tag with b, c and
    on (b1, b1b, b1c, ...), count of them, at most 26."""
    if count < 1 or count > 26:
        raise SystemExit('--starts takes 1 to 26, not %d' % count)
    return [tag] + [tag + chr(ord('a') + i) for i in range(1, count)]


def family(package):
    """The package's x86 family folder: nt-x86 with rdcuehci.inf, or the
    package folder itself when it is that family folder."""
    for cand in (os.path.join(package, 'nt-x86'), package):
        names = set(f.upper() for f in os.listdir(cand)) if os.path.isdir(cand) else set()
        if 'RDCUEHCI.INF' in names and 'RDCUEHCI.SYS' in names:
            return cand
    raise SystemExit('%s has no nt-x86 (or own) rdcuehci.inf and rdcuehci.sys' % package)


def uas_files(folder):
    """The two UAS package files, case ignored for lookup, names kept."""
    names = {f.upper(): f for f in os.listdir(folder)} if folder and os.path.isdir(folder) else {}
    wanted = ('RDCUAS.INF', 'RDCUAS.SYS')
    if not all(n in names and os.path.isfile(os.path.join(folder, names[n])) for n in wanted):
        raise SystemExit('--uas-pkg must hold RDCUAS.INF and RDCUAS.SYS')
    return [os.path.join(folder, names[n]) for n in wanted]


def rdcudev(tool):
    for cand in (os.path.join(tool, 'RDCUDEV.EXE'), os.path.join(tool, 'x86', 'RDCUDEV.EXE')):
        if os.path.isfile(cand):
            return cand
    raise SystemExit('%s has no RDCUDEV.EXE (or x86\\RDCUDEV.EXE)' % tool)


def check(a):
    with open(os.path.join(a.dir, 'result.json')) as f:
        rec = json.load(f)
    res = E.evaluate(rec)
    print(E.summary(res))
    return E.verdict(res)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    o = sub.add_parser('one')
    o.add_argument('--guest', required=True, choices=ORDER)
    for n in ('--base', '--package', '--tool', '--work'):
        o.add_argument(n, required=True)
    o.add_argument('--port', type=int, required=True)
    o.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    o.add_argument('--layout', choices=('qwerty', 'dvorak'))
    o.add_argument('--starts', type=int, default=STARTS,
                   help='starts allowed for each phase (default %d); the 2000 base needs more at some loads' % STARTS)
    o.add_argument('--device', choices=('stick', 'uas'), default='stick')
    o.add_argument('--uas-pkg')
    o.add_argument('--msd-trace', action='store_true', help='keep timestamped Bulk-Only trace per boot')
    o.add_argument('--copy-mib', type=int, choices=range(1, 17), default=1, metavar='1..16')
    o.add_argument('--poll-only', action='store_true',
                   help='set RdcUsbInterruptMode to 2 in the XP controller driver key (requires qemu flavour)')
    o.add_argument('--flavour', choices=('qemu', 'release'), default='qemu')
    o.add_argument('--tree', help='RDCUTR32.EXE for the settings or failed-start report reading')
    o.add_argument('--fail-start', action='store_true',
                   help="XP with the qemu package: fail the EHCI's next start, read its record and optional "
                        "Tree report, then restart the controller and read both again (design record 0261)")
    c = sub.add_parser('check')
    c.add_argument('--dir', required=True)
    a = ap.parse_args()
    if a.cmd == 'check':
        return check(a)
    if a.poll_only and a.flavour == 'release':
        ap.error('--poll-only requires --flavour qemu')
    if a.fail_start and (a.guest != 'xp' or a.flavour != 'qemu' or a.device != 'stick' or a.poll_only):
        ap.error('--fail-start requires XP and the qemu flavour, without --device uas or --poll-only')
    start_names('b1', a.starts)
    if a.device == 'uas':
        uas_files(a.uas_pkg)
    if a.poll_only and a.guest != 'xp':
        ap.error('--poll-only requires XP (REG.EXE)')
    for f in (a.base,):
        if not os.path.isfile(f):
            raise SystemExit('missing: ' + f)
    return Rig(a).run()


if __name__ == '__main__':
    sys.exit(main())
