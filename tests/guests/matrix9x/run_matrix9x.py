"""The exit matrix's legs on Windows 98 SE and ME (README.md): the matrix
rig of tests/guests/matrix, imported and not edited, with the legs of
roadmap task 6.1 that apply there (the interrupt modes 0, 1, 2, the two
polling periods, and 4, which these systems run as 0) added after phase 4.
MLEG.BAT has no legs: COMMAND.COM can read no file line by line and has no
"defined" test, so this rig builds the guest's E0LEG.BAT from matrix's
MLEG.BAT (build_leg_bat) and gives each leg a small batch file of its own.

  python run_matrix9x.py one --guest me --base <image> --package <folder>
         --e0cm <exe> --work <folder> --port N [--cdrom iso]
         --legs im0,im1,im2 [--flavour release|qemu]
  python run_matrix9x.py again ...      (as matrix's again)

"all" and "summary" are matrix's own (run_matrix.py): "all" starts
run_matrix.py's own "one", which has no 9x legs.
"""

import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'matrix'))
sys.path.insert(0, os.path.join(HERE, '..'))
import run_matrix as rm   # noqa: E402
import legs as L          # noqa: E402

GUEST = os.path.join(HERE, 'guest')
NINE = ('98se', '98se-sl', 'me')

# The legs of task 6.1 that mean something on 98 SE and ME: RdcUsbInterruptMode
# 0, 1, 2 (settings: no message-signalled interrupt there, so 3 always fails
# to start and is left out), 4 (run as 0 there), and the polling periods.
LEGS9 = ['im0', 'im1', 'im2', 'im2p', 'im4']
MAX_LEGS = 12

_select = L.select


def select9(spec, profile, have):
    """L.select for 98 SE and ME: the legs of LEGS9 (spec "all" is all of
    them) in that order, each kind dev; any other profile is L.select's."""
    if profile not in NINE:
        return _select(spec, profile, have)
    names = LEGS9 if spec == 'all' else [n.strip() for n in spec.split(',') if n.strip()]
    out, skipped = [], []
    for n in names:
        if n not in L.LEGS:
            raise ValueError('no leg named %r' % n)
        if n not in LEGS9:
            skipped.append((n, 'not for %s' % profile))
            continue
        if n in [x['name'] for x in out]:
            continue
        if len(out) >= MAX_LEGS:
            skipped.append((n, 'more than %d legs' % MAX_LEGS))
            continue
        out.append(dict(name=n, kind='dev', nn='%02d' % (len(out) + 1), arg='-'))
    return out, skipped


def leg_batch(leg):
    """The medium's E0DATA folder, file L<nn>.BAT: the leg's name, kind and argument as variables."""
    return 'set XLN=%s\r\nset XLK=%s\r\nset XLA=%s\r\n' % (leg['name'], leg['kind'], leg['arg'])


PH5 = r'''
:ph5
echo E0 PHASE 5 legs>COM1
set XLI=
for %%n in (01 02 03 04 05 06 07 08 09 10 11 12) do call %XC%:\LFIND2.BAT %%n
if "%XLI%"=="" goto ph5next
call %XC%:\E0DATA\L%XLI%.BAT
echo x>C:\E0\LD%XLI%.ON
echo E0 LEG %XLN% begin %XLK% %XLI% %XLA%>COM1
call %XC%:\M9SNAP.BAT leg-%XLN%
rem dev: the keyboard and the stick read under the leg's values (MLEG.CMD's
rem :lk-dev, without the "big" argument).
echo E0 WANT plug kbd>COM1
call %XC%:\E0NAP.BAT xxxxxx
call %XC%:\E0WKBD.BAT %XLN%-kbd
echo E0 WANT plug stick>COM1
call %XC%:\E0STICK.BAT %XLN%-stick xxxxxxxxxxxxxxxxxxxxxxxxxxxxxx L%XLI%.BIN
call %XC%:\M9SNAP.BAT %XLN%
call %XC%:\E0NAP.BAT x
echo E0 LEG %XLN% end>COM1
:ph5next
call %XC%:\LARM.BAT
if not "%XLN%"=="" goto off
echo x>C:\E0\P6.ON
echo E0 END>COM1
goto off
'''

ANCHORS = (
    r'if exist C:\E0\P5.ON goto again' + '\r\n',
    r'call %XC%:\M9SNAP.BAT cold2' + '\r\necho E0 END>COM1\r\ngoto off\r\n',
    '\r\n:again\r\n',
)


def build_leg_bat(text):
    """matrix's MLEG.BAT with phase 5 added: a restart after phase 4 goes
    to :ph5 and END is said at the end of it, or at the end of phase 4
    when there is no leg. Raises ValueError when matrix's file has changed
    so that an anchor is gone."""
    t = text.replace('\r\n', '\n').replace('\n', '\r\n')
    for a in ANCHORS:
        if t.count(a) != 1:
            raise ValueError('MLEG.BAT has no unique %r' % a)
    t = t.replace(ANCHORS[0], r'if exist C:\E0\P6.ON goto again' + '\r\n' + r'if exist C:\E0\P5.ON goto ph5' + '\r\n')
    t = t.replace(ANCHORS[1],
                  r'call %XC%:\M9SNAP.BAT cold2' + '\r\n' + r'call %XC%:\LARM.BAT' + '\r\n'
                  + 'if not "%XLN%"=="" goto off\r\n' + r'echo x>C:\E0\P6.ON' + '\r\necho E0 END>COM1\r\ngoto off\r\n')
    t = t.replace(ANCHORS[2], PH5.replace('\n', '\r\n') + ANCHORS[2])
    return t


class Matrix9(rm.Matrix):
    def prepare(self):
        if self.a.legs_only:
            raise SystemExit('--legs-only is not served on 98 SE and ME')
        super().prepare()
        m = os.path.join(self.dir, 'medium')
        for f in ('LARM.BAT', 'LFIND1.BAT', 'LFIND2.BAT'):
            with open(os.path.join(GUEST, f), 'rb') as s, open(os.path.join(m, f), 'wb') as d:
                d.write(s.read())
        with open(os.path.join(rm.M_GUEST, 'MLEG.BAT'), 'r', newline='') as f:
            text = f.read()
        with open(os.path.join(m, 'E0LEG.BAT'), 'w', newline='') as f:
            f.write(build_leg_bat(text))
        for leg in self.plan:
            with open(os.path.join(m, 'E0DATA', 'L%s.BAT' % leg['nn']), 'w', newline='') as f:
                f.write(leg_batch(leg))
        self.note('9x legs: %s' % (' '.join(l['name'] for l in self.plan) or 'none'))


def main():
    if len(sys.argv) > 1 and sys.argv[1] in ('all', 'summary'):
        raise SystemExit('use run_matrix.py for "%s"' % sys.argv[1])
    L.select = select9
    rm.Matrix = Matrix9
    return rm.main()


if __name__ == '__main__':
    sys.exit(main())
