"""The other drivers' controllers leg on one guest (README.md): this
project's package installed by its own installer on a guest with QEMU's
qemu-xhci and, beside it, QEMU's PIIX3 UHCI (and on 2000 and XP its
EHCI), which Windows' own drivers run; then the USB Tree's report, read
for the driver each controller is named by (design record 0044).

  python run_ctlown.py one --guest <profile> --base <image> --package <folder>
                           --e0cm <exe> --work <folder> --port N [--cdrom iso]
  python run_ctlown.py check --dir <work>/<profile>

"one" is tests/guests/tree/run_tree.py's run (the exit matrix's,
tests/guests/matrix/run_matrix.py, with the out disk and the Tree's boxes
answered by the host), imported, not copied, with this folder's
guest\\OLEG.CMD and guest\\OLEG.BAT put on the medium as E0LEG.CMD and
E0LEG.BAT in place of the Tree's legs; it ends with "check". "check"
reads the out disk back into files\\ and holds the report against what
the Tree's source says it prints (ol_check.py), writing check.txt and
check.json.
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
import ol_check            # noqa: E402
import run_tree as rt      # noqa: E402

O_GUEST = os.path.join(HERE, 'guest')

# The systems the legs are written for: 2000 and XP (OLEG.CMD), 98 SE and
# ME (OLEG.BAT), the systems the Tree's own legs are written for.
GUESTS = ['98se', 'me', '2000', 'xp']

# The files the guest copies to the out disk.
FILES = ['REP1.TXT', 'TREE.TXT']


def extra_controllers(family):
    """The controllers Windows' own drivers run, beside qemu-xhci: the
    PIIX3's UHCI on every system, and on 2000 and XP an EHCI, whose driver
    98 SE and ME do not have."""
    a = ['-device', 'piix3-usb-uhci,id=ouh']
    if family != '9x':
        a += ['-device', 'usb-ehci,id=oeh']
    return a


class Ctlown(rt.Tree):
    def prepare(self):
        super().prepare()
        # The Tree's legs out, this folder's in: E0POLL runs E0LEG.
        for f in os.listdir(O_GUEST):
            shutil.copy(os.path.join(O_GUEST, f), self.medium)
        for e in ('CMD', 'BAT'):
            os.replace(os.path.join(self.medium, 'OLEG.' + e), os.path.join(self.medium, 'E0LEG.' + e))
        self.note('medium: guest\\OLEG.CMD and OLEG.BAT as E0LEG.CMD and E0LEG.BAT')

    def qemu_args(self, tag):
        a = super().qemu_args(tag)
        a[a.index('-name') + 1] = 'co-' + self.a.guest
        return a + extra_controllers(self.p['family'])


def family_of(guest):
    return '9x' if guest in ('98se', 'me') else 'nt'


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
    guest = rec.get('guest') or os.path.basename(os.path.normpath(d))
    items = ol_check.verdicts(guest, files, rec.get('lines', []))
    text = ol_check.report(items)
    with open(os.path.join(d, 'check.txt'), 'w') as f:
        f.write(text)
    with open(os.path.join(d, 'check.json'), 'w') as f:
        json.dump({'guest': guest, 'items': [dict(zip(('key', 'title', 'verdict', 'detail'), x)) for x in items]},
                  f, indent=1)
    print(text)
    return 0 if all(x[2] == 'PASS' for x in items) else 1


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
    r = Ctlown(a)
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
