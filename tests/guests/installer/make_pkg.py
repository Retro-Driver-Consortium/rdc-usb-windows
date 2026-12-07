"""The package a reading of the installer runs from, laid out as the
installer's package check expects it (src/installer/rdcu_inst_eng.c,
check_package): the programs in tools\\rdcuinst, the Tree in
tools\\rdcutree, and one folder for each Windows family with the driver's
INF and images of one build.

  python make_pkg.py --out <tree>\\out --to <folder> [--flavour release]
                     [--signed <folder>] [--class <checkout>]
                     [--inst-dir <proof-installer-folder>] [--uas]

  tools\\rdcuinst\\   RDCUINST.EXE, RDCUWIZ.EXE, RDCUSCR.EXE (x86),
                     RDCUIN64.EXE, RDCUWZ64.EXE, RDCUSC64.EXE,
                     and the upgrade's finishing programs RDCUFIN.EXE and
                     RDCUFN64.EXE (design record 0056, section 2.5), and
                     RDCUDI.EXE (Win16) and README.TXT; all required
  SETUP.EXE and INSTALL.BAT at the root start the installer
  tools\\rdcutree\\   RDCUTR32.EXE, RDCUTR64.EXE, as far as the build has them
  nt-x86\\           rdcuxhci.inf, rdcuxhci.sys, rdcuhlpr.sys
  98-me\\            the same rdcuxhci.inf and rdcuxhci.sys
                     Basic files in the family folders and offered INFs in
                     USBDRV\\<kind>\\<family>, from the
                     checkout of rdc-usb-function-drivers (--class, else
                     RDCU_FUNCTION_DIR, else beside this repository), which
                     the installer's package check requires
  USBDRV\\test\\uac1\\98-me\\  the test set's uac1, from the build's out\\class\\uac1
                     (scripts\\build-class.ps1)
  nt-x64\\           with --signed only: rdcuxhci.inf, rdcuxhci.sys and
                     rdcuxhci.cat from that folder's amd64\\, which
                     tests\\guests\\rdcu-nt\\make-package.ps1 made of the same
                     build and flavour and signed with a throwaway
                     certificate; its rdcutest.cer at the package's root

  when the installer build carries the UAS part (INST_CARRIES_UAS, task
  11.30), from out\\basic\\uas:
  98-me\\   rdcuas.inf, rdcuas.sys (x86), rdcuasio.inf, rdcuasio.pdr
  nt-x86\\  rdcuas.inf, rdcuas.sys (x86)
  nt-x64\\  with --signed: rdcuas.inf, rdcuas.sys, rdcuas.cat (amd64)

  with --cm, the connection manager's parts as scripts\\make-packages.ps1
  lays them out (design record 0017, section 7.2), from the same build:
  98-me\\cm\\        rdcucm.inf, rdcucm.sys, RDCUPFW.VXD (out\\vxd\\x86\\, its
                     test build out\\vxd\\x86\\qemu\\)
  nt-x86\\cm\\       rdcucm.inf, rdcucm.sys, rdcucmf.inx (the build's
                     rdcucmf.inf), rdcuhlpr.sys, RDCUPFW.SYS
  tools\\rdcumark\\  RDCUMARK.EXE
                     The installer requires XHCIPFW's file and the mark
                     service with the connection manager and refuses them
                     without it (design record 0002, section 9.4), so
                     nt-x64\\ gets no cm\\ (its two catalogs are made by
                     scripts\\sign-test.ps1, not here) and tools\\rdcumark\\
                     no RDCUMK64.EXE.

  with --tbnet (which needs --cm), Thunderbolt networking's parts as
  scripts\\make-packages.ps1 lays them out (design record 0032, section
  7.2), from the same build's out\\wdm\\x86\\<flavour>\\net\\:
  98-me\\cm\\tbnet\\  rdcunet.inf, rdcunet.sys
  nt-x86\\cm\\tbnet\\ rdcunet.inf, rdcunet.sys, rdcunet6.sys

With --inst-dir the installer programs come from that folder's arch
subfolders, and the EHCI INF and image from out\\ehci\\x86\\<flavour>
are added to both x86 families. The four storage front-end files in
out\\class\\msc are required and added to 98-me, as scripts\\build-class.ps1
made them from --class at src\\wdm\\class.commit. Require RDCUMSBT.TXT
when the pin's tree contains scripts/msboot-receipt.ps1. Verify its
revision, descriptor claims and hashes, and carry it with SHA256.TXT.
Such a package is a proof package (README.md, "The EHCI box").

The flavour is release unless told: the installer takes a driver image
only when its build marker says RELEASE. UAS files follow INST_CARRIES_UAS
in this tree's installer source (design record 0002, section 9.1).
--uas asserts that the installer build carries the UAS part. Build the
installer from this source, including when supplying the programs through
--inst-dir. The connection manager is carried with --cm.
The class and test-set INFs take the x86 bus INF's DriverVer date.
PACKAGE.TXT lists each staged file's SHA-256. Python 3, standard library only.
"""

import argparse
from datetime import datetime
import hashlib
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys


DRIVERVER_TOKEN = b'@DRIVERVER_DATE@'
DATE_FIELD = rb'[0-9]{2}/[0-9]{2}/[0-9]{4}'
DATED_LINE = re.compile(rb'^([ \t]*DriverVer[ \t]*=[ \t]*)(' + DATE_FIELD + rb')([ \t]*,)', re.I | re.M)
DRIVERVER_LINE = re.compile(rb'^[ \t]*DriverVer[ \t]*=[ \t]*([^,;\r\n]*?)[ \t]*(?:[,;]|\r?$)', re.I | re.M)


def check_driverver(data, rel):
    # Staged INF/INX rules from Test-DriverVerDates in scripts/driverver.ps1.
    if DRIVERVER_TOKEN in data:
        raise SystemExit('DriverVer: %s still carries @DRIVERVER_DATE@' % rel)
    fields = DRIVERVER_LINE.findall(data)
    if not fields:
        return None
    if len(fields) != 1:
        raise SystemExit('DriverVer: %s has %d DriverVer lines, expected one' % (rel, len(fields)))
    field = fields[0]
    try:
        if not re.fullmatch(DATE_FIELD, field):
            raise ValueError
        datetime.strptime(field.decode('ascii'), '%m/%d/%Y')
    except ValueError:
        raise SystemExit('DriverVer: %s date %r is not a date written MM/dd/yyyy' %
                         (rel, field.decode('ascii', errors='replace'))) from None
    return field


def storage_receipt_pin(pin_path, class_dir):
    try:
        lines = [line.strip() for line in pin_path.read_text(encoding='ascii').splitlines()
                 if line.strip() and not line.lstrip().startswith('#')]
        if len(lines) != 1 or not re.fullmatch(r'[0-9a-f]{40}', lines[0]):
            raise ValueError('expected one 40-digit commit')
        pin = lines[0]
        tree = subprocess.run(['git', '-C', class_dir, 'ls-tree', '--name-only', pin,
                               '--', 'scripts/msboot-receipt.ps1'],
                              check=True, capture_output=True, text=True)
    except subprocess.CalledProcessError as exc:
        raise SystemExit('Cannot read class pin %s in %s: %s' %
                         (pin, class_dir, exc.stderr.strip())) from None
    except (OSError, ValueError) as exc:
        raise SystemExit('%s: %s' % (pin_path, exc)) from None
    return pin if tree.stdout.strip() else None


def storage_claims(image, role):
    magic = b'RDCU9XFD'
    at = image.find(magic)
    if at < 0 or len(image) - at < 28 or image.find(magic, at + 1) >= 0:
        raise ValueError('expected one complete storage boot descriptor')
    size, version, actual_role, bridge, handoff = struct.unpack_from('<5I', image, at + len(magic))
    if (size, version, actual_role) != (28, 1, role) or bridge > 1 or handoff > 1:
        raise ValueError('invalid storage boot descriptor')
    return bridge, handoff


def check_storage_receipt(path, artifacts, pin):
    try:
        blobs = [artifact.read_bytes() for artifact in artifacts]
        bridge, handoff = storage_claims(blobs[0], 1)
        if (bridge, handoff) != storage_claims(blobs[1], 2):
            raise ValueError('SYS and PDR boot descriptor claims disagree')
        rows = ['RDCU9XFD 1', 'FD ' + pin, 'BRIDGE %d' % bridge, 'HANDOFF %d' % handoff]
        rows.extend('%s %s' % (p.name.upper(), hashlib.sha256(data).hexdigest())
                    for p, data in zip(artifacts, blobs))
        receipt = path.read_bytes()
        if receipt != ('\r\n'.join(rows) + '\r\n').encode('ascii'):
            raise ValueError('receipt differs from the staged storage artifacts or class pin')
        return dict(zip([*artifacts, path], [*blobs, receipt]))
    except (OSError, ValueError) as exc:
        raise SystemExit('%s: %s' % (path, exc)) from None


def render_full_text(path, sections, prefix=b''):
    text = path.read_bytes()
    for section in sections:
        mark = rb'^' + re.escape(prefix + b'@SCOPE:' + section + b':')
        pattern = mark + rb'full@\r\n(.*?)' + mark + rb'98-up@\r\n(.*?)' + mark + rb'end@\r\n'
        regions = list(re.finditer(pattern, text, re.M | re.S))
        if len(regions) != 1 or len(re.findall(mark, text, re.M)) != 3:
            raise SystemExit('%s: expected one complete scope section %r' % (path, section))
        region = regions[0]
        if not region[1].strip() or not region[2].strip():
            raise SystemExit('%s: empty variant in scope section %r' % (path, section))
        text = text[:region.start()] + region[1] + text[region.end():]
    if b'@SCOPE:' in text:
        raise SystemExit('%s: unexpected scope marker' % path)
    return text


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--out', required=True, help="a build's out folder")
    ap.add_argument('--to', required=True, help='the package folder, which must not exist')
    ap.add_argument('--flavour', default='release', choices=['release', 'qemu'])
    ap.add_argument('--release-scope', choices=('full', '98-up', 'noboot'), default='full')
    ap.add_argument('--inst-dir', help='installer programs in x86, win16 and amd64 subfolders; proof packages only')
    ap.add_argument('--signed', help="make-package.ps1's folder, for nt-x64; use -UasDir when this installer carries UAS")
    ap.add_argument('--cm', action='store_true',
                    help="the connection manager's parts in 98-me and nt-x86, and tools\\rdcumark")
    ap.add_argument('--uas', action='store_true',
                    help='assert that the installer build carries the UAS part')
    ap.add_argument('--tbnet', action='store_true',
                    help="with --cm: Thunderbolt networking's cm\\tbnet\\ in 98-me and nt-x86")
    here = os.path.dirname(os.path.abspath(__file__))
    ap.add_argument('--class', dest='cls', help="rdc-usb-function-drivers' checkout",
                    default=os.environ.get('RDCU_FUNCTION_DIR'))
    a = ap.parse_args()
    if not a.cls:
        a.cls = os.environ.get('RDCU_CLASS_DIR')
        if a.cls:
            sys.stderr.write('WARNING: RDCU_CLASS_DIR is deprecated and is read for one more release; set RDCU_FUNCTION_DIR instead\n')
        else:
            a.cls = os.path.join(here, '..', '..', '..', '..', 'rdc-usb-function-drivers')
    if a.tbnet and not a.cm:
        ap.error('--tbnet goes with --cm: cm\\tbnet\\ is inside the connection manager\'s folder')
    source = Path(here).parents[2] / 'src' / 'installer'
    parts = source / 'rdcu_inst_parts.c'
    try:
        defines = [line for line in parts.read_text(encoding='ascii').splitlines()
                   if re.match(r'^\s*#\s*define\s+INST_CARRIES_UAS\b', line)]
    except (OSError, ValueError) as exc:
        ap.error('%s: %s' % (parts, exc))
    match = (re.fullmatch(r'\s*#\s*define\s+INST_CARRIES_UAS\s+([01])\s*', defines[0])
             if len(defines) == 1 else None)
    if match is None:
        ap.error('%s: expected one INST_CARRIES_UAS definition set to 0 or 1' % parts)
    carries_uas = match[1] == '1'
    if a.uas and not carries_uas:
        ap.error('--uas requires an installer build that carries the UAS part (INST_CARRIES_UAS=1)')
    if os.path.exists(a.to):
        raise SystemExit('%s exists already' % a.to)
    wdm = os.path.join(a.out, 'wdm', 'x86', a.flavour)
    plan = [
        (os.path.join(wdm, 'rdcuxhci.inf'), 'nt-x86/rdcuxhci.inf', True),
        (os.path.join(wdm, 'rdcuxhci.sys'), 'nt-x86/rdcuxhci.sys', True),
        (os.path.join(wdm, 'rdcuhlpr.sys'), 'nt-x86/rdcuhlpr.sys', True),
        (os.path.join(wdm, 'rdcuxhci.inf'), '98-me/rdcuxhci.inf', True),
        (os.path.join(wdm, 'rdcuxhci.sys'), '98-me/rdcuxhci.sys', True),
    ]
    if a.cm:
        cm = os.path.join(wdm, 'cm')
        vxd = os.path.join(a.out, 'vxd', 'x86', 'qemu') if a.flavour == 'qemu' else os.path.join(a.out, 'vxd', 'x86')
        plan += [
            (os.path.join(cm, 'rdcucm.inf'), '98-me/cm/rdcucm.inf', True),
            (os.path.join(cm, 'rdcucm.sys'), '98-me/cm/rdcucm.sys', True),
            (os.path.join(vxd, 'RDCUPFW.VXD'), '98-me/cm/RDCUPFW.VXD', True),
            (os.path.join(cm, 'rdcucm.inf'), 'nt-x86/cm/rdcucm.inf', True),
            (os.path.join(cm, 'rdcucm.sys'), 'nt-x86/cm/rdcucm.sys', True),
            (os.path.join(cm, 'rdcucmf.inf'), 'nt-x86/cm/rdcucmf.inx', True),
            (os.path.join(wdm, 'rdcuhlpr.sys'), 'nt-x86/cm/rdcuhlpr.sys', True),
            (os.path.join(wdm, 'pfw', 'rdcupfw.sys'), 'nt-x86/cm/RDCUPFW.SYS', True),
            (os.path.join(a.out, 'wdm', 'mark', 'x86', 'RDCUMARK.EXE'), 'tools/rdcumark/RDCUMARK.EXE', True),
        ]
    if a.tbnet:
        net = os.path.join(wdm, 'net')
        for fam, names in (('98-me', ('rdcunet.inf', 'rdcunet.sys')),
                           ('nt-x86', ('rdcunet.inf', 'rdcunet.sys', 'rdcunet6.sys'))):
            for n in names:
                plan.append((os.path.join(net, n), fam + '/cm/tbnet/' + n, True))
    scoped = a.release_scope != 'full'
    inst = a.inst_dir or os.path.join(a.out, 'installer-' + a.release_scope if scoped else 'installer')
    staged = Path(a.out) / 'pkg' / a.flavour
    launcher_text = staged / 'INSTALL.BAT' if scoped else source / 'INSTALL.BAT'
    readme = staged / 'tools/rdcuinst/README.TXT' if scoped else source / 'README.TXT'
    installer_text = {} if scoped else {
        launcher_text: render_full_text(launcher_text, (b'console', b'boot-systems'), b'rem '),
        readme: render_full_text(readme, (b'legacy', b'helper')),
    }
    receipt_files = {}
    if a.inst_dir:
        # The acting 98 SE base has no stock USB storage front end.
        msc = Path(a.out) / 'class' / 'msc'
        artifacts = [msc / name for name in ('rdcumsc.sys', 'rdcumsio.pdr', 'rdcumsc.inf', 'rdcumsio.inf')]
        plan.extend((p, '98-me/' + p.name, True) for p in artifacts)
        receipt = msc / 'RDCUMSBT.TXT'
        receipt_pin = storage_receipt_pin(source.parent / 'wdm/class.commit', a.cls)
        if receipt_pin is not None:
            receipt_files = check_storage_receipt(receipt, artifacts, receipt_pin)
            plan.append((receipt, '98-me/' + receipt.name, True))
        for fam in ('98-me', 'nt-x86'):
            for n in ('rdcuehci.inf', 'rdcuehci.sys'):
                plan.append((os.path.join(a.out, 'ehci', 'x86', a.flavour, n), fam + '/' + n, True))
    if carries_uas:
        # The UAS set is in the family folders, beside rdcuxhci.inf (design
        # record 0072, section 2.2).
        uas = Path(a.out) / 'basic' / 'uas'
        for fam in ('98-me', 'nt-x86'):
            plan += [(uas / 'rdcuas.sys', fam + '/rdcuas.sys', True),
                     (uas / 'rdcuas.inf', fam + '/rdcuas.inf', True)]
        for n in ('rdcuasio.pdr', 'rdcuasio.inf'):
            plan.append((uas / n, '98-me/' + n, True))
    plan += [(os.path.join(inst, 'x86', 'SETUP.EXE'), 'SETUP.EXE', True),
             (launcher_text, 'INSTALL.BAT', True),
             (readme, 'tools/rdcuinst/README.TXT', True)]
    for arch, names in (('x86', ('RDCUINST.EXE', 'RDCUWIZ.EXE', 'RDCUSCR.EXE', 'RDCUFIN.EXE')),
                        ('win16', ('RDCUDI.EXE',)),
                        ('amd64', ('RDCUIN64.EXE', 'RDCUWZ64.EXE', 'RDCUSC64.EXE', 'RDCUFN64.EXE'))):
        for n in names:
            plan.append((os.path.join(inst, arch, n), 'tools/rdcuinst/' + n, not (a.inst_dir and arch == 'amd64')))
    for arch, n in (('x86', 'RDCUTR32.EXE'), ('amd64', 'RDCUTR64.EXE')):
        plan.append((os.path.join(a.out, 'tree', arch, n), 'tools/rdcutree/' + n, False))
    if a.signed:
        for n in ('rdcuxhci.inf', 'rdcuxhci.sys', 'rdcuxhci.cat'):
            plan.append((os.path.join(a.signed, 'amd64', n), 'nt-x64/' + n, True))
        if carries_uas:
            for n in ('rdcuas.inf', 'rdcuas.sys', 'rdcuas.cat'):
                plan.append((os.path.join(a.signed, 'amd64', n), 'nt-x64/' + n, True))
        plan.append((os.path.join(a.signed, 'rdcutest.cer'), 'rdcutest.cer', True))
    kinds = {'rdcuflp9.inf': 'floppy', 'rdcuflpm.inf': 'floppy',
             'rdcuprnm.inf': 'printer',
             'rdcuptpm.inf': 'ptp', 'rdcucdc.inf': 'cdc',
             'rdcurnds.inf': 'network'}
    stamp = {}
    nt = ('rdcuflpn.inf', 'rdcucdc.inf', 'rdcurnds.inf')
    for fam, names in (('98-me', ('rdcuflp9.inf', 'rdcuflpm.inf', 'rdcuprnm.inf', 'rdcuptpm.inf')), ('nt-x86', nt),
                       ('nt-x64', nt if a.signed else ())):
        for n in names:
            rel = f'USBDRV/{kinds[n]}/{fam}/{n}' if n in kinds else f'{fam}/{n}'
            stamp[rel] = os.path.join(a.cls, 'src', 'class', 'inf', n)
    # The manufacturer set's INF, in nt-x86 alone (question 1827).
    stamp['USBDRV/cdc/nt-x86/rdcucdcm.inf'] = os.path.join(a.cls, 'src', 'manufacturer', 'inf', 'rdcucdcm.inf')
    stamp['USBDRV/test/uac1/98-me/rdcuuac1.inf'] = os.path.join(a.out, 'class', 'uac1', 'rdcuuac1.inf')
    plan.extend((src, rel, True) for rel, src in stamp.items())
    for n in ('rdcuuac1.sys', 'README.TXT'):
        plan.append((os.path.join(a.out, 'class', 'uac1', n), 'USBDRV/test/uac1/98-me/' + n, True))

    # As in make-packages.ps1, use the date from this flavour's x86 bus
    # build. The build already applied RDCU_DRIVERVER_DATE or the local build date.
    pkg_date = None
    first_date = first_inf = None
    prepared = []
    for src, rel, needed in plan:
        data = installer_text.get(src, receipt_files.get(src))
        if data is None and not os.path.exists(src):
            if needed:
                raise SystemExit('not found: %s' % src)
            continue
        if rel.lower().endswith(('.inf', '.inx')):
            if data is None:
                data = Path(src).read_bytes()
            if rel == 'nt-x86/rdcuxhci.inf':
                match = DATED_LINE.search(data)
                if match:
                    pkg_date = match[2]
            if rel in stamp and pkg_date is not None:
                if DRIVERVER_TOKEN in data:
                    data = data.replace(DRIVERVER_TOKEN, pkg_date)
                else:
                    data = DATED_LINE.sub(lambda match: match[1] + pkg_date + match[3], data)
            field = check_driverver(data, rel)
            if field is not None:
                if first_date is None:
                    first_date, first_inf = field, rel
                elif field != first_date:
                    raise SystemExit('DriverVer: the INFs carry different dates: %s (%s), %s (%s)' %
                                     (first_inf, first_date.decode('ascii'), rel, field.decode('ascii')))
        prepared.append((src, rel, data))

    lines = []
    for src, rel, data in prepared:
        dst = os.path.join(a.to, *rel.split('/'))
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        if data is None:
            shutil.copyfile(src, dst)
        else:
            Path(dst).write_bytes(data)
        with open(dst, 'rb') as f:
            lines.append('%s  %s' % (hashlib.sha256(f.read()).hexdigest(), rel))
    with open(os.path.join(a.to, 'PACKAGE.TXT'), 'w', newline='\r\n') as f:
        f.write('\n'.join(lines) + '\n')
    if receipt_files:
        with open(os.path.join(a.to, 'SHA256.TXT'), 'w', newline='\r\n', encoding='ascii') as f:
            f.write('\n'.join(lines) + '\n')
    print('\n'.join(lines))
    return 0


if __name__ == '__main__':
    sys.exit(main())
