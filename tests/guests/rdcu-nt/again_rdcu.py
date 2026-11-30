"""One more start of a guest after a reading of run_rdcu.py has ended: the
reading's disk taken as the read-only base of a new overlay, the guest
scripts of this folder put on a copy of the reading's medium, one start,
in which RLEG.CMD (told so by AGAIN.TXT on the medium) reads the state and the
system's state once more (its phase "again"), then switches off. For
telling what a start with QEMU's USB 3 ports present, or absent, does to
the state the reading left (README.md).

  python again_rdcu.py --reading <reading folder> --name <name> [--usb3 4|0]
                       [--qemu <exe>] [--port N]

Writes <reading folder>/../<name>/ as run_rdcu.py writes a reading's
folder; the reading's own folder is only read.
"""

import argparse
import os
import shutil
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import qemuguest as q          # noqa: E402
import run_rdcu                # noqa: E402


class Again(run_rdcu.Reading):
    def prepare(self):
        if os.path.exists(self.dir):
            raise SystemExit('%s exists already' % self.dir)
        os.makedirs(self.shots)
        src = os.path.abspath(self.a.reading)
        self.disk = os.path.join(self.dir, 'disk.qcow2')
        q.new_overlay(self.qimg, os.path.join(src, 'disk.qcow2'), 'qcow2', self.disk)
        self.medium = os.path.join(self.dir, 'medium')
        shutil.copytree(os.path.join(src, 'medium'), self.medium)
        for f in os.listdir(run_rdcu.GUEST_DIR):
            if f.upper().endswith(('.CMD', '.VBS', '.REG')):
                shutil.copy(os.path.join(run_rdcu.GUEST_DIR, f), self.medium)
        # RLEG.CMD goes to its phase "again" whatever its markers say.
        with open(os.path.join(self.medium, 'AGAIN.TXT'), 'w') as f:
            f.write('again' + chr(10))
        self.stick = os.path.join(src, 'stick.qcow2')
        self.pkg_hashes = {}
        self.note('again: overlay %s over the disk of %s; medium copied, guest scripts refreshed; '
                  'qemu-xhci p3=%d' % (self.disk, src, self.a.usb3))

    def phase_seen(self, n):
        # leg() starts each boot with USB 3 ports unless phase 2 was seen.
        if n == 2:
            return self.a.usb3 == 0
        return run_rdcu.Reading.phase_seen(self, n)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--reading', required=True, help="the ended reading's folder")
    ap.add_argument('--name', required=True)
    ap.add_argument('--usb3', type=int, choices=[0, 4], default=4, help="qemu-xhci's USB 3 ports, p3")
    ap.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    ap.add_argument('--port', type=int, required=True)
    a = ap.parse_args()
    r0 = os.path.abspath(a.reading)
    import json
    with open(os.path.join(r0, 'result.json')) as f:
        rec = json.load(f)
    # The fields run_rdcu.Reading reads from its arguments.
    a.guest = rec['guest']
    a.base = os.path.join(r0, 'disk.qcow2')
    a.package = rec['package']
    a.tool = None
    a.work = os.path.dirname(r0)
    a.elevate = None
    a.uninstall = rec.get('uninstall_mode', 'remove')
    r = Again(a)
    r.prepare()
    ok = False
    try:
        ok = r.leg()
    except Exception as e:
        r.note('stopped: %s' % e)
    finally:
        r.finish()
    r.note('again %s' % ('ended (END seen)' if ok else 'did not reach its end'))
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
