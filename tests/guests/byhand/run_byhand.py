"""The reading of task 8.2 on one guest: rdcuxhci installed by hand from a
family folder of the package scripts/make-packages.ps1 makes, read, then
updated by hand from a copy of that folder with a higher DriverVer, and
read again after a restart. See README.md.

  python run_byhand.py --guest <profile> --base <image> --family <folder>
                       --tool <folder> --work <folder> [--version 0.1.0.1]
                       [--qemu <exe>] [--port N]

--family is one family folder of the package (nt-x86 for the 32-bit
profiles), taken whole as the folder the user points Device Manager at;
--tool is tests/guests/rdcu-nt/build-rdcudev.cmd's output folder. The
machine, the boots, the poller and the host's answers are those of
tests/guests/rdcu-nt/run_rdcu.py, whose Reading this subclasses; only the
medium, the guest's phases and the record differ. The base image is only
read: the guest runs on a qcow2 overlay in <work>/<name>.
"""

import argparse
import faulthandler
import json
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RDCU_NT = os.path.join(os.path.dirname(HERE), 'rdcu-nt')
sys.path.insert(0, HERE)
sys.path.insert(1, RDCU_NT)
import byhand                  # noqa: E402
import run_rdcu                # noqa: E402
import qemuguest as q          # noqa: E402

# The 32-bit profiles: the family folder nt-x86 holds no catalog, and a
# 64-bit one needs the package signed (task 8.6), which this rig does not do.
PROFILES = [k for k, v in sorted(run_rdcu.PROFILES.items()) if v['arch'] == 'x86']


class ByHand(run_rdcu.Reading):
    def prepare(self):
        # The medium of run_rdcu.Reading.prepare, made from a package
        # folder of the form its PKG step reads (<package>\x86\...): the
        # family folder stands in for it, and PKG2, the update folder, and
        # this rig's leg are then added.
        fam = os.path.abspath(self.a.family)
        stage = os.path.join(os.path.abspath(self.a.work), (self.a.name or self.a.guest) + '-stage')
        if os.path.exists(stage):
            raise SystemExit('%s exists already' % stage)
        os.makedirs(os.path.join(stage, 'x86'))
        for f in sorted(os.listdir(fam)):
            if os.path.isfile(os.path.join(fam, f)):
                shutil.copy(os.path.join(fam, f), os.path.join(stage, 'x86', f))
        # Reading.prepare copies the package's rdcutest.cer, which the
        # family folder has none of (nothing in nt-x86 is signed): an empty
        # stand-in is made for that copy and taken off the medium after it,
        # so that PKG holds the family folder's files alone. RSETUP.CMD's
        # certutil on Vista and later then fails on the missing file, which
        # it only notes on COM1.
        open(os.path.join(stage, 'rdcutest.cer'), 'wb').close()
        self.a.package = stage
        run_rdcu.Reading.prepare(self)
        shutil.rmtree(stage)
        os.remove(os.path.join(self.medium, 'PKG', 'rdcutest.cer'))
        self.pkg_hashes.pop('rdcutest.cer', None)
        upd = os.path.join(self.medium, 'PKG2')
        self.update = byhand.make_update(fam, upd, self.a.version)
        self.update['hashes'] = dict((f, q.sha256_file(os.path.join(upd, f))) for f in self.update['files'])
        shutil.copy(os.path.join(HERE, 'guest', 'BLEG.CMD'), os.path.join(self.medium, 'RLEG.CMD'))
        self.family = fam
        self.note('family folder %s (DriverVer %s); update folder PKG2 (DriverVer %s); leg BLEG.CMD as RLEG.CMD'
                  % (fam, self.update['old'], self.update['new']))

    def finish(self):
        run_rdcu.Reading.finish(self)
        p = os.path.join(self.dir, 'result.json')
        with open(p) as f:
            rec = json.load(f)
        rows = byhand.evaluate(rec['lines'], self.logs(), self.update['old'], self.update['new'])
        rec['family'] = self.family
        rec['update'] = self.update
        rec['checks'] = rows
        rec['verdict'] = byhand.verdict(rows)
        with open(p, 'w') as f:
            json.dump(rec, f, indent=1)
        for r in rows:
            self.note('check %-32s %-8s %s' % r)
        self.note('verdict %s' % rec['verdict'])
        return rec['verdict']


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--guest', required=True, choices=PROFILES)
    ap.add_argument('--base', required=True, help='the installed system image, only read')
    ap.add_argument('--family', required=True, help="a family folder of make-packages.ps1's output (nt-x86)")
    ap.add_argument('--tool', required=True, help="build-rdcudev.cmd's output folder")
    ap.add_argument('--work', required=True, help='the working folder; <work>/<name> must not exist')
    ap.add_argument('--name', help='the reading folder name (default: the profile)')
    ap.add_argument('--version', default='0.1.0.1', help="the update folder's DriverVer version")
    ap.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    ap.add_argument('--port', type=int, help='QMP port (VNC on the next one)')
    ap.add_argument('--elevate', choices=['start-alt-c', 'start-alt-y', 'winx', 'runas', 'vbs', 'runbox'],
                    help="the set-up start's way to an elevated prompt, in place of the profile's")
    a = ap.parse_args()
    a.package = None
    a.setup_only = False
    a.uninstall = 'remove'
    a.device = None
    r = ByHand(a)
    r.prepare()
    stacks = open(os.path.join(r.dir, 'stacks.txt'), 'w')
    faulthandler.dump_traceback_later(900, repeat=True, file=stacks)
    ok = False
    v = 'INCOMPLETE'
    try:
        r.setup_boot()
        ok = r.leg()
    except Exception as e:
        r.note('stopped: %s' % e)
    finally:
        v = r.finish()
    r.note('reading %s' % ('ended (END seen)' if ok else 'did not reach its end'))
    return 0 if ok and v == 'PASS' else 1


if __name__ == '__main__':
    sys.exit(main())
