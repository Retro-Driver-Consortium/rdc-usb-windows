"""The Secure Boot refusal (README.md), roadmap task 11.11: on Windows 10
started by UEFI firmware with Secure Boot on, the installer's run with the
USB drivers is refused before any change.

  python run_secboot.py --guest 1064pc --base <image> --package <folder>
         --e0cm <exe> --work <folder> --port N --ovmf-code <edk2-x86_64-
         secure-code.fd> --ovmf-vars <vars.fd made by mkvars.py>
         [--qemu <exe>]

The rig is the matrix rig's (tests/guests/matrix, imported, not edited):
the machine of the profile, the set-up start that puts the poller on the
disk, the boots, the poller and the record. The installed system is a BIOS
install, so the reading has two parts on one disk overlay:

  start 1 (the base's own machine, BIOS): guest/SBLEG.CMD converts the
          system disk from MBR to GPT with the system's own mbr2gpt and
          copies Windows Boot Manager to the removable-media path of the
          system partition;
  start 2 (UEFI): the same overlay on a q35 machine with the secure OVMF
          code, a copy of the vars file, and the disk and medium on a
          PIIX3 IDE controller (the base's own IDE driver), so that
          only the firmware, the chipset and the controller's place
          change; the guest reads whether it
          started by UEFI, whether Windows reads Secure Boot as on, and
          the installer's run with the USB drivers: its exit code, its
          words, and whether the driver store, the driver file or the
          installer's list changed.
"""

import argparse
import json
import os
import re
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'matrix'))
sys.path.insert(0, os.path.join(HERE, '..'))
import qemuguest as q     # noqa: E402
import run_e0             # noqa: E402
import run_matrix as rm   # noqa: E402

GUEST = os.path.join(HERE, 'guest')

ROWS = [
    ('convert-validate', 'exit', 'mbr2gpt-validate', '0'),
    ('convert', 'exit', 'mbr2gpt-convert', '0'),
    ('esp-fallback-loader', 'check', 'esp-fallback', None),
    ('started-by-uefi', 'check', 'uefi-boot', None),
    ('secure-boot-on', 'check', 'secureboot-on', None),
    ('installer-list-exit-0', 'exit', 'list-before', '0'),
    ('installer-not-32-bit-on-x64', 'check', 'not-wow64', None),
    ('install-refused-exit-1', 'exit', 'install', '1'),
    ('refusal-says-secure-boot', 'check', 'refusal-text', None),
    ('refusal-says-nothing-changed', 'check', 'refusal-nothing', None),
    ('driver-store-unchanged', 'check', 'no-driver-added', None),
    ('driver-file-absent', 'check', 'no-driver-file', None),
]


def evaluate(lines):
    """The rows from the guest's COM1 lines: PASS or FAIL, NOT READ where
    the guest said nothing; 'end' for E0 END. The install's exit 1 passes
    only with the Secure Boot words beside it: any other exit, or an exit 1
    with other words (the 32-bit RDCUINST.EXE refusing under WOW64 also
    ends with 1, which the first smoke's rig would have read as a PASS),
    fails. The verdict is PASS when every row passed, FAIL when any failed,
    else INCOMPLETE."""
    checks, exits = {}, {}
    for l in lines:
        m = re.match(r'E0 CHECK (\S+) (PASS|FAIL)\b', l)
        if m:
            checks[m.group(1)] = m.group(2)
        m = re.match(r'E0 EXIT (\S+) (-?\d+)', l)
        if m:
            exits[m.group(1)] = m.group(2)
    rows = []
    for name, kind, key, want in ROWS:
        if kind == 'check':
            rows.append((name, checks.get(key, 'NOT READ')))
        elif key not in exits:
            rows.append((name, 'NOT READ'))
        else:
            ok = exits[key] == want
            if ok and key == 'install' and checks.get('refusal-text') != 'PASS':
                rows.append((name, 'FAIL (exit 1, not the Secure Boot refusal)'))
            else:
                rows.append((name, 'PASS' if ok else 'FAIL (exit %s)' % exits[key]))
    rows.append(('end', 'PASS' if any(l.startswith('E0 END') and not l.startswith('E0 END already')
                                      for l in lines) else 'NOT READ'))
    vals = [v for _, v in rows]
    verdict = 'FAIL' if any(v.startswith('FAIL') for v in vals) else (
        'PASS' if all(v == 'PASS' for v in vals) else 'INCOMPLETE')
    return rows, verdict


def check_x64_package(folder):
    """Stops before any guest starts when the package has no 64-bit half:
    on 10 x64 the guest runs RDCUIN64.EXE, which installs from nt-x64
    (make_pkg.py --signed). Without it the run could not reach the Secure
    Boot check, and the 32-bit RDCUINST.EXE refuses there with exit 1 for
    another reason."""
    need = ('tools/rdcuinst/RDCUIN64.EXE', 'nt-x64/rdcuxhci.inf', 'nt-x64/rdcuxhci.sys')
    gone = [n for n in need if not os.path.isfile(os.path.join(folder, *n.split('/')))]
    if gone:
        raise SystemExit('%s has no %s: make it with tests/guests/installer/make_pkg.py --signed'
                         % (folder, ', '.join(gone)))


def uefi_args(args, code, vars_copy):
    """The base's QEMU arguments moved to a q35 machine with secure OVMF:
    the machine replaced, the IDE disk and medium moved to a PIIX3 IDE
    controller, the firmware's two flash units added, the BIOS boot order
    dropped, and every accelerator but TCG (WHPX has no system management
    mode, which the secure firmware needs: the second smoke's UEFI start
    stopped at QEMU's "System Management Mode not supported by this
    hypervisor"). Raises ValueError when the arguments are not run_e0's
    or name no TCG."""
    a = []
    i = 0
    while i < len(args):
        if args[i] == '-accel' and i + 1 < len(args) and not args[i + 1].startswith('tcg'):
            i += 2
            continue
        a.append(args[i])
        i += 1
    if not any(a[k] == '-accel' and a[k + 1].startswith('tcg') for k in range(len(a) - 1)):
        raise ValueError('no TCG accelerator in the arguments')
    i = a.index('-machine')
    a[i + 1] = 'q35,smm=on'
    out = []
    n = 0
    for x in a:
        if x == 'ide-hd,drive=hd0,bus=ide.0,unit=0':
            x = 'ide-hd,drive=hd0,bus=pide.0,unit=0'
            n += 1
        elif x == 'ide-hd,drive=md0,bus=ide.0,unit=1':
            x = 'ide-hd,drive=md0,bus=pide.0,unit=1'
            n += 1
        out.append(x)
    if n != 2:
        raise ValueError('the IDE disk and medium were not both found')
    j = out.index('-boot')
    del out[j:j + 2]
    # QEMU resolves bus=pide.0 as it reads each -device, so the controller
    # must come before the first disk on it: appended after them (as it was),
    # QEMU stops with "Bus 'pide.0' not found". q35's own AHCI buses are
    # ide.0 to ide.5, one unit each; the base was installed on a PIIX IDE
    # controller, so the guest keeps a PIIX3 controller beside them.
    k = out.index('ide-hd,drive=hd0,bus=pide.0,unit=0') - 1
    out[k:k] = ['-device', 'piix3-ide,id=pide,addr=1e.0']
    return out + ['-global', 'driver=cfi.pflash01,property=secure,value=on',
                  '-global', 'ICH9-LPC.disable_s3=1',
                  '-drive', 'if=pflash,format=raw,unit=0,readonly=on,file=' + code,
                  '-drive', 'if=pflash,format=raw,unit=1,file=' + vars_copy]


class TcgForced(object):
    """qemuguest's accelerator variable set to tcg inside the block, as it
    was after it."""
    def __enter__(self):
        self.saved = os.environ.get(q.ACCEL_VAR)
        os.environ[q.ACCEL_VAR] = 'tcg'
        return self

    def __exit__(self, *exc):
        if self.saved is None:
            os.environ.pop(q.ACCEL_VAR, None)
        else:
            os.environ[q.ACCEL_VAR] = self.saved
        return False


class SecBoot(rm.Matrix):
    def __init__(self, a):
        super().__init__(a)
        self.uefi = False

    def have(self):
        return set()

    def prepare(self):
        a = self.a
        a.legs = None
        a.legs_only = False
        a.rdcudev = None
        a.flavour = 'release'
        super().prepare()
        m = os.path.join(self.dir, 'medium')
        shutil.copy(os.path.join(GUEST, 'SBLEG.CMD'), os.path.join(m, 'E0LEG.CMD'))
        self.vars_copy = os.path.join(self.dir, 'vars.fd')
        shutil.copy(a.ovmf_vars, self.vars_copy)
        self.note('OVMF: code %s, vars copied to %s' % (os.path.basename(a.ovmf_code), self.vars_copy))

    def qemu_args(self, tag):
        a = super().qemu_args(tag)
        if self.uefi:
            a = uefi_args(a, os.path.abspath(self.a.ovmf_code), self.vars_copy)
        return a

    def start(self, tag):
        self.uefi = any(l.startswith('E0 EXIT mbr2gpt-convert 0') for l in self.all_lines())
        self.note('this start is %s' % ('UEFI with Secure Boot, on the q35 machine' if self.uefi
                                         else 'BIOS, the base\'s own machine'))
        if not self.uefi:
            return super().start(tag)
        # start_qemu gives this profile WHPX by default
        # (qemuguest.ACCEL_VETTED); the UEFI start is forced to TCG.
        with TcgForced():
            return super().start(tag)

    def leg(self):
        # Two starts of the reading and one spare.
        orig = run_e0.screens.Watcher
        rm.Watch.dirs = None
        rm.Watch.menu = None
        run_e0.screens.Watcher = rm.Watch
        self.max_boots = 3
        try:
            return run_e0.Reading.leg(self)
        finally:
            run_e0.screens.Watcher = orig

    def finish(self):
        super().finish()
        p = os.path.join(self.dir, 'result.json')
        with open(p) as f:
            rec = json.load(f)
        rows, verdict = evaluate(rec.get('lines', []))
        rec.update({'rows': rows, 'verdict': verdict})
        with open(p, 'w') as f:
            json.dump(rec, f, indent=1)
        with open(os.path.join(self.dir, 'summary.txt'), 'w') as f:
            for n, v in rows:
                f.write('%-30s %s\n' % (n, v))
            f.write('verdict %s\n' % verdict)
        self.note('verdict %s' % verdict)
        self.verdict = verdict


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--guest', required=True, choices=('1064pc',))
    ap.add_argument('--base', required=True)
    ap.add_argument('--package', required=True)
    ap.add_argument('--e0cm', required=True)
    ap.add_argument('--work', required=True)
    ap.add_argument('--port', type=int, required=True)
    ap.add_argument('--ovmf-code', required=True, help="QEMU's edk2-x86_64-secure-code.fd")
    ap.add_argument('--ovmf-vars', required=True, help="the vars file mkvars.py made (copied, never written)")
    ap.add_argument('--cdrom')
    ap.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    ap.add_argument('--layout', choices=('qwerty', 'dvorak'))
    a = ap.parse_args()
    rm.check_package(a.package)
    check_x64_package(a.package)
    for f in (a.ovmf_code, a.ovmf_vars):
        if not os.path.isfile(f):
            raise SystemExit('%s is not a file' % f)
    r = SecBoot(a)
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
    return 0 if ok and getattr(r, 'verdict', '') == 'PASS' else 1


if __name__ == '__main__':
    sys.exit(main())
