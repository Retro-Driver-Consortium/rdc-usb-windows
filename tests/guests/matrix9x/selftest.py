"""Host self-test of run_matrix9x.py (no QEMU, no guest): the legs chosen
for 98 SE and ME, the guest batch file built from matrix's MLEG.BAT, and
the small batch files' names and labels. python selftest.py"""

import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_matrix9x as r   # noqa: E402
import legs as L           # noqa: E402

fails = []
n = [0]


def check(ok, what):
    n[0] += 1
    if not ok:
        fails.append(what)
        print('FAIL', what)


plan, skipped = r.select9('all', 'me', set())
check([l['name'] for l in plan] == ['im0', 'im1', 'im2', 'im2p', 'im4'], 'all: five legs')
check([l['nn'] for l in plan] == ['01', '02', '03', '04', '05'], 'numbered 01 to 05')
check(not skipped, 'nothing skipped')
plan, skipped = r.select9('im3,im2,im2', '98se', set())
check([l['name'] for l in plan] == ['im2'] and skipped and skipped[0][0] == 'im3', 'im3 left out, im2 once')
try:
    r.select9('nope', 'me', set())
    check(False, 'unknown leg raises')
except ValueError:
    check(True, 'unknown leg raises')
plan, skipped = r.select9('im0', '2000', set())
check([l['name'] for l in plan] == ['im0'], '2000 is matrix select')

check(r.leg_batch(dict(name='im2p', kind='dev', arg='-')) == 'set XLN=im2p\r\nset XLK=dev\r\nset XLA=-\r\n',
      'leg batch file')

with open(os.path.join(r.rm.M_GUEST, 'MLEG.BAT'), 'r', newline='') as f:
    src = f.read()
t = r.build_leg_bat(src)
check('\n' not in t.replace('\r\n', ''), 'CRLF only')
check(t.count(':ph5\r\n') == 1 and t.count('goto ph5' + chr(13)) == 1, 'one :ph5, one jump to it')
check(t.index('goto ph5') < t.index(r'if exist C:\E0\P4.ON goto ph4'), 'P5 tested before P4')
check(t.index(r'if exist C:\E0\P6.ON goto again') < t.index('goto ph5'), 'P6 tested first')
labels = set(re.findall(r'^:(\w+)', t, re.M))
for g in re.findall(r'goto (\w+)', t):
    if g.lower() != 'eof':
        check(g in labels, 'goto %s has a label' % g)
check(len(set(l.lower() for l in re.findall(r'^:(\w+)', t, re.M))) == len(re.findall(r'^:(\w+)', t, re.M)),
      'no label twice')
try:
    r.build_leg_bat(src.replace('M9SNAP.BAT cold2', 'M9SNAP.BAT cold3'))
    check(False, 'a changed MLEG.BAT is refused')
except ValueError:
    check(True, 'a changed MLEG.BAT is refused')

# The helper batch files: every file they call is on the medium (matrix's
# guest folder, tests/guests/guest or this folder's).
here = set(os.listdir(os.path.join(HERE, 'guest')))
mine = set(os.listdir(r.rm.M_GUEST)) | set(os.listdir(r.rm.E0_GUEST)) | here
for f in sorted(here):
    with open(os.path.join(HERE, 'guest', f), 'rb') as fh:
        b = fh.read()
    check(all(c < 128 for c in b), '%s is ASCII' % f)
    check(len(f.split('.')[0]) <= 8, '%s is 8.3' % f)
    text = b.decode('ascii')
    for called in re.findall(r'call %XC%:[\\](\w+\.BAT)', text):
        check(called in mine, '%s calls %s, which is on the medium' % (f, called))
for called in re.findall(r'call %XC%:[\\](\w+\.BAT)', t):
    check(called in mine, 'E0LEG.BAT calls %s, which is on the medium' % called)

# The values of the legs are matrix's own, written for 98 SE and ME.
for name in r.LEGS9:
    reg = L.leg_reg(name, 'me')
    check(reg is not None and 'RdcUsbInterruptMode' in reg, '%s sets RdcUsbInterruptMode' % name)
check('RdcUsbInterruptMode' in L.reset_reg(), 'the reset deletes the mode')

print('%d checks, %d failed' % (n[0], len(fails)))
sys.exit(1 if fails else 0)
