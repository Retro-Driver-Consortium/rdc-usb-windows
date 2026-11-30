"""The install log's leg on one guest (README.md): this project's package
installed by its console installer with no /log, then the script
installer's and the window's unattended updates with no /log, a /log
path, the root's file read-only and writable again, and a /log path that
cannot be written; after each run the root's RDCUINST.LOG and the temp
folder's kept.

  python run_instlog.py one --guest <profile> --base <image> --package <folder>
                            --e0cm <exe> --work <folder> --port N [--cdrom iso]
  python run_instlog.py check --dir <work>/<profile>

"one" is tests/guests/tree/run_tree.py's run (the exit matrix's,
tests/guests/matrix/run_matrix.py, with the out disk), with this folder's
guest\\LLEG.CMD and guest\\LLEG.BAT put on the medium as E0LEG.CMD and
E0LEG.BAT in place of the Tree's legs; it ends with "check". "check"
reads the out disk back into files\\ and holds each file and exit code
against what the installer's source says of the log's place
(il_check.py), writing check.txt and check.json.
"""

import argparse
import json
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..'))
sys.path.insert(0, os.path.join(HERE, '..', 'matrix'))
sys.path.insert(0, os.path.join(HERE, '..', 'tree'))
import il_check            # noqa: E402
import run_tree as rt      # noqa: E402

L_GUEST = os.path.join(HERE, 'guest')

# The systems the leg is written for: 98 SE and ME (LLEG.BAT), 2000 and XP
# (LLEG.CMD). Vista and later ask for consent before an administrator's
# program, which this leg does not answer.
FAMILY = {'98se': '9x', 'me': '9x', '2000': 'nt', 'xp': 'nt'}


class Instlog(rt.Tree):
    def prepare(self):
        super().prepare()
        # The Tree's legs out, this folder's in: E0POLL runs E0LEG.
        for f in os.listdir(L_GUEST):
            shutil.copy(os.path.join(L_GUEST, f), self.medium)
        for e in ('CMD', 'BAT'):
            os.replace(os.path.join(self.medium, 'LLEG.' + e), os.path.join(self.medium, 'E0LEG.' + e))
        self.note('medium: guest\\LLEG.CMD and LLEG.BAT as E0LEG.CMD and E0LEG.BAT')

    def qemu_args(self, tag):
        a = super().qemu_args(tag)
        a[a.index('-name') + 1] = 'il-' + self.a.guest
        return a


def check(a):
    d = a.dir
    keep = os.path.join(d, 'files')
    files = {}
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
    elif os.path.isdir(keep):
        files = dict((n, open(os.path.join(keep, n), 'rb').read()) for n in os.listdir(keep))
    with open(os.path.join(d, 'result.json')) as f:
        rec = json.load(f)
    guest = rec.get('guest') or getattr(a, 'guest', None)
    family = FAMILY.get(guest)
    if family is None:
        print('the guest %r is not one this leg is written for' % guest)
        return 1
    items = il_check.verdicts(files, rec.get('lines', []), family)
    text = 'guest %s (%s)\n' % (guest, family) + il_check.report(items)
    with open(os.path.join(d, 'check.txt'), 'w') as f:
        f.write(text)
    with open(os.path.join(d, 'check.json'), 'w') as f:
        json.dump({'guest': guest, 'family': family,
                   'items': [dict(zip(('key', 'title', 'verdict', 'detail'), x)) for x in items]}, f, indent=1)
    print(text)
    return 0 if all(x[2] == 'PASS' for x in items) else 1


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    o = sub.add_parser('one')
    o.add_argument('--guest', required=True, choices=sorted(FAMILY))
    for n in ('--base', '--package', '--e0cm', '--work'):
        o.add_argument(n, required=True)
    o.add_argument('--port', type=int, required=True)
    o.add_argument('--cdrom')
    o.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    o.add_argument('--layout', choices=('qwerty', 'dvorak'))
    rt.rm.add_leg_args(o)
    c = sub.add_parser('check')
    c.add_argument('--dir', required=True)
    c.add_argument('--guest', choices=sorted(FAMILY), help='when result.json does not name it')
    c.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or '')
    a = ap.parse_args()
    if a.cmd == 'check':
        return check(a)
    r = Instlog(a)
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
