"""The tray leg on one guest (README.md): this project's package installed
by its own installer without /notray, then the USB Tree's notification-area
icon (roadmap task 12.6): its Run value "RDC USB Tree" and the one under
xHCI98's name an earlier build wrote, the Tree started by it at logon, the
icon green with a stick on a root port, red with a balloon (98 SE and ME:
the pop-up in its place) with the stick behind QEMU's full-speed hub, green
again with the stick back; and the Run value after /notray, a run without
it and /uninstall.

  python run_tray.py one --guest <profile> --base <image> --package <folder>
                         --e0cm <exe> --work <folder> --port N [--cdrom iso]
  python run_tray.py check --dir <work>/<profile>

"one" is tests/guests/tree/run_tree.py's run (the exit matrix's,
tests/guests/matrix/run_matrix.py, with the out disk), with this folder's
guest\\YLEG.CMD and YLEG.BAT put on the medium as E0LEG.CMD and E0LEG.BAT
in place of the Tree's legs; at each "E0 WANT tray <name> <seconds>" the
host keeps a screen every 5 s for that long (screens\\tray-<name>-<n>.png)
and counts its pixels (tray_check.counts) into tray.json; it ends with
"check", which writes check.txt and check.json (tray_check.verdicts).
"""

import argparse
import json
import os
import shutil
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..'))
sys.path.insert(0, os.path.join(HERE, '..', 'matrix'))
sys.path.insert(0, os.path.join(HERE, '..', 'tree'))
import qemuguest as q      # noqa: E402
import run_tree as rt      # noqa: E402
import tray_check          # noqa: E402

rm = rt.rm
Y_GUEST = os.path.join(HERE, 'guest')

# The Tree's topology (run_tree.py: the keyboard on root port 1, the
# full-speed hub on port 2 with the mouse on its port 1, the stick on 3),
# and the same stick behind the hub, on its port 3. The legs plug the mouse
# in phase 2 only (README.md).
rm.DEVICES['hstick'] = ('usb-storage', 'e0stick', '2.3')

GUESTS = ['98se', 'me', '2000', 'xp']


class Tray(rt.Tree):
    def prepare(self):
        super().prepare()
        for f in os.listdir(Y_GUEST):
            shutil.copy(os.path.join(Y_GUEST, f), self.medium)
        for e in ('CMD', 'BAT'):
            os.replace(os.path.join(self.medium, 'YLEG.' + e), os.path.join(self.medium, 'E0LEG.' + e))
        self.note('medium: guest\\YLEG.CMD and YLEG.BAT as E0LEG.CMD and E0LEG.BAT')

    def qemu_args(self, tag):
        a = super().qemu_args(tag)
        a[a.index('-name') + 1] = 'ty-' + self.a.guest
        return a

    def tray(self, name, seconds):
        """A screen every 5 s for the seconds given, each kept and counted."""
        path = os.path.join(self.dir, 'tray.json')
        got = json.load(open(path)) if os.path.exists(path) else {}
        got[name] = []
        t0 = time.time()
        n = 0
        while time.time() - t0 < seconds:
            n += 1
            s = self.shot('tray-%s-%d' % (name, n))
            if s is not None:
                c = tray_check.counts(s)
                c['t'] = int(time.time() - t0)
                c['shot'] = 'tray-%s-%d' % (name, n)
                got[name].append(c)
                self.note('tray %s %d: red %d, green %d, balloon ground %d (%dx%d)' % (
                    name, n, c['red'], c['green'], c['info'], c['w'], c['h']))
            with open(path, 'w') as f:
                json.dump(got, f, indent=1)
            time.sleep(max(0, 5 - (time.time() - t0) % 5))

    def on_line(self, l, w):
        p = l.split()
        if l.startswith('E0 WANT tray ') and len(p) > 4 and p[4].isdigit():
            self.note('guest: ' + l)
            self.tray(p[3], int(p[4]))
        else:
            super().on_line(l, w)


def recount(d, readings):
    """The readings counted again from the kept screens (screens\tray-<name>-
    <n>.png) where they are there, so that check counts by tray_check as it
    is now; a reading with no kept screen stays as tray.json has it."""
    shots = os.path.join(d, 'screens')
    out = {}
    for name, rs in readings.items():
        out[name] = []
        for i, c in enumerate(rs):
            # A run before 'shot' was kept: the n-th reading is screen n.
            f = os.path.join(shots, c.get('shot', 'tray-%s-%d' % (name, i + 1)) + '.png')
            if os.path.exists(f):
                n = tray_check.counts(tray_check.read_png(f))
                n['t'] = c.get('t')
                n['shot'] = c.get('shot')
                out[name].append(n)
            else:
                out[name].append(c)
    return out


def check(a):
    d = a.dir
    keep = os.path.join(d, 'files')
    if os.path.exists(os.path.join(d, 'out.qcow2')):
        qimg = os.path.join(os.path.dirname(getattr(a, 'qemu', '') or shutil.which('qemu-img') or ''), 'qemu-img.exe')
        if not os.path.exists(qimg):
            qimg = 'qemu-img'
        try:
            files = rt.fat_root(qimg, os.path.join(d, 'out.qcow2'), d)
            os.makedirs(keep, exist_ok=True)
            for n, b in files.items():
                with open(os.path.join(keep, n), 'wb') as f:
                    f.write(b)
        except Exception as e:
            print('out disk not read: %s' % e)
    with open(os.path.join(d, 'result.json')) as f:
        rec = json.load(f)
    p = os.path.join(d, 'tray.json')
    readings = json.load(open(p)) if os.path.exists(p) else {}
    readings = recount(d, readings)
    family = '9x' if rec.get('guest', os.path.basename(d.rstrip('\\/'))) in ('98se', 'me') else 'nt'
    items = tray_check.verdicts(rec.get('lines', []), readings, family)
    text = tray_check.report(items)
    with open(os.path.join(d, 'check.txt'), 'w') as f:
        f.write(text)
    with open(os.path.join(d, 'check.json'), 'w') as f:
        json.dump({'family': family,
                   'items': [dict(zip(('key', 'title', 'verdict', 'detail'), x)) for x in items]}, f, indent=1)
    print(text)
    return 0 if all(x[2] in ('PASS', 'SEE SCREENS') for x in items) else 1


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    o = sub.add_parser('one')
    o.add_argument('--guest', required=True, choices=GUESTS)
    for n in ('--base', '--package', '--e0cm', '--work'):
        o.add_argument(n, required=True)
    o.add_argument('--port', type=int, required=True)
    o.add_argument('--cdrom')
    o.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    o.add_argument('--layout', choices=('qwerty', 'dvorak'))
    rt.rm.add_leg_args(o)
    c = sub.add_parser('check')
    c.add_argument('--dir', required=True)
    c.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or '')
    a = ap.parse_args()
    if a.cmd == 'check':
        return check(a)
    r = Tray(a)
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
    a.dir = r.dir
    check_rc = 1
    try:
        check_rc = check(a)
    except Exception as e:
        r.note('check not run: %s' % e)
    return 0 if ok and check_rc == 0 else 1


if __name__ == '__main__':
    sys.exit(main())
