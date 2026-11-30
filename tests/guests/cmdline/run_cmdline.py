"""The command-line leg on one guest (README.md): this project's package
installed by its own installer, then the script installer's settings
(RDCUSCR /set /show, /list /set, /set Name=Value and what it refuses) and
the USB Tree's device list and eject (RDCUTR32 /devices, /eject
"id=<instance id>", design record 0036), with a keyboard and a stick on
QEMU's qemu-xhci.

  python run_cmdline.py one --guest <profile> --base <image> --package <folder>
                            --e0cm <exe> --work <folder> --port N
  python run_cmdline.py check --dir <work>/<profile>

"one" is tests/guests/tree/run_tree.py's run (the exit matrix's,
tests/guests/matrix/run_matrix.py, with the out disk and the Tree's boxes
answered by the host), with this folder's guest\\CLEG.CMD put on the
medium as E0LEG.CMD in place of the Tree's legs; it ends with "check".
"check" reads the out disk back into files\\ and holds each file and exit
code against what the Tree's and the installer's source say it prints
(cl_check.py), writing check.txt and check.json.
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
import cl_check            # noqa: E402
import run_tree as rt      # noqa: E402

C_GUEST = os.path.join(HERE, 'guest')

# The systems CLEG.CMD is written for: the NT systems TLEG.CMD serves,
# 2000 to 7. On Vista and 7 the poller runs elevated (E0SETUP.CMD's logon
# task), so the script installer, an administrator's program, starts with
# no consent prompt (README.md). 98 SE and ME run E0LEG.BAT.
GUESTS = ['2000', 'xp', 'vista', '7']

# The files the guest copies to the out disk and sends on COM1 (by the
# LOG-BEGIN name, the file's own name in lower case without .TXT).
FILES = ['STK0.TXT', 'SHOW1.TXT', 'SHOW2.TXT', 'SHOW3.TXT', 'LIST1.TXT', 'BAD.TXT', 'UNK.TXT', 'SET1.TXT',
         'SHOW4.TXT', 'SET0.TXT', 'SDEV.TXT', 'SEJ.TXT', 'DEV1.TXT', 'DEVX.TXT', 'EJX.TXT', 'DEV2.TXT']


class Cmdline(rt.Tree):
    def restart_keys(self):
        # This leg confirms ejects, whose own button is the default.
        return ['ret']

    def prepare(self):
        super().prepare()
        # The Tree's legs out, this folder's in: E0POLL.CMD runs E0LEG.CMD.
        for f in os.listdir(C_GUEST):
            shutil.copy(os.path.join(C_GUEST, f), self.medium)
        os.replace(os.path.join(self.medium, 'CLEG.CMD'), os.path.join(self.medium, 'E0LEG.CMD'))
        os.remove(os.path.join(self.medium, 'E0LEG.BAT'))
        self.note('medium: guest\\CLEG.CMD as E0LEG.CMD')

    def qemu_args(self, tag):
        a = super().qemu_args(tag)
        a[a.index('-name') + 1] = 'cl-' + self.a.guest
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
    # A file the out disk lacks (the guest stopped before its copy) is
    # taken from its LOG-BEGIN block, and said so.
    from_log = []
    for n in FILES + ['DID.TXT']:
        if n in files:
            continue
        p = os.path.join(d, 'logs', n[:-4].lower() + '.txt')
        if os.path.exists(p):
            with open(p, 'rb') as f:
                files[n] = f.read()
            from_log.append(n)
    items = cl_check.verdicts(files, rec.get('lines', []), from_log)
    text = cl_check.report(items)
    if from_log:
        text += 'from COM1, not the out disk (their line ends not read): %s\n' % ', '.join(from_log)
    with open(os.path.join(d, 'check.txt'), 'w') as f:
        f.write(text)
    with open(os.path.join(d, 'check.json'), 'w') as f:
        json.dump({'items': [dict(zip(('key', 'title', 'verdict', 'detail'), x)) for x in items],
                   'from_log': from_log}, f, indent=1)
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
    r = Cmdline(a)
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
