"""The USB Tree read on one guest (README.md): this project's package
installed by its own installer, then the Tree's report, snapshot, probe,
firmware tables, quick save, the restart of the controller and the
restart's refusals, with a keyboard, a hub with a mouse behind it and a
stick on QEMU's qemu-xhci.

  python run_tree.py one --guest <profile> --base <image> --package <folder>
                         --e0cm <exe> --work <folder> --port N [--cdrom iso]
  python run_tree.py check --dir <work>/<profile> --core <rdc-usb-core>

  one and check also take --controller xhci|ehci|ich9, --inf rdcuxhci.inf|
  rdcuehci.inf and --mode full|door|trkey (ctlopt.py, README.md)

"one" is tests/guests/matrix/run_matrix.py's run with this folder's legs
and one disk more, the out disk, to which the guest copies the files the
Tree wrote. "check" reads those files back and compares them with what
was plugged, with the driver's header of the counter block and with each
other.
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
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..'))
sys.path.insert(0, os.path.join(HERE, '..', 'matrix'))
import qemuguest as q      # noqa: E402
import run_e0              # noqa: E402
import run_matrix as rm    # noqa: E402
import ctlopt              # noqa: E402

T_GUEST = os.path.join(HERE, 'guest')

# The topology the Tree is read against: the keyboard on root port 1, the
# full-speed hub on port 2 with the mouse on its port 1, the stick on 3.
rm.DEVICES.update({'hub': ('usb-hub', 'mhub', '2'), 'hmouse': ('usb-mouse', 'e0mouse', '2.1')})


MODES = ('full', 'door', 'trkey')
TRKEY_EXPORTS = {
    'RDC0': 'rdc0', 'RDC1': 'rdc1', 'RDCBLIST': 'rdcbeforelist',
    'RDCALIST': 'rdcafterlist', 'RDC2': 'rdc2',
}


class Tree(rm.Matrix):
    def __init__(self, a):
        super().__init__(a)
        if getattr(a, 'xp_standard_pc', False):
            hw = ['-machine', 'pc', '-cpu', 'pentium3', '-smp', '1', '-m', '1024',
                  '-rtc', 'base=localtime']
            self.p = dict(self.p, hw=hw, host_poweroff=True)
        self.mode = getattr(a, 'mode', 'full')
        self.ctl = ctlopt.resolve(getattr(a, 'controller', 'xhci'), getattr(a, 'inf', None))

    def guest_scripts(self):
        """The phase scripts on the medium as the reading's mode and
        controller want them (ctlopt.guest_text, ctlopt.door_text)."""
        for e in ('CMD', 'BAT'):
            p = os.path.join(self.medium, 'E0LEG.' + e)
            with open(p, 'rb') as f:
                t = f.read().decode('latin-1')
            if self.mode == 'door':
                t = ctlopt.door_text(t, ehci=self.ctl['controller'] != 'xhci')
            t = ctlopt.guest_text(t, self.ctl)
            with open(p, 'wb') as f:
                f.write(t.encode('latin-1'))

    def prepare(self):
        super().prepare()
        for f in os.listdir(T_GUEST):
            shutil.copy(os.path.join(T_GUEST, f), self.medium)
        os.remove(os.path.join(self.medium, 'E0DATA', 'BIG.BIN'))
        if self.mode == 'trkey':
            fixture = 'foreign' if os.environ.get('RDCU_TRKEY_FOREIGN') == '1' else 'genuine'
            with open(os.path.join(self.dir, 'tree-fixture.txt'), 'w') as expected:
                expected.write(fixture + '\n')
            if fixture == 'foreign':
                with open(os.path.join(self.medium, 'TREEFOR.NAM'), 'w') as marker:
                    marker.write('foreign\n')
        lead = 'KLEG' if self.mode == 'trkey' else 'TLEG'
        for e in ('CMD', 'BAT'):
            os.replace(os.path.join(self.medium, lead + '.' + e), os.path.join(self.medium, 'E0LEG.' + e))
        self.guest_scripts()
        self.note('mode %s, controller %s, INF %s%s' % (self.mode, self.ctl['controller'], self.ctl['inf'],
                                                       ' (does not suit the controller)' if not self.ctl['matches'] else ''))
        src = os.path.join(self.dir, 'out-src')
        os.makedirs(src)
        with open(os.path.join(src, 'OUTDISK.TAG'), 'w') as f:
            f.write('out\n')
        self.out = os.path.join(self.dir, 'out.qcow2')
        q.make_fat_image(self.qimg, src, self.out)

    def start(self, tag):
        if not getattr(self.a, 'w2k_sp3_logon', False):
            return super().start(tag)
        # The SP3 base stops at Administrator's logon or, intermittently,
        # a msgina dialog whose default button restarts the guest.
        for attempt in range(3):
            proc = super().start(tag)
            try:
                if self.wait_desktop(proc, 120, 400):
                    self.shot('%s-logon-%d' % (tag, attempt + 1))
                    q.send_chord(self.qmp, 'ret', self.layout)
                    try:
                        proc.wait(timeout=30)
                    except subprocess.TimeoutExpired:
                        return proc
            except (OSError, q.QmpError):
                if proc.poll() is None:
                    q.stop_qemu(proc, self.qmp)
                    raise
            if proc.poll() != 0 or attempt == 2:
                return proc
            self.note('%s: guest restarted at logon, trying another cold start' % tag)
            self.boots.pop()

    def run_box(self, text):
        """With an EHCI controller Windows can show System Settings Change
        (restart now?) once it has installed the companions' drivers, which
        takes the keys meant for the Run box and leaves the set-up's
        shutdown unsent. Yes restarts, and the machine's reboot action is to
        power off, which is what the shutdown is for."""
        if not self.ctl['default'] and text.lower().startswith(('shutdown ', 'cscript //nologo c:\\e0\\e0off.vbs')):
            try:
                q.send_chord(self.qmp, 'alt-y', self.layout)
                time.sleep(3)
                return super().run_box(text)
            except (OSError, q.QmpError) as e:
                self.note('shutdown after the restart question: %s' % e)
                return False
        return super().run_box(text)

    def qemu_args(self, tag):
        self.cold_hub = False
        a = ctlopt.qemu_args(super().qemu_args(tag), self.ctl)
        a[a.index('-name') + 1] = 'tr-' + self.a.guest
        return a + ['-drive', 'if=none,id=od0,format=qcow2,file=' + os.path.join(self.dir, 'out.qcow2'),
                    '-device', 'ide-hd,drive=od0,bus=ide.1,unit=1']

    @property
    def cd_source(self):
        # The out disk takes E: on 98 SE before the CD letter is observed.
        source = super().cd_source
        return r'F:\WIN98' if source and self.cd_drive is None else source

    # ---------------------------------------------------- the Tree's boxes

    def said(self, word):
        return any(l.startswith(word) for l in q.serial_lines(self.serial))

    def alive(self):
        try:
            q.hmp(self.qmp, 'info status')
            return True
        except Exception:
            return False

    def points(self):
        s = q.grab(self.qmp, os.path.join(self.dir, 't.ppm'))
        self.across = len(range(0, s.w, 4))
        return [s.px(x, y) for y in range(0, s.h - 32, 4) for x in range(0, s.w, 4)]

    @staticmethod
    def differ(a, b):
        return 10 ** 6 if len(a) != len(b) else sum(1 for x, y in zip(a, b) if x != y)

    def still(self, a, b):
        """Whether the screen stayed the same between two readings. On
        Vista and 7 a box's default button pulses while the box has the
        focus (105 points of this grid in a reading of 7 and of Vista, all
        within 80 by 16 pixels) and the busy pointer turns while a program
        starts: there a screen whose changed points all lie within 120 by
        48 pixels is still."""
        if self.p.get('watch') != 'nt6':
            return self.differ(a, b) < 20
        if len(a) != len(b):
            return False
        at = [i for i, (x, y) in enumerate(zip(a, b)) if x != y]
        if not at:
            return True
        n = self.across
        xs = [i % n for i in at]
        ys = [i // n for i in at]
        return (max(xs) - min(xs)) * 4 <= 120 and (max(ys) - min(ys)) * 4 <= 48

    def focused(self, least=60):
        """Whether a window's active title bar is on the screen: a row with
        least points of its dark blue, above the taskbar (2000 and XP; on 98 SE
        and ME the boxes opened with the focus). Vista's and 7's basic theme
        draws the active and an inactive title bar in nearly the same pale
        blue, which no pixel reading here tells apart; there the guest
        brings the box forward itself (guest/TRUN.VBS) and boxes() asks
        nothing of this."""
        if self.p['family'] == '9x' or self.p.get('watch') == 'nt6':
            return True
        s = q.grab(self.qmp, os.path.join(self.dir, 't.ppm'))
        for y in range(0, s.h - 40, 2):
            run = 0
            for x in range(s.w):
                c = s.px(x, y)
                run = run + 1 if c[0] < 56 and c[1] < 100 and c[2] > 96 and c[2] > c[0] + 60 else 0
                if run >= least:
                    return True
        return False

    def keys(self, name, seq):
        for k in seq:
            q.send_chord(self.qmp, k, self.layout)
            time.sleep(1.5)
        self.note('%s: keys %s' % (name, ' '.join(seq)))

    def restart_keys(self):
        return ['tab' if self.p.get('watch') == 'nt6' else 'shift-tab', 'ret']

    def consent(self, name):
        # The Tree's shield button starts ShellExecute's runas request.
        # Keep the secure desktop before and after the profile's answer.
        time.sleep(15)
        self.shot('uac-%s-before' % name)
        key = 'alt-n' if name == 'rst-lim-no' else self.p['elevated']
        self.keys(name, [key])
        time.sleep(15)
        self.shot('uac-%s-after' % name)

    def boxes(self, name, mode, limit=1500):
        """One run of the Tree (the guest waits for it): a screen that
        changed from the desktop's and then stayed the same is a box; it is
        kept and answered, the restart question's with Tab, Enter on nt6
        and Shift+Tab, Enter elsewhere, or Enter (Cancel, the default), the
        others with Enter, until the guest gives the exit code."""
        if mode == 'none':
            acts = []
        elif mode == 'confirm':
            acts = [self.restart_keys()]
        else:
            acts = [['ret']]
        t0 = time.time()
        n = 0
        # The desktop as the first run of this start found it: a box can be
        # up before the host reads a later run's request.
        base = getattr(self, 'desk', None)
        prev = last = None
        since = time.time()
        while time.time() - t0 < limit and not self.said('E0 EXIT %s ' % name):
            if not self.alive():
                return
            try:
                cur = self.points()
            except Exception:
                time.sleep(3)
                continue
            if base is None:
                base = self.desk = cur
            stable = prev is not None and self.still(cur, prev)
            prev = cur
            if stable and (self.differ(cur, base) > 300 or time.time() - since > 240):
                n += 1
                self.shot('tree-%s-%d' % (name, n))
                if self.p.get('watch') == 'nt6':
                    # The guest's TRUN.VBS brings the Tree's box forward
                    # every 2 s; an Alt+Tab would take the focus from it.
                    pass
                elif last is not None and self.differ(cur, last) < 300 or not self.focused():
                    # It opened without the focus.
                    self.keys(name, ['alt-tab'])
                last = cur
                if mode != 'none' or time.time() - t0 > 300:
                    self.keys(name, acts.pop(0) if acts else ['ret'])
                    if n == 1 and name in ('rst-lim', 'rst-lim-no'):
                        if self.said('E0 WANT uac %s' % name):
                            self.consent(name)
                time.sleep(3)
                prev = None
                since = time.time()
            time.sleep(3)
        self.note('%s: %d boxes, %d s' % (name, n, time.time() - t0))

    def win_restart(self, name):
        """The same restart from the window: the controller selected in the
        tree (its fifth row), Action > Restart Controller. The watcher is
        off from here on: it would take the window for a wizard."""
        rm.Watch.look = lambda w: None
        self.shot('tree-%s-window' % name)
        if not self.focused(100):    # a selected row is up to 70 points
            self.keys(name, ['alt-tab'])
            time.sleep(3)
        self.keys(name, ['home', 'down', 'down', 'down', 'down'])
        time.sleep(6)
        self.shot('tree-%s-selected' % name)
        self.keys(name, ['alt-a'])
        self.shot('tree-%s-menu' % name)
        self.keys(name, ['r'])
        time.sleep(25)
        self.shot('tree-%s-question' % name)
        if not self.focused(100):    # a selected row is up to 70 points
            self.keys(name, ['alt-tab'])
        self.keys(name, self.restart_keys())
        time.sleep(75)
        self.shot('tree-%s-answer' % name)
        self.keys(name, ['ret'])
        time.sleep(15)
        self.shot('tree-%s-after' % name)

    def on_line(self, l, w):
        p = l.split()
        if l.startswith('E0 WANT tree ') and len(p) > 4:
            self.note('guest: ' + l)
            self.boxes(p[3], p[4])
        elif l.startswith('E0 WANT uac '):
            self.note('guest: ' + l)
        elif l.startswith('E0 WANT winrestart'):
            self.note('guest: ' + l)
            self.win_restart(p[3])
        elif l.startswith('E0 WANT quicksave'):
            self.note('guest: ' + l)
            self.keys('quicksave', ['ctrl-alt-f11'])
            for i in range(8):
                time.sleep(15)
                self.shot('tree-qs-%d' % i)
        elif l.startswith('E0 WANT pmem'):
            self.note('guest: ' + l)
            mem = int(self.p['hw'][self.p['hw'].index('-m') + 1]) << 20
            try:
                q.qmp(self.qmp, 'pmemsave', {'val': 0, 'size': mem, 'filename': os.path.join(self.dir, 'pmem.bin')})
            except Exception as e:
                self.note('pmemsave: %s' % e)
        else:
            super().on_line(l, w)


# ---------------------------------------------------------------- read-back

def fat_root(qimg, image, work):
    """Every file of the root directory of a FAT16 disk image, by name."""
    raw = os.path.join(work, 'out.raw')
    subprocess.run([qimg, 'convert', '-O', 'raw', image, raw], check=True, capture_output=True)
    out = {}
    with open(raw, 'rb') as f:
        mbr = f.read(512)
        start = struct.unpack_from('<I', mbr, 0x1c6)[0] * 512
        f.seek(start)
        bs = f.read(512)
        bps, spc, rsv, nfat, nroot = struct.unpack_from('<HBHBH', bs, 11)
        spf = struct.unpack_from('<H', bs, 22)[0]
        f.seek(start + rsv * bps)
        fat = f.read(spf * bps)
        root_off = start + (rsv + nfat * spf) * bps
        f.seek(root_off)
        root = f.read(nroot * 32)
        data = root_off + nroot * 32
        for i in range(nroot):
            e = root[i * 32:(i + 1) * 32]
            if e[0] == 0:
                break
            if e[0] == 0xe5 or e[11] & 0x18:
                continue
            n = e[0:8].decode('latin-1').rstrip()
            x = e[8:11].decode('latin-1').rstrip()
            c, size = struct.unpack_from('<HI', e, 26)
            b = bytearray()
            while 2 <= c < 0xfff8 and len(b) < size:
                f.seek(data + (c - 2) * spc * bps)
                b.extend(f.read(spc * bps))
                c = struct.unpack_from('<H', fat, c * 2)[0]
            out[n + ('.' + x if x else '')] = bytes(b[:size])
    os.remove(raw)
    return out


def counter_fields(core):
    """The words of XHCIHC_COUNTERS in order, arrays expanded, from the
    core's header."""
    p = os.path.join(core, 'src', 'xhci', 'xhci_counters.h')
    if not os.path.exists(p):   # a pinned core older than the move of the header
        p = os.path.join(core, 'candidate', 'xhci98', 'xhci_counters.h')
    t = open(p, encoding='latin-1').read()
    consts = dict((k, int(v.rstrip('uUlL'), 0)) for k, v in re.findall(r'#define\s+(\w+)\s+\(?(\w+)\)?', t)
                  if re.match(r'^(0x[0-9a-fA-F]+|\d+)[uUlL]*$', v))
    t = re.sub(r'/\*.*?\*/', '', t, flags=re.S)
    m = re.search(r'typedef\s+struct\s+_XHCIHC_COUNTERS\s*\{(.*?)\}\s*XHCIHC_COUNTERS', t, re.S)
    out = []
    for names in re.findall(r'\bULONG\s+([^;]+);', m.group(1)):
        for n in names.split(','):
            n = n.strip()
            a = re.match(r'(\w+)\s*\[\s*(\w+)\s*\]', n)
            if a:
                k = a.group(2)
                k = consts[k] if k in consts else int(k.rstrip('uUlL'), 0)
                out += ['%s[%d]' % (a.group(1), i) for i in range(k)]
            else:
                out.append(n)
    return out


def acpi_ok(b):
    if b[:8] == b'RSD PTR ':
        return sum(b[:20]) % 256 == 0
    if b[:4] == b'FACS':
        return len(b) >= 64 and struct.unpack_from('<I', b, 4)[0] == len(b)
    return len(b) >= 36 and struct.unpack_from('<I', b, 4)[0] == len(b) and sum(b) % 256 == 0


def ctl_check(a, want_stick=True):
    """The reading's checks on the controller (ctlopt.check_controller),
    written to door.txt; the exit code 1 when one failed."""
    lines, logs, checks = ctlopt.load(a.dir)
    ctl = ctlopt.resolve(a.controller, a.inf)
    strict = a.mode == 'door' and ctl['controller'] != 'xhci' and ctl['matches']
    profile = None
    if strict:
        with open(os.path.join(a.dir, 'result.json')) as f:
            profile = json.load(f).get('profile', '')
    res = ctlopt.check_controller(logs, checks, ctl, want_stick, strict_profile=profile)
    if a.mode == 'door' and ctl['matches']:
        res.append(ctlopt.exit_check(lines, 'install', '0', '3'))
        if 'driver-file' not in checks:
            res.append(('guest:driver-file', 'FAIL', 'missing driver-file check'))
    ended = 'E0 END' in lines
    text = 'controller %s, INF %s\n' % (ctl['controller'], ctl['inf'])
    text += '\n'.join(ctlopt.format_checks(res)) + '\n'
    text += 'reading %s\n' % ('ended (E0 END seen)' if ended else 'did not reach its end')
    with open(os.path.join(a.dir, 'door.txt'), 'w') as f:
        f.write(text)
    print(text)
    return ctlopt.verdict_code(res) or (0 if ended else 1)


def trkey_exports(files, lines):
    """Registry exports copied to OUT and marked complete on COM1."""
    logs = {}
    for stage, name in TRKEY_EXPORTS.items():
        data = files.get(stage + '.REG')
        prefix = 'E0 EXPORT ' + stage + ' '
        marks = [line for line in lines if line.startswith(prefix)]
        if not data or marks != [prefix + str(len(data))]:
            continue
        encoding = 'utf-16' if data.startswith(b'\xff\xfe') else 'latin-1'
        try:
            text = data.decode(encoding)
        except UnicodeError:
            continue
        header = text.split('\r\n', 1)[0]
        if (header in ('REGEDIT4', 'Windows Registry Editor Version 5.00') and
                text.endswith('\r\n\r\n') and '\x00' not in text):
            logs[name] = text
    return logs


def trkey_check(d, qimg=None):
    """Check the live OUT disk or replay its saved exports, then write trkey.txt."""
    lines, logs, _ = ctlopt.load(d)
    names = [stage + '.REG' for stage in TRKEY_EXPORTS]
    keep = os.path.join(d, 'exports')
    files = {}
    if qimg is not None:
        try:
            files = fat_root(qimg, os.path.join(d, 'out.qcow2'), d)
        except (OSError, subprocess.CalledProcessError, struct.error) as e:
            print('OUT disk read failed: %s' % e)
        os.makedirs(keep, exist_ok=True)
        for name in names:
            path = os.path.join(keep, name)
            if name in files:
                with open(path, 'wb') as f:
                    f.write(files[name])
            elif os.path.isfile(path):
                os.remove(path)
    else:
        for name in names:
            path = os.path.join(keep, name)
            if os.path.isfile(path):
                with open(path, 'rb') as f:
                    files[name] = f.read()
    for name in TRKEY_EXPORTS.values():
        logs.pop(name, None)
    logs.update(trkey_exports(files, lines))
    expected = os.path.join(d, 'tree-fixture.txt')
    fixture = None
    if os.path.isfile(expected):
        with open(expected) as f:
            fixture = f.read().strip()
    res = ctlopt.check_trkey(logs, lines, expected_fixture=fixture)
    ended = lines.count('E0 END') == 1
    text = '\n'.join(ctlopt.format_checks(res)) + '\nreading %s\n' % (
        'ended (E0 END seen)' if ended else 'did not reach its end')
    with open(os.path.join(d, 'trkey.txt'), 'w') as f:
        f.write(text)
    print(text)
    return ctlopt.verdict_code(res) or (0 if ended else 1)


def limited_checks(profile, lines, mouse=None):
    if profile not in ('vista', '7'):
        return []
    out = []
    for name, code in (('rst-lim', '0'), ('rst-lim-no', '1')):
        exits = [l.split()[-1] for l in lines if l.startswith('E0 EXIT %s ' % name)]
        out.append((name + ' exit ' + code, exits == [code]))
        for check in ('kbd-' + name, 'stick-' + name + '-write', 'stick-' + name + '-read'):
            readings = [l.split()[3] for l in lines if l.startswith('E0 CHECK %s ' % check)]
            out.append((check, readings == ['PASS']))
        motion = (mouse or {}).get('mouse-' + name, {})
        out.append(('mouse-' + name, motion.get('usb_mouse_active') is True and
                    motion.get('pixels_changed', 0) > 0))
    return out


def check(a):
    mode = getattr(a, 'mode', 'full')
    if mode == 'trkey':
        return trkey_check(a.dir)
    if mode == 'door':
        return ctl_check(a)
    if not a.core:
        raise SystemExit('check: --core is needed for the full reading')
    d = a.dir
    qimg = os.path.join(os.path.dirname(shutil.which('qemu-img') or ''), 'qemu-img.exe')
    if not os.path.exists(qimg):
        qimg = 'qemu-img'
    keep = os.path.join(d, 'files')
    if os.path.exists(os.path.join(d, 'out.qcow2')):
        files = fat_root(qimg, os.path.join(d, 'out.qcow2'), d)
        os.makedirs(keep, exist_ok=True)
        for n, b in files.items():
            with open(os.path.join(keep, n), 'wb') as f:
                f.write(b)
    else:
        files = dict((n, open(os.path.join(keep, n), 'rb').read()) for n in os.listdir(keep))
    out = []
    say = out.append
    for n in sorted(files):
        say('%-14s %8d  %s' % (n, len(files[n]), hashlib.sha256(files[n]).hexdigest()))
    want = counter_fields(a.core)
    say('counter words in the core\'s header: %d' % len(want))
    if 'CTR.TXT' in files:
        got = {}
        for m in re.finditer(r'^\s*([A-Za-z]\w*(?:\[\d+\])?|counter \d+)\s*[:=]?\s+(\d+)\s*$',
                             files['CTR.TXT'].decode('latin-1').replace('\r', ''), re.M):
            got.setdefault(int(m.group(2)) - 1, m.group(1))
        bad = [(i, w, got.get(i)) for i, w in enumerate(want) if got.get(i) != w]
        say('self-test counters: %d named of %d, %d not as the header: %s' % (
            len([i for i in got if i < len(want)]), len(want), len(bad), bad[:6]))
        say('  past the block: %s' % [got.get(i) for i in range(len(want), len(want) + 2)])
    pm = os.path.join(d, 'pmem.bin')
    mem = open(pm, 'rb').read() if os.path.exists(pm) else None
    for n in sorted(files):
        if n.endswith('.DAT'):
            b = files[n]
            say('%s: %s; in guest memory: %s' % (n, 'checks out' if acpi_ok(b) else 'DOES NOT CHECK OUT',
                                                 '-' if mem is None else ('%#x' % mem.find(b) if b in mem else 'no')))
    with open(os.path.join(d, 'result.json')) as f:
        rec = json.load(f)
    limited = limited_checks(rec.get('profile'), rec.get('lines', []), rec.get('mouse', {}))
    for title, ok in limited:
        say('%s %s' % ('PASS' if ok else 'FAIL', title))
    text = '\n'.join(out) + '\n'
    with open(os.path.join(d, 'check.txt'), 'w') as f:
        f.write(text)
    print(text)
    controller_result = ctl_check(a) if getattr(a, 'controller', 'xhci') != 'xhci' or getattr(a, 'inf', None) else 0
    return 1 if controller_result or any(not ok for _, ok in limited) else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    o = sub.add_parser('one')
    o.add_argument('--guest', required=True, choices=rm.ORDER)
    for n in ('--base', '--package', '--e0cm', '--work'):
        o.add_argument(n, required=True)
    o.add_argument('--port', type=int, required=True)
    o.add_argument('--cdrom')
    o.add_argument('--prepare-only', action='store_true',
                   help='build the overlay and guest media without launching a guest')
    o.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    o.add_argument('--layout', choices=('qwerty', 'dvorak'))
    o.add_argument('--xp-standard-pc', action='store_true',
                   help="use the XP first-release base's single CPU and wait for its manual power-off")
    o.add_argument('--w2k-sp3-logon', action='store_true',
                   help="answer the SP3 base's logon and retry a restart at its first-start dialog")
    rm.add_leg_args(o)
    ctlopt.add_args(o)
    o.add_argument('--mode', choices=MODES, default='full',
                   help="full (default); door: the controller, root hub and stick listed, the Tree's report and "
                        "first snapshot, no restart of the controller; trkey: the settings key move and the "
                        "uninstall")
    c = sub.add_parser('check')
    c.add_argument('--dir', required=True)
    c.add_argument('--core')
    ctlopt.add_args(c)
    c.add_argument('--mode', choices=MODES, default='full')
    a = ap.parse_args()
    if a.cmd == 'one' and a.mode in ('door', 'trkey') and a.guest not in ('98se', 'me', '2000', 'xp'):
        o.error('--mode %s supports 98se, me, 2000 and xp' % a.mode)
    if a.cmd == 'check':
        return check(a)
    if a.xp_standard_pc and a.guest != 'xp':
        o.error('--xp-standard-pc requires --guest xp')
    if a.w2k_sp3_logon and a.guest != '2000':
        o.error('--w2k-sp3-logon requires --guest 2000')
    r = Tree(a)
    r.prepare()
    if a.prepare_only:
        return 0
    ok = False
    try:
        r.setup_boot()
        ok = r.leg()
    except Exception as e:
        r.note('stopped: %s' % e)
    finally:
        r.finish()
    r.note('reading %s' % ('ended (E0 END seen)' if ok else 'did not reach its end'))
    verdict = trkey_check(r.dir, r.qimg) if a.mode == 'trkey' else 0
    return verdict if ok else 1


if __name__ == '__main__':
    sys.exit(main())
