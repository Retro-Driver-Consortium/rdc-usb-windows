"""Run the x98sim legs on the fault-switch QEMU model, judge a saved
reading, or print a leg's QEMU command line and host script (README.md)."""
# Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.

import argparse
import copy
import json
import os
import re
import shutil
import socket
import subprocess
import sys
import threading
import time
from pathlib import Path

# Imports must not write caches into the imported rigs.
sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..', 'x98reg'))
sys.path.insert(0, os.path.join(HERE, '..', 'matrix'))
sys.path.insert(0, os.path.join(HERE, '..', 'matrix9x'))
import run_x98reg as r98          # noqa: E402  (imports run_matrix and legs)
import x98sim_legs as XL          # noqa: E402
import run_matrix9x as m9         # noqa: E402
import x98sim_check as XC         # noqa: E402
import screens                   # noqa: E402

rm = r98.rm
legs = r98.legs
q = rm.q

for _leg in XL.LEGS:
    _entry = dict(kind='xsim', task=_leg['row'], qemu=True, systems=_leg['systems'],
                  values=dict(_leg['values']))
    if _leg.get('needs'):
        _entry['needs'] = tuple(_leg['needs'])
    if _leg['name'] in legs.LEGS and legs.LEGS[_leg['name']] != _entry:
        raise ValueError('leg collision: ' + _leg['name'])
    legs.LEGS[_leg['name']] = _entry
    if _leg['name'] not in legs.ORDER:
        legs.ORDER.append(_leg['name'])

# One QMP client at a time: the sampler thread and the matrix's own loop
# share QEMU's single QMP server.
_QLOCK = threading.RLock()
if not getattr(q.qmp, 'x98sim_locked', False):
    _raw_qmp = q.qmp

    def _locked_qmp(*args, **kw):
        with _QLOCK:
            return _raw_qmp(*args, **kw)
    _locked_qmp.x98sim_locked = True
    q.qmp = _locked_qmp

UAS_MIB = 64
UAS_SIGNATURE = 0x314C4B58  # 'XKL1'
G2_SIGNATURE = 0x324A5358   # 'XSJ2'
G2_READS = 6                # XREAD1..6.BIN, 256 KiB each: reads no cache has seen
SJ_SERIAL = 'XSJ00001'
# :stick can wait 420 s, then pause 30 s after printing the drive.
SILENT_S = int(os.environ.get('RDCU_SILENT_S', '450'))
BOT_FILES = ('rdcumsc.inf', 'rdcumsc.sys', 'rdcumsio.inf', 'rdcumsio.pdr')
UAS_9X_FILES = ('rdcuas.inf', 'rdcuas.sys', 'rdcuasio.inf', 'rdcuasio.pdr')


def build_98se_batch(text):
    # Keep the matrix's install (which can restart before the install
    # returns). Verify the release binding on the next boot.
    text = text.replace('\r\n', '\n')
    install, sep, _ = text.partition('\n:ph2\n')
    restart = r'if exist C:\E0\P2.ON goto ph2'
    if not sep or install.count(restart) != 1:
        raise ValueError('matrix MLEG.BAT has no unique phase 2 entry')
    for phase in (3, 4, 5):
        install = install.replace(r'if exist C:\E0\P%d.ON goto %s' %
                                  (phase, 'again' if phase == 5 else 'ph%d' % phase) + '\n', '')
    install = install.replace(restart, r'if exist C:\E0\P2.ON goto xrelease')
    script = os.path.join(HERE, 'guest', 'XSIM9.BAT')
    return (install + '\n' + _read(script)).replace('\r\n', '\n').replace('\n', '\r\n')


def check_98se_packages(package, release_package):
    rm.check_package(package)
    installer = Path(release_package, 'tools', 'rdcuinst', 'RDCUINST.EXE')
    if not installer.is_file():
        raise ValueError('missing 98 SE release installer: ' + str(installer))
    for folder, flavour in ((package, b'QEMU'), (release_package, b'RELEASE')):
        driver = Path(folder, '98-me', 'rdcuxhci.sys')
        markers = re.findall(rb'RDCUXHCI_FLAVOUR_([A-Z]+)\x00', driver.read_bytes())
        if markers != [flavour]:
            raise ValueError('%s needs exactly one %s marker' % (driver, flavour.decode('ascii')))
    inf = ('98-me', 'rdcuxhci.inf')
    if Path(package, *inf).read_bytes() != Path(release_package, *inf).read_bytes():
        raise ValueError('98 SE release and QEMU xHCI INF identities differ')


def select_98se(spec):
    return [name for name in XL.names(spec) if '98se' in XL.BY_NAME[name]['systems']]


def delete_qmp_device(port, device, timeout=30.0):
    """Keep the device_del connection open until QEMU releases the device."""
    wait_for = 'waiting for %s DEVICE_DELETED' % device
    with _QLOCK, socket.create_connection(('127.0.0.1', port), timeout=5.0) as sock:
        with sock.makefile('rwb') as f:
            f.readline()
            f.write(b'{"execute":"qmp_capabilities"}\r\n')
            f.flush()
            q._answer(f, 'qmp_capabilities', False)
            request = {'execute': 'device_del', 'arguments': {'id': device}}
            f.write(json.dumps(request).encode('ascii') + b'\r\n')
            f.flush()
            deadline = time.monotonic() + timeout
            replied = deleted = False
            while not (replied and deleted):
                remaining = deadline - time.monotonic()
                if remaining <= 0:
                    raise q.QmpError('timed out ' + wait_for)
                sock.settimeout(remaining)
                try:
                    line = f.readline()
                except TimeoutError as exc:
                    raise q.QmpError('timed out ' + wait_for) from exc
                if not line:
                    raise q.QmpError('QMP closed while ' + wait_for)
                reply = json.loads(line)
                if 'error' in reply:
                    raise q.QmpError('device_del %s: %s' % (device, reply['error']))
                if 'return' in reply:
                    replied = True
                if reply.get('event') == 'DEVICE_DELETED':
                    data = reply.get('data', {})
                    if data.get('device') == device or data.get('path') == '/machine/peripheral/' + device:
                        deleted = True


def audio_path(folder, tag):
    return os.path.join(folder, 'audio-%s.wav' % tag)


def cpu_samples(registers, count):
    samples = {}
    for cpu, dump in re.findall(r'(?ms)^CPU#(\d+)\s*\n(.*?)(?=^CPU#|\Z)', registers):
        summary = q.cpu_summary(dump)
        rip = re.search(r'\bRIP=([0-9A-Fa-f]+)', dump)
        if rip:
            summary = summary.replace('EIP=unread', 'RIP=' + rip[1].upper())
        samples[cpu] = summary
    return samples if set(samples) == {str(i) for i in range(count)} else {}


class Sampler(threading.Thread):
    """The leg start's host side: the model's counters every second, the
    debugcon, trace and COM1 sizes every half second (the arrival time of
    each line), the leg's reactions, and register samples after SILENT_S
    without COM1 or debugcon output. Saved as xsim-<tag>.json."""

    def __init__(self, rig, tag, leg, proc):
        threading.Thread.__init__(self, daemon=True)
        self.rig, self.tag, self.leg, self.proc = rig, tag, leg, proc
        self.stop = threading.Event()
        self.t_start = time.time()
        self.rec = dict(leg=leg['name'], tag=tag, t_start=self.t_start, events=[], samples=[],
                        sizes=dict(dbg=[], trace=[], serial=[]), regs=[])
        self.fired = set()
        self.pending = []
        self.text = ''
        self.checks = {}
        self.exits = {}
        self.lock = threading.Lock()

    def path(self, kind):
        return os.path.join(self.rig.dir, '%s-%s.log' % (kind, self.tag))

    def event(self, what, **kw):
        with self.lock:
            self.rec['events'].append(dict(kw, t=time.time(), what=what))

    def wav_bytes(self):
        try:
            return os.path.getsize(audio_path(self.rig.dir, self.tag))
        except OSError:
            return None

    def act(self, actions, why):
        for a in actions:
            if a[0] == 'set':
                evidence = {}
                if self.leg.get('audio') and why == 'arm' and a[2] == 'x-iso-stop-at':
                    evidence['wav_bytes'] = self.wav_bytes()
                r = q.qmp(self.rig.qmp, 'qom-set', {'path': a[1], 'property': a[2], 'value': a[3]},
                          allow_error=True)
                ok = not (isinstance(r, dict) and 'error' in r)
                self.event(why, path=a[1], prop=a[2], value=a[3], ok=ok,
                           error=None if ok else str(r.get('error')), **evidence)
            elif a[0] == 'migrate':
                if getattr(self.rig, 'is_98se', False):
                    self.sizes()
                    if not self.rig.unplug_98se_stick():
                        continue
                else:
                    self.rig.unplug(a[1])
                if self.rig.plug_at(a[1], a[2]):
                    self.event('migrate', dev=a[1], port=a[2])
            elif a[0] == 'set_next':
                # The next data command (READ/WRITE 10/16) the drive sees.
                value = None
                error = None
                try:
                    n = q.qmp(self.rig.qmp, 'qom-get', {'path': a[1], 'property': 'data-commands'})
                    if type(n) is not int:
                        raise q.QmpError('StoreJet data-commands counter unavailable')
                    value = n + 1
                    q.qmp(self.rig.qmp, 'qom-set', {'path': a[1], 'property': a[2], 'value': value})
                except (OSError, q.QmpError, ValueError) as exc:
                    error = str(exc)
                    self.rig.note('RIG %s: cannot set %s: %s' % (self.leg['name'], a[2], error))
                self.event(why, path=a[1], prop=a[2], value=value, ok=error is None, error=error)
            elif a[0] in ('unplug', 'replug'):
                error = None
                try:
                    if a[0] == 'unplug':
                        for suffix in ('-mid-write', '-mid-read'):
                            self.checks.pop(self.leg['name'] + suffix, None)
                        delete_qmp_device(self.rig.qmp, 'xsj')
                    elif self.storejet_deleted():
                        self.rig.replug_storejet(a[1])
                    else:
                        raise q.QmpError('xsj DEVICE_DELETED was not received')
                except (OSError, q.QmpError, ValueError) as exc:
                    error = str(exc)
                    self.rig.note('RIG %s: StoreJet %s failed: %s' % (self.leg['name'], a[0], error))
                self.event(a[0], ok=error is None, error=error)

    def storejet_deleted(self):
        return XC.storejet_last_action(self.rec['events']) == 'unplug'

    def can_arm(self):
        name = self.leg['name']
        ctx = {'checks': self.checks}
        if self.leg['steps'] == 'xl7keep':
            return (self.exits.get(name + '-stage') == '0'
                    and any(e.get('what') == 'attach-uas' and e.get('ok') is True
                            for e in self.rec['events'])
                    and self.exits.get(name + '-update') == '0'
                    and self.checks.get(name + '-started') == 'PASS'
                    and XC.io_ok_guest(ctx, name + '-before'))
        if self.leg['steps'] == 'x2ppcsc':
            return self.exits.get('cm-fixture-disable') == '0' and XC.io_ok_guest(ctx, name + '-before')
        if self.leg.get('fast'):
            return (XC.storejet_last_action(self.rec['events']) == 'replug'
                    and XC.io_ok_guest(ctx, name + '-mid'))
        if getattr(self.rig, 'is_98se', False) and self.leg['steps'] == 'x29hub':
            return XC.io_ok_guest(ctx, name + '-ss')
        if name == 'x29ones':
            trace = [(None, line) for line in _read(self.path('trace')).splitlines()]
            return XC.root_moved(trace) and XC.io_ok_guest(ctx, name + '-fb')
        return True

    def armed_at(self):
        for e in self.rec['events']:
            if e['what'] == 'arm':
                return e['t']
        return None

    def sample(self):
        c = {}
        for path, prop in self.leg['counters']:
            qom_path = XL.XH_CORE if (path, prop) in XL.ROOT_COUNTERS else path
            r = q.qmp(self.rig.qmp, 'qom-get', {'path': qom_path, 'property': prop}, allow_error=True)
            if qom_path != path and type(r) is not int:
                r = q.qmp(self.rig.qmp, 'qom-get', {'path': path, 'property': prop}, allow_error=True)
            c[XC.ckey(path, prop)] = r if type(r) is int else None
        with self.lock:
            self.rec['samples'].append(dict(t=time.time(), c=c))
        return c

    def sizes(self):
        with self.lock:
            for kind, name in (('dbg', 'debugcon'), ('trace', 'trace'), ('serial', 'serial')):
                try:
                    n = os.path.getsize(self.path(name))
                except OSError:
                    n = 0
                samples = self.rec['sizes'][kind]
                if not samples or samples[-1][1] != n:
                    samples.append((time.time(), n))
            try:
                with open(self.path('debugcon'), 'rb') as f:
                    f.seek(len(self.text))
                    self.text += f.read().decode('latin-1')
            except OSError:
                pass

    def react(self, counters):
        now = time.time()
        t_arm = self.armed_at()
        for i, r in enumerate(self.leg.get('react', [])):
            if i in self.fired:
                continue
            hit = False
            if 'dbg' in r:
                since = 0
                if self.leg.get('arm') and t_arm is None:
                    continue
                if self.leg.get('arm'):
                    since = self.rec.get('dbg_at_arm', 0)
                hit = re.search(r['dbg'], self.text[since:]) is not None
            elif 'ctr' in r:
                v = counters.get(XC.ckey(*r['ctr']))
                hit = isinstance(v, int) and v >= r['at_least']
            elif 'armed_for' in r:
                hit = t_arm is not None and now - t_arm >= r['armed_for']
            if hit:
                self.fired.add(i)
                self.pending.append((now + r.get('after', 0.0), r['do']))
        for item in list(self.pending):
            if item[0] <= now:
                self.pending.remove(item)
                self.act(item[1], 'react')

    def hang_capture(self, stuck=False):
        """Opt-in (RDCU_HANG_CAPTURE): at a frozen guest save the full register
        dump, the kernel code window below the first CPU's EIP and its stack,
        so the module at that address can be named from the image header."""
        folder = os.path.abspath(os.path.dirname(self.path('serial')))
        dump = q.hmp(self.rig.qmp, 'info registers -a', timeout=10.0)
        with open(os.path.join(folder, 'hang-regs-%s.txt' % self.tag), 'w') as f:
            f.write(dump)
        cpu0 = re.search(r'(?ms)^CPU#0\s*\n(.*?)(?=^CPU#|\Z)', dump)
        text = cpu0.group(1) if cpu0 else dump
        def reg(name):
            m = re.search(r'\b' + name + r'=([0-9A-Fa-f]{8})', text)
            return int(m.group(1), 16) if m else None
        eip, esp = reg('EIP'), reg('ESP')
        out = []
        if eip:
            lo = max(0, (eip & ~0xFFF) - 0x200000)
            out.append(q.hmp(self.rig.qmp, 'memsave 0x%X 0x%X "%s"' % (
                lo, 0x201000, os.path.join(folder, 'hang-code-%s.bin' % self.tag).replace('\\', '/')), timeout=60.0))
            out.append(q.hmp(self.rig.qmp, 'x/24i 0x%X' % max(0, eip - 0x30), timeout=10.0))
        if esp:
            out.append(q.hmp(self.rig.qmp, 'memsave 0x%X 0x%X "%s"' % (
                esp & ~0xFFF, 0x3000, os.path.join(folder, 'hang-stack-%s.bin' % self.tag).replace('\\', '/')), timeout=30.0))
        if os.environ.get('RDCU_HANG_RAM'):
            out.append(q.hmp(self.rig.qmp, 'pmemsave 0 0x%X "%s"' % (int(os.environ['RDCU_HANG_RAM'], 0),
                os.path.join(folder, 'hang-ram-%s.bin' % self.tag).replace('\\', '/')), timeout=600.0))
        with open(os.path.join(folder, 'hang-notes-%s.txt' % self.tag), 'w') as f:
            f.write('EIP=%s ESP=%s%s%s' % (hex(eip or 0), hex(esp or 0), os.linesep, os.linesep.join(out)))
        self.event('hang-captured', eip=hex(eip or 0))

    def registers(self):
        started = time.time()
        regs = []
        for i in range(5):
            if self.stop.is_set() or self.proc.poll() is not None or self.rig.leg_ended:
                break
            try:
                dump = q.hmp(self.rig.qmp, 'info registers -a', timeout=5.0)
                regs.append(cpu_samples(dump, self.rig.vcpu_count))
            except Exception as e:
                self.event('registers-error', error=str(e))
                regs.append({})
            if i < 4:
                self.stop.wait(2)
        if os.environ.get('RDCU_HANG_CAPTURE'):
            try:
                stuck = len(regs) == 5 and all(r.get('0') and r.get('0') == regs[0].get('0') for r in regs)
                try:
                    self.hang_capture(stuck)
                finally:
                    if stuck and os.environ.get('RDCU_HANG_QUIT'):
                        q.qmp(self.rig.qmp, 'quit', timeout=3, allow_error=True)
            except Exception as e:
                try:
                    self.event('hang-capture-error', error=str(e))
                except Exception:
                    pass
        with self.lock:
            self.rec.update(regs_started=started, regs=regs)

    def run(self):
        boot = [(self.t_start + d, acts) for d, acts in self.leg.get('boot', [])]
        last_c = 0
        last_save = 0
        silent_since = time.time()
        last_sizes = None
        sampled_regs = False
        while not self.stop.is_set() and self.proc.poll() is None:
            try:
                now = time.time()
                for item in list(boot):
                    if item[0] <= now:
                        boot.remove(item)
                        self.act(item[1], 'boot')
                self.sizes()
                counters = {}
                if now - last_c >= 1.0:
                    counters = self.sample()
                    last_c = now
                self.react(counters)
                if self.leg.get('audio') and self.xl12_deadline(now):
                    break
                sizes = tuple(self.rec['sizes'][k][-1][1] for k in ('serial', 'dbg'))
                if sizes != last_sizes:
                    last_sizes, silent_since = sizes, now
                    sampled_regs = False
                elif (not sampled_regs and self.rig.leg_begun and not self.rig.leg_ended
                      and now - silent_since >= SILENT_S):
                    sampled_regs = True
                    self.registers()
                if now - last_save >= 10:
                    self.save()
                    last_save = now
            except Exception as e:
                self.event('sampler-error', error=str(e))
            self.stop.wait(0.5)
        try:
            self.sizes()
        except Exception:
            pass
        self.save()

    def xl12_deadline(self, now):
        arm = XC.xl12_arm(self.rec)
        if arm is None or now - arm['t'] <= XL.XL12_RECOVERY_S:
            return False
        # Read COM1 directly in case the matrix has not polled the last line.
        prefix = 'E0 EXIT %s-tone' % self.leg['name']
        lines = q.serial_lines(self.path('serial'))
        if any(line.startswith(prefix + '2 ') or
               (line.startswith(prefix + '1 ') and not line.endswith(' 0')) for line in lines):
            return False
        self.event('audio-timeout')
        try:
            self.rig.shot(self.tag + '-audio-timeout')
        finally:
            q.qmp(self.rig.qmp, 'quit', timeout=3, allow_error=True)
        return True

    def save(self):
        with self.lock:
            text = json.dumps(self.rec, indent=1)
        with open(os.path.join(self.rig.dir, 'xsim-%s.json' % self.tag), 'w') as f:
            f.write(text)


class X98Sim(r98.X98Reg):
    """x98reg's rig (and so the matrix's) with the x98sim legs' machines."""

    is_98se = False

    def __init__(self, a):
        self.is_98se = a.guest == '98se'
        if self.is_98se:
            self.test_package = a.package
            a = copy.copy(a)
            # Let the matrix stage the release installer and its payload as PKG.
            a.package = getattr(a, 'release_package', None) or a.package
        super().__init__(a)
        # The guarded Run box withholds keys after a dialog it does not know, so the empty
        # D: CD drive of these bases must not be tried first: the stick is E:.
        screens.X98SIM_DESKTOPS = True
        # run_e0 loads its own copy of screens.py (module e0_screens): the flag is read there.
        e0 = sys.modules.get('run_e0')
        if e0 is not None:
            e0.screens.X98SIM_DESKTOPS = True
        if not self.is_98se:
            self.p = dict(self.p, letters=('E', 'D'))
        self.sampler = None
        self.leg_begun = False
        self.leg_ended = False

    def xleg(self):
        return XL.BY_NAME.get(self.cur_leg['name']) if self.cur_leg else None

    def have(self):
        h = super().have()
        if getattr(self.a, 's1uas', None):
            h.add('s1uas')
        return h

    def install_tool(self):
        if self.is_98se:
            for name in BOT_FILES:
                path = os.path.join(self.a.storage_9x, name)
                if not os.path.isfile(path):
                    raise ValueError('98 SE Bulk-Only payload missing: ' + path)
            return None
        return super().install_tool()

    def prepare_install(self, m):
        if self.is_98se:
            shutil.copyfile(os.path.join(self.test_package, '98-me', 'rdcuxhci.sys'),
                            os.path.join(m, 'XHQ.SYS'))
            for name in ('XBIND.BAT', 'XBIND.VBS'):
                shutil.copyfile(os.path.join(HERE, 'guest', name), os.path.join(m, name))
            for name in BOT_FILES:
                shutil.copyfile(os.path.join(self.a.storage_9x, name),
                                os.path.join(m, 'PKG', '98-me', name))
        else:
            super().prepare_install(m)

    def prepare_98se_legs(self, m):
        # The matrix's NT selector and COMMAND.COM script use different
        # formats. Keep the latter's numbered batches and short REG names.
        self.plan = [dict(name=name, kind='xsim', nn='%02d' % i, arg=XL.BY_NAME[name]['steps'])
                     for i, name in enumerate(select_98se(self.a.legs), 1)]
        data = os.path.join(m, 'E0DATA')
        for leg in self.plan:
            stem = os.path.join(data, 'L' + leg['nn'])
            with open(stem + '.BAT', 'w', newline='') as f:
                f.write(m9.leg_batch(leg))
            with open(stem + '.REG', 'w', newline='') as f:
                f.write(legs.leg_reg(leg['name'], self.a.guest))
        with open(os.path.join(data, 'LRESET.REG'), 'w', newline='') as f:
            f.write(legs.reset_reg())
        for name in ('LFIND1.BAT', 'LFIND2.BAT'):
            shutil.copy(os.path.join(m9.GUEST, name), m)
        with open(os.path.join(m, 'E0LEG.BAT'), 'w', newline='') as f:
            f.write(build_98se_batch(_read(os.path.join(rm.M_GUEST, 'MLEG.BAT'))))
        with open(os.path.join(self.dir, 'legs.json'), 'w') as f:
            json.dump(dict(plan=self.plan, skipped=[], legs_only=True), f, indent=1)
        self.note('98 SE legs: ' + ' '.join(leg['name'] for leg in self.plan))

    def copy_dirs_9x(self):
        dirs = super().copy_dirs_9x()
        return ([self.cd_source] + dirs) if self.is_98se and self.cd_source else dirs

    def prepare_legs(self, m):
        if self.is_98se:
            self.prepare_98se_legs(m)
        else:
            super().prepare_legs(m)
        names = [x['name'] for x in self.plan]
        if not self.is_98se:
            with open(os.path.join(HERE, 'guest', 'XSIM.CMD'), 'rb') as f:
                extra = f.read()
            with open(os.path.join(m, 'E0LEG.CMD'), 'ab') as f:
                f.write(b'\r\n' + extra)
        for n in names:
            leg = XL.BY_NAME.get(n)
            if leg and leg.get('fire'):
                with open(os.path.join(m, 'E0DATA', 'F-%s.REG' % n), 'wb') as f:
                    f.write(XL.fire_reg(leg, legs.KEY).encode('ascii'))
        if 'xl7keep' in names:
            shutil.copy(os.path.join(HERE, 'guest', 'XUAS.VBS'), m)
        if 'xl12' in names:
            shutil.copy(os.path.join(HERE, 'guest', 'XISO.VBS'), m)
            for i, hz in enumerate(XL.XL12_TONES, 1):
                legs.tone_wav(os.path.join(m, 'E0DATA', 'ISO%d.WAV' % i),
                              seconds=24 if i == 1 else 5, hz=hz)
        if 's1stop' in names:
            os.makedirs(os.path.join(m, 'S1'))
            for f in ('s1uas.sys', 's1uas.inf'):
                shutil.copy(os.path.join(self.a.s1uas, f), os.path.join(m, 'S1', f))
        if any(XL.BY_NAME.get(n, {}).get('storejet') for n in names):
            src = os.path.join(self.dir, 'g2-src')
            os.makedirs(src)
            shutil.copy(os.path.join(self.dir, 'stick-src', 'TESTDATA.BIN'), src)
            for i in range(1, G2_READS + 1):
                with open(os.path.join(src, 'XREAD%d.BIN' % i), 'wb') as f:
                    f.write(os.urandom(256 << 10))
            if self.is_98se:
                self.stage_reads_98se(m, src)
                self.stage_uas_98se(m)
            image = self.g2_image()
            q.make_fat_image(self.qimg, src, image, disk_signature=G2_SIGNATURE)
            self.note('SHA-256 g2.qcow2: ' + q.sha256_file(image))
            tree = os.path.join(m, 'PKG', 'tools', 'rdcutree', 'RDCUTR64.EXE')
            if os.path.isfile(tree):
                self.note('SHA-256 RDCUTR64.EXE: ' + q.sha256_file(tree))
            for f in os.listdir(os.path.join(HERE, 'guest')):
                if f.upper() not in ('XSIM.CMD', 'XSIM9.BAT', 'XUAS.VBS'):
                    shutil.copy(os.path.join(HERE, 'guest', f), os.path.join(m, f))
        uas = [XL.BY_NAME[n] for n in names if XL.BY_NAME.get(n, {}).get('uas_port')]
        if any(not leg.get('uas_fat') for leg in uas):
            with open(self.uas_image(False), 'wb') as f:
                f.truncate(UAS_MIB << 20)
        if any(leg.get('uas_fat') for leg in uas):
            # A drive the guest can read and write: the stick's own files
            # (TESTDATA.BIN), so the matrix's :stick finds and checks it.
            # A signature of its own: the IDE medium and the stick carry vvfat's
            # default one, and Windows can take a fixed disk with a colliding
            # signature offline (as tests/guests/power/run_power.py notes).
            q.make_fat_image(self.qimg, os.path.join(self.dir, 'stick-src'), self.uas_image(True),
                             disk_signature=UAS_SIGNATURE)

    def stage_reads_98se(self, m, src):
        """The guest compares each read with the host's file: FC on the
        medium's copy, as no guest tool hashes."""
        for i in range(1, G2_READS + 1):
            shutil.copy(os.path.join(src, 'XREAD%d.BIN' % i), os.path.join(m, 'E0DATA', 'XREAD%d.BIN' % i))

    def stage_uas_98se(self, m):
        """The test package's 98 SE UAS parent and IOS child files and its
        USB Tree, on the medium: the guest places them as 0.1.2.0 Setup does
        (INF search folder and driver destinations) before the drive arrives."""
        # The UAS set is in the family folder from 0.1.5.0 (design record
        # 0072, section 2.2); an earlier package has it under USBDRV/uas/.
        src = os.path.join(self.test_package, '98-me')
        if not os.path.isfile(os.path.join(src, 'rdcuas.inf')):
            src = os.path.join(self.test_package, 'USBDRV', 'uas', '98-me')
        dst = os.path.join(m, 'UAS98')
        os.makedirs(dst, exist_ok=True)
        for name in UAS_9X_FILES:
            path = os.path.join(src, name)
            if not os.path.isfile(path):
                raise ValueError('98 SE UAS file missing: ' + path)
            shutil.copy(path, os.path.join(dst, name))
            self.note('SHA-256 UAS98/%s: %s' % (name, q.sha256_file(path)))
        tree = os.path.join(self.test_package, 'tools', 'rdcutree', 'RDCUTR32.EXE')
        if not os.path.isfile(tree):
            raise ValueError('98 SE USB Tree missing: ' + tree)
        shutil.copy(tree, os.path.join(dst, 'RDCUTR32.EXE'))
        self.note('SHA-256 RDCUTR32.EXE: ' + q.sha256_file(tree))

    def g2_image(self):
        return os.path.join(self.dir, 'g2.qcow2')

    def storejet_args(self, leg, extra=None):
        props = [('id', 'xsj'), ('bus', 'xh.0'), ('port', '4'), ('drive', 'xsjd'),
                 ('serial', SJ_SERIAL), ('commandlog', 'on')]
        if leg.get('sj_props'):
            props += [tuple(p.split('=', 1)) for p in leg['sj_props'].split(',')]
        props += sorted((extra or {}).items())
        return props

    def replug_storejet(self, props):
        """Re-add the same StoreJet so Windows keeps its Device Parameters."""
        d = dict(self.storejet_args(self.xleg(), props))
        d['driver'] = 'usb-uas-storejet'
        d['commandlog'] = True
        q.qmp(self.qmp, 'device_add', d, timeout=5)
        attached = {'path': XL.SJ, 'property': 'attached'}
        if q.qmp(self.qmp, 'qom-get', attached, timeout=5) is not True:
            q.qmp(self.qmp, 'qom-set', dict(attached, value=True), timeout=5)
            if q.qmp(self.qmp, 'qom-get', attached, timeout=5) is not True:
                raise q.QmpError('StoreJet is detached after device_add and attached=true')
        self.note('StoreJet replugged and attached with %s' % props)

    def uas_image(self, fat=False):
        return os.path.join(self.dir, 'uas.qcow2' if fat else 'uas.raw')

    def audiodev(self, tag):
        leg = self.xleg()
        if leg and leg.get('audio'):
            return ('wav,id=e0snd,path=%s,out.frequency=48000,out.channels=2,out.format=s16'
                    % audio_path(self.dir, tag))
        return super().audiodev(tag)

    def qemu_args(self, tag):
        a = super().qemu_args(tag)
        if self.is_98se:
            a += ['-accel', 'tcg']
        leg = self.xleg()
        if not leg:
            return a
        i = a.index('qemu-xhci,id=xh,p2=4,p3=0')
        a[i] = XL.xhci_device(leg)
        if leg.get('smp'):
            if '-smp' in a:
                a[a.index('-smp') + 1] = str(leg['smp'])
            else:
                a += ['-smp', str(leg['smp'])]
        self.vcpu_count = int(a[a.index('-smp') + 1]) if '-smp' in a else 1
        if not self.is_98se:
            for d in leg.get('devices', []):
                a += ['-device', d]
        if leg.get('stick_at_boot'):
            d = rm.dev_args('stick', 'e0stk')
            a += ['-blockdev', 'node-name=e0stk,driver=qcow2,file.driver=file,file.filename='
                  + self.stick,
                  '-device', ','.join([d.pop('driver')] + ['%s=%s' % (k, 'on' if v is True else v)
                                                         for k, v in d.items()])]
        if leg.get('uas_port'):
            fat = bool(leg.get('uas_fat'))
            a += ['-blockdev', 'node-name=xsuas,driver=%s,file.driver=file,file.filename=%s'
                  % ('qcow2' if fat else 'raw', self.uas_image(fat))]
            if leg['steps'] != 'xl7keep':
                a += ['-device', 'usb-uas,id=xsuas,bus=xh.0,port=' + leg['uas_port'],
                      '-device', 'scsi-hd,bus=xsuas.0,scsi-id=0,lun=0,drive=xsuas,serial=XSUAS0001']
        if leg.get('storejet'):
            a += ['-blockdev', 'node-name=xsjd,driver=qcow2,file.driver=file,file.filename='
                  + self.g2_image()]
            if not (self.is_98se and leg.get('sj_hot')):
                a += ['-device', 'usb-uas-storejet,' + ','.join('%s=%s' % kv for kv in self.storejet_args(leg))]
        for t in leg['traces']:
            a += ['-trace', t]
        a += ['-D', os.path.join(self.dir, 'trace-%s.log' % tag)]
        return a

    def start(self, tag):
        self.stop_sampler()
        proc = super().start(tag)
        leg = self.xleg()
        self.leg_begun = self.leg_ended = False
        if self.is_98se:
            try:
                pci = q.qmp(self.qmp, 'query-pci', timeout=5)
                with open(os.path.join(self.dir, 'pci-%s.json' % tag), 'w') as f:
                    json.dump(pci, f, indent=1)
            except (OSError, q.QmpError) as exc:
                self.note('PCI inventory unavailable: %s' % exc)
        if leg:
            if leg.get('stick_at_boot'):
                self.plugged.add('stick')
            self.sampler = Sampler(self, tag, leg, proc)
            self.sampler.start()
        return proc

    def exited_after_poweroff(self, proc, deadline=None):
        sampler = self.sampler
        if (sampler is not None and sampler.proc is proc and
                XC.event_time(sampler.rec, 'audio-timeout') is not None):
            seconds = 30 if deadline is None else min(30, max(0, deadline - time.time()))
            try:
                return proc.wait(timeout=seconds) == 0
            except subprocess.TimeoutExpired:
                return False
        return super().exited_after_poweroff(proc, deadline)

    def stop_sampler(self):
        if self.sampler is not None:
            self.sampler.stop.set()
            # The final save must finish before the next sampler or check.
            self.sampler.join()
            self.sampler = None

    def plug_at(self, what, port):
        """The stick on a port of the leg's own (behind a hub, or the hub's
        USB 2.0 half after SS.Disabled), as Matrix.plug otherwise does."""
        if what in self.plugged:
            return True
        q.qmp(self.qmp, 'blockdev-add', {'node-name': 'e0stk', 'driver': 'qcow2',
                                         'file': {'driver': 'file', 'filename': self.stick}},
              allow_error=True)
        d = rm.dev_args(what, 'e0stk')
        d['port'] = port
        r = q.qmp(self.qmp, 'device_add', d, allow_error=True)
        if isinstance(r, dict) and 'error' in r:
            self.note('could not plug %s on port %s (%s)' % (what, port, r))
            return False
        self.plugged.add(what)
        time.sleep(2)
        self.note('plugged %s on port %s (%s)' % (what, port, r))
        return True

    def plug(self, what):
        leg = self.xleg()
        if leg and what == 'stick' and (self.is_98se or XL.stick_port(leg) != rm.DEVICES['stick'][2]):
            return self.plug_at(what, XL.stick_port(leg))
        return super().plug(what)

    def unplug_98se_stick(self):
        try:
            delete_qmp_device(self.qmp, rm.DEVICES['stick'][1])
        except (OSError, q.QmpError, ValueError) as exc:
            self.sampler.event('unplug-98se', ok=False, error=str(exc))
            self.note('98 SE stick removal failed: ' + str(exc))
            return False
        self.plugged.discard('stick')
        self.sampler.event('unplug-98se', ok=True)
        return True

    def attach_uas(self, leg):
        for attempt in range(2):
            added = False
            try:
                q.qmp(self.qmp, 'device_add', dict(driver='usb-uas', id='xsuas', bus='xh.0', port=leg['uas_port']))
                added = True
                q.qmp(self.qmp, 'device_add', {'driver': 'scsi-hd', 'bus': 'xsuas.0', 'scsi-id': 0,
                                              'lun': 0, 'drive': 'xsuas', 'serial': 'XSUAS0001'})
                attached = {'path': '/machine/peripheral/xsuas', 'property': 'attached'}
                if q.qmp(self.qmp, 'qom-get', attached) is not True:
                    q.qmp(self.qmp, 'qom-set', dict(attached, value=True))
                    if q.qmp(self.qmp, 'qom-get', attached) is not True:
                        raise q.QmpError('usb-uas is still detached after adding its LUN')
            except (OSError, q.QmpError, ValueError) as exc:
                error = str(exc)
                if added:
                    try:
                        delete_qmp_device(self.qmp, 'xsuas')
                    except (OSError, q.QmpError, ValueError) as cleanup:
                        error += ', partial fixture removal failed: ' + str(cleanup)
                    else:
                        if attempt == 0:
                            self.note('xsim: retrying UAS at 4.1 after removing the partial fixture: ' + error)
                            continue
                self.note('RIG %s: cannot attach UAS at 4.1: %s' % (leg['name'], error))
                self.sampler.event('attach-uas', ok=False, error=error)
                return
            self.sampler.event('attach-uas', ok=True)
            return

    def on_line(self, l, w):
        leg = self.xleg()
        if leg and self.sampler is not None:
            check = re.match(r'E0 CHECK (\S+) (PASS|FAIL)\b', l)
            if check:
                key, result = check.groups()
                checks = self.sampler.checks
                checks[key] = 'FAIL' if 'FAIL' in (checks.get(key), result) else result
            result = re.match(r'E0 EXIT (\S+) (\S+)', l)
            if result:
                self.sampler.exits[result[1]] = result[2]
                if leg.get('audio') and result.groups() == (leg['name'] + '-tone1', '0'):
                    if XC.event_time(self.sampler.rec, 'tone1-end') is None:
                        self.sampler.event('tone1-end', wav_bytes=self.sampler.wav_bytes())
        m = re.match(r'E0 WANT xsim (\w+) (\S+)$', l)
        if m:
            self.note('guest: ' + l)
            if not leg or m.group(2) != leg['name'] or self.sampler is None:
                self.note('xsim: no leg %s in this start' % m.group(2))
                return
            word = m.group(1)
            if word == 'attach' and self.is_98se and leg.get('sj_hot'):
                try:
                    self.replug_storejet({})
                    self.sampler.event('attach-98se', ok=True, dev='storejet')
                except (OSError, q.QmpError, ValueError) as exc:
                    self.sampler.event('attach-98se', ok=False, error=str(exc))
                    self.note('98 SE StoreJet attach failed: ' + str(exc))
                return
            if word == 'attach' and self.is_98se:
                try:
                    for spec in leg.get('devices', []):
                        driver, *pairs = spec.split(',')
                        props = dict(pair.split('=', 1) for pair in pairs)
                        q.qmp(self.qmp, 'device_add', dict(props, driver=driver))
                    self.sampler.event('attach-98se', ok=True)
                except (OSError, q.QmpError, ValueError) as exc:
                    self.sampler.event('attach-98se', ok=False, error=str(exc))
                    self.note('98 SE fixture attach failed: ' + str(exc))
                return
            if word == 'attach' and leg['steps'] == 'xl7keep':
                if (self.sampler.exits.get(leg['name'] + '-stage') == '0'
                        and XC.event_time(self.sampler.rec, 'attach-uas') is None):
                    self.attach_uas(leg)
                return
            if word == 'arm':
                if self.is_98se:
                    # Record pre-fault I/O before the switch even when the
                    # periodic sampler has not seen the COM1 lines yet.
                    self.sampler.sizes()
                self.sampler.event('arm-request')
                if leg.get('audio') and XC.xl12_arm(self.sampler.rec) is not None:
                    return
                if not self.sampler.can_arm():
                    if leg.get('fast'):
                        self.note('RIG %s: StoreJet did not rebind with working guest I/O' % leg['name'])
                    return
                self.sampler.rec['dbg_at_arm'] = len(self.sampler.text)
            self.sampler.event(word)
            self.sampler.act(leg.get(word, []), word)
            return
        if leg and self.is_98se and self.sampler is not None:
            if l == 'E0 WANT plug stick':
                self.note('guest: ' + l)
                plugged = 'stick' not in self.plugged and self.plug('stick')
                self.sampler.event('plug-98se', ok=plugged)
                return
            if l == 'E0 WANT unplug stick':
                self.note('guest: ' + l)
                self.unplug_98se_stick()
                return
        if leg and re.match(r'E0 LEG %s begin' % re.escape(leg['name']), l):
            self.leg_begun = True
        if leg and re.match(r'E0 LEG %s end' % re.escape(leg['name']), l):
            self.leg_ended = True
        return super().on_line(l, w)

    def finish(self):
        self.stop_sampler()
        super().finish()
        path = os.path.join(self.dir, 'result.json')
        with open(path) as f:
            rec = json.load(f)
        if self.is_98se:
            rec['test_image_sha256'] = q.sha256_file(os.path.join(self.medium, 'XHQ.SYS'))
        if 'xl7keep' in rec.get('leg_boots', {}):
            rec['xl7keep_update'] = {
                key: _read(os.path.join(self.dir, 'logs', 'xl7keep-' + key + '.txt'))
                for key in ('update', 'pnp')
            }
        if self.is_98se or 'xl7keep_update' in rec:
            with open(path, 'w') as f:
                json.dump(rec, f, indent=1)


# ------------------------------------------------------------ check

def _read(path):
    return r98.read_text(path)


def start_checks(lines):
    checks = {}
    for line in lines:
        m = re.match(r'E0 CHECK (\S+) (PASS|FAIL)\b', line)
        if m:
            key, value = m.groups()
            checks[key] = 'FAIL' if 'FAIL' in (checks.get(key), value) else value
    return checks


def same_98se_controller(folder, tag, serial):
    """Match the live guest binding's PCI instance to QMP's xHCI device."""
    binding = re.search(r'^E0 LOG-BEGIN xhci-binding[ \t]*\r?\n(.*?)^E0 LOG-END xhci-binding\b',
                        serial, re.M | re.S)
    if not binding:
        return False
    guest = re.search(r'^PCI\\VEN_1B36&DEV_000D[^\\\n]*\\BUS_([0-9A-F]+)&'
                      r'DEV_([0-9A-F]+)&FUNC_([0-9A-F]+)[ \t]*\r?$', binding[1], re.M)
    if not guest:
        return False
    try:
        with open(os.path.join(folder, 'pci-%s.json' % tag)) as f:
            buses = json.load(f)
        devices = [node for bus in buses for node in bus['devices'] if node['qdev_id'] == 'xh']
        if len(devices) != 1:
            return False
        node = devices[0]
        return ((node['id']['vendor'], node['id']['device']) == (0x1b36, 0x000d)
                and (node['bus'], node['slot'], node['function']) ==
                tuple(int(value, 16) for value in guest.groups()))
    except (OSError, ValueError, KeyError, TypeError):
        return False


def swap_before(folder, rec, tag):
    """Use the release and queue records from an earlier powered-off boot."""
    boots = rec.get('boots', [])
    if tag not in boots:
        return False
    for boot in boots:
        if boot == tag:
            break
        if not re.fullmatch(r'b[0-9]+', boot):
            continue
        path = os.path.join(folder, 'serial-%s.log' % boot)
        lines = q.serial_lines(path)
        if 'E0 POWEROFF' not in lines:
            continue
        checks = start_checks(lines[:lines.index('E0 POWEROFF')])
        if (all(checks.get(name) == 'PASS' for name in
                ('s98-release-image', 's98-release-bind', 's98-swap-queued'))
                and same_98se_controller(folder, boot, _read(path))):
            return True
    return False

def context(folder, rec, name, plan, boots):
    """The judge's input for one leg, from the reading's files."""
    tag = boots.get(name)
    if tag is None:
        return dict(begun=False, profile=rec.get('profile'))
    if not re.fullmatch(r'[a-zA-Z0-9_-]+', str(tag)):
        raise ValueError('invalid start tag')
    try:
        with open(os.path.join(folder, 'xsim-%s.json' % tag)) as f:
            xs = json.load(f)
    except (OSError, ValueError):
        xs = {}
    sizes = xs.get('sizes', {})
    serial = q.serial_lines(os.path.join(folder, 'serial-%s.log' % tag))
    nn = plan.get(name, {}).get('nn')
    report = ''
    raw = _read(os.path.join(folder, 'serial-%s.log' % tag))
    m = re.search(r'E0 LOG-BEGIN %s-report\r?\n(.*?)E0 LOG-END %s-report' % (name, name), raw, re.S)
    if m:
        report = m.group(1)
    want = rec.get('rand_sha256')
    got = (rec.get('stick_readback_sha256') or {}).get('L%s.BIN' % nn)
    audio = {}
    if XL.BY_NAME[name].get('audio'):
        capture = audio_path(folder, tag)
        arm = XC.xl12_arm(xs) or {}
        closed = next((e for e in xs.get('events', []) if e.get('what') == 'tone1-end'), {})
        start, end = arm.get('wav_bytes'), closed.get('wav_bytes')
        tones = None
        try:
            if (type(start) is int and type(end) is int and 0 < start <= end <= os.path.getsize(capture)
                    and arm['t'] < closed['t']):
                first, second = XL.XL12_TONES
                tones = [legs.analyse_wav(capture, hz=first, end_byte=start)['heard'],
                         legs.analyse_wav(capture, hz=second, start_byte=end)['heard']]
        except (OSError, ValueError):
            pass
        before = re.search(r'E0 LOG-BEGIN %s-before\r?\n(.*?)E0 LOG-END %s-before' % (name, name),
                           raw, re.S)
        audio = dict(tones=tones, report_before=before[1] if before else '')
    fixture_logs = {}
    if name in ('x2ppcsc', 'xl7keep'):
        for log in ('cm-kbd-disable', 'cm-kbd-enable', 'cm-fixture-disable', 'cm-disable', 'cm-enable',
                    'cm-fixture-enable', name + '-stage', name + '-update', name + '-pnp'):
            block = re.search(r'^E0 LOG-BEGIN %s\r?\n(.*?)^E0 LOG-END %s\b' % (log, log), raw, re.M | re.S)
            fixture_logs[log] = block[1] if block else _read(os.path.join(folder, 'logs', log + '.txt'))
        if name == 'xl7keep':
            for key, value in rec.get('xl7keep_update', {}).items():
                log = 'xl7keep-' + key
                if not fixture_logs.get(log):
                    fixture_logs[log] = value
    return dict(begun=True, tag=tag, profile=rec.get('profile'), xs=xs, serial=serial,
                checks=start_checks(serial), report=report,
                swap_queued=rec.get('profile') == '98se' and swap_before(folder, rec, tag),
                pci_match=rec.get('profile') == '98se' and same_98se_controller(folder, tag, raw),
                fixture_logs=fixture_logs,
                serial_lines=XC.arrivals(raw, sizes.get('serial')),
                readback_present=bool(want and got),
                readback=bool(want) and got == want,
                lines=XC.arrivals(_read(os.path.join(folder, 'debugcon-%s.log' % tag)),
                                  sizes.get('dbg')),
                trace=XC.arrivals(_read(os.path.join(folder, 'trace-%s.log' % tag)),
                                  sizes.get('trace')), **audio)


def parse_expect(text):
    out = {}
    for item in (text or '').split(','):
        if '=' in item:
            k, v = item.split('=', 1)
            out[k.strip()] = v.strip().upper()
    return out


def check(folder, expect=''):
    """Write the reports. Exit 0 on a match, 2 on an unexpected outcome
    with product evidence, or 4 on an unexpected RIG or NOT RUN."""
    with open(os.path.join(folder, 'result.json')) as f:
        rec = json.load(f)
    plan = dict((x['name'], x) for x in rec.get('legs', []))
    boots = rec.get('leg_boots') or {}
    want = parse_expect(expect)
    items = []
    for name in XL.NAMES:
        if name not in plan and name not in boots:
            continue
        item = XC.judge(name, context(folder, rec, name, plan, boots))
        item['expected'] = want.get(name, XL.BY_NAME[name].get('expected', 'PASS'))
        if name in plan and name not in boots and item['verdict'] == 'NOT RUN':
            item['detail'] = ['selected but no start recorded']
        items.append(item)
    report = ''.join('%s %s (%s)%s%s\n' % (
        x['verdict'], x['name'], x['brief'],
        '' if x['verdict'] == x['expected'] else ' [expected %s]' % x['expected'],
        ': ' + '; '.join(x['detail']) if x['detail'] else '') for x in items)
    for filename, content in (('check.txt', report),
                              ('check.json', json.dumps(dict(items=items), indent=2) + '\n')):
        with open(os.path.join(folder, filename), 'wb') as f:
            f.write(content.replace('\n', '\r\n').encode('ascii', errors='backslashreplace'))
    print(report, end='')
    if items and all(x['verdict'] == x['expected'] for x in items):
        return 0
    if any(x['verdict'] not in ('RIG', 'NOT RUN') and x['verdict'] != x['expected'] for x in items):
        return 2
    return 4


# ------------------------------------------------------------ print

def print_leg(a):
    """The leg start's QEMU command line and the host's script, as the run
    would make them; nothing is started or written."""
    name = XL.names(a.leg)
    if a.guest == '98se' and a.leg == 'all':
        name = select_98se(a.leg)
    out = []
    for n in name:
        leg = XL.BY_NAME[n]
        ns = argparse.Namespace(guest=a.guest, base=a.base or '<base>', package=a.package or '<package>',
                                e0cm='<E0CM.EXE>', work=a.work or '<work>', port=a.port, cdrom=getattr(a, 'cdrom', None),
                                qemu=a.qemu, layout=None, legs=n, legs_only=True, flavour='qemu',
                                rdcudev='<rdcudev>', ftdi=None, dbgview=None, ctllen=None, xhci98=None,
                                s1uas=a.s1uas)
        rig = X98Sim(ns)
        rig.disk = os.path.join(rig.dir, 'disk.qcow2')
        rig.medium = os.path.join(rig.dir, 'medium')
        rig.stick = os.path.join(rig.dir, 'stick.qcow2')
        rig.cur_leg = dict(name=n, kind='xsim', nn='01', arg='-')
        args = rig.qemu_args('<tag>')
        ok = a.guest in leg['systems']
        out.append('== %s (%s, %s): %s' % (n, leg['brief'], leg['row'], leg['note']))
        out.append('systems: %s%s' % (', '.join(leg['systems']),
                                      '' if ok else '  [not for %s]' % a.guest))
        out.append('registry before the leg start (%s): %s' % (legs.KEY, ', '.join(
            '%s=0x%X' % kv for kv in sorted(leg['values'].items())) or 'none'))
        if rig.is_98se:
            out.append('guest steps: XSIM9.BAT :%s (appended to the matrix install)' % leg['steps'])
            out.extend('  hotplug after Windows starts: ' + d for d in leg.get('devices', []))
        else:
            out.append('guest steps: XSIM.CMD :xs-%s (appended to E0LEG.CMD)' % n)
        out.append('QEMU (TCG):' if rig.is_98se else
                   'QEMU (accelerator added at start by qemuguest.accel_args from RDCU_QEMU_ACCEL):')
        out.append(subprocess.list2cmdline([a.qemu] + args))
        out.append('host script:')
        out += ['  ' + x for x in XL.qmp_script(leg)]
        out.append('')
    text = '\n'.join(out) + '\n'
    print(text, end='')
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    sub = ap.add_subparsers(dest='cmd', required=True)
    qemu = shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64'
    one = sub.add_parser('one')
    one.add_argument('--guest', required=True, choices=XL.S98)
    for opt in ('base', 'package', 'e0cm', 'work'):
        one.add_argument('--' + opt, required=True)
    one.add_argument('--port', required=True, type=int)
    one.add_argument('--cdrom')
    one.add_argument('--release-package', help='matching release installer package for 98 SE')
    one.add_argument('--storage-9x', help='the published 98-me Bulk-Only and IOS bridge files')
    one.add_argument('--qemu', default=qemu)
    one.add_argument('--layout', choices=('qwerty', 'dvorak'))
    one.add_argument('--s1uas', help='the built test driver of the S1 fix, s1uas.sys and s1uas.inf (leg s1stop)')
    one.add_argument('--expect', default='', help='name=VERDICT,... (default PASS)')
    rm.add_leg_args(one)
    one.set_defaults(legs='all', legs_only=True, xhci98=None)
    verify = sub.add_parser('verify-98se', help='verify both 98 SE packages without booting a guest')
    verify.add_argument('--package', required=True)
    verify.add_argument('--release-package', required=True)
    ck = sub.add_parser('check')
    ck.add_argument('--dir', required=True)
    ck.add_argument('--expect', default='')
    pr = sub.add_parser('print')
    pr.add_argument('--leg', default='all')
    pr.add_argument('--guest', default='xp', choices=XL.S98)
    pr.add_argument('--qemu', default=qemu)
    pr.add_argument('--base')
    pr.add_argument('--cdrom')
    pr.add_argument('--package')
    pr.add_argument('--work')
    pr.add_argument('--port', type=int, default=47400)
    pr.add_argument('--s1uas')
    a = ap.parse_args()
    if a.cmd == 'check':
        return check(a.dir, a.expect)
    if a.cmd == 'print':
        return print_leg(a)
    if a.cmd == 'verify-98se':
        try:
            check_98se_packages(a.package, a.release_package)
        except (OSError, ValueError) as exc:
            ap.error(str(exc))
        return 0
    if a.flavour != 'qemu':
        ap.error('these legs require --flavour qemu')
    if a.guest == '98se':
        requested = XL.names(a.legs)
        selected = select_98se(a.legs)
        if a.legs != 'all' and set(requested) - set(selected):
            ap.error('98 SE legs: ' + ','.join(select_98se('all')))
        if not selected:
            return 0
        if not a.cdrom or not a.storage_9x or not a.release_package:
            ap.error('98 SE needs --cdrom, --storage-9x and --release-package')
        try:
            check_98se_packages(a.package, a.release_package)
        except (OSError, ValueError) as exc:
            ap.error(str(exc))
        a.legs = ','.join(selected)
        os.environ[q.ACCEL_VAR] = 'tcg'
    else:
        a.legs = ','.join(XL.names(a.legs))
    if 's1stop' in a.legs.split(',') and not a.s1uas:
        ap.error('leg s1stop needs --s1uas')
    if a.guest != '98se':
        rm.check_package(a.package)
    rig = X98Sim(a)
    rig.prepare()
    ended = False
    try:
        rig.setup_boot()
        ended = rig.leg()
    except Exception as exc:
        rig.note('stopped: %s' % exc)
    finally:
        rig.finish()
    code = check(rig.dir, a.expect)
    return code if ended or code != 0 else 4


if __name__ == '__main__':
    sys.exit(main())
