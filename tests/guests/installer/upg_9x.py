"""The upgrade reading on Windows 98 SE and ME (README.md, "The upgrade";
design record 0002, section 6.9, items 1 and 2): xHCI98's release folder
installed by its own INSTALL.BAT, then this package's script installer
with /upgrade /yes, and the starts after it read (guest/UPLEG9.BAT,
guest/U9UP.BAT). It is tests/guests/matrix/run_matrix.py's reading of 98
SE and ME, subclassed, not copied: its boots, its set-up start (the
controller's Add New Hardware wizard walked to its end), the poller, the
dialogs, the CD's folders offered to a copy prompt, and its record; what
changes is the leg put on the medium as E0LEG.BAT, xHCI98's folder on the
medium as X98, and the keyboard and the stick, plugged over QMP 10 s
after power-on from the start after xHCI98's install, before Windows
loads the controller's driver (the matrix's way on these systems), so
that stage 1 keeps them beneath the controller and the finishing
program's check finds them again. upg_eval.py judges the reading.

  python upg_9x.py --guest 98se --base <image> --package <folder>
                   --x98 <xHCI98 folder> --e0cm <E0CM.EXE> --work <folder>
                   --port N [--cdrom <98 SE CD>] [--how switch|noswitch|ref]
                   [--expect 1131|1132] [--tb] [--qemu exe]

With --tb xHCI98 is installed with /thunderbolt from a package of
make_pkg.py --cm, and the reading is judged also by design record 0056,
section 8 (XHCIPFW.VXD's StaticVxD taken out at step 8).

The base image is only read. Exit 0: the reading ended and every check
passed; 2: it ended and a check failed or was not read; 1: it did not end.
"""

import argparse
import json
import os
import shutil
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'matrix'))
sys.path.insert(0, HERE)
import run_matrix          # noqa: E402
import upg_eval            # noqa: E402

GUEST = os.path.join(HERE, 'guest')


class Upgrade9x(run_matrix.Matrix):
    def prepare(self):
        super().prepare()
        m = self.medium
        shutil.copy(os.path.join(GUEST, 'UPLEG9.BAT'), os.path.join(m, 'E0LEG.BAT'))
        shutil.copy(os.path.join(GUEST, 'U9UP.BAT'), m)
        shutil.copytree(self.a.x98, os.path.join(m, 'X98'))
        for how, flag in (('noswitch', 'NOSWITCH.TXT'), ('ref', 'REF.TXT')):
            if self.a.how == how:
                with open(os.path.join(m, flag), 'w') as f:
                    f.write('x\r\n')
        if self.a.tb:
            with open(os.path.join(m, 'X98TB.TXT'), 'w') as f:
                f.write('x\r\n')
        self.note('upgrade medium: %s, X98 from %s' % (self.a.how, self.a.x98))

    def install_seen(self):
        # Every restart question once xHCI98's install has begun is
        # answered No: each phase ends by switching the machine off.
        return any(l.startswith('E0 PHASE') for l in self.all_lines()) or super().install_seen()

    def start(self, tag):
        p = super().start(tag)
        if tag != 'setup' and self.phase_seen(1):
            time.sleep(10)
            for n in ('kbd', 'stick'):
                self.plug(n)
            self.note('boot %s: keyboard and stick plugged 10 s after power-on' % tag)
        return p

    def finish(self):
        super().finish()
        p = os.path.join(self.dir, 'result.json')
        with open(p) as f:
            rec = json.load(f)
        want = rec.get('rand_sha256')
        back = dict((n, v == want) for n, v in (rec.get('stick_readback_sha256') or {}).items())
        cs = upg_eval.checks(self.all_lines(), self.logs(), self.a.how, '9x', self.a.expect, back, self.a.tb)
        v, bad = upg_eval.verdict(cs)
        rec.update({'upgrade_how': self.a.how, 'upgrade_expect': self.a.expect, 'upgrade_tb': self.a.tb,
                    'upgrade_checks': cs, 'upgrade_verdict': v})
        with open(p, 'w') as f:
            json.dump(rec, f, indent=1)
        self.upgrade_verdict = v
        for c in cs:
            self.note('upgrade check %-32s %s %s' % (c[0], {True: 'PASS', False: 'FAIL', None: 'NOT READ'}[c[1]], c[2]))
        self.note('upgrade verdict %s%s' % (v, (': ' + ', '.join(bad)) if bad else ''))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--guest', required=True, choices=['98se', 'me'])
    ap.add_argument('--base', required=True, help='the installed system image, only read')
    ap.add_argument('--package', required=True, help="make_pkg.py's folder")
    ap.add_argument('--x98', required=True, help="xHCI98's release folder, INSTALL.BAT at its top")
    ap.add_argument('--e0cm', required=True, help='E0CM.EXE (tests/guests/build-e0cm.cmd)')
    ap.add_argument('--work', required=True, help='the working folder; <work>/<guest> must not exist')
    ap.add_argument('--port', type=int, required=True, help='QMP port (VNC on the next one)')
    ap.add_argument('--cdrom', help="the system's CD, offered to Windows' copy prompts as E:")
    ap.add_argument('--how', default='switch', choices=['switch', 'noswitch', 'ref'])
    ap.add_argument('--expect', default='1132', choices=['1131', '1132'])
    ap.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    ap.add_argument('--layout', choices=('qwerty', 'dvorak'))
    ap.add_argument('--tb', action='store_true',
                    help="xHCI98 installed with its Thunderbolt part (INSTALL.BAT /thunderbolt), the package one of "
                         "make_pkg.py --cm; judged also by record 0056, section 8 (XHCIPFW.VXD's StaticVxD)")
    a = ap.parse_args()
    if not os.path.exists(os.path.join(a.x98, 'INSTALL.BAT')):
        raise SystemExit('no INSTALL.BAT in ' + a.x98)
    if a.tb and not os.path.exists(os.path.join(a.package, '98-me', 'cm', 'rdcucm.inf')):
        # Without the connection manager the upgrade stops, exit 5 (Q1296).
        raise SystemExit('--tb needs a package with the connection manager (make_pkg.py --cm)')
    # The matrix's own arguments a reading without legs leaves unset.
    for k in ('legs', 'legs_only', 'rdcudev', 'ftdi', 'dbgview', 'ctllen'):
        setattr(a, k, None)
    a.flavour = 'release'
    r = Upgrade9x(a)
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
    return 2 if getattr(r, 'upgrade_verdict', 'PASS') != 'PASS' else 0


if __name__ == '__main__':
    sys.exit(main())
