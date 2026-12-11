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
import cm_fault as F           # noqa: E402
import cm_eval as E            # noqa: E402

GUEST_DIR = os.path.join(HERE, 'guest')
X18_QEMU = 'E:/rdc-usb-vm/x98simg4/qemu/qemu-system-x86_64.exe'
X18_FIXTURES = {
    'x18place': {case: (options, {}) for case, options in E.X18_PLACE.items()},
    'x18reopen': {
        'overlap': ({'x-x98-sib': '1M'}, {'x-x98-overlap': True}),
        'hide': ({'x-x98-sib': '1M'}, {'x-x98-hide-ms': 600}),
        # A short hide requests replay of the BAR and Command from the
        # completed first plug, with no lasting endpoint visibility change.
        'active': ({'x-x98-bar': 'dsp:1M:64'}, {'x-x98-hide-ms': 1}),
        'norestore': ({'x-x98-bar': 'dsp:1M:64'},
                      {'x-x98-trig': 'fn=dsp off=0x10 nth=1 act=norestore'}),
        'idswap': ({'x-x98-bar': 'dsp:1M:64'},
                   {'x-x98-trig': 'fn=dsp off=0x04 nth=1 act=idswap'}),
    },
}
X18_TRACE = ('pci_cfg_read', 'pci_cfg_write', 'usb4_x98pci_trigger')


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


# X18 on Windows 98 SE: PCI.VXD gives a function its memory address only when
# the function's devnode is configured, which needs a driver INF to match. The
# model's endpoints (the NVMe 1B36:0010 and the test function 1B36:0005) have
# none on 98 SE, so the wizard leaves them at Problem 28 with no resources and
# no BAR. This test INF matches them and loads nothing (no driver file, no
# loader), so they start and PCI.VXD places their BARs; the readings then judge
# where. The staged copy goes into the system INF folder with the CM's own.
X18EP_INF = r"""[Version]
Signature="$CHICAGO$"
Class=System
ClassGUID={4D36E97D-E325-11CE-BFC1-08002BE10318}
Provider=%Mfg%

[Manufacturer]
%Mfg%=Models

[Models]
%Ep0%=EpNone,PCI\VEN_1B36&DEV_0005
%Ep1%=EpNone,PCI\VEN_1B36&DEV_0010

[EpNone]
AddReg=EpNone.Reg

[EpNone.Reg]
HKR,,RdcuX18Endpoint,,"test"

[Strings]
Mfg="X18 test"
Ep0="X18 test endpoint"
Ep1="X18 test NVMe endpoint"
"""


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


def fault_package_files(fault):
    files = [os.path.join(fault.package_9x, name) for name in
             ('rdcuxhci.sys', 'rdcuxhci.inf', 'rdcuehci.sys', 'rdcuehci.inf')]
    for file in files + ([fault.pfwq] if fault.leg == 'x21line' else []):
        if not os.path.isfile(file):
            raise RigFault('missing G3 input: %s' % file)
    return files


def make_medium(images, rdcudev, medium, spec, nvment=None, fault=None, x18ep=False):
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
    if fault:
        # The 9x wizard uses the staged test INF and the candidate xHCI.
        inf = inf.replace(b'RdcUsbCmBridgeNumbering,0x00010003,1',
                          b'RdcUsbCmBridgeNumbering,0x00010001,1')
        if b'RdcUsbCmBridgeNumbering,0x00010001,1' not in inf:
            raise RigFault('the test CM INF cannot force bridge numbering on')
        for file in fault_package_files(fault):
            shutil.copy(file, os.path.join(medium, 'CM'))
        if fault.leg == 'x21line':
            shutil.copy(fault.pfwq, os.path.join(medium, 'RDCUPFWQ.VXD'))
            key = r'HKEY_LOCAL_MACHINE\System\CurrentControlSet\Services\VxD\RDCUPFW'
            with open(os.path.join(medium, 'PFW.REG'), 'w') as reg:
                reg.write('REGEDIT4\n\n[%s]\n"StaticVxD"="RDCUPFW.VXD"\n"Start"=hex:00\n'
                          '"RdcUsbPfwNhiLine"=dword:%08x\n' % (key, E.LINE_CASES[fault.case]))
    with open(os.path.join(medium, 'CM', 'rdcucm.inf'), 'wb') as f:
        f.write(inf)
    if x18ep:
        with open(os.path.join(medium, 'CM', 'X18EP.INF'), 'wb') as f:
            f.write(X18EP_INF.replace('\n', '\r\n').encode('ascii'))
    if spec.get('nvdrv'):
        nvp = os.environ['NV36_PKG']
        for f in ('nvmew9x.inf', 'NVMEW9X.MPD', 'NVMEWVSD.VXD'):
            shutil.copy(os.path.join(nvp, '9X', f), os.path.join(medium, 'CM', f.upper()))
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
           '-Usb4', ('none' if ((a.leg in X18_FIXTURES or spec.get('nvdrv')) and tag == 'a') else spec.get('usb4', 'tb3ar')), '-Enc', spec.get('enc', 'tb3'), '-Xfer', medium, '-DryRun']
    if a.leg in X18_FIXTURES or spec.get('nvdrv') or spec.get('prep'):
        if a.base:
            cmd += ['-Base', a.base]
        if a.cdrom:
            cmd += ['-Iso', a.cdrom]
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True)
    if r.returncode != 0:
        raise RigFault('the launcher refused: ' + (r.stderr or r.stdout).strip()[:400])
    lines = [l.strip() for l in r.stdout.splitlines() if l.strip()]
    enc = ''
    cl = ''
    for l in lines:
        if l.startswith('enc:'):
            enc = l[4:].strip()
        else:
            first = re.match(r'(?:"[^"]*"|[^"\s]+)(?=\s|$)', l)
            if first:
                filename = first[0].strip('"').replace('\\', '/').rsplit('/', 1)[-1]
                if re.fullmatch(r'qemu-system-[\w+-]+(?:\.exe)?', filename, re.IGNORECASE):
                    cl = l
    if not cl:
        raise RigFault('the launcher printed no command line: ' + r.stdout.strip()[:300])
    parts = [p[1:-1] if len(p) > 1 and p[0] == p[-1] == '"' else p for p in shlex.split(cl, posix=False)]
    exe, args = parts[0], parts[1:]
    if a.leg in X18_FIXTURES:
        if not enc and tag != 'a':
            raise RigFault("the launcher printed no enclosure spec (the 'enc:' line)")
        options, _ = X18_FIXTURES[a.leg][a.case]
        # Both creation options (BAR layout and sibling sizes) are text.
        # Typed runtime controls are sent through QMP in x18_replug.
        if enc:
            enc += ''.join(',%s=%s' % (name, value.replace(',', ',,')) for name, value in options.items())
        exe = a.qemu_exe or X18_QEMU
        if tag == 'c':
            trace_events = os.path.join(a.dir, 'trace-events.txt')
            with open(trace_events, 'w', encoding='ascii') as f:
                f.write('\n'.join(X18_TRACE) + '\n')
            args += ['-trace', 'events=' + trace_events.replace(',', ',,')]
    elif a.qemu_exe:
        exe = a.qemu_exe
    return exe, args, enc


def pci_devices(devices):
    for device in devices:
        yield device
        yield from pci_devices(device.get('pci_bridge', {}).get('devices', []))


def pci_bdf(device):
    return (device['bus'] << 8) | (device['slot'] << 3) | device['function']


def configure_9x_copy(watcher, fault):
    watcher.copy_dirs = [r'D:\CM', r'E:\CM', r'C:\RDCUCM']
    if fault:
        # The FAT transfer disk is the second IDE disk, before the CD.
        watcher.setup_media_dir = r'E:\WIN98'
        watcher.copy_dirs.extend([watcher.setup_media_dir, r'C:\WINDOWS\OPTIONS\CABS'])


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
        self.events = {'case': a.case} if self.spec.get('fault') or self.leg in X18_FIXTURES else {}
        if self.spec.get('nvdrv'):
            # What the guest's NVMe driver and the emulator were set up to do
            # (nv-leg.ps1): the no-interrupt start is only reachable with the
            # switch ports given no Interrupt Pin, and every NVMEW9X
            # binding is admitted to it (record 0219).
            self.events['cold'] = os.environ.get('NV36_COLD') == '1'
            self.events['nointx'] = os.environ.get('RDC_ASM_NO_INTX') == '1'
            self.events['mpd'] = os.environ.get('NV36_MPDKIND', 'new')
        self.proc = None
        self.enc = ''
        self.watcher = None
        self.letter = ''
        self.created = False
        self.plug_ring = ''
        self.x18_trace_start = 0

    def note(self, line):
        t = '%s %s' % (time.strftime('%H:%M:%S'), line)
        self.notes.append(t)
        print(t, flush=True)

    def shot(self, name):
        return q.shot(self.a.port, os.path.join(self.shots, name + '.png'), self.scratch)

    # ------------------------------------------------------------ starts

    def start(self, tag):
        if self.spec.get('fault'):
            exe, args, enc = F.launch(self.a, tag, self.medium)
        else:
            exe, args, enc = launch_line(self.a, self.spec, tag, self.medium)
        if enc:
            self.enc = enc
        if not q.port_free(self.a.port):
            raise RigFault('port %d is in use' % self.a.port)
        env = dict(os.environ)
        env['PATH'] = self.a.qemu_dll + os.pathsep + env.get('PATH', '')
        flags = 0x08000000 if os.name == 'nt' else 0
        with open(os.path.join(self.dir, 'cmdline-%s.txt' % tag), 'w') as f:
            f.write(subprocess.list2cmdline([exe] + args) + '\n')
        with open(os.path.join(self.dir, 'qemu-%s.out' % tag), 'wb') as out:
            self.proc = subprocess.Popen([exe] + args, stdout=out, stderr=subprocess.STDOUT,
                                         stdin=subprocess.DEVNULL, env=env, cwd=self.dir, creationflags=flags)
        t = time.time()
        while not q.qmp_up(self.a.port):
            if self.proc.poll() is not None:
                raise RigFault('QEMU ended at start rc=%s: ' % self.proc.returncode + q._read(os.path.join(self.dir, 'qemu-%s.out' % tag))[:300])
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
            configure_9x_copy(self.watcher, self.spec.get('fault'))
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

    def wait_serial(self, text, seconds, look=True, more_than=0):
        """Waits until the serial log holds more than more_than lines equal
        to text (the screen looked at every 10 s and the dialogs answered
        meanwhile). more_than keeps a repeated step (the NVCHK runs) from
        taking the earlier run's end marker for its own."""
        t = time.time()
        last = 0
        while time.time() - t < seconds:
            if sum(1 for l in q._read(self.serial).splitlines() if l.strip() == text) > more_than:
                return True
            if not self.alive():
                self.events['crashed'] = True
                self.note('QEMU ended while waiting for "%s"' % text)
                return False
            if look and time.time() - last > 10:
                last = time.time()
                try:
                    self.watcher.look()
                except screens.GuestFault:
                    raise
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
            before = sum(1 for l in q._read(self.serial).splitlines() if l.strip() == marker_end)
            self.run_box(line, elevated=(self.spec['watch'] == 'nt6' and args.startswith('inst')))
            self.note('typed %s' % line)
            if self.wait_serial(marker_end, seconds if self.letter else 90, look=True, more_than=before):
                self.letter = letter
                return True
            if any(l.startswith('CM ') for l in q._read(self.serial).splitlines()):
                # It ran (a begin marker came) and is slow: wait for the rest.
                self.letter = letter
                return self.wait_serial(marker_end, seconds, more_than=before)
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

    def x18_drive_wizards(self, minimum, maximum, quiet=75):
        """98 SE opens the Add New Hardware wizard for each bridge and function
        the plug brings (PCI.VXD makes their devnodes with no driver, and
        CONFIGMG calls block while a wizard is open), so the reading waits for
        them to be answered as phase b answers the NHI's: Enter, and No to a
        restart. Ends when nothing has been answered for `quiet` seconds after
        at least `minimum`, or at `maximum`."""
        w = self.watcher
        w.restart_key = w.question_key = 'alt-n'
        self.shot('c-plugged')
        start = time.time()
        last = start
        first = acts = w.n
        while self.alive() and time.time() - start < maximum:
            time.sleep(10)
            if not self.alive():
                break
            w.look()
            if w.n != acts:
                acts = w.n
                last = time.time()
            if time.time() - start >= minimum and time.time() - last >= quiet:
                break
        self.note('plug wizards: %d screens answered in %d s' % (acts - first, time.time() - start))

    def nvchk_steps(self):
        """The NVCHK step, retried (twice at most) where its end marker did
        not come. Whether the last attempt ended is recorded for the
        verdict (events nvchk_ended): an attempt that wrote no marker is a
        failure, never read as an earlier attempt's output. Each attempt has
        a token of its own (the script's third argument) that its begin and
        end lines carry, so a late end marker of an attempt that timed out
        cannot end the retry's wait, and the judge reads an end only with the
        token of the begin it judges. When QEMU ends during an attempt the
        attempt is recorded as not ended and the leg goes on to be judged."""
        ended = False
        for i in range(3):
            token = 'A%d' % (i + 1)
            try:
                ended = self.step('CMLEG9.BAT', '{L} nvchk ' + token, 'CM NVCHK END ' + token, 240)
            except (OSError, q.QmpError, ValueError) as e:
                if self.alive():
                    raise
                self.events['crashed'] = True
                self.note('QEMU ended during NVCHK attempt %s: %s: %s' % (token, type(e).__name__, e))
                ended = False
            if ended or not self.alive():
                break
            time.sleep(60)
        self.events['nvchk_ended'] = bool(ended)

    def read_nvme_bdf(self):
        """The NVMe function's BDF as the emulator sees it after the guest
        numbered the buses (the view the driver's records carry)."""
        found = []
        try:
            buses = q.qmp(self.a.port, 'query-pci')
        except Exception as e:
            self.note('NVMe BDF not read: %s' % e)
            return
        for bus in buses:
            for dev in pci_devices(bus['devices']):
                ident = dev.get('id', {})
                if ident.get('vendor') == 0x1B36 and ident.get('device') == 0x10:
                    found.append(pci_bdf(dev))
        if len(found) == 1:
            self.events['nvme_bdf'] = found[0]
        else:
            self.note('NVMe BDF not read: %d candidates' % len(found))

    def x18_preflight(self):
        buses = q.qmp(self.a.port, 'query-pci')
        tunnel = next((dev for bus in buses for dev in pci_devices(bus['devices']) if dev['qdev_id'] == 'tp0'), None)
        if tunnel is None or 'pci_bridge' not in tunnel:
            raise RigFault('X18 needs the PCIe tunnel bridge tp0')
        aperture = tunnel['pci_bridge']['bus']['memory_range']
        # QMP exposes the last decoded address, inclusive.
        self.events['x18'] = {'port': pci_bdf(tunnel),
                              'aperture': [aperture['base'], aperture['limit'] + 1]}

    def x18_place(self):
        port = self.a.port
        options, _ = X18_FIXTURES[self.leg][self.a.case]
        fixture = self.events['x18']
        fixture['options'] = {name: q.qmp(port, 'qom-get', F.property_args('enc0', name)) for name in options}
        state = q.qmp(port, 'qom-get', F.property_args('enc0', 'x-x98-state'))
        self.events['x98_state'] = fixture['final'] = state
        ep = E.x98_function(state, 'ep')
        buses = q.qmp(port, 'query-pci')
        bdf = E.x98_uint(ep, 'bdf', 'BDF', limit=0xffff)
        nvme = next((dev for bus in buses for dev in pci_devices(bus['devices']) if pci_bdf(dev) == bdf), None)
        if nvme is not None:
            fixture['nvme-bar-size'] = next((r['size'] for r in nvme['regions'] if r['bar'] == 0), None)

    def x18_replug(self):
        port = self.a.port
        state = F.property_args('enc0', 'x-x98-state')
        cable = F.property_args('enc0', 'x-cable')
        self.events['x98_state_before'] = q.qmp(port, 'qom-get', state)
        q.qmp(port, 'qom-set', dict(cable, value=False))
        self.events['unplugged'] = True
        time.sleep(30)
        _, controls = X18_FIXTURES[self.leg][self.a.case]
        # The emulator owns the trigger grammar and returns QMP errors.
        for name, value in controls.items():
            q.qmp(port, 'qom-set', dict(F.property_args('enc0', name), value=value))
        self.x18_trace_start = os.path.getsize(os.path.join(self.dir, 'qemu-c.out'))
        q.qmp(port, 'qom-set', dict(cable, value=True))
        self.events['replugged'] = True

    def x18_trace(self):
        trace_path = os.path.join(self.dir, 'pci-config.trace')
        pattern = re.compile(rb'\b(?:pci_cfg_read|pci_cfg_write|usb4_x98pci_trigger) ')
        with open(os.path.join(self.dir, 'qemu-c.out'), 'rb') as raw, open(trace_path, 'wb') as trace:
            # Freeze the end while QEMU is still writing to the log.
            end = os.fstat(raw.fileno()).st_size
            raw.seek(self.x18_trace_start)
            while raw.tell() < end:
                line = raw.readline(end - raw.tell())
                if not line:
                    break
                # Keep raw event lines for diagnosis; cm_eval parses their fields.
                if line.endswith(b'\n') and pattern.search(line):
                    trace.write(line)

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

    def clear_fault_stage_dialogs(self):
        deadline = time.monotonic() + 120
        while self.alive() and time.monotonic() < deadline:
            screen = q.grab(self.a.port, self.watcher.scratch)
            self.watcher.check_fatal_exception(screen)
            dialog = screens.dialog98(screen, recognize_restart=True, recognize_insert_disk=True)
            if dialog in ('wizard', 'box'):
                self.watcher.escape98()
            elif dialog not in ('other', 'unknown'):
                self.watcher.look9x(screen)
            elif dialog == 'other' and q.settled(self.a.port, self.scratch):
                screen = q.grab(self.a.port, self.watcher.scratch)
                self.watcher.check_fatal_exception(screen)
                if screens.dialog98(screen, recognize_restart=True, recognize_insert_disk=True) == 'other':
                    return
            time.sleep(5)
        self.shot('a-stage-blocked')
        raise RigFault('PnP dialogs did not clear before G3 staging')

    def x18_verify_cm(self):
        # Save both witnesses even when the installed image is missing.
        image_done = self.step('CMLEG9.BAT', '{L} image', 'CM IMAGE END', 120)
        snap_done = self.step('CMLEG9.BAT', '{L} snapu install', 'CM SNAPU install END', 180)
        serial = q._read(self.serial)
        image_level = E.install_level(serial, 'image') if image_done else None
        started = E.started_9x(E.snap_block(serial, 'install'), None, 'VEN_1B21&DEV_2425') if snap_done else None
        if image_level != 0 or started is not True:
            raise RigFault('X18 CM install unverified (image compare errorlevel %s, NHI started %s); see serial-c.log'
                           % (image_level, started))
        self.note('X18 candidate CM image matches and the NHI devnode is started')

    def prep_9x(self):
        # Bake a q35 98 SE base: let the chipset redetection finish, answering
        # Yes to every restart (QEMU is told to stop at a reboot).
        self.start('a')
        w = self.watcher
        t = time.time()
        while self.alive() and time.time() - t < 3000:
            time.sleep(10)
            w.look()
        if self.alive():
            self.stop()
        self.note('prep boot a ended after %d s' % (time.time() - t))
        for n in (2, 3, 4):
            self.start('b')
            w = self.watcher
            t = time.time()
            quiet = 0
            last = w.n
            while self.alive() and time.time() - t < 1500:
                time.sleep(10)
                w.look()
                if w.n != last:
                    last = w.n
                    quiet = 0
                else:
                    quiet += 10
                if quiet >= 240 and q.settled(self.a.port, self.scratch):
                    break
            self.note('prep boot %d: alive=%s answered=%d after %d s' % (n, self.alive(), w.n, time.time() - t))
            if self.alive():
                try:
                    self.run_box('D:'+chr(92)+'CMLEG9.BAT D off')
                    self.wait_off(300)
                except Exception as e:
                    self.note('off: %s' % e)
            if w.n == last and quiet >= 240:
                break
            self.proc = None
            # next pass reuses the overlay: launcher tag b
        self.note('prep done')
        sh = os.path.join(self.dir, 'disk.qcow2')
        out = os.environ.get('NV36_PREP_OUT')
        if out and os.path.exists(sh):
            subprocess.run([os.environ['NV36_QIMG'], 'convert', '-O', 'qcow2', sh, out], check=True)
            self.note('prepared base written: ' + out)

    def cold_leg(self):
        # Power off, then power on with the enclosure already attached.
        lt = self.letter or 'D'
        self.run_box(lt+':'+chr(92)+'CMLEG9.BAT '+lt+' off')
        self.wait_off(300)
        self.proc = None
        self.start('d')
        w = self.watcher
        w.restart_key = w.question_key = 'alt-n'
        t = time.time()
        quiet = 0
        last = w.n
        while self.alive() and time.time() - t < 2400:
            time.sleep(10)
            w.look()
            if w.n != last:
                last = w.n
                quiet = 0
            else:
                quiet += 10
            if time.time() - t > 300 and quiet >= 150 and q.settled(self.a.port, self.scratch):
                break
        self.shot('d-desktop')
        self.note('cold boot d: %d wizards answered, %d s' % (w.n, time.time() - t))
        self.nvchk_steps()
        self.step('CMLEG9.BAT', '{L} snapu cold', 'CM SNAPU cold END', 300)
        self.shot('d-after-nvchk')

    def leg_9x(self):
        if self.spec.get('prep'):
            return self.prep_9x()
        x18 = self.leg in X18_FIXTURES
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
        fault = self.spec.get('fault')
        if fault:
            w.restart_key = 'alt-n'
            self.clear_fault_stage_dialogs()
        stage = 'stageg3' if fault else ('copy nhidel' if x18 else 'copy')
        if not self.step('CMLEG9.BAT', '{L} ' + stage, 'CM COPY END', 300):
            self.note('the copy step did not end')
            if fault:
                raise RigFault('G3 staging did not finish')
        if x18:
            copy_level = E.install_level(q._read(self.serial), 'copy')
            if copy_level != 0:
                raise RigFault('X18 CM staging failed or is unverified (copy errorlevel %s); see serial-a.log'
                               % copy_level)
        self.shot('a-copy')
        if fault and E.install_level(q._read(self.serial), 'copy') != 0:
            raise RigFault('G3 staging failed')
        self.off('CMLEG9.BAT', '{L} off')
        self.wait_off(300)
        # Start b: the Add New Hardware wizard for the NHI, the files from the medium.
        self.start('b')
        w = self.watcher
        w.question_key = 'ret'
        t = time.time()
        while self.alive() and time.time() - t < (900 if fault else 1500):
            time.sleep(10)
            w.look()
        if self.alive():
            if x18:
                self.shot('b-wizard-timeout')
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
        if fault:
            self.read_fault()
        elif self.spec.get('route') == 'u4':
            # The USB4 software-CM legs: the enclosure hot-added behind the
            # tunnel port after the desktop, the devnodes read, then issue
            # 18's re-plug and the devnodes read again.
            if x18:
                self.x18_verify_cm()
                self.x18_preflight()
                self.x18_trace_start = os.path.getsize(os.path.join(self.dir, 'qemu-c.out'))
            self.plug()
            if x18 and not self.events['plugged']:
                raise RigFault('X18 enclosure did not plug')
            if (x18 or self.spec.get('nvdrv')) and os.environ.get('RDCU_X18_NOWIZ') != '1':
                self.x18_drive_wizards(90, 1200)
            else:
                time.sleep(90)
            self.step('CMLEG9.BAT', '{L} snapu plug', 'CM SNAPU plug END', 300)
            if self.spec.get('nvdrv'):
                self.shot('c-before-nvchk')
                self.nvchk_steps()
                self.shot('c-after-nvchk')
                if self.spec.get('nvdrv') and os.environ.get('NV36_COLD') == '1':
                    self.cold_leg()
                if self.spec.get('nvdrv'):
                    self.read_nvme_bdf()
            if x18:
                self.shot('c-after-plug')
            if self.spec.get('replug'):
                # The plug-phase ring snapshot, taken before the pull, so the
                # checks judge the plug and the re-plug phases apart.
                self.plug_ring = q._read(self.debugcon)
                if x18:
                    self.x18_replug()
                else:
                    self.unplug()
                    time.sleep(30)
                    self.replug()
                time.sleep(90)
                self.step('CMLEG9.BAT', '{L} snapu replug', 'CM SNAPU replug END', 300)
        else:
            self.step('CMLEG9.BAT', '{L} snap', 'CM SNAP END', 300)
        time.sleep(20)
        self.read_ring = q._read(self.debugcon)
        if self.leg == 'x18place':
            self.x18_place()
        elif self.leg == 'x18reopen':
            self.events['x98_state'] = q.qmp(self.a.port, 'qom-get', F.property_args('enc0', 'x-x98-state'))
        if self.leg in X18_FIXTURES:
            self.x18_trace()
        self.off('CMLEG9.BAT', '{L} off')
        self.wait_off(300)

    def read_fault(self):
        port = self.a.port
        if self.leg == 'x21line':
            if not self.step('CMLEG9.BAT', '{L} line', 'CM SNAPU line END', 180):
                raise RigFault('PFW registry and devnode capture did not finish')
            if not self.step('CMLEG9.BAT', '{L} diag line-pci', 'CM REG line-pci END', 180):
                raise RigFault('PCI Enum capture did not finish')
            devices = tuple(E.FW_LINES)
        else:
            if not self.step('CMLEG9.BAT', '{L} diag before', 'CM REG before END', 180):
                raise RigFault('pre-plug bridge diagnostic capture did not finish')
            pre = E.ring_records(q._read(self.debugcon))
            self.events['already_open'] = bool(E.names(
                pre, ('cm.brnum.9x.pci-open', 'cm.brnum.9x.pci-refused')))
            if self.events['already_open']:
                self.events['pci'], _ = F.snapshot(port)
                return
            _, ranges = F.snapshot(port)
            self.events['buses'] = ranges.get('tp0')
            self.events['armed'] = F.armed_plug(port, self.a.case, self.enc)
            self.events['plugged'] = True
            time.sleep(90)
            records = E.ring_records(q._read(self.debugcon))
            decision = E.names(records, ('cm.brnum.9x.pci-open', 'cm.brnum.9x.pci-refused'))
            if self.a.case != 'mismatch' and not decision:
                served = q.qmp(port, 'qom-get', F.property_args('tp0', 'cfg-fault-served'))
                if served == 2:
                    # If the first plug did not schedule a later useful pass,
                    # make a second request while preserving the same worker.
                    self.unplug()
                    for _ in range(15):
                        ret = q.qmp(port, 'qom-list', {'path': '/machine/peripheral/enc0'},
                                    allow_error=True)
                        if isinstance(ret, dict) and 'error' in ret:
                            break
                        time.sleep(2)
                    else:
                        raise RigFault('enclosure removal did not complete before retry')
                    self.replug()
                    if not self.events['replugged']:
                        raise RigFault('enclosure retry did not attach')
                    time.sleep(90)
            if not self.step('CMLEG9.BAT', '{L} diag after', 'CM REG after END', 180):
                raise RigFault('post-plug bridge diagnostic capture did not finish')
            devices = ('tp0',)
        self.events['pci'], _ = F.snapshot(port)
        if self.leg == 'x17route':
            self.events['direct_endpoint'] = any(
                dev.startswith('tp0-nvme') for dev in self.events['pci'])
        self.events['served'] = {
            dev: q.qmp(port, 'qom-get', F.property_args(dev, 'cfg-fault-served'))
            for dev in devices
        }

    # ------------------------------------------------------------ the run

    def run(self):
        if os.path.exists(self.dir):
            raise RigFault('%s exists already: a reading starts from a new folder' % self.dir)
        os.makedirs(self.shots)
        self.created = True
        make_medium(self.a.images, self.a.rdcudev, self.medium, self.spec, self.a.nvment,
                    self.a if self.spec.get('fault') else None, x18ep=self.leg in X18_FIXTURES)
        self.read_ring = ''
        try:
            (self.leg_nt if self.spec['family'] == 'nt' else self.leg_9x)()
        except screens.GuestFault:
            raise
        except Exception as e:
            # QEMU ending on its own (during or after NVCHK, or at any step) is a finding of the leg, not a
            # fault of the rig: what was captured is judged, and the leg fails cleanly. A fault with the
            # guest still running stays a rig fault.
            if self.alive():
                raise
            self.events['crashed'] = True
            self.note('QEMU had ended when the leg stopped (%s: %s); judging what was read' % (type(e).__name__, e))
        finally:
            self.stop()
        if self.spec.get('prep'):
            return 0
        return self.judge()

    def judge(self):
        serial = ''
        for tag in ('a', 'b', 'c', 'd'):
            p = os.path.join(self.dir, 'serial-%s.log' % tag)
            if os.path.exists(p):
                serial += 'CM RIG BOOT %s\n' % tag + q._read(p).replace('\r', '') + '\n'
        ring = self.read_ring
        if not ring:
            # A cold leg's ring is the cold boot's (tag d) alone: no fallback to the hot boots'.
            for tag in (('d',) if os.environ.get('NV36_COLD') == '1' and self.spec.get('nvdrv') else ('c', 'b')):
                p = os.path.join(self.dir, 'debugcon-%s.log' % tag)
                if os.path.exists(p):
                    ring = q._read(p)
                    break
        trace = q._read(os.path.join(self.dir, 'qemu-c.out')) if self.spec.get('fault') else ''
        plug_ring = self.plug_ring
        if self.leg in X18_FIXTURES:
            trace = q._read(os.path.join(self.dir, 'pci-config.trace'))
            if self.leg == 'x18place':
                plug_ring = None
        cs = E.checks(self.leg, ring, serial, self.events, plug_ring, trace)
        v, bad = E.verdict(cs)
        for c in cs:
            self.note('check %-20s %-6s %s' % (c[0], {True: 'PASS', False: 'FAIL', None: 'NOT READ', 'RIG': 'RIG'}[c[1]], c[2]))
        self.note('verdict %s%s' % (v, (': ' + ', '.join(bad)) if bad else ''))
        rec = {'leg': self.leg, 'system': self.spec['name'], 'checks': cs, 'verdict': v, 'not_passed': bad,
               'events': self.events, 'notes': self.notes}
        for key in ('x98_state', 'x98_state_before'):
            if key in self.events:
                rec[key] = self.events[key]
        with open(os.path.join(self.dir, 'result.json'), 'w') as f:
            json.dump(rec, f, indent=1)
        return {'PASS': 0, 'RIG': 3}.get(v, 2)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--leg', required=True, help='cmrig leg name (see README.md)')
    ap.add_argument('--images', required=True)
    ap.add_argument('--rdcudev', help='RDCUDEV.EXE (the NT legs; the amd64 one for a 64-bit leg)')
    ap.add_argument('--nvment', help="NVMENT 3.3's bin\\2KXP folder (legs whose nvme is 'nvment')")
    ap.add_argument('--launcher', help="the q35 launcher, launch-q35.ps1")
    ap.add_argument('--qemu-dll', required=True, help="the folder of the emulator's DLLs (the launcher's own)")
    ap.add_argument('--qemu-exe', help='override the launcher executable (X18 default: ' + X18_QEMU + ')')
    ap.add_argument('--base', help='read-only 98 SE qcow2 for the G3 or X18 legs')
    ap.add_argument('--cdrom', help='98 SE install CD for the G3 or X18 legs')
    ap.add_argument('--package-9x', help='candidate package 98-me directory for the G3 legs')
    ap.add_argument('--pfwq', help='debug-port RDCUPFW.VXD for x21line')
    ap.add_argument('--case', help='fixture variant for G3 or X18 (see README.md)')
    ap.add_argument('--work', required=True)
    ap.add_argument('--port', type=int, required=True)
    ap.add_argument('--keep', help='a folder the logs, screens and result.json are copied to; the leg folder under --work must not exist before the run and is then deleted')
    a = ap.parse_args(argv)
    if a.leg in E.NOT_QUEUEABLE:
        print('%s is not queueable: %s' % (a.leg, E.NOT_QUEUEABLE[a.leg]))
        return 3
    if a.leg not in E.LEGS:
        ap.error('unknown leg %s' % a.leg)
    if E.LEGS[a.leg].get('fault'):
        cases = E.LINE_CASES if a.leg == 'x21line' else E.ROUTE_VALUES
        if a.case not in cases or not all((a.base, a.cdrom, a.package_9x)):
            ap.error('fault legs require --case (%s), --base, --cdrom and --package-9x' % ', '.join(cases))
        if a.leg == 'x21line' and not a.pfwq:
            ap.error('x21line requires --pfwq')
    elif not a.launcher:
        ap.error('--launcher goes with the standard legs')
    if a.leg in X18_FIXTURES and a.case not in X18_FIXTURES[a.leg]:
        ap.error('%s requires --case (%s)' % (a.leg, ', '.join(X18_FIXTURES[a.leg])))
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
    except screens.GuestFault as e:
        r.note(str(e))
        code = 1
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
