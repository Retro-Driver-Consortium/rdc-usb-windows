"""Hosted mode 4 readings using the older-system INF harness.

--stage-only makes the floppy and command manifest without starting a guest.
Every required observation is retained; missing evidence prevents PASS.
The adjacent legs.json supplies the matrix and the package root is portable.
"""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import run_oldinf as R
W = R.W


def write(path, text):
    Path(path).write_bytes(W.crlf(text))


def notes(text):
    out = {}
    for key, val in re.findall(r"\b([\w.]+)=([0-9a-fA-F]{8})\b", text):
        out.setdefault(key, []).append(int(val, 16))
    return out


def decode_kernel(w):
    names = (w >> 16) & 7
    return dict(version_found=bool(w & 0x80000000),
                names=names, affinity=bool(names & 1), active=bool(names & 2),
                processor=bool(names & 4), major=(w >> 8) & 255, minor=w & 255)


def publication_values(text):
    return sorted(re.findall(r'^pub=.+$', text, re.M))


def stage(a, spec):
    run = Path(a.run)
    run.mkdir(parents=True, exist_ok=False)
    pkg = Path(a.pkg) / 'common'
    hostpkg = Path(a.pkg) / ('old' if spec.get('old') else 'new')
    medium = run / 'floppy-files'
    medium.mkdir()
    files = ['WDMHOST.SYS', 'HOSTCTL.EXE', 'rdcuxhci.sys',
             'rdcuhlpr.sys', 'MSIOBS.EXE']
    for name in files:
        shutil.copyfile((hostpkg if name in ('WDMHOST.SYS', 'HOSTCTL.EXE') else pkg) / name, medium / name.upper())
    inf = (pkg / 'rdcuxhcw.inf').read_text(encoding='ascii')
    for name, value in [('RdcUsbInterruptMode', 4), ('RdcUsbMsiStrategy', 1),
                        ('RdcUsbLogDebugView', 1)]:
        pattern = r'(?im)^(HKR,,%s,)(?:0x000100[0-9a-f]{2},[^\r\n]*|[0-9]+,(?:[0-9a-f]{2},){3}[0-9a-f]{2})' % name
        inf, count = re.subn(pattern, lambda m: m[1] + '0x00010001,%d' % value, inf)
        if not count:
            raise ValueError('missing INF value ' + name)
    write(medium / 'RDCUXHCW.INF', inf)
    lines = ['@echo off',
             'a:\\hostctl install rdcuhlpr a:\\rdcuhlpr.sys ROOT\\RDCUHLPR > a:\\helper.txt',
             'a:\\hostctl install rdcuxhci a:\\rdcuxhci.sys /inf a:\\rdcuxhcw.inf > a:\\inst.txt',
             'a:\\hostctl start > a:\\start.txt',
             'a:\\hostctl tree > a:\\tree.txt',
             'echo LOAD > a:\\load.txt',
             'a:\\hostctl log > a:\\before.txt',
             'a:\\msiobs load > a:\\observe.txt',
             'a:\\hostctl log > a:\\after.txt',
             'a:\\hostctl log > a:\\log.txt',
             'a:\\hostctl restart 0 > a:\\restart.txt',
             'a:\\hostctl hold NUL 10 > nul',
             'a:\\msiobs state > a:\\prestop.txt',
             'a:\\hostctl eject 0 > a:\\eject.txt',
             'a:\\hostctl tree > a:\\tree2.txt',
             'a:\\msiobs state > a:\\stateend.txt',
             'a:\\hostctl log > a:\\endlog.txt',
             'echo DONE > a:\\done.txt']
    write(medium / 'RUN.CMD', '\n'.join(lines) + '\n')
    R.floppy.make(str(run / 'floppy.img'), [str(p) for p in medium.iterdir()], label='MSIHOST')
    R.make_stick(str(run))
    # Slot 5 INTA is the only PCI interrupt source. No NIC, audio, USB
    # companion or other PCI function with an interrupt pin is configured.
    args = R.nt_qemu_args(a.system, str(run / 'disk.qcow2'),
                         str(run / 'floppy.img'), str(run), 'xhci')
    for key in ('-cpu', '-smp'):
        if key in args:
            at = args.index(key)
            del args[at:at + 2]
    args += ['-cpu', spec.get('cpu', 'pentium'), '-smp', '%d,sockets=%d,cores=1,threads=1' % (spec['cpus'], spec['cpus']),
             '-nodefaults', '-parallel', 'none']
    manifest = dict(spec, base=a.base, system=a.system, command=[a.qemu] + args,
                    package={p.name: W.sha256(str(p)) for p in medium.iterdir()},
                    settings={'XhciInterruptMode': 4, 'RdcUsbInterruptMode': 4, 'RdcUsbMsiStrategy': 1},
                    privacy='pc slot 5 INTA alone; verify IRQ and shared scan in guest log')
    write(run / 'stage.json', json.dumps(manifest, indent=2) + '\n')
    return args


class Reading(W.NtRun):
    def steps(self):
        q = self.g.q
        self.settle('boot', 60, 420)
        if self.dead('boot'):
            self.a.boot_stopped = True
            return 3
        q.key('ctrl-alt-delete', 3)
        q.key('alt-u', 1)
        q.type('Administrator')
        q.key('ret')
        self.settle('logon', 30, 300)
        if self.shell == 'explorer':
            q.key('ret', 3)
            q.key('ctrl-esc', 2)
            q.key('r', 2)
        else:
            q.key('alt-f', 1)
            q.key('r', 2)
        q.type('cmd\n')
        self.settle('cmd', 5, 60, 3)
        q.type('a:\\run\n')
        begin = time.time()
        sampled = False
        while time.time() - begin < self.a.timeout * self.scale:
            fl = os.path.join(self.run, 'floppy.img')
            try:
                R.floppy.get(fl, 'DONE.TXT')
                write(Path(self.run) / 'lapic-after-removal.txt', q.hmp('info lapic'))
                self.shot('finished')
                return 0
            except (KeyError, OSError, ValueError):
                pass
            if not sampled:
                try:
                    R.floppy.get(fl, 'LOAD.TXT')
                    for command in ('info pci', 'info irq', 'info pic', 'info lapic', 'info cpus'):
                        answer = q.hmp(command)
                        write(Path(self.run) / (command.replace(' ', '-') + '.txt'), str(answer))
                    sampled = True
                except (KeyError, OSError, ValueError):
                    pass
            if self.dead('wait'):
                return 3
            time.sleep(5)
        self.shot('timeout')
        return 2


def evaluate(a, spec, harness):
    root = Path(a.run)
    def read(path):
        return path.read_bytes().decode('latin-1') if path.is_file() else ''
    log = read(root / 'debugcon.log')
    host = read(root / 'floppy' / 'ENDLOG.TXT')
    obs = read(root / 'floppy' / 'OBSERVE.TXT')
    n = notes(log)
    checks = []
    def check(what, passed, detail=''):
        checks.append(dict(what=what, verdict='PASS' if passed else 'FAIL', detail=detail))
    if harness:
        checks.append(dict(what='guest reading completed', verdict='NOT READ', detail='harness exit %d' % harness))
    else:
        check('mode 4 selected', 4 in n.get('intr.mode.read', []))
        check('strategy 1 selected', 1 in n.get('msg4.strategy.read', []))
        decoded = [decode_kernel(w) for w in n.get('msg4.kernel', [])]
        refused = spec.get('old') or spec.get('refusal')
        check('kernel diagnostic present', bool(decoded), str(decoded))
        if spec.get('old'):
            check('old host missing current-processor answer', bool(decoded) and all(not w['processor'] for w in decoded), str(decoded))
        else:
            check('version 3 or 4 and the three resolver names', any(w['version_found'] and w['names'] == 7 and w['major'] in (3, 4) for w in decoded), str(decoded))
        if refused:
            check('no message connection or vector', not n.get('msg4.vector') and not n.get('msg4.connect.live') and 0 not in n.get('msg4.status', []))
            check('message refusal observed', any(v != 0 for v in n.get('msg4.status', [])) or any(v != 0 for v in n.get('msg4.init', [])))
            check('line fallback selected', bool(n.get('intr.delivery')) and n['intr.delivery'][-1] == 1)
        else:
            check('strategy 1 connected', 0 in n.get('msg4.status', []) and bool(n.get('msg4.vector')) and not n.get('msg4.connect.live'))
            check('line has no PCI sharing veto', 0 in n.get('msg4.shared', []))
            check('ISR entries and ring events', n.get('isr.entries', [0])[-1] > 0 and n.get('events.total', [0])[-1] > 0)
            check('disconnect completed', bool(n.get('msg4.disconnect')) and all((v & 0xffffff) == 0 for v in n['msg4.disconnect']))
            check('no quarantine or stranded work', not any(any(v for v in n.get(k, [])) for k in ('msg4.quarantine', 'msg4.quarantine.nt', 'msg4.stranded')))
            if spec.get('pic'):
                lines = n.get('msg4.line', [])
                vectors = n.get('msg4.vector', [])
                check('PIC vector equals 30h plus IRQ', bool(lines) and bool(vectors) and all(0x31 <= v <= 0x3f and v == (line & 0xffffff) for v, line in zip(vectors, lines)) and len(vectors) == len(lines))
        check('controller ejected', bool(re.search(r'(?i)eject 0: status 00000000\b', read(root / 'floppy' / 'EJECT.TXT'))))
        endstate = read(root / 'floppy' / 'STATEEND.TXT')
        if spec.get('publication') == 'present':
            check('Snapshot and History after connect', 'snapshots=' in obs and bool(re.search(r'snapshots=[1-9]\d* histories=[1-9]\d* errors=0', obs)))
            check('Snapshot and History after disconnect', bool(re.search(r'snapshots=[1-9]\d* histories=[1-9]\d* errors=0', endstate)))
            check('publication changed at disconnect', publication_values(read(root / 'floppy' / 'PRESTOP.TXT')) != publication_values(endstate) and bool(publication_values(read(root / 'floppy' / 'PRESTOP.TXT'))) and bool(publication_values(endstate)))
        else:
            check('publication key absent after connect and teardown', 'state-open=2' in obs and 'state-open=2' in endstate)
        check('disk and clock load completed', bool(re.search(r'disk-reads=[1-9]\d* clock-ms=6\d{4,} errors=0', obs)))
        check('host has no failed affinity arrival', not re.search(r'did not arrive|not bound|bind ->', host))
        for item in spec.get('unobservable', []):
            checks.append(dict(what=item, verdict='NOT READ', detail='needs additional guest instrumentation; see leg matrix'))
    code = 1 if any(c['verdict'] == 'FAIL' for c in checks) else 2 if any(c['verdict'] == 'NOT READ' for c in checks) else 0
    if spec.get('boot_attempt') and getattr(a, 'boot_stopped', False):
        code = 2
        checks = [dict(what='APIC HAL attempt', verdict='NOT READ', detail='unread, no system starts; harness exit %d' % harness)]
    write(root / 'result.json', json.dumps(dict(leg=a.leg, checks=checks, harness_exit=harness, exit=code), indent=2) + '\n')
    return code


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for arg in ('leg', 'matrix', 'pkg', 'base', 'system', 'run', 'qemu'):
        p.add_argument('--' + arg, required=True)
    p.add_argument('--port', type=int, default=46100)
    p.add_argument('--timeout', type=int, default=600)
    p.add_argument('--stage-only', action='store_true')
    a = p.parse_args()
    spec = json.loads(Path(a.matrix).read_text())[a.leg]
    if spec.get('blocked'):
        print('BLOCKED: ' + spec['blocked'])
        return 4
    args = stage(a, spec)
    if a.stage_only:
        print('STAGED ' + a.leg)
        return 0
    before = W.sha256(a.base)
    disk = str(Path(a.run) / 'disk.qcow2')
    W.overlay(W.qemu_img_for(a.qemu), a.base, disk)
    run = Reading(a)
    run.g = W.Guest(a.qemu, args, a.run, a.port, 'nt')
    try:
        rc = run.steps()
    finally:
        run.g.quit()
        run.collect(str(Path(a.run) / 'floppy.img'))
    if W.sha256(a.base) != before:
        raise RuntimeError('base changed')
    return evaluate(a, spec, rc)


if __name__ == '__main__':
    sys.exit(main())
