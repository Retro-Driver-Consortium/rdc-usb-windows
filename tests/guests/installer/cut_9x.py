"""The power cut right after Setup copied a bridge's port driver, on Windows
98 SE and ME: the console installer (/uas /yes) with its output on COM1, and
QEMU ended the moment it says "Copied <name>.pdr to". The disk is written
through, so what the guest gave the disk is kept and what still lay in its
cache is lost, as at a real power cut. The disk is read here at once: every
file Setup had said was copied is there with the package's bytes. Then
Windows is started again, the installer run again to its end, and the disk
read once more. A subclass of tests/guests/matrix/run_matrix.py's reading.

  python cut_9x.py --guest 98se --base <image> --package <folder>
                   --e0cm <E0CM.EXE> --work <folder> --port N [--cdrom <CD>]
                   [--programs <folder>] [--qemu exe]

--programs: the folder whose installer programs replace the package's (the
build under test, or an earlier one as the failing control).
Exit 0: every check passed; 2: a check failed; 1: the reading did not end.
"""

import argparse
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'matrix'))
import run_matrix          # noqa: E402
import qemuguest as q      # noqa: E402

# A file and where it went: a folder or the file itself, whole or below the Windows folder. Only a whole
# line is read here: the last one, the port driver's, can stop anywhere, and its folder is known.
COPIED = re.compile(rb'^Copied (\S+\.\w{3}) to\s+(?:the )?(\S*?)(?: folder)?\.?\r?\n', re.M | re.I)
PDR = re.compile(rb'^Copied \S+\.pdr to ', re.M | re.I)
RUN = r'%XC%:\PKG\TOOLS\RDCUINST\RDCUINST.EXE /uas /yes /nopause /notray /log C:\E0\RUN.LOG'

CUT = ['@echo off', 'set XC=%1', 'echo E0 PHASE 1 cut>COM1', r'call %XC%:\E0NAP.BAT xxxxxx',
       RUN + '>COM1', r'call %XC%:\E0EXIT.BAT cut-run', 'echo E0 END>COM1']


def probe(name):
    """The guest's half of the input check: up to 180 s for the line the host types into Run."""
    return [r'if exist C:\E0\KBD.ON del C:\E0\KBD.ON', 'echo E0 WANT input %s %%XC%%>COM1' % name, 'set XN=',
            ':loop', r'if exist C:\E0\KBD.ON goto ok', 'if "%XN%"=="xxxxxxxxxxxxxxxxxx" goto no',
            'choice /c:x /t:x,10 /n >NUL', 'set XN=%XN%x', 'goto loop',
            ':ok', 'echo E0 CHECK keyboard-%s PASS>COM1' % name, 'goto typed',
            ':no', 'echo E0 CHECK keyboard-%s FAIL>COM1' % name, ':typed']


# The first start after the cut: the machine's keyboard and pointer before anything is run, then Setup again.
AGAIN = ['@echo off', 'set XC=%1', 'echo E0 PHASE 2 again>COM1', r'call %XC%:\E0NAP.BAT xxxxxx'] + probe('cut') + [
         RUN + r'>C:\E0\RUN.TXT', r'call %XC%:\E0EXIT.BAT again', r'call %XC%:\E0SEND.BAT out-again C:\E0\RUN.TXT',
         'echo E0 POWEROFF>COM1', 'rundll32.exe shell32.dll,SHExitWindowsEx 5']
LAST = ['@echo off', 'set XC=%1', 'echo E0 PHASE 2 last>COM1', r'call %XC%:\E0NAP.BAT xxxxxx'] + probe('last') + [
        'echo E0 END>COM1', 'echo E0 POWEROFF>COM1', 'rundll32.exe shell32.dll,SHExitWindowsEx 5']


def fat_files(raw, folders):
    """{folder\\NAME.EXT: bytes} of the named folders of the first partition (FAT16 or FAT32) of a raw image; a file
    whose cluster chain is shorter than its size keeps the bytes there are."""
    out = {}
    with open(raw, 'rb') as f:
        start = struct.unpack_from('<I', f.read(512), 0x1c6)[0] * 512
        f.seek(start)
        b = f.read(512)
        bps, spc, rsv, nfat, nroot = struct.unpack_from('<HBHBH', b, 11)
        spf = struct.unpack_from('<H', b, 22)[0]
        fat32 = spf == 0
        if fat32:
            spf = struct.unpack_from('<I', b, 36)[0]
        fat_at = start + rsv * bps
        root_at = fat_at + nfat * spf * bps
        data_at = root_at + nroot * 32
        size = spc * bps
        f.seek(fat_at)
        fat = f.read(spf * bps)
        end = 0x0ffffff8 if fat32 else 0xfff8

        def chain(c):
            data, seen = b'', set()
            while 2 <= c < end and c not in seen:
                seen.add(c)
                f.seek(data_at + (c - 2) * size)
                data += f.read(size)
                c = (struct.unpack_from('<I', fat, c * 4)[0] & 0x0fffffff if fat32
                     else struct.unpack_from('<H', fat, c * 2)[0])
            return data

        def entries(d):
            for i in range(0, len(d), 32):
                e = d[i:i + 32]
                if len(e) < 32 or e[0] == 0:
                    return
                if e[0] == 0xe5 or e[11] & 0x08:
                    continue
                n = e[:8].decode('latin1').rstrip()
                x = e[8:11].decode('latin1').rstrip()
                c = struct.unpack_from('<H', e, 26)[0]
                if fat32:
                    c |= struct.unpack_from('<H', e, 20)[0] << 16
                yield (n + ('.' + x if x else '')).upper(), e[11], c, struct.unpack_from('<I', e, 28)[0]

        if fat32:
            root = chain(struct.unpack_from('<I', b, 44)[0])
        else:
            f.seek(root_at)
            root = f.read(nroot * 32)
        for folder in folders:
            d = root
            for part in folder.split('\\'):
                sub = [e for e in entries(d) if e[0] == part and e[1] & 16]
                if not sub:
                    d = b''
                    break
                d = chain(sub[0][2])
            for n, attr, c, length in entries(d):
                if not attr & 16:
                    out[folder + '\\' + n] = chain(c)[:length]
    return out


class Cut9x(run_matrix.Matrix):
    FOLDERS = ('WINDOWS\\SYSTEM\\IOSUBSYS', 'WINDOWS\\INF', 'WINDOWS\\INF\\OTHER', 'WINDOWS\\SYSTEM32\\DRIVERS',
               'RDCUSB', 'RDCUSB\\CLASS')

    def prepare(self):
        self.step, self.cut_at, self.disks, self.said = 'setup', None, {}, []
        super().prepare()
        if self.a.programs:
            for n in os.listdir(self.a.programs):
                if n.upper().endswith('.EXE') and n.upper() != 'SETUP.EXE':
                    shutil.copy(os.path.join(self.a.programs, n), os.path.join(self.medium, 'PKG', 'tools', 'rdcuinst'))
        inst = os.path.join(self.medium, 'PKG', 'tools', 'rdcuinst', 'RDCUINST.EXE')
        self.inst = run_matrix.q.sha256_file(inst)
        self.note('installer under test: RDCUINST.EXE SHA-256 ' + self.inst)

    def qemu_args(self, tag):
        a = super().qemu_args(tag)
        i = [k for k, x in enumerate(a) if x.startswith('if=none,id=hd0,')][0]
        a[i] = a[i].replace('id=hd0,', 'id=hd0,cache=writethrough,')
        return a

    def start(self, tag):
        if tag.startswith('b'):
            self.step = {'setup': 'cut', 'cut': 'again', 'again': 'last'}[self.step]
            lines = {'cut': CUT, 'again': AGAIN, 'last': LAST}[self.step]
            with open(os.path.join(self.medium, 'E0LEG.BAT'), 'w', newline='') as f:
                f.write('\r\n'.join(lines) + '\r\n')
            if self.step != 'cut':
                self.read_disk('after-cut' if self.step == 'again' else 'after-again')
        p = super().start(tag)
        if self.step == 'cut':
            threading.Thread(target=self.cut, args=(p, os.path.join(self.dir, 'serial-%s.log' % tag)),
                             daemon=True).start()
        return p

    def cut(self, proc, serial):
        """The power cut: QEMU killed as soon as the port driver's line is on COM1."""
        while proc.poll() is None:
            try:
                with open(serial, 'rb') as f:
                    text = f.read()
            except OSError:
                text = b''
            if PDR.search(text):
                proc.kill()
                self.cut_at = time.time()
                self.said = sorted(set(self.place(m.group(1), m.group(2)) for m in COPIED.finditer(text)) |
                                   set(self.place(m.group(0).split()[1], b'') for m in PDR.finditer(text)))
                self.note('power cut after: ' + ', '.join(self.said))
                return
            time.sleep(0.005)

    @staticmethod
    def place(name, to):
        """The path below C: of a file Setup said it copied."""
        name, to = name.decode('latin1').upper(), to.decode('latin1').upper() or 'SYSTEM\\IOSUBSYS'
        to = to[3:] if to.startswith('C:\\') else 'WINDOWS\\' + to
        return to if to.endswith('\\' + name) else to + '\\' + name

    def exited_after_poweroff(self, proc, deadline=None):
        if self.step == 'cut' and self.cut_at is not None:
            return True
        return super().exited_after_poweroff(proc, deadline)

    def on_line(self, l, w):
        super().on_line(l, w)
        if l.startswith('E0 WANT input '):
            # the machine's own keyboard and pointer: the pointer moved, then a line typed into Run, over the
            # poller's own window (console=True: the desktop with that window is taken too)
            self.move_mouse(l.split()[3])
            back = 1 if len(self.mouse) % 2 == 0 else -1
            typed = False
            for _ in range(6):      # back by steps, off the icons and the tray, until the desktop gate knows the screen
                for _ in range(2):
                    q.qmp(self.qmp, 'input-send-event', {'events': [
                        {'type': 'rel', 'data': {'axis': 'x', 'value': 15 * back}},
                        {'type': 'rel', 'data': {'axis': 'y', 'value': 10 * back}}]})
                    time.sleep(0.15)
                time.sleep(2)
                if self.open_run(w, console=True):
                    time.sleep(5)
                    typed = (self.type_run(w, l.split()[4] + r':\E0KBD.BAT K1', console=True)
                             and self.window_input(w, 'run', 'ret', console=True))
                    break
            self.note('Run line for the keyboard check: ' + ('sent' if typed else 'not sent'))

    def read_disk(self, name):
        raw = os.path.join(self.dir, name + '.raw')
        subprocess.run([self.qimg, 'convert', '-O', 'raw', self.disk, raw], check=True, capture_output=True)
        try:
            self.disks[name] = fat_files(raw, self.FOLDERS)
        finally:
            os.remove(raw)
        for n, data in sorted(self.disks[name].items()):
            if 'RDCU' in n.rsplit('\\', 1)[-1] or 'RETROD' in n:
                self.note('%s: %s %d %s' % (name, n, len(data), hashlib.sha256(data).hexdigest()))

    def checks(self):
        out = []
        pkg = {}
        for d, _, names in os.walk(os.path.join(self.medium, 'PKG')):
            for n in names:
                with open(os.path.join(d, n), 'rb') as f:
                    pkg.setdefault(n.upper(), set()).add(f.read())
        out.append(('cut', self.cut_at is not None and bool(self.said), 'the power was cut at the port driver\'s line'))
        end = self.disks.get('after-again', {})
        cut = self.disks.get('after-cut', {})
        for k in self.said:
            n = k.rsplit('\\', 1)[-1]
            good = set(pkg.get(n, ()))
            if n.endswith('.INF') and k in end:
                good.add(end[k])    # one INF is written without its CopyFiles line: the finished run's is right too
            for name, disk in (('cut', cut), ('again', end)):
                got = disk.get(k)
                out.append((name + '.' + k, got in good,
                            'absent' if got is None else '%d bytes%s' % (len(got), '' if got in good else ', damaged')))
        # ME has its own USB storage driver, and Setup installs this one on 98 SE alone.
        files = () if self.a.guest == 'me' else (
            'WINDOWS\\SYSTEM\\IOSUBSYS\\RDCUMSIO.PDR', 'WINDOWS\\INF\\RDCUMSIO.INF', 'WINDOWS\\INF\\RDCUMSC.INF',
            'WINDOWS\\SYSTEM32\\DRIVERS\\RDCUMSC.SYS')
        for k in files:
            out.append(('storage.' + k.rsplit('\\', 1)[-1], end.get(k) in pkg.get(k.rsplit('\\', 1)[-1], ()),
                        'the storage driver after the second run'))
        left = [k for k in end if re.search(r'\\(RDCU|RETROD)[^\\]*\.(TX\d|OLD|TMP|BAK|OUT|NEW|RDN|RDO|IS\$|IN\$|X\d\d)$', k)]
        out.append(('again.nothing-left', bool(end) and not left, ', '.join(left) or 'no marker or side copy'))
        lines = self.all_lines()
        out.append(('again.exit', any(re.match(r'E0 EXIT again [03]\b', l) for l in lines), 'the second run ended done'))
        out.append(('started', any(l.startswith('E0 PHASE 2 last') for l in lines), 'Windows started after it'))
        for name in ('cut', 'last'):
            out.append(('keyboard.' + name, 'E0 CHECK keyboard-%s PASS' % name in lines, 'a line typed into Run was run'))
            # The pointer gone from one place and drawn 150 by 100 away: a cursor that blinks changes no such span.
            box = self.mouse.get(name, {}).get('box') or (0, 0, 0, 0)
            out.append(('pointer.' + name, box[2] - box[0] >= 100 and box[3] - box[1] >= 60, 'changed box %s' % (box,)))
        return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--guest', required=True, choices=['98se', 'me'])
    for n, text in (('base', 'the installed system image, only read'), ('package', "make_pkg.py's folder"),
                    ('e0cm', 'E0CM.EXE'), ('work', 'the working folder; <work>/<guest> must not exist')):
        ap.add_argument('--' + n, required=True, help=text)
    ap.add_argument('--port', type=int, required=True)
    ap.add_argument('--cdrom')
    ap.add_argument('--programs')
    ap.add_argument('--layout', choices=('qwerty', 'dvorak'))
    ap.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    a = ap.parse_args()
    for k in ('legs', 'legs_only', 'rdcudev', 'ftdi', 'dbgview', 'ctllen'):
        setattr(a, k, None)
    a.flavour = 'release'
    r = Cut9x(a)
    r.prepare()
    ok = False
    try:
        r.setup_boot()
        ok = r.leg()
    except Exception as e:
        r.note('stopped: %r' % e)
    checks = r.checks()
    for n, good, why in checks:
        r.note('check %-24s %s  %s' % (n, 'PASS' if good else 'FAIL', why))
    with open(os.path.join(r.dir, 'cut.json'), 'w') as f:
        json.dump({'installer_sha256': r.inst, 'said': r.said, 'checks': checks, 'ended': ok}, f, indent=1)
    if not ok:
        return 1
    return 0 if all(c[1] for c in checks) else 2


if __name__ == '__main__':
    sys.exit(main())
