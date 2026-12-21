"""What this driver set imports set against what rdc-winwdm gives (task 25.1).

    python -I scripts/gap/winwdm.py --winwdm <rdc-winwdm clone>
        --class <rdc-usb-function-drivers clone> --out <csv file>

Reads rdc-winwdm's source as text and runs nothing of it: the name tables
its two loaders resolve imports from (src/host for WDMHOST.SYS on NT 3.1 to
4.0, src/kernel for WINWDM.386 on Windows 95), and the order in which
WDMHOST.SYS's WhResolveImport (src/host/hexport.c) and WINWDM.386's
WkLoaderLookup (src/kernel/vxd_loader.c) consult them, as this script's
tables below copy it.  Reads this repository's import lists
(scripts/imports/*.allow), the calls the WDM shim supplied
(src/ntwdm/calls.tsv, where a tree still holds it), the kernels' exports already in docs/gap-analysis
(usbnt-exports.csv for NT 3.1 to 4.0 SP1, wdm9x.csv for Windows 98 first
edition and Windows 95's NTKERN, framework-exports-systems.csv for 98 first
edition's class framework files, wdm98se.csv for every name 98 SE gives),
and rdc-usb-function-drivers' import lists (scripts/imports/*.imports).

On NT a module other than ntoskrnl.exe, hal.dll, portcls.sys, ks.sys and
usbd.sys is also loaded from a file of its name beside the importing image
or in the System32 Drivers folder (src/host/hload.c, loadDependency); the rows assume
no such file is supplied.

Writes one row per module!name needed: module, name, needed by, then one
column per system with what answers the import there: WDMHOST.SYS or
WINWDM.386 (rdc-winwdm), the kernel's own ntoskrnl.exe or hal.dll, the
98 first edition file that registers it, or "missing".  Prints a count per
image and system.

A table this script cannot find in rdc-winwdm's source, or one it finds
with no names, stops it: a failed read is never taken as an absence.
"""

import argparse
import csv
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
GAP = os.path.join(REPO, 'docs', 'gap-analysis')

# rdc-winwdm's tables: (file under src, array name).
HOST_TABLES = {
    'WhKernelOverride': 'host/hkernel.c',
    'WhExactInterlocked': 'host/hkernel.c',
    'WhNt3Formats': 'host/hwdm.c',
    'WhNt31Override': 'host/hwdm.c',
    'halBusData': 'host/hexport.c',
    'WhKernelFallback': 'host/hkernel.c',
    'WhKernelFallback2': 'host/hkernel.c',
    'WhKernelFallback3': 'host/hkernel2.c',
    'WhKernelFallback4': 'host/hkernel3.c',
    'WhKernelFallback5': 'host/hwdm.c',
    'WhHalFallback': 'host/hkernel.c',
    'WhPortClsExports': 'host/pcadapter.c',
    'WhKsExports': 'host/hksusb.c',
    'WhUsbdExports': 'host/hksusb.c',
    'WkSvcExports': 'kernel/wdmsvc.c',
    'WkRtlExports': 'kernel/wdmrtl.c',
}
VXD_TABLES = {
    'WkSchedExports': 'kernel/vxd_sched.c',
    'WkObjectExports': 'kernel/vxd_obj.c',
    'WkIoExports': 'kernel/vxd_hio.c',
    'WkMemoryExports': 'kernel/vxd_mem.c',
    'WkPciExports': 'kernel/vxd_pci.c',
    'WkDmaExports': 'kernel/vxd_dma.c',
    'WkRegistryExports': 'kernel/vxd_reg.c',
    'WkInterruptExports': 'kernel/vxd_irq.c',
    'WkPnpExports': 'kernel/vxd_pnp.c',
    'WkWdmExports': 'kernel/vxd_wdm.c',
    'WkFileExports': 'kernel/vxd_file.c',
    'WkSyncExports': 'kernel/vxd_sync.c',
    'WkSvcExports': 'kernel/wdmsvc.c',
    'WkRtlExports': 'kernel/wdmrtl.c',
    'WkSehExports': 'kernel/vxd_sehx.c',
    'kernelExports': 'kernel/vxd_loader.c',
}

# The systems of task 25.1, in its order, with the NT version WDMHOST.SYS
# computes (src/host/hload.c) and the column of usbnt-exports.csv.
NT = [('NT 3.1', 0x0310, 'kernel NT 3.1'), ('NT 3.5', 0x0350, 'kernel NT 3.5'),
      ('NT 3.51', 0x0351, 'kernel NT 3.51'), ('NT 4.0 SP1', 0x0400, 'kernel NT 4.0 SP1')]
W95 = ['95 RTM', '95 OSR2', '95 + USB supplement']
SYSTEMS = W95 + [n for n, _, _ in NT] + ['98 FE']

# This repository's WDM images that rdc-winwdm is to load (task 25.1, item 5;
# rdcuusbd.sys by question 498, item 10; the test driver of task 25.4, item 4).
OWN = ['rdcuxhci.sys-x86', 'rdcuehci.sys-x86', 'rdcucm.sys-x86',
       'rdcuusbd.sys-x86', 'rdcuwtst.sys-x86']
CLASS = ['rdcupad', 'rdcuuac1', 'hidclass', 'rdcuclwk', 'rdcumsc', 'rdcuser']

ENTRY = re.compile(r'\{\s*"([^"]+)"|(?<![A-Za-z0-9_])E\(\s*"([^"]+)"'
                   r'|(?<![A-Za-z0-9_])[EX]\(\s*([A-Za-z_][A-Za-z0-9_]*)\s*\)')


def table(root, rel, name):
    path = os.path.join(root, 'src', rel)
    with open(path, encoding='latin-1') as f:
        lines = f.read().splitlines()
    head = re.compile(r'(?<![A-Za-z0-9_])' + name + r'\s*\[\]\s*=')
    for i, line in enumerate(lines):
        if head.search(line) and not line.lstrip().startswith('extern'):
            break
    else:
        sys.exit('%s: table %s not found' % (rel, name))
    names = []
    for line in lines[i + 1:]:
        s = line.strip()
        if s.startswith('#'):
            sys.exit('%s: table %s has a preprocessor line: %s' % (rel, name, s))
        for m in ENTRY.finditer(line):
            names.append(m.group(1) or m.group(2) or m.group(3))
        if re.search(r'\{\s*(NULL|0)\s*,', line) or s.startswith('};'):
            break
    if not names:
        sys.exit('%s: table %s read with no names' % (rel, name))
    return set(names)


def allow_rows(path):
    rows = set()
    with open(path, encoding='ascii') as f:
        for line in f:
            s = line.split('#', 1)[0].strip()
            if s:
                mod, _, name = s.split()[0].partition('!')
                rows.add((mod.lower(), name))
    if not rows:
        sys.exit('%s: no rows' % path)
    return rows


def read_csv(name):
    with open(os.path.join(GAP, name), encoding='ascii', newline='') as f:
        return list(csv.DictReader(f))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--winwdm', required=True)
    ap.add_argument('--class', dest='cls', required=True)
    ap.add_argument('--out', required=True)
    a = ap.parse_args()

    host = {t: table(a.winwdm, f, t) for t, f in HOST_TABLES.items()}
    vxd = {t: table(a.winwdm, f, t) for t, f in VXD_TABLES.items()}
    vxd_lower = {n.lower() for s in vxd.values() for n in s}

    kern = {}   # (module, name) -> set of NT columns where exported
    for r in read_csv('usbnt-exports.csv'):
        kern[(r['module'], r['name'])] = {c for _, _, c in NT if r[c] == 'yes'}
    w9x = {(r['module'], r['name']): r for r in read_csv('wdm9x.csv')}
    fe_frame = {(r['file'], r['name']) for r in read_csv('framework-exports-systems.csv')
                if r['system'] == '98 FE'}
    w98se = {(r['module'], r['name']) for r in read_csv('wdm98se.csv')}

    def nt_kernel(module, name, col):
        return col in kern.get((module, name), set())

    def on_nt(module, name, ver, col):
        """WhResolveImport's order (src/host/hexport.c)."""
        def h(t):
            return name in host[t]
        if module == 'ntoskrnl.exe':
            if h('WhKernelOverride'):
                return 'WDMHOST.SYS'
            if ver < 0x0400 and h('WhExactInterlocked'):
                return 'WDMHOST.SYS'
            if ver < 0x0400 and h('WhNt3Formats'):
                return 'WDMHOST.SYS' if h('WkRtlExports') else 'missing'
            if ver < 0x0350 and h('WhNt31Override'):
                return 'WDMHOST.SYS'
            if h('halBusData'):
                return 'WDMHOST.SYS'
            if nt_kernel('ntoskrnl.exe', name, col):
                return 'ntoskrnl.exe'
            if nt_kernel('hal.dll', name, col):
                return 'hal.dll'
            for t in ('WhKernelFallback', 'WhKernelFallback2', 'WhKernelFallback3',
                      'WhKernelFallback4', 'WhKernelFallback5', 'WkSvcExports',
                      'WkRtlExports', 'WhHalFallback'):
                if h(t):
                    return 'WDMHOST.SYS'
            return 'missing'
        if module == 'hal.dll':
            if h('halBusData'):
                return 'WDMHOST.SYS'
            if nt_kernel('hal.dll', name, col):
                return 'hal.dll'
            if nt_kernel('ntoskrnl.exe', name, col):
                return 'ntoskrnl.exe'
            for t in ('WhHalFallback', 'WhKernelOverride', 'WhKernelFallback',
                      'WhKernelFallback4', 'WkRtlExports'):
                if h(t):
                    return 'WDMHOST.SYS'
            return 'missing'
        own = {'portcls.sys': 'WhPortClsExports', 'ks.sys': 'WhKsExports',
               'usbd.sys': 'WhUsbdExports'}.get(module)
        if own:
            return 'WDMHOST.SYS' if h(own) else 'missing'
        # Any other module: an image the host has loaded (WhFindModule), else
        # a file of that name beside the importing image or in
        # System32\Drivers (src/host/hload.c, loadDependency). This script
        # assumes no such file is supplied: a stand-in someone copies there
        # would answer, and is not counted.
        return 'missing'

    def on_vxd(module, name):
        """WkLoaderLookup (src/kernel/vxd_loader.c): ntoskrnl.exe and hal.dll alone."""
        if module not in ('ntoskrnl.exe', 'hal.dll'):
            return 'missing'
        # same() compares names without regard to case.
        return 'WINWDM.386' if name.lower() in vxd_lower else 'missing'

    def on_fe(module, name):
        r = w9x.get((module, name))
        if r and r['98 FE'] != 'missing':
            return r['98 FE']
        if (module, name) in fe_frame:
            return module
        return 'missing'

    need = {}

    def add(rows, who):
        for k in rows:
            need.setdefault(k, set()).add(who)

    for img in OWN:
        add(allow_rows(os.path.join(REPO, 'scripts', 'imports', img + '.allow')),
            img.split('-')[0])
    for img in CLASS:
        add(allow_rows(os.path.join(a.cls, 'scripts', 'imports', img + '.imports')),
            img + '.sys')
    # The retired shim's calls (src/ntwdm/calls.tsv, removed with the shim):
    # read only where a tree still holds the file, as the study's tree did.
    shim = set()
    calls = os.path.join(REPO, 'src', 'ntwdm', 'calls.tsv')
    if os.path.exists(calls):
        with open(calls, encoding='ascii') as f:
            for line in f:
                if line.strip() and not line.startswith('#'):
                    p = line.rstrip('\r\n').split('\t')
                    shim.add((p[0].lower(), p[1]))
    add(shim, 'shim')
    add(w98se, '98 SE')

    order = ['rdcuxhci.sys', 'rdcuehci.sys', 'rdcucm.sys', 'rdcuusbd.sys',
             'rdcuwtst.sys', 'rdcupad.sys', 'rdcuuac1.sys', 'hidclass.sys', 'rdcuclwk.sys',
             'rdcumsc.sys', 'rdcuser.sys', 'shim', '98 SE']
    out = []
    for (mod, name) in sorted(need):
        row = {'module': mod, 'name': name,
               'needed by': '; '.join(w for w in order if w in need[(mod, name)])}
        for s in W95:
            row[s] = on_vxd(mod, name)
        for s, ver, col in NT:
            row[s] = on_nt(mod, name, ver, col)
        row['98 FE'] = on_fe(mod, name)
        out.append(row)
    with open(a.out, 'w', encoding='ascii', newline='') as f:
        w = csv.DictWriter(f, ['module', 'name', 'needed by'] + SYSTEMS,
                           lineterminator='\r\n')
        w.writeheader()
        w.writerows(out)

    print('tables: WDMHOST.SYS %d names in %d tables; WINWDM.386 %d names in %d tables'
          % (len(set().union(*host.values())), len(host),
             len(set().union(*vxd.values())), len(vxd)))
    print('%-14s %6s ' % ('image', 'names') + ' '.join('%-11s' % s[:11] for s in SYSTEMS))
    for who in order:
        rows = [r for r in out if who in need[(r['module'], r['name'])]]
        miss = ['%-11d' % sum(1 for r in rows if r[s] == 'missing') for s in SYSTEMS]
        print('%-14s %6d ' % (who, len(rows)) + ' '.join(miss))
    print('(the columns count the names missing)')


if __name__ == '__main__':
    main()
