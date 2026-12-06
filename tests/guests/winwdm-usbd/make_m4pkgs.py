r"""Assembles the two package folders of the hosted mode 4 readings (design record 0231,
roadmap task 25.3-R) from a build of scripts/build-wdm.ps1 and an rdc-winwdm host build.

  python make_m4pkgs.py --build <out\wdm\x86> --host <folder with WDMHOST.SYS and HOSTCTL.EXE>
        --msiobs <MSIOBS.EXE> --out <folder> --version <a.b.c.d> [--date MM/dd/yyyy]

<out>\m4pkg: strategy 0 readings (read.py m4-*): rdcuxhci.sys (release) and rdcuxhci_q.sys (qemu)
with the INF variants m0 (mode 0), m4 (mode 4), c4 / c6 / c14 (mode 4 with the legacy line
claimed for ISA IRQ 4 / 6 / 14: the conflict legs), the host files beside them.
<out>\s1pkg: strategy 1 readings (run_msi.py): common\ (rdcuxhci.sys of the qemu flavour,
rdcuhlpr.sys, MSIOBS.EXE, rdcuxhcw.inf) and new\ (the host).
The environment variable RDCUXHCW_INF names src\wdm\rdcuxhcw.inf of the tree (its DriverVer is filled with --date, else RDCU_DRIVERVER_DATE).
Nothing here is tracked; the INF variants only change the values named above.
"""
import argparse
import datetime
import hashlib
import os
import re
import shutil
import sys


def sha(path):
    return hashlib.sha256(open(path, 'rb').read()).hexdigest()


def setting(text, name, value, verbosity=None):
    pat = re.compile(r'(?im)^(HKR,,%s,)(?:0x000100[0-9a-f]{2},[^\r\n]*|[0-9]+,(?:[0-9a-f]{2},){3}[0-9a-f]{2})' % name)
    text, n = pat.subn(lambda m: m.group(1) + '0x00010003,%d' % value, text)
    if not n:
        raise SystemExit('INF has no %s' % name)
    return text


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for k in ('build', 'host', 'msiobs', 'out'):
        p.add_argument('--' + k, required=True)
    p.add_argument('--version', default=os.environ.get('RDCU_WINDOWS_VERSION'), required=not os.environ.get('RDCU_WINDOWS_VERSION'),
                   help='the release version written into the INF (a.b.c.d)')
    p.add_argument('--date', default=os.environ.get('RDCU_DRIVERVER_DATE'), required=not os.environ.get('RDCU_DRIVERVER_DATE'))
    a = p.parse_args()
    # Everything is checked before the first file is written.
    if not re.fullmatch(r'[0-9]+\.[0-9]+\.[0-9]+\.[0-9]+', a.version):
        raise SystemExit('--version must be a.b.c.d, got %r' % a.version)
    try:
        if not re.fullmatch(r'[0-9]{2}/[0-9]{2}/[0-9]{4}', a.date):
            raise ValueError
        datetime.datetime.strptime(a.date, '%m/%d/%Y')
    except ValueError:
        raise SystemExit('--date must be a real MM/dd/yyyy date, got %r' % a.date)
    src = os.environ.get('RDCUXHCW_INF')
    if not src:
        raise SystemExit('set RDCUXHCW_INF to the path of src wdm rdcuxhcw.inf')
    needed = [os.path.join(a.host, f) for f in ('HOSTCTL.EXE', 'WDMHOST.SYS')] + [a.msiobs, src]
    needed += [os.path.join(a.build, flavour, f) for flavour, f in (
        ('release', 'rdcuxhci.sys'), ('qemu', 'rdcuxhci.sys'), ('qemu', 'rdcuxhci.inf'), ('qemu', 'rdcuhlpr.sys'))]
    missing = []
    for f in needed:
        try:
            with open(f, 'rb') as fh:
                fh.read(1)
        except OSError:
            missing.append(f)
    if missing:
        raise SystemExit('missing or unreadable input file(s): ' + ', '.join(missing))
    template = open(src, encoding='ascii', newline='').read()
    for token in ('@DRIVERVER_DATE@', '@RDCU_WINDOWS_VERSION@'):
        if token not in template:
            raise SystemExit('%s has no %s' % (src, token))
    base = open(os.path.join(a.build, 'qemu', 'rdcuxhci.inf'), encoding='ascii', newline='').read()
    base = setting(setting(base, 'RdcUsbLogVerbosity', 4), 'RdcUsbLogDebugView', 1)
    variants = {'m0': (0, 0), 'm4': (4, 0), 'c4': (4, 4), 'c6': (4, 6), 'c14': (4, 14)}
    texts = {n: setting(setting(base, 'RdcUsbInterruptMode', m), 'RdcUsbMsiIsaIrq', q) for n, (m, q) in variants.items()}
    os.makedirs(a.out, exist_ok=True)
    m4 = os.path.join(a.out, 'm4pkg')
    s1 = os.path.join(a.out, 's1pkg')
    for d in (m4, os.path.join(s1, 'common'), os.path.join(s1, 'new')):
        os.makedirs(d, exist_ok=True)
    for f in ('HOSTCTL.EXE', 'WDMHOST.SYS'):
        shutil.copyfile(os.path.join(a.host, f), os.path.join(m4, f))
        shutil.copyfile(os.path.join(a.host, f), os.path.join(s1, 'new', f))
    shutil.copyfile(os.path.join(a.build, 'release', 'rdcuxhci.sys'), os.path.join(m4, 'rdcuxhci.sys'))
    shutil.copyfile(os.path.join(a.build, 'qemu', 'rdcuxhci.sys'), os.path.join(m4, 'rdcuxhci_q.sys'))
    for name, t in texts.items():
        open(os.path.join(m4, name + '.inf'), 'w', encoding='ascii', newline='').write(t)
    c = os.path.join(s1, 'common')
    shutil.copyfile(os.path.join(a.build, 'qemu', 'rdcuxhci.sys'), os.path.join(c, 'rdcuxhci.sys'))
    shutil.copyfile(os.path.join(a.build, 'qemu', 'rdcuhlpr.sys'), os.path.join(c, 'rdcuhlpr.sys'))
    shutil.copyfile(a.msiobs, os.path.join(c, 'MSIOBS.EXE'))
    t = template.replace('@DRIVERVER_DATE@', a.date).replace('@RDCU_WINDOWS_VERSION@', a.version)
    open(os.path.join(c, 'rdcuxhcw.inf'), 'w', encoding='ascii', newline='').write(t)
    for root, _, files in os.walk(a.out):
        for f in sorted(files):
            print('SHA256 %s %s' % (sha(os.path.join(root, f)), os.path.relpath(os.path.join(root, f), a.out)))


if __name__ == '__main__':
    sys.exit(main())
