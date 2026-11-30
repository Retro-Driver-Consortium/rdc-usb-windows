"""One reading of the installer's reading on one Windows 2000 to 10 guest
(README.md): RDCUINST.EXE /list run once from a package on the medium, on
an overlay of an installed image with the USB host controllers of the
detection readings, and what it prints and logs sent back on COM1. /list
reads and prints the plan and changes nothing.

  python inst_nt.py --guest <profile> --base <image> --package <folder>
                    --bin <folder> --work <folder> --port N [--name N]
                    [--bare-setup] [--qemu exe]

--package is make_pkg.py's folder. --bin is the folder
tests/guests/rdcu-nt's build-rdcudev.cmd built into (x86\\RDCUDEV.EXE,
which switches Windows 2000 off). The base image is only read. The boots,
the poller and the host's answers to the dialogs are
tests/guests/rdcu-nt/run_rdcu.py's, through tests/guests/detect's
detect_nt.py, imported, not copied: the medium and the leg are replaced.
"""

import argparse
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'rdcu-nt'))
sys.path.insert(0, os.path.join(HERE, '..', 'detect'))
import qemuguest as q     # noqa: E402
import run_rdcu           # noqa: E402
import detect_nt          # noqa: E402

GUEST = os.path.join(HERE, 'guest')
RDCU_GUEST = os.path.join(HERE, '..', 'rdcu-nt', 'guest')

# A Windows 10 x86 base installed on the i440FX machine with an IDE disk
# and autologon (its own README names the line it was confirmed with). The
# board is named q35 only so that run_rdcu's reading of xHCI98's boot menu
# is not made: this base shows none.
run_rdcu.PROFILES['10pc'] = dict(
    name='Windows 10 (i440FX base)', arch='x86', layout='qwerty', watch='nt6', board='q35',
    elevate='runbox',
    hw=['-machine', 'pc', '-accel', 'tcg,thread=multi', '-cpu', 'qemu64', '-smp', '2',
        '-m', '3072', '-rtc', 'base=localtime'], vga='VGA')


class Inst(detect_nt.Detect):
    def prepare(self):
        if os.path.exists(self.dir):
            raise SystemExit('%s exists already: a reading starts from a new folder' % self.dir)
        os.makedirs(self.shots)
        fmt = q.image_format(self.qimg, self.a.base)
        self.disk = os.path.join(self.dir, 'disk.qcow2')
        q.new_overlay(self.qimg, self.a.base, fmt, self.disk)
        self.note('overlay %s over %s (%s)' % (self.disk, self.a.base, fmt))
        m = os.path.join(self.dir, 'medium')
        os.makedirs(m)
        for f in ('RSETUP.CMD', 'RPOLL.CMD', 'RRUN.VBS', 'RSETNT.REG', 'RELEV.VBS'):
            shutil.copy(os.path.join(RDCU_GUEST, f), m)
        shutil.copy(os.path.join(GUEST, 'ILEG.CMD'), os.path.join(m, 'RLEG.CMD'))
        shutil.copy(os.path.join(self.a.bin, 'x86', 'RDCUDEV.EXE'), os.path.join(m, 'RDCUDEV.EXE'))
        # RSETUP.CMD adds PKG\rdcutest.cer to the certificate stores; no
        # driver is installed here and the package has no certificate, so
        # certutil reports the file missing.
        shutil.copytree(self.a.package, os.path.join(m, 'PKG'))
        self.medium = m
        self.pkg_hashes = {}
        for root, _, files in os.walk(m):
            for f in files:
                p = os.path.join(root, f)
                self.pkg_hashes[os.path.relpath(p, m).replace(os.sep, '/')] = q.sha256_file(p)
        self.note('medium %s (%s)' % (m, self.pkg_hashes))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--guest', required=True, choices=sorted(run_rdcu.PROFILES))
    ap.add_argument('--base', required=True, help='the installed system image, only read')
    ap.add_argument('--package', required=True, help="make_pkg.py's folder")
    ap.add_argument('--bin', required=True, help='x86\\RDCUDEV.EXE')
    ap.add_argument('--work', required=True, help='the working folder; <work>/<name> must not exist')
    ap.add_argument('--name')
    ap.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    ap.add_argument('--port', type=int, required=True, help='QMP port (VNC on the next one)')
    ap.add_argument('--elevate', choices=['start-alt-c', 'start-alt-y', 'winx', 'runas', 'vbs', 'runbox'])
    ap.add_argument('--bare-setup', action='store_true', help='no USB controller at the set-up start')
    a = ap.parse_args()
    a.tool = None
    r = Inst(a)
    r.set_now = list(detect_nt.ALL)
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
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
