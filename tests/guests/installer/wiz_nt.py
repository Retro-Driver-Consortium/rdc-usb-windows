"""The window's pages on one Windows 2000 to 10 guest, as screen dumps
(README.md): RDCUWIZ.EXE started from the medium's package through Start,
Run on a new overlay with one qemu-xhci in the machine, Next pressed
--next times with a screen dump before each and after the last, then QEMU
ended by the host. Nothing is installed: the presses stop at the
Components page, and the overlay is thrown away with the reading.

  python wiz_nt.py --guest <profile> --base <image> --package <folder>
                   --bin <folder> --work <folder> --port N [--name N]
                   [--next 2] [--settle 120] [--drive D] [--consent]

--consent answers the elevation prompt of Windows Vista and later (Alt+Y)
before the first dump. The screens are in <work>\\<name>\\screens, to be
read by eye: a reading of them says so.
"""

import argparse
import os
import shutil
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..', 'rdcu-nt'))
import qemuguest as q     # noqa: E402
import run_rdcu           # noqa: E402
import screens            # noqa: E402
import inst_run           # noqa: E402


class Loose(argparse.Namespace):
    """inst_run.Install reads many switches this rig never sets: off for every one."""
    def __getattr__(self, name):
        if name.startswith('_'):
            raise AttributeError(name)
        return False


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--guest', required=True, choices=sorted(run_rdcu.PROFILES))
    ap.add_argument('--base', required=True)
    ap.add_argument('--package', required=True)
    ap.add_argument('--bin', required=True)
    ap.add_argument('--work', required=True)
    ap.add_argument('--name')
    ap.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    ap.add_argument('--port', type=int, required=True)
    ap.add_argument('--next', type=int, default=2, help='how many times Next is pressed')
    ap.add_argument('--settle', type=int, default=120, help='seconds let pass at the desktop first')
    ap.add_argument('--drive', default='D', help="the medium's letter in the guest")
    ap.add_argument('--consent', action='store_true')
    a = Loose(**vars(ap.parse_args()))
    a.elevate = None
    a.bare_setup = False
    a.two_runs = False
    a.other = False
    for n in ('short', 'move', 'two_xhci', 'take', 'mixed', 'control'):
        setattr(a, n, False)
    r = inst_run.Install(a)
    r.prepare()
    proc = r.start('wiz')
    try:
        r.wait_desktop(proc, 120 if r.p['watch'] == 'xp' else 240, 1200)
        w = screens.Watcher(r.qmp, r.layout, 'xp', r.shots, r.note)
        w.prefix = 'wiz-'
        time.sleep(a.settle)
        if r.p['watch'] == 'xp':
            r.note('desktop: ' + w.cancel_fnh())
        r.shot('wiz-desktop')
        r.run_box(a.drive + ':\\PKG\\tools\\rdcuinst\\RDCUWIZ.EXE')
        time.sleep(40)
        if a.consent:
            for i in range(3):
                r.shot('wiz-consent-%d' % i)
                q.send_chord(r.qmp, 'alt-y', r.layout)
                time.sleep(25)
        for i in range(a.next):
            time.sleep(20)
            r.shot('wiz-page-%d' % i)
            q.send_chord(r.qmp, 'alt-n', r.layout)
            r.note('Next pressed (%d)' % (i + 1))
        time.sleep(45)
        r.shot('wiz-page-%d' % a.next)
        time.sleep(20)
        r.shot('wiz-page-%d-again' % a.next)
    finally:
        q.stop_qemu(proc, r.qmp)
    r.note('ended by the host; the screens are in %s' % r.shots)
    return 0


if __name__ == '__main__':
    sys.exit(main())
