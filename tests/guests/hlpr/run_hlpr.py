"""The x86 helper's reading on one guest (README.md): the 32-bit package of
rdcuxhci.sys with rdcuhlpr.sys installed as tests/guests/rdcu-nt installs
it, then one case a Windows start, each case's values set before the start
it is read in: the interrupt mode and the finer timer in the machine-wide
key, the test build's injection in the helper's own key; in each start a
stick written and compared, and the USB Tree's report, whose counters say
what the driver made of the helper.

  python run_hlpr.py one --guest <profile> --base <image> --package <folder>
                         --tool <folder> --tree <RDCUTR32.EXE> --work <folder>
                         --plan <plan> [--qemu <exe>] [--port N] [--name <name>]
  python run_hlpr.py check --dir <work>/<name>

"one" is tests/guests/rdcu-nt/run_rdcu.py's reading (imported, not copied:
its overlay, medium, set-up start, phase 1's install, the host's answers),
with guest\\HLEG.CMD on the medium as RLEG.CMD, the rdcu-nt RLEG.CMD beside
it as RLEGO.CMD, and the plan's cases as CASES.TXT; it ends with "check".
"check" reads each case's report and port 0xE9 lines and holds them to
what the source says that case gives (hl_check.py), writing check.txt and
check.json.
"""

import argparse
import json
import os
import shutil
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..', 'rdcu-nt'))
import hl_check            # noqa: E402
import qemuguest as q      # noqa: E402
import run_rdcu as rr      # noqa: E402
import screens             # noqa: E402

H_GUEST = os.path.join(HERE, 'guest')


class Helper(rr.Reading):
    def __init__(self, a):
        super().__init__(a)
        self.cases = hl_check.PLANS[a.plan]

    def prepare(self):
        super().prepare()
        m = self.medium
        os.replace(os.path.join(m, 'RLEG.CMD'), os.path.join(m, 'RLEGO.CMD'))
        shutil.copy(os.path.join(H_GUEST, 'HLEG.CMD'), os.path.join(m, 'RLEG.CMD'))
        shutil.copy(os.path.join(H_GUEST, 'HSET.VBS'), m)
        shutil.copy(self.a.tree, os.path.join(m, 'RDCUTR32.EXE'))
        with open(os.path.join(m, 'CASES.TXT'), 'w', newline='\r\n') as f:
            for c in self.cases:
                f.write('%s %s %s %s\n' % (c[0], c[1], c[2], c[3]))
        self.tree_sha = q.sha256_file(os.path.join(m, 'RDCUTR32.EXE'))
        self.note('medium: guest\\HLEG.CMD as RLEG.CMD, rdcu-nt RLEG.CMD as RLEGO.CMD; plan %s: %s; '
                  'RDCUTR32.EXE %s' % (self.a.plan, ' '.join(c[0] for c in self.cases), self.tree_sha))

    def qemu_args(self, tag):
        a = super().qemu_args(tag)
        a[a.index('-name') + 1] = 'hlpr-' + (self.a.name or self.a.guest)
        return a

    def leg(self):
        """run_rdcu.py's loop, for as many starts as the plan has cases
        and with the USB 3 ports present at every one: the install's start,
        case 0's, then one a case."""
        mode = self.p['watch']
        self.usb3 = True
        for k in range(1, len(self.cases) + 3):
            tag = 'b%d' % k
            self.serial = os.path.join(self.dir, 'serial-%s.log' % tag)
            proc = self.start(tag)
            t_start = time.time()
            w = screens.Watcher(self.qmp, self.layout, mode, self.shots, self.note)
            w.prefix = tag + '-'
            seen = 0
            booted = False
            t = time.time()
            last_look = 0
            ended_by = 'qemu exit'
            try:
                while proc.poll() is None:
                    lines = q.serial_lines(self.serial, 'R ')
                    for l in lines[seen:]:
                        if l.startswith('R BOOT') and not booted:
                            booted = True
                            self.boot_times[tag] = round(time.time() - t_start)
                        self.on_line(l, w)
                    seen = len(lines)
                    nt6_i440 = self.p['board'] == 'i440' and self.p['watch'] == 'nt6'
                    if not booted and nt6_i440 and time.time() - last_look > 8:
                        self.boot_menu()
                    if time.time() - last_look > 8:
                        if mode == 'xp' and not booted and time.time() - t > 90:
                            self.note('before the poller: ' + w.cancel_fnh(2))
                        else:
                            w.fnh = self.quiet_done or self.install_seen()
                            w.look()
                        last_look = time.time()
                    if not booted and time.time() - t > 1800:
                        self.shot('%s-noboot' % tag)
                        self.note('%s: no BOOT line in 1800 s' % tag)
                        ended_by = 'no boot'
                        break
                    if any(l.startswith('R POWEROFF') or l.startswith('R RESTART') for l in lines):
                        t_off = time.time()
                        self.wait_off(proc)
                        self.note('%s: off %d s after its last line' % (tag, time.time() - t_off))
                        ended_by = 'off'
                        break
                    if time.time() - t > 2 * 3600:
                        self.note('%s: 2 h deadline' % tag)
                        ended_by = 'deadline'
                        break
                    time.sleep(2)
            finally:
                if proc.poll() is None:
                    self.shot('%s-end' % tag)
                q.stop_qemu(proc, self.qmp)
            self.note('boot %s ended (%s, exit %s)' % (tag, ended_by, proc.returncode))
            if self.ended() or ended_by in ('no boot', 'deadline'):
                return self.ended()
        return False

    def finish(self):
        super().finish()
        with open(os.path.join(self.dir, 'result.json')) as f:
            rec = json.load(f)
        rec['plan'] = self.a.plan
        rec['cases'] = self.cases
        rec['tree_sha256'] = getattr(self, 'tree_sha', None)
        # Which start read which case: its "R CASE n name" line.
        starts = {}
        for tag in self.boots:
            for l in q.serial_lines(os.path.join(self.dir, 'serial-%s.log' % tag), 'R '):
                if l.startswith('R CASE '):
                    starts[l.split()[3]] = tag
        rec['case_starts'] = starts
        with open(os.path.join(self.dir, 'result.json'), 'w') as f:
            json.dump(rec, f, indent=1)


def check(a):
    items, text = hl_check.check_dir(a.dir)
    with open(os.path.join(a.dir, 'check.txt'), 'w') as f:
        f.write(text)
    with open(os.path.join(a.dir, 'check.json'), 'w') as f:
        json.dump({'items': items}, f, indent=1)
    print(text)
    return 0 if items and all(x['verdict'] == 'PASS' for x in items) else 1


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    o = sub.add_parser('one')
    o.add_argument('--guest', required=True, choices=['2000', 'xp', 'vista', '7'])
    for n in ('--base', '--package', '--tool', '--tree', '--work'):
        o.add_argument(n, required=True)
    o.add_argument('--plan', required=True, choices=sorted(hl_check.PLANS))
    o.add_argument('--name')
    o.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    o.add_argument('--port', type=int)
    c = sub.add_parser('check')
    c.add_argument('--dir', required=True)
    a = ap.parse_args()
    if a.cmd == 'check':
        return check(a)
    # run_rdcu.Reading's own arguments, at their defaults.
    a.elevate = None
    a.uninstall = 'remove'
    a.device = None
    r = Helper(a)
    r.prepare()
    ok = False
    try:
        r.setup_boot()
        ok = r.leg()
    except Exception as e:
        r.note('stopped: %s' % e)
    finally:
        r.finish()
    r.note('reading %s' % ('ended (END seen)' if ok else 'did not reach its end'))
    a.dir = r.dir
    rc = 1
    try:
        rc = check(a)
    except Exception as e:
        r.note('check not run: %s' % e)
    return 0 if ok and rc == 0 else 1


if __name__ == '__main__':
    sys.exit(main())
