"""The OVMF variable store the Secure Boot reading starts from (README.md):
the firmware's own empty store with Secure Boot on and the keys Windows
needs enrolled (the Microsoft KEK, the Microsoft Windows and UEFI db
certificates, a Red Hat platform key), made with the virt-firmware Python
package, which the user fetches (nothing of it is tracked).

  python mkvars.py --virt-firmware <folder holding the package> \
         --template <QEMU's share folder>/edk2-i386-vars.fd --out <vars.fd>
"""

import argparse
import os
import subprocess
import sys


def command(python, template, out):
    """The virt-firmware command line: the empty store read, Red Hat's
    platform key, the Microsoft KEK and db certificates (the package's own
    default set) enrolled, Secure Boot enabled, the store written."""
    return [python, '-I', '-m', 'virt.firmware.vars', '-i', template, '-o', out, '--enroll-redhat', '--sb']


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--virt-firmware', required=True, help='a folder with the virt-firmware package installed in it')
    ap.add_argument('--template', required=True)
    ap.add_argument('--out', required=True)
    a = ap.parse_args()
    if os.path.exists(a.out):
        raise SystemExit('%s exists' % a.out)
    env = dict(os.environ, PYTHONPATH=a.virt_firmware)
    # -I would drop PYTHONPATH: the folder goes in front through -c.
    cmd = [sys.executable, '-c',
           'import sys; sys.path.insert(0, %r); sys.argv[0] = "vars"; sys.argv[1:] = %r; '
           'import runpy; runpy.run_module("virt.firmware.vars", run_name="__main__")' %
           (a.virt_firmware, command('x', a.template, a.out)[4:])]
    r = subprocess.run(cmd, env=env)
    if r.returncode or not os.path.exists(a.out):
        raise SystemExit('virt-firmware failed (%s)' % r.returncode)
    print('%s: %d bytes' % (a.out, os.path.getsize(a.out)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
