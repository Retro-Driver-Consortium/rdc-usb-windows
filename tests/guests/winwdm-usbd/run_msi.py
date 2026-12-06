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


def lifetimes(text):
    """The notes of the debug console split into controller start lifetimes, each from one
    msg4.strategy.read (written once by every start) to the next; the teardown of a lifetime
    (msg4.disconnect) is in the same piece, before the next start's notes."""
    pieces = []
    for key, val in re.findall(r"\b([\w.]+)=([0-9a-fA-F]{8})\b", text):
        if key == 'msg4.strategy.read':
            pieces.append({})
        if pieces:
            pieces[-1].setdefault(key, []).append(int(val, 16))
            pieces[-1].setdefault('_order', []).append(key)
    return pieces


def teardown_last(life):
    """True when the start's last msg4.disconnect comes after its connection (msg4.vector)."""
    order = life.get('_order', [])
    return 'msg4.vector' in order and 'msg4.disconnect' in order and order.index('msg4.vector') < len(order) - 1 - order[::-1].index('msg4.disconnect')


def decode_kernel(w):
    names = (w >> 16) & 7
    return dict(version_found=bool(w & 0x80000000),
                names=names, affinity=bool(names & 1), active=bool(names & 2),
                processor=bool(names & 4), major=(w >> 8) & 255, minor=w & 255)


def publication_values(text):
    return sorted(re.findall(r'^pub=.+$', text, re.M))


def snapshot_fields(text):
    """(key, ConnState, ClaimState, LastCall, Generation) of every Snapshot value in a state dump."""
    out = []
    for key, size, data in re.findall(r'^pub=(\S+/Snapshot) type=3 bytes=(\d+) data=([0-9a-f]+)', text, re.M):
        if len(data) % 2:
            continue
        raw = bytes.fromhex(data)
        if len(raw) < 40 or int(size) != len(raw):
            continue
        word = lambda i: int.from_bytes(raw[4 * i:4 * i + 4], 'little')
        out.append((key, word(7), word(8), word(9), word(6)))
    return out


def history_fields(text):
    """(key, record count, last-write time) of every History value in a state dump."""
    out = []
    for key, size, data in re.findall(r'^pub=(\S+/History) type=3 bytes=(\d+) data=([0-9a-f]+)', text, re.M):
        if len(data) % 2:
            continue
        raw = bytes.fromhex(data)
        if len(raw) < 48 or int(size) != len(raw):
            continue
        out.append((key, int.from_bytes(raw[20:24], 'little'), int.from_bytes(raw[40:48], 'little')))
    return out


def observer_complete(text):
    """True when an MSIOBS state dump finished: its summary line counts a Snapshot and a History and no error."""
    return bool(re.search(r'(?m)^snapshots=[1-9]\d* histories=[1-9]\d* errors=0\s*$', text))


# The eject's own steps in the host log, in this order, each a whole line (the bounded log may begin with a
# partial line after the banner, so nothing before the eject is required): the root hub (node 1) and the
# controller (node 0) asked, every child of the root hub the log names removed, the root hub removed, the
# controller stopped, its teardown's disconnect note, and last the controller removed.
EJECT_STEPS = [r'host: node 1 query remove -> 0', r'host: node 0 query remove -> 0', r'host: node 1 remove -> 0',
               r'rdcuxhci: hcd: stop controller', r'msg4\.disconnect=[0-9a-fA-F]{8}', r'host: node 0 remove -> 0']


def eject_covered(host, tree):
    """True when the host log holds the banner, then the eject's steps in order, the children of the root hub
    removed between the controller's query remove and the root hub's removal, and ends with the controller removed.
    The number of children comes from the tree read before the eject (TREE.TXT), which the bounded log cannot
    truncate; every child removal the log retains must have status 0."""
    lines = [l.rstrip() for l in host.replace('\r\n', '\n').split('\n') if l.strip()]
    if not lines or not re.match(r'host: NT \d+\.\d+, \d+ hosted device\(s\)$', lines[0]) or lines[-1] != 'host: node 0 remove -> 0':
        return False
    # From the last root hub query remove: an earlier stop (the restart's) cannot stand in for the eject's.
    first = [i for i, l in enumerate(lines) if re.fullmatch(EJECT_STEPS[0], l)]
    at, found = (first[-1] if first else len(lines)), []
    for step in EJECT_STEPS:
        while at < len(lines) and not re.fullmatch(step, lines[at]):
            at += 1
        if at == len(lines):
            return False
        found.append(at)
        at += 1
    children = set(re.findall(r'(?m)^host: node (\d+) child of 1: ', host))
    window = '\n'.join(lines[found[1]:found[2]])
    removals = re.findall(r'(?m)^host: node (\d+) remove -> (\S+)$', window)
    removed = {n for n, s in removals if s == '0'}
    # Children of the root hub in the pre-eject tree: nodes indented four spaces (the hub itself is at two).
    expected = len(re.findall(r'(?m)^ {4}\d+ ', tree.replace('\r\n', '\n')))
    return (found[-1] == len(lines) - 1 and expected > 0 and all(s == '0' for _, s in removals)
            and len(removed) >= expected and children <= removed)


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
                        ('RdcUsbLogVerbosity', 4), ('RdcUsbLogDebugView', 1)]:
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
                    settings={'XhciInterruptMode': 4, 'RdcUsbInterruptMode': 4, 'RdcUsbMsiStrategy': 1, 'RdcUsbLogVerbosity': 4},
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
    start = read(root / 'floppy' / 'START.TXT')
    n = notes(log)
    checks = []
    def check(what, passed, detail=''):
        checks.append(dict(what=what, verdict='PASS' if passed else 'FAIL', detail=detail))
    if harness:
        checks.append(dict(what='guest reading completed', verdict='NOT READ', detail='harness exit %d' % harness))
    else:
        cpus = spec['cpus']
        said = [int(v) for v in re.findall(r'(?m)^host: (\d+) processors', start)]
        qcpus = len(re.findall(r'(?m)^\*? *CPU #\d+', read(root / 'info-cpus.txt')))
        check('NT brought %d processor(s) online' % cpus,
              qcpus == cpus and (said == [cpus] if cpus > 1 else not said or said == [1]),
              'qemu cpus %d, WDMHOST processors line %s' % (qcpus, said))
        check('helper and controller installed and started',
              re.search(r'(?m)^installed rdcuhlpr: ', read(root / 'floppy' / 'HELPER.TXT')) and re.search(r'(?m)^installed rdcuxhci: ', read(root / 'floppy' / 'INST.TXT'))
              and re.search(r'(?m)^host: rdcuhlpr DriverEntry -> 0\s*$', start) and re.search(r'(?m)^host: rdcuxhci DriverEntry -> 0\s*$', start)
              and re.search(r'(?m)^host: node 0 function rdcuxhci AddDevice -> 0\s*$', start)
              and re.search(r'(?m)^host: node 0 rdcuxhci start device -> 0\s*$', start)
              and re.search(r'(?im)^restart 0: status 00000000\s*$', read(root / 'floppy' / 'RESTART.TXT')))
        # The first start and the restart are two lifetimes; the restart stops the first, the eject the second.
        lives = lifetimes(log)
        check('two controller starts, each with strategy 1 selected', len(lives) == 2 and all(life['msg4.strategy.read'] == [1] for life in lives),
              'lifetimes %d, strategies %s' % (len(lives), [life['msg4.strategy.read'] for life in lives]))
        decoded = [decode_kernel(w) for life in lives for w in life.get('msg4.kernel', [])]
        refused = spec.get('old') or spec.get('refusal')
        # Each start is judged on its own notes: one start's answer never stands in for the other's.
        check('mode 4 read in each start', len(lives) == 2 and all(4 in life.get('intr.mode.read', []) for life in lives),
              str([life.get('intr.mode.read') for life in lives]))
        check('kernel diagnostic present and non-zero in each start', len(lives) == 2 and all(life.get('msg4.kernel') and all(life['msg4.kernel']) for life in lives), str(decoded))
        per = [[decode_kernel(w) for w in life.get('msg4.kernel', [])] for life in lives]
        if spec.get('old'):
            check('old host missing current-processor answer in each start', len(lives) == 2 and all(ws and all(not w['processor'] for w in ws) for ws in per), str(per))
        else:
            check('version 3 or 4 and the three resolver names in each start', len(lives) == 2 and all(ws and all(w['version_found'] and w['names'] == 7 and w['major'] in (3, 4) for w in ws) for ws in per), str(per))
        if refused:
            check('no message connection or vector', not n.get('msg4.vector') and not n.get('msg4.connect.live') and 0 not in n.get('msg4.status', []))
            check('message refusal observed', any(v != 0 for v in n.get('msg4.status', [])) or any(v != 0 for v in n.get('msg4.init', [])))
            check('line fallback selected', bool(n.get('intr.delivery')) and n['intr.delivery'][-1] == 1)
        else:
            check('each start delivered by mode 4 to its end', len(lives) == 2 and all(life.get('intr.delivery') and life['intr.delivery'][-1] == 4 for life in lives),
                  str([life.get('intr.delivery') for life in lives]))
            check('strategy 1 connected in each start', bool(lives) and all(life.get('msg4.status') == [0] and bool(life.get('msg4.vector')) and all(life['msg4.vector']) and not life.get('msg4.connect.live') for life in lives),
                  str([(life.get('msg4.status'), life.get('msg4.vector')) for life in lives]))
            check('ISR entries and ring events in each start', bool(lives) and all(life.get('isr.entries', [0])[-1] > 0 and life.get('events.total', [0])[-1] > 0 for life in lives),
                  str([(life.get('isr.entries'), life.get('events.total')) for life in lives]))
            check('each start ended by its own clean disconnect (the restart stops the first, the eject the second)',
                  len(lives) == 2 and all(life.get('msg4.disconnect') and all((v & 0xffffff) == 0 for v in life['msg4.disconnect'])
                                          and teardown_last(life)
                                          for life in lives),
                  str([life.get('msg4.disconnect') for life in lives]))
            check('no quarantine or stranded work', not any(any(v for v in n.get(k, [])) for k in ('msg4.quarantine', 'msg4.quarantine.nt', 'msg4.stranded', 'msg4.lost')))
            if spec.get('apic'):
                lines = n.get('msg4.line', [])
                vectors = n.get('msg4.vector', [])
                check('APIC vector is 50h or above and equals the line', bool(lines) and len(vectors) == len(lines) and all(v >= 0x50 and v == (line & 0xffffff) for v, line in zip(vectors, lines)))
            if spec.get('pic'):
                lines = n.get('msg4.line', [])
                vectors = n.get('msg4.vector', [])
                irqs = [int(i) for i, _ in re.findall(r'interrupt line (\d+) -> vector ([0-9a-fA-F]+)', start)]
                pci = re.search(r'(?m)^\s*Bus\s+0, device\s+5, function 0:\n(?:(?!\s*Bus ).*\n)*?\s*IRQ (\d+)', read(root / 'info-pci.txt').replace('\r\n', '\n'))
                check('PIC vector equals 30h plus the controller IRQ', bool(irqs) and bool(pci) and bool(vectors) and len(vectors) == len(lines)
                      and all(i == int(pci[1]) for i in irqs)
                      and all(v == 0x30 + irqs[0] and v == (line & 0xffffff) for v, line in zip(vectors, lines)),
                      'irq %s vectors %s pci irq %s' % (irqs, [hex(v) for v in vectors], pci[1] if pci else None))
        check('controller ejected', bool(re.search(r'(?i)eject 0: status 00000000\b', read(root / 'floppy' / 'EJECT.TXT'))))
        endstate = read(root / 'floppy' / 'STATEEND.TXT')
        if spec.get('publication') == 'present':
            check('Snapshot and History after connect', 'snapshots=' in obs and bool(re.search(r'snapshots=[1-9]\d* histories=[1-9]\d* errors=0', obs)))
            check('Snapshot and History after disconnect', bool(re.search(r'snapshots=[1-9]\d* histories=[1-9]\d* errors=0', endstate)))
            prestop = read(root / 'floppy' / 'PRESTOP.TXT')
            before = snapshot_fields(prestop)
            first = snapshot_fields(obs)
            # PRESTOP is the restart's publication: a finished observer run, the same key, connected again, its
            # generation moved on by the restart's disconnect and new connection, and a longer, later History.
            hfirst, hbefore = history_fields(obs), history_fields(prestop)
            check('connected snapshot after the restart is complete and newer than the first observation',
                  observer_complete(prestop) and bool(first) and len(first) == len(before) and len(hfirst) == len(hbefore) == 1
                  and all(f[0] == b[0] and b[1] == 1 and b[4] >= f[4] + 2 for f, b in zip(first, before))
                  and hbefore[0][0] == hfirst[0][0] and hbefore[0][1] > hfirst[0][1] and hbefore[0][2] > hfirst[0][2],
                  'first %s %s restart %s %s' % (first, hfirst, before, hbefore))
            after = snapshot_fields(endstate)
            same = bool(before) and len(before) == len(after) and all(b[0] == e[0] for b, e in zip(before, after))
            # ConnState 1 connected before the eject; after it ConnState 3 (down) by LastCall 2 (disconnect), the generation moved on.
            check('same controller published connected before and disconnected after eject',
                  same and all(b[1] == 1 for b in before) and all(e[1] == 3 and e[3] == 2 and e[4] > b[4] for b, e in zip(before, after)),
                  'before %s after %s' % (before, after))
        else:
            check('publication key absent after connect and teardown', 'state-open=2' in obs and 'state-open=2' in endstate)
        check('disk and clock load completed', bool(re.search(r'disk-reads=[1-9]\d* clock-ms=6\d{4,} errors=0', obs)))
        failure = r'did not arrive|not bound|bind ->|no running processor'
        # The eject ends with the host removing node 0; a capture that stops before that line (a partial
        # floppy read, a truncated log) cannot show that no affinity arrival failed during the eject.
        removed = r'(?m)^host: node 0 remove -> 0\s*$'
        reached = bool(re.search(removed, host)) and host.strip().splitlines()[-1].strip() == 'host: node 0 remove -> 0' and not re.search(removed, start)
        check('host log ends with the eject (node 0 removed)', reached, 'last lines %s' % host.strip().splitlines()[-2:])
        check('host log holds the eject steps before its end', eject_covered(host, read(root / 'floppy' / 'TREE.TXT')))
        check('host log present and has no failed affinity arrival', bool(host.strip()) and 'host:' in host
              and reached and not re.search(failure, host) and not re.search(failure, start) and not re.search(failure, log))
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
