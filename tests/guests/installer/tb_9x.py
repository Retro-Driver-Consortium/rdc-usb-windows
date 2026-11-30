"""The Thunderbolt and USB4 reading of the installer on Windows 98 SE and
ME (README.md, "The Thunderbolt and USB4 readings"; design record 0002,
section 9.4; design record 0032, section 11.3): inst_run.py --tb's
reading for these two systems, the guest side guest/TLEG9.BAT with
guest/T9RUN.BAT and guest/T9ST.BAT. It is tests/guests/matrix/
run_matrix.py's reading of 98 SE and ME, subclassed, not copied: its
boots, its set-up start (the controller's Add New Hardware wizard walked
to its end), the poller, the dialogs, the CD's folders offered to a copy
prompt, and its record; what changes is the leg put on the medium as
E0LEG.BAT. tb_eval.py judges the reading.

  python tb_9x.py --guest 98se|me --base <image> --package <folder>
                  --e0cm <E0CM.EXE> --work <folder> --port N
                  --tb pkg|install [--tbnet] [--cdrom <CD>] [--qemu exe]

--package is make_pkg.py --cm's folder. The base image is only read.
Exit 0: the reading ended and every check passed; 2: it ended and a check
failed or was not read; 1: it did not end.
"""

import argparse
import json
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'matrix'))
sys.path.insert(0, HERE)
import run_matrix          # noqa: E402
import tb_eval             # noqa: E402

GUEST = os.path.join(HERE, 'guest')


class Tb9x(run_matrix.Matrix):
    def prepare(self):
        super().prepare()
        m = self.medium
        shutil.copy(os.path.join(GUEST, 'TLEG9.BAT'), os.path.join(m, 'E0LEG.BAT'))
        for f in ('T9RUN.BAT', 'T9ST.BAT'):
            shutil.copy(os.path.join(GUEST, f), m)
        for flag, on in (('TBPKG.TXT', self.a.tb == 'pkg'), ('TB.TXT', self.a.tb == 'install'),
                         ('TBNET.TXT', self.a.tbnet)):
            if on:
                with open(os.path.join(m, flag), 'w') as f:
                    f.write('x\r\n')
        self.note('tb medium: %s%s' % (self.a.tb, ' with /tbnet' if self.a.tbnet else ''))

    def install_seen(self):
        # Every restart question once the leg has begun is answered No:
        # each phase ends by switching the machine off.
        return any(l.startswith('E0 PHASE') for l in self.all_lines()) or super().install_seen()

    def on_line(self, l, w):
        # From the leg's first line on, a restart question is No, in the
        # start it begins in too (the matrix's watcher reads this when a
        # start begins).
        if l.startswith('E0 PHASE'):
            run_matrix.Watch.installed = True
        super().on_line(l, w)

    def finish(self):
        super().finish()
        p = os.path.join(self.dir, 'result.json')
        with open(p) as f:
            rec = json.load(f)
        cs = tb_eval.checks(self.all_lines(), self.logs(), self.a.tb, '9x', self.a.tbnet)
        v, bad = tb_eval.verdict(cs)
        rec.update({'tb_mode': self.a.tb, 'tbnet': self.a.tbnet, 'tb_checks': cs, 'tb_verdict': v})
        with open(p, 'w') as f:
            json.dump(rec, f, indent=1)
        self.tb_verdict = v
        for c in cs:
            self.note('tb check %-40s %s %s' % (c[0], {True: 'PASS', False: 'FAIL', None: 'NOT READ'}[c[1]], c[2]))
        self.note('tb verdict %s%s' % (v, (': ' + ', '.join(bad)) if bad else ''))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--guest', required=True, choices=['98se', 'me'])
    ap.add_argument('--base', required=True, help='the installed system image, only read')
    ap.add_argument('--package', required=True, help="make_pkg.py --cm's folder")
    ap.add_argument('--e0cm', required=True, help='E0CM.EXE (tests/guests/build-e0cm.cmd)')
    ap.add_argument('--work', required=True, help='the working folder; <work>/<guest> must not exist')
    ap.add_argument('--port', type=int, required=True, help='QMP port (VNC on the next one)')
    ap.add_argument('--tb', required=True, choices=['pkg', 'install'])
    ap.add_argument('--tbnet', action='store_true', help='with --tb install: /tbnet, and the two /list runs first')
    ap.add_argument('--cdrom', help="the system's CD, offered to Windows' copy prompts as E:")
    ap.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    ap.add_argument('--layout', choices=('qwerty', 'dvorak'))
    a = ap.parse_args()
    if a.tbnet and a.tb != 'install':
        ap.error('--tbnet goes with --tb install')
    # The matrix's own arguments a reading without legs leaves unset.
    for k in ('legs', 'legs_only', 'rdcudev', 'ftdi', 'dbgview', 'ctllen'):
        setattr(a, k, None)
    a.flavour = 'release'
    r = Tb9x(a)
    r.prepare()
    ok = False
    try:
        r.setup_boot()
        ok = r.leg()
    except Exception as e:
        r.note('stopped: %s' % e)
    finally:
        r.finish()
    r.note('reading %s' % ('ended (E0 END seen)' if ok else 'did not reach its end'))
    if not ok:
        return 1
    return 2 if getattr(r, 'tb_verdict', 'PASS') != 'PASS' else 0


if __name__ == '__main__':
    sys.exit(main())
