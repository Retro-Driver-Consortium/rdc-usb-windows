"""One leg of the connection manager reading (README.md): rdcucm.sys, the
image of the branch under test, installed by hand on a q35 guest whose
Thunderbolt host is usb4-emu's Alpine Ridge model, and what its log and the
guest's device tree say about the system it found (design record 0025,
section 9, stage 5; legs L1 to L5 of task 2.12; cm_eval.py judges).

  python run_cm.py --leg L1 --images <folder> --rdcudev <RDCUDEV.EXE>
                   --launcher <launch-q35.ps1> --qemu-dll <folder>
                   --work <new folder> --port <qmp port> [--keep <folder>]

--images is a build's folder as scripts/build-wdm.ps1 leaves it: x86\\qemu\\
with cm\\rdcucm.sys, cm\\rdcucm.inf, cm\\rdcucmf.inf and rdcuhlpr.sys (the
qemu flavour: only it mirrors the log to the debug console). The guest is
started from the q35 launcher's own command line (its -DryRun), started
here as this process's child, so that a job's kill reaches it. The base
images are never written: the launcher makes an overlay in --work.

NT guests (L1, L2, L5): start a installs (guest/CMLEG.CMD inst: the NHI by
Have Disk, the four switch ports by Update), start b reads (the device
tree, the enclosure plugged, the tree again, on L2 the enclosure pulled and
the tree once more). 98 SE and ME (L3, L4): start a stages the INF and the
image (guest/CMLEG9.BAT copy), start b is the Add New Hardware wizard, the
files asked for from the medium, start c reads. The verdict is cm_eval.py's.

Exit 0: PASS. Exit 2: FAIL or INCOMPLETE (result.json says which check).
Exit 3: the rig itself failed (nothing is judged). Python 3, standard
library only; QEMU's own tools are the launcher's.
"""

import argparse
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..'))
sys.path.insert(0, HERE)
import qemuguest as q          # noqa: E402
import screens                 # noqa: E402
import cm_eval as E            # noqa: E402

GUEST_DIR = os.path.join(HERE, 'guest')


def overlap(a, b):
    """Whether two folders are one, or one lies inside the other: by their
    real paths and with the file system's case rule (Windows ignores case)."""
    pa = os.path.normcase(os.path.realpath(a))
    pb = os.path.normcase(os.path.realpath(b))
    try:
        return os.path.commonpath([pa, pb]) in (pa, pb)
    except ValueError:
        return False


class RigFault(Exception):
    pass


def patch_inf(data, verbosity, debugview=1):
    """rdcucm.inf's bytes with the log's two values set: the level the leg
    asks for and RdcUsbCmLogDebugView 1 (the emission to the debug console
    only happens with it; rdcu_cm_log.c CmLogApply). The two lines are
    written as a plain REG_DWORD (0x00010001) in place of the INF's
    no-clobber one (0x00010003), so that a value already in the driver key
    is written over and the leg reads what it asked for. Line ends are
    kept."""
    out, n1 = re.subn(rb'HKR,,RdcUsbCmLogVerbosity,0x00010003,\d+',
                      b'HKR,,RdcUsbCmLogVerbosity,0x00010001,' + str(verbosity).encode(), data)
    out, n2 = re.subn(rb'HKR,,RdcUsbCmLogDebugView,0x00010003,\d+',
                      b'HKR,,RdcUsbCmLogDebugView,0x00010001,' + str(debugview).encode(), out)
    if n1 < 1 or n2 < 1:
        raise RigFault('rdcucm.inf has no RdcUsbCmLogVerbosity or RdcUsbCmLogDebugView line to set')
    return out


def make_medium(images, rdcudev, medium, spec, nvment=None):
    """The folder the guest reads (the launcher's -Xfer): CM\\ with the
    image, its INFs (rdcucm.inf patched as above) and the helper, the guest
    tool, and the legs' scripts."""
    if spec.get('arch') == 'amd64':
        return make_medium64(images, rdcudev, medium, spec)
    src = os.path.join(images, 'x86', 'qemu')
    cmdir = os.path.join(src, 'cm')
    for f in (os.path.join(cmdir, 'rdcucm.sys'), os.path.join(cmdir, 'rdcucm.inf'),
              os.path.join(cmdir, 'rdcucmf.inf'), os.path.join(src, 'rdcuhlpr.sys')):
        if not os.path.isfile(f):
            raise RigFault('missing %s (--images must hold x86\\qemu as build-wdm.ps1 leaves it)' % f)
    os.makedirs(os.path.join(medium, 'CM'))
    for f in ('rdcucm.sys', 'rdcucmf.inf'):
        shutil.copy(os.path.join(cmdir, f), os.path.join(medium, 'CM'))
    shutil.copy(os.path.join(src, 'rdcuhlpr.sys'), os.path.join(medium, 'CM'))
    with open(os.path.join(cmdir, 'rdcucm.inf'), 'rb') as f:
        inf = patch_inf(f.read(), spec['verbosity'])
    with open(os.path.join(medium, 'CM', 'rdcucm.inf'), 'wb') as f:
        f.write(inf)
    if spec['family'] == 'nt':
        shutil.copy(rdcudev, os.path.join(medium, 'RDCUDEV.EXE'))
    if spec.get('nvme') == 'nvment' and nvment:
        # NVMENT 3.3's 2000/XP x86 files as its release's bin\2KXP lays them out: nvment.inf at the top,
        # the x86 files under i386\ (the INF's SourceDisksNames.x86 names \i386)
        os.makedirs(os.path.join(medium, 'NVMENT', 'i386'))
        for f in ('nvment.inf', os.path.join('i386', 'nvment.sys'), os.path.join('i386', 'nvmentpp.dll')):
            p = os.path.join(nvment, f)
            if not os.path.isfile(p):
                raise RigFault("missing %s (--nvment must hold NVMENT 3.3's bin\\2KXP files)" % p)
            shutil.copy(p, os.path.join(medium, 'NVMENT', f))
    for f in os.listdir(GUEST_DIR):
        if f.upper().endswith(('.BAT', '.CMD', '.VBS')):
            shutil.copy(os.path.join(GUEST_DIR, f), medium)


def make_medium64(images, rdcudev, medium, spec):
    """The 64-bit legs' medium: images\\amd64 holds the signed package's
    qemu flavour (cm\\ as nt-x64\\cm: rdcucm.sys, rdcucm.inf, rdcucm.cat,
    rdcucmf.inx, rdcucmf.cat) and rdcutest.cer. The INFs stay as signed
    (rdcucmf.inx put back under the name rdcucmf.inf, as make-packages.ps1
    staged it); the log's two values go to CM\\VERB.TXT, which
    CMLEG.CMD inst writes under Services\\RdcUsb, where a value wins over
    the driver key's. rdcudev is the amd64 RDCUDEV.EXE."""
    src = os.path.join(images, 'amd64')
    cmdir = os.path.join(src, 'cm')
    need = [os.path.join(cmdir, f) for f in ('rdcucm.sys', 'rdcucm.inf', 'rdcucm.cat', 'rdcucmf.inx', 'rdcucmf.cat')]
    need.append(os.path.join(src, 'rdcutest.cer'))
    for f in need:
        if not os.path.isfile(f):
            raise RigFault('missing %s (--images must hold amd64\\cm and amd64\\rdcutest.cer for a 64-bit leg)' % f)
    os.makedirs(os.path.join(medium, 'CM'))
    for f in ('rdcucm.sys', 'rdcucm.inf', 'rdcucm.cat', 'rdcucmf.cat'):
        shutil.copy(os.path.join(cmdir, f), os.path.join(medium, 'CM'))
    shutil.copy(os.path.join(cmdir, 'rdcucmf.inx'), os.path.join(medium, 'CM', 'rdcucmf.inf'))
    shutil.copy(os.path.join(src, 'rdcutest.cer'), os.path.join(medium, 'CM'))
    with open(os.path.join(medium, 'CM', 'VERB.TXT'), 'w') as f:
        f.write('%d\n' % spec['verbosity'])
    shutil.copy(rdcudev, os.path.join(medium, 'RDCUDEV.EXE'))
    for f in os.listdir(GUEST_DIR):
        if f.upper().endswith(('.BAT', '.CMD', '.VBS')):
            shutil.copy(os.path.join(GUEST_DIR, f), medium)


def launch_line(a, spec, tag, medium):
    """(exe, args, enclosure spec) from the launcher's own -DryRun, which
    also makes the guest's overlay and the NVMe disk's on the first call."""
    cmd = ['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', a.launcher,
           '-Os', spec['os'], '-Dir', a.dir, '-Qmp', str(a.port), '-Tag', tag,
           '-Usb4', spec.get('usb4', 'tb3ar'), '-Enc', spec.get('enc', 'tb3'), '-Xfer', medium, '-DryRun']
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True)
    if r.returncode != 0:
        raise RigFault('the launcher refused: ' + (r.stderr or r.stdout).strip()[:400])
    lines = [l.strip() for l in r.stdout.splitlines() if l.strip()]
    enc = ''
    cl = ''
    for l in lines:
        if l.startswith('enc:'):
            enc = l[4:].strip()
        elif l.startswith('"') or l.lower().endswith('qemu-system-x86_64.exe') or 'qemu-system' in l:
            cl = l
    if not cl:
        raise RigFault('the launcher printed no command line: ' + r.stdout.strip()[:300])
    parts = [p[1:-1] if len(p) > 1 and p[0] == p[-1] == '"' else p for p in shlex.split(cl, posix=False)]
    return parts[0], parts[1:], enc


class Reading(object):
    def __init__(self, a):
        self.a = a
        self.leg = a.leg
        self.spec = E.LEGS[a.leg]
        self.layout = self.spec['layout']
        self.dir = os.path.join(os.path.abspath(a.work), a.leg)
        a.dir = self.dir
        self.shots = os.path.join(self.dir, 'screens')
        self.medium = os.path.join(self.dir, 'medium')
        self.scratch = os.path.join(self.dir, 'g.ppm')
        self.notes = []
        self.events = {}
        self.proc = None
        self.enc = ''
        self.watcher = None
        self.letter = ''
        self.created = False
        self.plug_ring = ''

    def note(self, line):
        t = '%s %s' % (time.strftime('%H:%M:%S'), line)
        self.notes.append(t)
        print(t, flush=True)

    def shot(self, name):
        return q.shot(self.a.port, os.path.join(self.shots, name + '.png'), self.scratch)

    # ------------------------------------------------------------ starts

    def start(self, tag):
        exe, args, enc = launch_line(self.a, self.spec, tag, self.medium)
        if enc:
            self.enc = enc
        if not q.port_free(self.a.port):
            raise RigFault('port %d is in use' % self.a.port)
        env = dict(os.environ)
        env['PATH'] = self.a.qemu_dll + os.pathsep + env.get('PATH', '')
        out = open(os.path.join(self.dir, 'qemu-%s.out' % tag), 'wb')
        flags = 0x08000000 if os.name == 'nt' else 0
        with open(os.path.join(self.dir, 'cmdline-%s.txt' % tag), 'w') as f:
            f.write(subprocess.list2cmdline([exe] + args) + '\n')
        self.proc = subprocess.Popen([exe] + args, stdout=out, stderr=subprocess.STDOUT,
                                     stdin=subprocess.DEVNULL, env=env, cwd=self.dir, creationflags=flags)
        t = time.time()
        while not q.qmp_up(self.a.port):
            if self.proc.poll() is not None:
                raise RigFault('QEMU ended at start: ' + q._read(os.path.join(self.dir, 'qemu-%s.out' % tag))[:300])
            if time.time() - t > 60:
                self.proc.kill()
                raise RigFault('QMP did not come up on %d' % self.a.port)
            time.sleep(0.5)
        self.serial = os.path.join(self.dir, 'serial-%s.log' % tag)
        self.debugcon = os.path.join(self.dir, 'debugcon-%s.log' % tag)
        mode = self.spec['watch']
        self.watcher = screens.Watcher(self.a.port, self.layout, mode, self.shots, self.note)
        self.watcher.prefix = tag + '-'
        if self.spec['family'] == '9x':
            self.watcher.copy_dirs = [r'D:\CM', r'E:\CM', r'C:\RDCUCM']
        self.note('start %s: %s, pid %d' % (tag, self.spec['name'], self.proc.pid))

    def alive(self):
        return self.proc is not None and self.proc.poll() is None

    def stop(self):
        if self.proc is not None:
            q.stop_qemu(self.proc, self.a.port)

    def wait_desktop(self, minimum, maximum):
        t = time.time()
        while time.time() - t < minimum:
            if not self.alive():
                self.events['crashed'] = True
                return False
            time.sleep(3)
        while time.time() - t < maximum:
            if not self.alive():
                self.events['crashed'] = True
                return False
            if q.settled(self.a.port, self.scratch, 8):
                return True
        return True

    def wait_serial(self, text, seconds, look=True):
        """Waits until the serial log holds a line equal to text (the
        screen looked at every 10 s and the dialogs answered meanwhile)."""
        t = time.time()
        last = 0
        while time.time() - t < seconds:
            if any(l.strip() == text for l in q._read(self.serial).splitlines()):
                return True
            if not self.alive():
                self.events['crashed'] = True
                self.note('QEMU ended while waiting for "%s"' % text)
                return False
            if look and time.time() - last > 10:
                last = time.time()
                try:
                    self.watcher.look()
                except Exception as e:
                    self.note('screen look failed: %s' % e)
            time.sleep(2)
        return False

    def wait_off(self, seconds=300):
        """The guest switched off, or ended once its disk and screen are
        still (2000 under the Standard PC HAL stops at 'safe to turn off')."""
        t = time.time()
        last = None
        quiet = 0
        while time.time() - t < seconds:
            if not self.alive():
                return True
            time.sleep(5)
            if time.time() - t > 45:
                try:
                    w = [d['stats']['wr_operations'] for d in q.qmp(self.a.port, 'query-blockstats')
                         if d.get('device') == 'hd0'][0]
                except Exception:
                    w = None
                if w is not None and w == last and q.settled(self.a.port, self.scratch, 5):
                    quiet += 1
                else:
                    quiet = 0
                last = w
                if quiet >= 4:
                    self.note('guest still after its shut down: QEMU ended by the host')
                    self.stop()
                    return True
        self.note('guest did not switch off in %d s: QEMU ended by the host' % seconds)
        self.stop()
        return False

    # ------------------------------------------------------------ the guest

    def run_box(self, text, elevated=False):
        """A line typed into Start, Run (Vista and 7: into the Start menu's
        search, elevated, the consent answered)."""
        p = self.a.port
        q.send_chord(p, 'esc')
        time.sleep(2)
        how = self.spec.get('elevate', 'search')
        consent = self.spec.get('consent', 'alt-y')
        if elevated and how == 'winx':
            # 8 and 8.1: the Win+X menu's Command Prompt (Admin), the consent, then the line typed there.
            q.send_chord(p, 'meta_l-x', self.layout)
            time.sleep(4)
            q.send_chord(p, 'a', self.layout)
            # Under TCG the first key can go unanswered (Windows 10 x86 and
            # x64): the consent is answered every 15 s.
            for i in range(5):
                time.sleep(10 if i == 0 else 15)
                if i == 0:
                    self.shot('consent')
                q.send_chord(p, consent, self.layout)
            time.sleep(8)
            q.send_text(p, text, self.layout)
            time.sleep(1)
            q.send_chord(p, 'ret')
            return
        if elevated and how == 'runbox':
            # 10: the Run box, Ctrl+Shift+Enter (its own way to run a line elevated), the consent.
            q.send_chord(p, 'meta_l-r', self.layout)
            time.sleep(5)
            q.send_text(p, text, self.layout)
            time.sleep(1)
            q.send_chord(p, 'ctrl-shift-ret')
            # Under TCG the consent came 20 s to a minute after the keys (run_rdcu.py's runbox): answered every 15 s.
            for i in range(5):
                time.sleep(15)
                if i == 0:
                    self.shot('consent')
                q.send_chord(p, consent, self.layout)
            return
        if elevated:
            q.send_chord(p, 'meta_l')
            time.sleep(5)
            q.send_text(p, text, self.layout, gap=0.3)   # 7's search box read E:| for E:\ at the plain gap
            time.sleep(3)
            q.send_chord(p, 'ctrl-shift-ret')
            time.sleep(10)
            self.shot('consent')
            q.send_chord(p, consent, self.layout)
            return
        q.send_chord(p, 'meta_l-r', self.layout)
        time.sleep(5)
        q.send_text(p, text, self.layout)
        time.sleep(1)
        q.send_chord(p, 'ret')

    def step(self, script, args, marker_end, seconds):
        """One script of the medium, typed with the medium's letter (the one
        that answered before, else the leg's first and, where nothing was heard in
        90 s, its second); '{L}' in args is the letter. True when its end marker came."""
        for letter in ([self.letter] if self.letter else self.spec['letters']):
            line = '%s:\\%s %s' % (letter, script, args.replace('{L}', letter))
            self.run_box(line, elevated=(self.spec['watch'] == 'nt6' and args.startswith('inst')))
            self.note('typed %s' % line)
            if self.wait_serial(marker_end, seconds if self.letter else 90, look=True):
                self.letter = letter
                return True
            if any(l.startswith('CM ') for l in q._read(self.serial).splitlines()):
                # It ran (a begin marker came) and is slow: wait for the rest.
                self.letter = letter
                return self.wait_serial(marker_end, seconds)
        return False

    def tree(self, tag):
        ok = self.step('CMLEG.CMD', 'tree ' + tag, 'CM TREE-END ' + tag, 240)
        self.shot('tree-' + tag)
        return ok

    def plug(self):
        if not self.enc:
            raise RigFault("the launcher's command line carried no enclosure spec (the 'enc:' line)")
        said = q.hmp(self.a.port, 'device_add ' + self.enc).strip()
        time.sleep(2)
        self.events['plugged'] = not said
        self.note('plugged the enclosure: %s%s' % (self.enc, ('; the monitor said: ' + said) if said else ''))

    def off(self, script, args):
        """The guest switched off by its own leg script."""
        letter = self.letter or 'D'
        self.run_box('%s:\\%s %s' % (letter, script, args.replace('{L}', letter)))

    def unplug(self):
        q.qmp(self.a.port, 'device_del', {'id': 'enc0'}, allow_error=True)
        self.events['unplugged'] = True
        self.note('pulled the enclosure (device_del enc0)')

    def replug(self):
        if not self.enc:
            raise RigFault("the launcher's command line carried no enclosure spec (the 'enc:' line)")
        said = q.hmp(self.a.port, 'device_add ' + self.enc).strip()
        time.sleep(2)
        self.events['replugged'] = not said
        self.note('re-plugged the enclosure: %s%s' % (self.enc, ('; the monitor said: ' + said) if said else ''))

    # ------------------------------------------------------------ the legs

    def leg_nt(self):
        # Start a: the install.
        self.start('a')
        self.wait_desktop(120 if self.spec['watch'] != 'nt6' else 240, 900)
        if self.spec['watch'] == 'xp' or self.spec.get('fnh'):
            self.note('Found New Hardware: ' + self.watcher.cancel_fnh())
        self.shot('a-desktop')
        if not self.step('CMLEG.CMD', 'instasm' if self.spec.get('route') == 'u4' else 'inst', 'CM INST END', 600):
            self.note('the install step did not end')
        self.shot('a-installed')
        self.off('CMLEG.CMD', 'off')
        self.wait_off(300)
        # Start b: the reading.
        self.start('b')
        self.wait_desktop(120 if self.spec['watch'] != 'nt6' else 240, 900)
        if self.spec['watch'] == 'xp' or self.spec.get('fnh'):
            self.note('Found New Hardware: ' + self.watcher.cancel_fnh())
        time.sleep(30)
        self.tree('b0')
        if self.spec['plug']:
            self.plug()
            time.sleep(90)
            self.tree('plug')
            if self.spec.get('nvme'):
                # NVMENT installed on the drive where the system has no NVMe driver, the volume found,
                # a file written on it and read back (guest/CMLEG.CMD instnvme; elevated on 6.x).
                self.step('CMLEG.CMD', 'instnvme ' + self.spec['nvme'], 'CM NVME END', 600)
                self.shot('nvme')
        if self.spec.get('replug'):
            # Issues 18's reopen: the enclosure pulled and plugged in again,
            # the tree read once more (tagged 'replug'). The plug-phase ring
            # snapshot is taken first, so the checks judge the plug and the
            # re-plug phases apart.
            self.plug_ring = q._read(self.debugcon)
            self.unplug()
            time.sleep(30)
            self.replug()
            time.sleep(90)
            self.tree('replug')
        if self.spec['unplug']:
            self.unplug()
            time.sleep(45)
            self.tree('pull')
        # The log is emitted at the thread's passes: one more is let pass.
        time.sleep(20)
        self.read_ring = q._read(self.debugcon)
        self.off('CMLEG.CMD', 'off')
        self.wait_off(300)

    def leg_9x(self):
        self.start('a')
        w = self.watcher
        t = time.time()
        while time.time() - t < 300:
            time.sleep(10)
            if time.time() - t > 40 and w.escape98():
                continue
            if time.time() - t > 120 and q.settled(self.a.port, self.scratch):
                break
        self.shot('a-desktop')
        if not self.step('CMLEG9.BAT', '{L} copy', 'CM COPY END', 300):
            self.note('the copy step did not end')
        self.off('CMLEG9.BAT', '{L} off')
        self.wait_off(300)
        # Start b: the Add New Hardware wizard for the NHI, the files from the medium.
        self.start('b')
        w = self.watcher
        w.question_key = 'ret'
        t = time.time()
        while self.alive() and time.time() - t < 1500:
            time.sleep(10)
            w.look()
        if self.alive():
            self.note('the wizard start did not end by itself: QEMU ended by the host')
            self.stop()
        # Start c: the reading.
        self.start('c')
        w = self.watcher
        w.restart_key = w.question_key = 'alt-n'
        t = time.time()
        while time.time() - t < 400:
            time.sleep(10)
            if time.time() - t > 40 and w.escape98():
                continue
            if time.time() - t > 150 and q.settled(self.a.port, self.scratch):
                break
        self.shot('c-desktop')
        if self.spec.get('route') == 'u4':
            # The USB4 software-CM legs: the enclosure hot-added behind the
            # tunnel port after the desktop, the devnodes read, then issue
            # 18's re-plug and the devnodes read again.
            self.plug()
            time.sleep(90)
            self.step('CMLEG9.BAT', '{L} snapu plug', 'CM SNAPU plug END', 300)
            if self.spec.get('replug'):
                # The plug-phase ring snapshot, taken before the pull, so the
                # checks judge the plug and the re-plug phases apart.
                self.plug_ring = q._read(self.debugcon)
                self.unplug()
                time.sleep(30)
                self.replug()
                time.sleep(90)
                self.step('CMLEG9.BAT', '{L} snapu replug', 'CM SNAPU replug END', 300)
        else:
            self.step('CMLEG9.BAT', '{L} snap', 'CM SNAP END', 300)
        time.sleep(20)
        self.read_ring = q._read(self.debugcon)
        self.off('CMLEG9.BAT', '{L} off')
        self.wait_off(300)

    # ------------------------------------------------------------ the run

    def run(self):
        if os.path.exists(self.dir):
            raise RigFault('%s exists already: a reading starts from a new folder' % self.dir)
        os.makedirs(self.shots)
        self.created = True
        make_medium(self.a.images, self.a.rdcudev, self.medium, self.spec, self.a.nvment)
        self.read_ring = ''
        try:
            (self.leg_nt if self.spec['family'] == 'nt' else self.leg_9x)()
        finally:
            self.stop()
        return self.judge()

    def judge(self):
        serial = ''
        for tag in ('a', 'b', 'c'):
            p = os.path.join(self.dir, 'serial-%s.log' % tag)
            if os.path.exists(p):
                serial += q._read(p).replace('\r', '') + '\n'
        ring = self.read_ring
        if not ring:
            for tag in ('c', 'b'):
                p = os.path.join(self.dir, 'debugcon-%s.log' % tag)
                if os.path.exists(p):
                    ring = q._read(p)
                    break
        cs = E.checks(self.leg, ring, serial, self.events, self.plug_ring)
        v, bad = E.verdict(cs)
        for c in cs:
            self.note('check %-20s %-6s %s' % (c[0], {True: 'PASS', False: 'FAIL', None: 'NOT READ'}[c[1]], c[2]))
        self.note('verdict %s%s' % (v, (': ' + ', '.join(bad)) if bad else ''))
        rec = {'leg': self.leg, 'system': self.spec['name'], 'checks': cs, 'verdict': v, 'not_passed': bad,
               'events': self.events, 'notes': self.notes}
        with open(os.path.join(self.dir, 'result.json'), 'w') as f:
            json.dump(rec, f, indent=1)
        return 0 if v == 'PASS' else 2


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--leg', required=True, help='L1 to L5 (L6 is not queueable: README.md)')
    ap.add_argument('--images', required=True)
    ap.add_argument('--rdcudev', help='RDCUDEV.EXE (the NT legs; the amd64 one for a 64-bit leg)')
    ap.add_argument('--nvment', help="NVMENT 3.3's bin\\2KXP folder (legs whose nvme is 'nvment')")
    ap.add_argument('--launcher', required=True, help="the q35 launcher, launch-q35.ps1")
    ap.add_argument('--qemu-dll', required=True, help="the folder of the emulator's DLLs (the launcher's own)")
    ap.add_argument('--work', required=True)
    ap.add_argument('--port', type=int, required=True)
    ap.add_argument('--keep', help='a folder the logs, screens and result.json are copied to; the leg folder under --work must not exist before the run and is then deleted')
    a = ap.parse_args(argv)
    if a.leg in E.NOT_QUEUEABLE:
        print('%s is not queueable: %s' % (a.leg, E.NOT_QUEUEABLE[a.leg]))
        return 3
    if a.leg not in E.LEGS:
        ap.error('unknown leg %s' % a.leg)
    if E.LEGS[a.leg]['family'] == 'nt' and not a.rdcudev:
        ap.error('--rdcudev goes with the NT legs')
    if E.LEGS[a.leg].get('nvme') == 'nvment' and not a.nvment:
        ap.error("--nvment (NVMENT 3.3's bin\\2KXP folder) goes with leg %s" % a.leg)
    if a.keep and overlap(a.work, a.keep):
        ap.error('--keep and --work must not be one folder or inside one another')
    r = Reading(a)
    code = 3
    try:
        code = r.run()
    except RigFault as e:
        r.note('rig fault: %s' % e)
    except Exception as e:
        r.note('rig fault: %s: %s' % (type(e).__name__, e))
    finally:
        r.stop()
        if a.keep and r.created and os.path.isdir(r.dir):
            os.makedirs(a.keep, exist_ok=True)
            for f in os.listdir(r.dir):
                p = os.path.join(r.dir, f)
                if os.path.isfile(p) and not f.endswith('.qcow2') and f != 'g.ppm':
                    shutil.copy(p, a.keep)
            if os.path.isdir(r.shots):
                shutil.copytree(r.shots, os.path.join(a.keep, 'screens'), dirs_exist_ok=True)
            shutil.rmtree(r.dir, ignore_errors=True)
    return code


if __name__ == '__main__':
    sys.exit(main())
