"""The USB Tree's Properties command on one Windows 2000 to 10 guest, as
screen dumps (README.md): RDCUTR32.EXE started from the medium's package
through Start, Run on a new overlay with one qemu-xhci in the machine, the
tree's first item selected, Down pressed --down times, Enter (the
Properties command's key), a screen dump after each step, then QEMU ended
by the host. Nothing is installed, and the overlay is thrown away with the
reading.

  python tree_nt.py --guest <profile> --base <image> --package <folder>
                    --bin <folder> --work <folder> --port N [--name N]
                    [--down 1] [--settle 120] [--start-wait 150] [--keep]

The screens are in <work>\\<name>\\screens, to be read by eye: a reading of
them says so.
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
    ap.add_argument('--down', type=int, default=1, help='how many times Down is pressed before Enter')
    ap.add_argument('--settle', type=int, default=120, help='seconds let pass at the desktop first')
    ap.add_argument('--start-wait', type=int, default=150, help='seconds let pass after the Tree is started')
    ap.add_argument('--keep', action='store_true',
                    help='after the Tree has started, leave QEMU running for steps by hand '
                         '(tests/guests/rdcu-9x/vm9x.py --port N keys and shot)')
    a = ap.parse_args()
    a.elevate = None
    a.bare_setup = False
    a.two_runs = False
    a.other = False
    r = inst_run.Install(a)
    r.prepare()
    proc = r.start('tree')
    try:
        r.wait_desktop(proc, 120 if r.p['watch'] == 'xp' else 240, 1200)
        w = screens.Watcher(r.qmp, r.layout, 'xp', r.shots, r.note)
        w.prefix = 'tree-'
        time.sleep(a.settle)
        if r.p['watch'] == 'xp':
            r.note('desktop: ' + w.cancel_fnh())
        r.shot('tree-desktop')
        r.run_box('D:\\PKG\\tools\\rdcutree\\RDCUTR32.EXE')
        time.sleep(a.start_wait)
        r.shot('tree-started')
        if a.keep:
            r.note('kept running for steps by hand: QMP %d, pid %d' % (a.port, proc.pid))
            return 0
        # The tree has the focus: Home selects its first item.
        q.send_chord(r.qmp, 'home', r.layout)
        time.sleep(5)
        for i in range(a.down):
            q.send_chord(r.qmp, 'down', r.layout)
            time.sleep(4)
        r.shot('tree-selected')
        q.send_chord(r.qmp, 'ret', r.layout)
        r.note('Enter pressed (Properties) after %d Down' % a.down)
        time.sleep(45)
        r.shot('tree-properties')
        time.sleep(20)
        r.shot('tree-properties-again')
        # The Action menu, where the command is listed.
        q.send_chord(r.qmp, 'esc', r.layout)
        time.sleep(5)
        q.send_chord(r.qmp, 'alt-a', r.layout)
        time.sleep(8)
        r.shot('tree-action-menu')
    except BaseException:
        q.stop_qemu(proc, r.qmp)
        raise
    q.stop_qemu(proc, r.qmp)
    r.note('ended by the host; the screens are in %s' % r.shots)
    return 0


if __name__ == '__main__':
    sys.exit(main())
