"""Made-up debugcon and matrix records; no guest is started."""
# Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.

import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import x98_check as c
import run_x98reg as r
from unittest.mock import patch

RESULTS = []


def check(name, got, want=True):
    ok = got == want
    RESULTS.append(ok)
    if not ok:
        print('FAIL %s: got %r, want %r' % (name, got, want))


SAMPLES = {
    'x11e460': ['hcd: device enumerated at location=00000003',
                'port speed decoded - superspeed=00000001'],
    'x12busy': ['hcd: device enumerated at location=00000003',
                'hcd: device enumerated at location=00000001'],
    'x12dead': ['hcd: device enumerated at location=00000003'],
    'x31ring': ['hcd: device enumerated at location=00000003'],
    'x30aud': ['URBs refused - malformed=00000000'],
}
FORBIDDEN = {
    'x11e460': ['hcd: enumeration failed, port/cause=00030001'],
    'x12busy': ['hcd: enumeration failed, port/cause=00030002'],
    'x12dead': [], 'x31ring': [],
    'x30aud': ['URBs refused - malformed=00000001'],
}
START = dict(check=True, mode=0, grant=1, delivery=1, status='00000000')
for profile in ('xp', '2000'):
    for name in c.NAMES:
        samples = list(SAMPLES[name])
        if name == 'x30aud' and profile == '2000':
            samples.append('hcd: URB header short, served, function/length=00010000')
        text = '\n'.join(samples)
        required, forbidden = c.patterns(name, profile)
        check('%s %s passing trace' % (profile, name),
              c.trace_failures(name, profile, text), [])
        for i, pattern in enumerate(required):
            bad = '\n'.join(samples[:i] + samples[i + 1:])
            check('%s %s required %d' % (profile, name, i + 1),
                  'missing required pattern: ' + pattern in c.trace_failures(name, profile, bad))
        for i, pattern in enumerate(forbidden):
            check('%s %s forbidden %d' % (profile, name, i + 1),
                  'forbidden pattern: ' + pattern in c.trace_failures(
                      name, profile, text + '\n' + FORBIDDEN[name][i]))
        checks = {name + '-stick-write': 'PASS', name + '-stick-read': 'PASS',
                  name + '-big': 'PASS'}
        record = dict(rand_sha256='same', stick_readback_sha256={'L01.BIN': 'same'})
        def judge(**kw):
            args = dict(name=name, profile=profile, text=text, begun=True,
                        checks=checks, leg={'nn': '01'}, record=record,
                        starts=[START], audio={'heard': True})
            args.update(kw)
            return c.judge(**args)['verdict']
        check('%s %s complete pass' % (profile, name), judge(), 'PASS')
        check('%s %s not begun' % (profile, name), judge(begun=False), 'NOT RUN')
        check('%s %s no trace' % (profile, name), judge(text=''), 'FAIL')
        if name != 'x30aud':
            for key in checks:
                if key.endswith('-big') and name != 'x31ring':
                    continue
                missing = dict(checks)
                del missing[key]
                check('%s %s missing %s' % (profile, name, key), judge(checks=missing), 'FAIL')
                failed = dict(checks, **{key: 'FAIL'})
                check('%s %s failed %s' % (profile, name, key), judge(checks=failed), 'FAIL')
            check('%s %s missing host readback' % (profile, name), judge(record={}), 'FAIL')
        else:
            check('%s audio absent' % profile, judge(audio=None), 'FAIL')
            check('%s audio silent' % profile, judge(audio={'heard': False}), 'FAIL')
        if name == 'x12dead':
            check('%s start absent' % profile, judge(starts=[]), 'FAIL')
            check('%s start bad checksum' % profile,
                  judge(starts=[dict(START, check=False)]), 'FAIL')
            check('%s start already polling' % profile,
                  judge(starts=[dict(START, delivery=2)]), 'FAIL')

for name in c.NAMES:
    check('leg name ' + name, r.legs.NAME.fullmatch(name) is not None)
    check('registered ' + name, name in r.legs.LEGS and name in r.legs.ORDER)
    check('qemu only ' + name, r.legs.LEGS[name]['qemu'])
check('ORDER has no duplicates', len(r.legs.ORDER), len(set(r.legs.ORDER)))
plan, skipped = r.legs.select(','.join(c.NAMES), '2000', {'qemu'})
check('all five selected', [x['name'] for x in plan], list(c.NAMES))
check('none skipped', skipped, [])
check('big argument', next(x for x in plan if x['name'] == 'x31ring')['arg'], 'big')
for name in c.NAMES:
    for setting in r.EXTRA[name].get('values', {}):
        check('reset deletes ' + setting, '"%s"=-' % setting in r.legs.reset_reg())

# Exercise argument changes and hotplug without starting a process.
rig = object.__new__(r.X98Reg)
for name in (None,) + c.NAMES:
    rig.cur_leg = {'name': name, 'kind': r.EXTRA[name]['kind']} if name else None
    base = ['-device', 'qemu-xhci,id=xh,p2=4,p3=0']
    with patch.object(r.rm.Matrix, 'qemu_args', return_value=list(base)):
        got = rig.qemu_args('b1')
    check('SS ports only for requested leg %s' % name,
          'qemu-xhci,id=xh,p2=4,p3=4' in got, name == 'x11e460')
    check('boot keyboard only for BUSY %s' % name,
          any(x.startswith('usb-kbd,') for x in got), name == 'x12busy')
check('stick connector shared with SS half', r.rm.dev_args('stick', 'e0stk')['port'], '3')

# The shared QEMU route must leave every regression leg's settings intact.
import argparse
import tempfile
with tempfile.TemporaryDirectory() as tmp:
    pkg = os.path.join(tmp, 'pkg')
    bins = os.path.join(tmp, 'bin')
    os.makedirs(os.path.join(pkg, 'nt-x86'))
    os.makedirs(os.path.join(bins, 'x86'))
    for path in (os.path.join(pkg, 'nt-x86', 'rdcuxhci.inf'),
                 os.path.join(bins, 'x86', 'RDCUDEV.EXE')):
        with open(path, 'wb') as f:
            f.write(b'fixture')
    a = argparse.Namespace(guest='xp', base='base', package=pkg, e0cm='e',
                           work=os.path.join(tmp, 'work'), port=48990, cdrom=None,
                           qemu='qemu', layout=None, legs=','.join(c.NAMES),
                           legs_only=True, flavour='qemu', rdcudev=bins,
                           ftdi=None, dbgview=None, ctllen=None, xhci98=None)
    rig = r.X98Reg(a)
    rig.note = lambda text: None
    medium = os.path.join(rig.dir, 'medium')
    os.makedirs(os.path.join(medium, 'E0DATA'))
    rig.prepare_install(medium)
    rig.prepare_legs(medium)
    check('regression QEMU install marker', os.path.isfile(os.path.join(medium, 'QEMU.TXT')))
    check('regression QEMU install command', os.path.isfile(os.path.join(medium, 'QINSTALL.CMD')))
    check('regression QEMU all five planned', [x['name'] for x in rig.plan], list(c.NAMES))
    for name in c.NAMES:
        want = r.legs.leg_reg(name, 'xp')
        if want:
            with open(os.path.join(medium, 'E0DATA', 'L-' + name + '.REG'), 'rb') as f:
                check('regression setting file ' + name, f.read(), want.encode('ascii'))
    for name in ('LRESET.REG', 'LEGS.TXT', 'LEGSONLY.ON', 'TONE.WAV'):
        check('regression medium ' + name, os.path.isfile(os.path.join(medium, 'E0DATA', name)))

# The saved-reading adapter: no real files are opened by these cases.
import contextlib
import io
from unittest.mock import mock_open

def start_line(mode, grant, delivery, reason, status=0, bad_checksum=False):
    fields = (mode, grant, 0, 0, 0, delivery, reason, status)
    body = 'M86 S 0001 0001 0001 ' + ' '.join('%08X' % x for x in fields)
    checksum = (sum(body.encode('ascii')) & 255) ^ bad_checksum
    return body + ' c%02X' % checksum


line = start_line(0, 1, 1, 0)
check('real matrix start parser accepts made-up record', r.legs.start_records(line)[0],
      dict(START, helper=0, reason=0))
rec = dict(profile='xp', legs=[dict(name='x12busy', kind='dev', nn='01')],
           leg_boots={'x12busy': 'b2'}, rand_sha256='same',
           stick_readback_sha256={'L01.BIN': 'same'},
           lines=['E0 CHECK x12busy-stick-write PASS', 'E0 CHECK x12busy-stick-read PASS'])

def saved_check(record, trace):
    with patch('builtins.open', mock_open()), patch.object(r.json, 'load', return_value=record), \
            patch.object(r, 'read_text', side_effect=lambda path: trace.get(os.path.basename(path), '')), \
            contextlib.redirect_stdout(io.StringIO()):
        return r.check('<reading>')

trace = {'debugcon-b2.log': '\r\n'.join(SAMPLES['x12busy'])}
check('saved subset passes with unselected NOT RUN', saved_check(rec, trace), 0)
check('saved trace from another start does not pass', saved_check(rec, {'debugcon-b1.log': trace['debugcon-b2.log']}), 1)
check('selected but not begun fails', saved_check(dict(rec, leg_boots={}), trace), 1)
check('no rig legs fails', saved_check(dict(rec, legs=[], leg_boots={}), trace), 1)
check('duplicate success cannot hide failure', saved_check(dict(rec, lines=[
    'E0 CHECK x12busy-stick-write FAIL', *rec['lines']]), trace), 1)

dead = dict(rec, profile='7', legs=[dict(name='x12dead', kind='dev', nn='01')],
            leg_boots={'x12dead': 'b4'},
            lines=['E0 CHECK x12dead-stick-write PASS', 'E0 CHECK x12dead-stick-read PASS'])
dead_trace = SAMPLES['x12dead'][0] + '\n'
for delivery, label in ((3, 'MSI'), (4, 'MSI-X'), (5, 'message')):
    text = dead_trace + start_line(0, 2, delivery, 10)
    item = c.judge('x12dead', '7', text, True,
                   {'x12dead-stick-write': 'PASS', 'x12dead-stick-read': 'PASS'},
                   dead['legs'][0], dead, r.legs.start_records(text))
    check('saved ' + label + ' start verdict and detail', item,
          dict(name='x12dead', verdict='N/A',
               detail=['not applicable: %s start (grant message, delivery %s, reason 10)' %
                       (label, label)]))

message = start_line(0, 2, 4, 10)
trace = {'debugcon-b4.log': dead_trace + message}
check('saved message start exits successfully', saved_check(dead, trace), 0)
check('saved message start with failed stick check fails',
      saved_check(dict(dead, lines=[*dead['lines'], 'E0 CHECK x12dead-stick-read FAIL']), trace), 1)
check('saved message start with bad checksum fails', saved_check(
    dead, {'debugcon-b4.log': dead_trace + start_line(0, 2, 4, 10, bad_checksum=True)}), 1)
check('saved message start with nonzero status fails', saved_check(
    dead, {'debugcon-b4.log': dead_trace + start_line(0, 2, 4, 10, status=1)}), 1)
check('saved message start outside auto mode fails', saved_check(
    dead, {'debugcon-b4.log': dead_trace + start_line(1, 2, 4, 10)}), 1)
check('saved invalid line start cannot fall back to message verdict', saved_check(
    dead, {'debugcon-b4.log': dead_trace + message + '\n' + start_line(1, 1, 1, 0)}), 1)

for delivery in (0, 2):
    text = dead_trace + message + '\n' + start_line(0, 1, delivery, 0)
    item = c.judge('x12dead', '7', text, True,
                   {'x12dead-stick-write': 'PASS', 'x12dead-stick-read': 'PASS'},
                   dead['legs'][0], dead, r.legs.start_records(text))
    check('saved message start with line grant and delivery %d fails' % delivery,
          item, dict(name='x12dead', verdict='FAIL',
                     detail=['matrix start record: line grant or line delivery '
                             'requires a valid successful auto line start']))


for name in ('run_x98reg.py', 'x98_check.py', 'selftest.py', 'README.md'):
    with open(os.path.join(HERE, name), 'rb') as f:
        raw = f.read()
    check(name + ' ASCII and controls', all(b in (9, 10, 13) or 32 <= b < 127 for b in raw))
    check(name + ' CRLF', raw.count(b'\n') == raw.count(b'\r\n') and
          raw.count(b'\r') == raw.count(b'\r\n'))

import subprocess
check('shared QEMU installation selftest', subprocess.run([
    sys.executable, '-I', os.path.join(HERE, '..', 'matrix', 'test_qinstall.py')], check=False).returncode, 0)
check('shared 9x setup selftest', subprocess.run([
    sys.executable, '-I', os.path.join(HERE, '..', 'matrix', 'test_setup.py')], check=False).returncode, 0)
check('OS-side sibling selftest', subprocess.run([
    sys.executable, '-I', os.path.join(HERE, '..', 'x98os', 'selftest.py')], check=False).returncode, 0)

print('%d checks, %d failed' % (len(RESULTS), RESULTS.count(False)))
sys.exit(0 if all(RESULTS) else 1)
