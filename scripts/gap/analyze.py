"""Build the gap analysis tables from the extracted files.

    python -I scripts/gap/analyze.py --extracted <dir of extract.py>
        --xhci98 <xHCI98 3.6.0.0 snapshot files> --out docs/gap-analysis

Writes calls.csv, calls.md, wdm98se.csv, wdm9x.csv, usbd.csv,
frameworks.csv, ndis-samples.csv and the generated parts of README.md
(between the "generated" marker lines) in --out.  A system extract.py
could not read is "not read", with the reason extract.py recorded.
Nothing read is run.
"""

import argparse
import csv
import hashlib
import io
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import le  # noqa: E402
import media  # noqa: E402
import pe  # noqa: E402
import vxdexp  # noqa: E402

NT_IDS = ['nt31', 'nt35', 'nt351', 'nt40', 'w2k', 'w2ksp4', 'xpsp3']
NINE_X_IDS = ['w95rtm', 'w95', 'w95supp', 'w95osr25', 'w98fe', 'w98se',
              'wme']
OLDER = ['nt31', 'nt35', 'nt351', 'nt40', 'w95rtm', 'w95', 'w95supp',
         'w95osr25', 'w98fe']
# The pairs of Windows 9x systems whose tables are set against each other.
PAIRS = [('w98fe', 'w98se'), ('w95supp', 'w98fe'), ('w95supp', 'w98se'),
         ('w95', 'w95supp'), ('w95rtm', 'w95'), ('w95', 'w95osr25')]
# The modules a WDM driver imports from on Windows 9x, in the comparisons.
NINE_X_MODULES = ['ntoskrnl.exe', 'hal.dll', 'ndis.sys', 'usbd.sys',
                  'ntpnp.sys', 'scsiport.sys', 'pci.dll', 'tcpip.sys']
# The class framework and USB files whose presence is compared (F3, F5).
FRAMEWORK_FILES = [
    'ntkern.vxd', 'usbd.sys', 'usbhub.sys', 'uhcd.sys', 'openhci.sys',
    'usbccgp.sys', 'usbstor.sys', 'usbstor.inf', 'usbntmap.sys',
    'usbmphlp.pdr', 'hidclass.sys', 'hidparse.sys', 'hidusb.sys',
    'ks.sys', 'portcls.sys', 'stream.sys', 'usbcamd.sys', 'usbaudio.sys',
    'wdmaud.sys', 'sysaudio.sys', 'ccport.sys', 'usbprint.sys',
    'usbscan.sys', 'usbser.sys', 'usb.inf', 'ndis.vxd', 'ndis.sys',
    'ntmap.sys', 'scsiport.pdr', 'pci.vxd',
]
LABEL = dict(media.COLUMNS)


def sha256(path):
    with open(path, 'rb') as f:
        return hashlib.sha256(f.read()).hexdigest()


def write_text(path, text):
    """Write ASCII text with CRLF line ends."""
    text.encode('ascii')
    with open(path, 'w', newline='\r\n', encoding='ascii') as f:
        f.write(text)


class System:
    """What one system gives a WDM driver: module -> {name: provider}."""

    def __init__(self, sid, root):
        self.id = sid
        self.root = root
        self.read = os.path.isdir(root)
        self.mods = {}
        self.sources = []        # (file, version, size, sha256, note)
        self.notes = []
        self.image = None
        self.other_hals = {}     # HAL file -> set of names (NT only)
        self.mp = None           # NTKRNLMP names (NT only)
        self.reason = None
        if not self.read:
            rf = root + '.not-read.txt'
            if os.path.exists(rf):
                with open(rf) as f:
                    self.reason = f.read().strip()
            return
        with open(os.path.join(root, 'image.txt')) as f:
            self.image = f.read().strip().split('\t')
        if sid in NT_IDS:
            self._read_nt()
        else:
            self._read_9x()

    def _add_pe(self, module, path, note=''):
        p = pe.Pe(path)
        _, ex = p.exports()
        names = self.mods.setdefault(module, {})
        for ordinal, name, fwd in ex:
            if name:
                names[name] = os.path.basename(path) + (
                    ' (forwarded to %s)' % fwd if fwd else '')
        self.sources.append((os.path.basename(path), p.version(),
                             os.path.getsize(path), sha256(path), note))
        return set(n for _, n, _ in ex if n)

    def _read_nt(self):
        files = os.listdir(self.root)
        self._add_pe('ntoskrnl.exe', os.path.join(self.root, 'NTOSKRNL.EXE'),
                     'kernel, uniprocessor')
        self._add_pe('hal.dll', os.path.join(self.root, 'HAL.DLL'),
                     'HAL, standard PC')
        mp = os.path.join(self.root, 'NTKRNLMP.EXE')
        if os.path.exists(mp):
            p = pe.Pe(mp)
            self.mp = set(n for _, n, _ in p.exports()[1] if n)
            self.sources.append(('NTKRNLMP.EXE', p.version(),
                                 os.path.getsize(mp), sha256(mp),
                                 'kernel, multiprocessor'))
        for n in sorted(files):
            if n.startswith('HAL') and n.endswith('.DLL') and n != 'HAL.DLL':
                path = os.path.join(self.root, n)
                p = pe.Pe(path)
                self.other_hals[n] = set(x for _, x, _ in p.exports()[1] if x)
                self.sources.append((n, p.version(), os.path.getsize(path),
                                     sha256(path), 'HAL, other'))
        for n, mod in (('NDIS.SYS', 'ndis.sys'), ('SCSIPORT.SYS', 'scsiport.sys'),
                       ('USBD.SYS', 'usbd.sys')):
            path = os.path.join(self.root, n)
            if os.path.exists(path):
                self._add_pe(mod, path, 'export driver')

    def _read_9x(self):
        fdir = os.path.join(self.root, 'files')
        self.fdir = fdir
        self.scanned = 0
        self.problems = []
        self.skipped = []
        self.supp = []
        self.setup_notes = []
        over = set()
        op = os.path.join(self.root, 'overrides.txt')
        if os.path.exists(op):
            with open(op) as f:
                over = set(l.strip() for l in f if l.strip())
        self.overrides = over
        sp = os.path.join(self.root, 'supplement.txt')
        if os.path.exists(sp):
            with open(sp) as f:
                for l in f:
                    if l.strip():
                        n, size, h = l.strip().split('\t')
                        ip = os.path.join(self.root, 'inner', n)
                        self.supp.append((n, pe.file_version_any(ip),
                                          int(size), h))
        stp = os.path.join(self.root, 'setup.txt')
        if os.path.exists(stp):
            with open(stp) as f:
                self.setup_notes = [l.strip() for l in f
                                    if l.startswith('not a cabinet')]
        for n in sorted(os.listdir(fdir)):
            path = os.path.join(fdir, n)
            try:
                mods = le.modules(path)
            except le.LeError as e:
                self.notes.append('%s: %s' % (n, e))
                continue
            for mname, h in mods:
                if mname and (mname.lower() + '.vxd') in over and \
                        n not in over:
                    # The supplement's own file of that name stands in for
                    # the module inside the base's container.
                    self.skipped.append('%s(%s)' % (n, mname))
                    continue
                self.scanned += 1
                with open(path, 'rb') as f:
                    raw = f.read()
                if vxdexp.PATTERN not in raw and vxdexp.PATTERN_JMP not in raw:
                    continue
                tables, problems = vxdexp.export_tables(path, h)
                label = n + ('(%s)' % mname if mname else '')
                for pr in problems:
                    self.problems.append('%s: %s' % (label, pr))
                if not tables:
                    continue
                self.sources.append((label, pe.file_version_any(path),
                                     os.path.getsize(path), sha256(path),
                                     'registers: ' + ', '.join(
                                         '%s %d' % (t[2], len(t[3]))
                                         for t in tables)))
                for t in tables:
                    d = self.mods.setdefault(t[2].lower(), {})
                    for name in t[3]:
                        d.setdefault(name, label)
        usbd = os.path.join(fdir, 'usbd.sys')
        if os.path.exists(usbd):
            self._add_pe('usbd.sys', usbd, 'export driver (PE)')
        for n in ('ndis.vxd',):
            path = os.path.join(fdir, n)
            if os.path.exists(path) and not any(s[0] == n for s in self.sources):
                self.sources.append((n, pe.file_version_any(path),
                                     os.path.getsize(path), sha256(path),
                                     'registers no PE export table'))
        if self.scanned == 0:
            raise SystemExit('%s: no LE module found in its files: a read '
                             'that found nothing is not taken as an '
                             'absence' % self.id)
        with open(os.path.join(self.root, 'cab-listing.txt')) as f:
            self.cab_files = set(l.strip().split('\t')[-1].lower()
                                 for l in f if l.strip())
        self.cab_files |= set(n.lower() for n, _, _, _ in self.supp)
        with open(os.path.join(self.root, 'image-listing.txt')) as f:
            self.image_usb = sorted(
                l.strip() for l in f
                if 'usb' in l.lower().replace('\\', '/').split('/')[-1]
                or 'ntkern' in l.lower())

    def has(self, module, name):
        return name in self.mods.get(module, {})

    def status(self, module, name):
        if not self.read:
            return 'not read'
        if self.has(module, name):
            return 'present'
        for m in self.mods:
            if m != module and name in self.mods[m] and \
                    m in ('ntoskrnl.exe', 'hal.dll'):
                return 'missing (in %s)' % m
        return 'missing'


def xhci98_imports(root):
    rel = os.path.join(root, media.XHCI98_RELEASE)
    out = []
    for path, role, on98 in media.XHCI98_BINARIES:
        full = os.path.join(rel, path)
        p = pe.Pe(full)
        out.append({'path': path, 'role': role, 'on98': on98,
                    'version': p.version(), 'size': os.path.getsize(full),
                    'sha256': sha256(full),
                    'imports': [(m.lower(), n) for m, n in p.imports()]})
    same = []
    for path in media.XHCI98_98ME_SAME:
        a = sha256(os.path.join(rel, path))
        b = sha256(os.path.join(rel, path.replace('98-me/', 'nt-x86/')))
        same.append((path, a == b))
    return out, same


def read_allow(path):
    allow, deny = set(), set()
    sect = None
    with open(path) as f:
        for line in f:
            line = line.split('#', 1)[0].strip()
            if not line:
                continue
            if line.startswith('['):
                sect = line
                continue
            parts = line.split()
            pair = parts[0]
            if '!' not in pair:
                continue
            m, n = pair.split('!', 1)
            key = (m.lower(), n)
            if sect == '[imports]':
                flav = parts[1] if len(parts) > 1 else 'all'
                if flav in ('all', 'release'):
                    allow.add(key)
            elif sect == '[deny]':
                deny.add(key)
    return allow, deny


ALLOW_FILE = {
    'nt-x86/xhci98.sys': 'xhci98-imports.allow',
    'nt-x86/xhciuas.sys': 'xhciuas-imports.allow',
    'nt-x86/cm/xhcicm.sys': 'xhcicm-imports.allow',
    'nt-x86/cm/tbnet/xhcinet.sys': 'xhcinet-imports.allow',
    'nt-x86/cm/tbnet/xhcinet6.sys': 'xhcinet6-imports.allow',
    'nt-x86/xhcihlpr.sys': 'xhcihlpr-imports.allow',
    'nt-x86/cm/XHCIPFW.SYS': 'xhcipfw-imports.allow',
}

SHORT = {
    'nt-x86/xhci98.sys': 'xhci98', 'nt-x86/xhciuas.sys': 'xhciuas',
    'nt-x86/cm/xhcicm.sys': 'xhcicm', 'nt-x86/cm/tbnet/xhcinet.sys': 'xhcinet',
    'nt-x86/cm/tbnet/xhcinet6.sys': 'xhcinet6',
    'nt-x86/xhcihlpr.sys': 'xhcihlpr', 'nt-x86/cm/XHCIPFW.SYS': 'xhcipfw',
}


def cell(s):
    return {'present': 'yes', 'missing': '**no**', 'not read': 'not read'}.get(
        s, '**no** (%s)' % s[len('missing (in '):-1] if s.startswith('missing (in')
        else s)


def replace_generated(path, key, body):
    with open(path, encoding='ascii') as f:
        text = f.read()
    begin = '<!-- generated: %s -->' % key
    end = '<!-- end generated: %s -->' % key
    i = text.index(begin) + len(begin)
    j = text.index(end)
    text = text[:i] + '\n' + body + text[j:]
    write_text(path, text)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--extracted', required=True)
    ap.add_argument('--xhci98', required=True)
    ap.add_argument('--out', required=True)
    a = ap.parse_args()

    systems = {}
    for sid, _ in media.COLUMNS:
        systems[sid] = System(sid, os.path.join(a.extracted, sid))

    bins, same = xhci98_imports(a.xhci98)

    # --- The xHCI98 import set -------------------------------------------
    calls = {}
    for b in bins:
        for key in b['imports']:
            calls.setdefault(key, set()).add(SHORT[b['path']])
    on98 = set(SHORT[b['path']] for b in bins if b['on98'])

    # --- Validation: every 98-loading import resolves on 98 SE -----------
    s98 = systems['w98se']
    unresolved = []
    unresolved_me = []
    unresolved_fe = []
    for (m, n), users in sorted(calls.items()):
        if users & on98 and m in ('ntoskrnl.exe', 'hal.dll', 'ndis.sys',
                                  'usbd.sys', 'scsiport.sys'):
            if not s98.has(m, n):
                unresolved.append('%s!%s' % (m, n))
            if systems['wme'].read and not systems['wme'].has(m, n):
                unresolved_me.append('%s!%s' % (m, n))
            if systems['w98fe'].read and not systems['w98fe'].has(m, n):
                unresolved_fe.append('%s!%s' % (m, n))

    # --- Allowlist cross-check -------------------------------------------
    gate = []
    for b in bins:
        af = os.path.join(a.xhci98, 'scripts', 'import-gate',
                          ALLOW_FILE[b['path']])
        allow, deny = read_allow(af)
        imp = set(b['imports'])
        gate.append((SHORT[b['path']], ALLOW_FILE[b['path']], len(imp),
                     len(allow), sorted(imp - allow), sorted(imp & deny),
                     len(allow - imp)))

    cols = [sid for sid, _ in media.COLUMNS]

    # --- calls.csv ---------------------------------------------------------
    buf = io.StringIO()
    w = csv.writer(buf, lineterminator='\n')
    w.writerow(['module', 'name', 'imported_by', 'loads_on_98'] +
               [LABEL[c] for c in cols])
    rows = []
    for (m, n) in sorted(calls, key=lambda k: (k[0], k[1].lower())):
        users = calls[(m, n)]
        st = [systems[c].status(m, n) for c in cols]
        rows.append((m, n, users, st))
        w.writerow([m, n, ' '.join(sorted(users)),
                    'yes' if users & on98 else 'no'] + st)
    write_text(os.path.join(a.out, 'calls.csv'), buf.getvalue())

    # --- wdm98se.csv: every name 98 SE gives WDM drivers -------------------
    buf = io.StringIO()
    w = csv.writer(buf, lineterminator='\n')
    wide_cols = ['nt31', 'nt35', 'nt351', 'nt40', 'w95rtm', 'w95',
                 'w95supp', 'w95osr25', 'w98fe', 'wme', 'w2k', 'w2ksp4',
                 'xpsp3']
    w.writerow(['module', 'name', '98 SE provider'] +
               [LABEL[c] for c in wide_cols])
    wide = []
    for m in ('ntoskrnl.exe', 'hal.dll'):
        for n in sorted(s98.mods.get(m, {}), key=str.lower):
            st = [systems[c].status(m, n) for c in wide_cols]
            wide.append((m, n, st))
            w.writerow([m, n, s98.mods[m][n]] + st)
    write_text(os.path.join(a.out, 'wdm98se.csv'), buf.getvalue())

    # --- usbd.csv ----------------------------------------------------------
    usbd_cols = list(cols)
    allusbd = set()
    for c in usbd_cols:
        allusbd |= set(systems[c].mods.get('usbd.sys', {}))
    buf = io.StringIO()
    w = csv.writer(buf, lineterminator='\n')
    w.writerow(['name'] + [LABEL[c] for c in usbd_cols])
    for n in sorted(allusbd, key=str.lower):
        w.writerow([n] + [systems[c].status('usbd.sys', n) for c in usbd_cols])
    write_text(os.path.join(a.out, 'usbd.csv'), buf.getvalue())

    # --- wdm9x.csv: every name any Windows 9x system registers ------------
    nx = [c for c in NINE_X_IDS if systems[c].read]
    buf = io.StringIO()
    w = csv.writer(buf, lineterminator='\n')
    w.writerow(['module', 'name'] + [LABEL[c] for c in NINE_X_IDS])
    for m in NINE_X_MODULES:
        names = set()
        for c in nx:
            names |= set(systems[c].mods.get(m, {}))
        for n in sorted(names, key=str.lower):
            w.writerow([m, n] + [
                (systems[c].mods[m][n] if systems[c].has(m, n) else 'missing')
                if systems[c].read else 'not read' for c in NINE_X_IDS])
    write_text(os.path.join(a.out, 'wdm9x.csv'), buf.getvalue())

    def pair_counts(x, y, m):
        """(names of x, names of y, both, only x, only y) for a module."""
        a1 = set(systems[x].mods.get(m, {}))
        b1 = set(systems[y].mods.get(m, {}))
        return a1, b1, a1 & b1, sorted(a1 - b1, key=str.lower), \
            sorted(b1 - a1, key=str.lower)

    # --- frameworks.csv: class framework and USB files ---------------------
    fw = {}
    buf = io.StringIO()
    w = csv.writer(buf, lineterminator='\n')
    w.writerow(['file', 'system', 'present', 'version', 'size', 'sha256'])
    for c in NINE_X_IDS:
        s = systems[c]
        for fn in FRAMEWORK_FILES:
            if not s.read:
                fw[(c, fn)] = ('not read', None, None, None)
                w.writerow([fn, LABEL[c], 'not read', '', '', ''])
                continue
            path = os.path.join(s.fdir, fn)
            if fn not in s.cab_files and not os.path.exists(path):
                fw[(c, fn)] = ('absent', None, None, None)
                w.writerow([fn, LABEL[c], 'absent', '', '', ''])
                continue
            if os.path.exists(path):
                v = pe.file_version_any(path) or 'none'
                fw[(c, fn)] = ('present', v, os.path.getsize(path),
                               sha256(path))
            else:
                fw[(c, fn)] = ('present', None, None, None)
            r = fw[(c, fn)]
            w.writerow([fn, LABEL[c], r[0], r[1] or '', r[2] or '',
                        r[3] or ''])
    write_text(os.path.join(a.out, 'frameworks.csv'), buf.getvalue())

    # --- NDIS 5.0 miniports with a WDM lower edge, against 9x tables ------
    samples = []
    for rel, label in media.NDIS_SAMPLES:
        full = os.path.join(a.xhci98, *rel.split('/'))
        if not os.path.exists(full):
            samples.append((rel, label, None))
            continue
        p = pe.Pe(full)
        samples.append((rel, label, {
            'version': p.version(), 'size': os.path.getsize(full),
            'sha256': sha256(full),
            'imports': sorted(set((m.lower(), n) for m, n in p.imports()),
                              key=lambda k: (k[0], k[1].lower()))}))
    ndis_cols = ['nt40', 'w95', 'w95supp', 'w98fe', 'w98se', 'wme', 'w2k']
    buf = io.StringIO()
    w = csv.writer(buf, lineterminator='\n')
    w.writerow(['binary', 'module', 'name'] + [LABEL[c] for c in ndis_cols])
    for rel, label, info in samples:
        if info is None:
            continue
        for m, n in info['imports']:
            w.writerow([rel, m, n] + [systems[c].status(m, n)
                                      for c in ndis_cols])
    write_text(os.path.join(a.out, 'ndis-samples.csv'), buf.getvalue())

    # --- calls.md ------------------------------------------------------------
    L = []
    L.append('# The calls, present or missing on each system')
    L.append('')
    L.append('Generated by `scripts/gap/analyze.py` from the files listed in '
             '[README.md](README.md); do not edit by hand. The same data is in '
             '[calls.csv](calls.csv). "yes": the system exports the name from '
             'that module to a WDM driver. "**no**": it does not. '
             '"**no** (in hal.dll)": the name is there, but from the other '
             'module, and a PE import names its module, so it does not '
             'resolve. "not read": the system\'s image was not read, or its '
             'read failed (the reason is in README.md, "Sources"). These are '
             'readings of files, not of running systems.')
    L.append('')
    L.append('On Windows NT a name counts as present when the uniprocessor '
             'kernel `NTOSKRNL.EXE` or the standard HAL `HAL.DLL` exports it; '
             'where the multiprocessor kernel or another HAL on the same '
             'media differs, the note column says so. On Windows 95, 98 '
             'and ME a name counts as present when a VxD of the setup CAB '
             'set registers it for that module with VXDLDR (method in '
             '[README.md](README.md)); `usbd.sys` is a PE file there. '
             '"95 + USB supplement" is the OSR2 CAB set with the OSR 2.1 '
             'USB supplement\'s files in place of its own (README.md, '
             '"How the Windows 9x export tables are read", item 5).')
    L.append('')
    L.append('Imported by: ' + ', '.join(
        '`%s` (%s%s)' % (SHORT[b['path']], b['role'],
                         '' if b['on98'] else '; not loaded on 98 or ME')
        for b in bins) + '.')
    L.append('')
    hdr = ['Call', 'Imported by'] + [LABEL[c] for c in cols] + ['Note']
    noted = 0
    for m in sorted(set(k[0] for k in calls)):
        L.append('## %s' % m)
        L.append('')
        L.append('| ' + ' | '.join(hdr) + ' |')
        L.append('|' + '---|' * len(hdr))
        for (mm, n, users, st) in rows:
            if mm != m:
                continue
            notes = []
            for c in NT_IDS:
                s = systems[c]
                if not s.read:
                    continue
                if m == 'ntoskrnl.exe' and s.mp is not None and \
                        (n in s.mp) != s.has(m, n):
                    notes.append('%s: NTKRNLMP %s' % (
                        LABEL[c], 'has it' if n in s.mp else 'lacks it'))
                if m == 'hal.dll' and s.has(m, n):
                    lack = [h for h, names in s.other_hals.items()
                            if n not in names]
                    if lack:
                        notes.append('%s: not in %s' % (LABEL[c],
                                                        ', '.join(lack)))
            if notes:
                noted += 1
            L.append('| `%s` | %s | ' % (n, ', '.join(sorted(users))) +
                     ' | '.join(cell(x) for x in st) + ' | ' +
                     '; '.join(notes) + ' |')
        L.append('')
    L.append('Rows with a note: %d. Where the note column is empty, '
             '`NTKRNLMP.EXE` and every other HAL of the same image agree '
             'with `NTOSKRNL.EXE` and `HAL.DLL`.' % noted)
    L.append('')

    # Summary: missing sets
    L.append('## The missing set of each older system')
    L.append('')
    L.append('The first work list of each system\'s shim: the calls above '
             'that the system does not resolve. Counted over the drivers '
             'that load on Windows 98 SE and ME (`' + '`, `'.join(
                 sorted(on98)) + '`), which keep to what Windows 98 exports '
             '(`docs/architecture.md`, "Limits"), and separately over the '
             'binaries xHCI98 builds for Windows 2000 and later only.')
    L.append('')
    L.append('| System | Calls imported | Present | Missing: kernel and HAL '
             '| Missing: ndis.sys | Missing, NT-only binaries |')
    L.append('|---|---|---|---|---|---|')
    for c in cols:
        s = systems[c]
        if not s.read:
            L.append('| %s | %d | not read | not read | not read | not read |'
                     % (LABEL[c], sum(1 for r in rows if r[2] & on98)))
            continue
        r98 = [r for r in rows if r[2] & on98]
        pres = sum(1 for r in r98 if s.status(r[0], r[1]) == 'present')
        mk = sum(1 for r in r98 if r[0] in ('ntoskrnl.exe', 'hal.dll')
                 and s.status(r[0], r[1]) != 'present')
        mn = sum(1 for r in r98 if r[0] == 'ndis.sys'
                 and s.status(r[0], r[1]) != 'present')
        rnt = [r for r in rows if not (r[2] & on98)]
        mnt = sum(1 for r in rnt if s.status(r[0], r[1]) != 'present')
        L.append('| %s | %d | %d | %d | %d | %d of %d |' % (
            LABEL[c], len(r98), pres, mk, mn, mnt, len(rnt)))
    L.append('')
    for c in OLDER:
        s = systems[c]
        r98 = [r for r in rows if r[2] & on98]
        miss = [r for r in r98 if r[0] in ('ntoskrnl.exe', 'hal.dll')
                and s.status(r[0], r[1]) != 'present']
        L.append('### %s' % LABEL[c])
        L.append('')
        if not s.read:
            L.append('Not read%s.' % (': ' + s.reason if s.reason else ''))
            L.append('')
            continue
        if c in NINE_X_IDS and 'ntkern.vxd' not in s.cab_files:
            L.append('This image carries no `NTKERN.VXD`; the names it does '
                     'resolve are those its `NDIS.VXD` registers for NT-style '
                     'NDIS miniports (README.md, "How the Windows 9x export '
                     'tables are read"). A shim on it supplies the rest, and '
                     'has to stand beside those tables.')
            L.append('')
        if c == 'w95supp':
            L.append('OSR2 (`win95-osr2-4.00.1111.iso`) with the OSR 2.1 USB '
                     'supplement over it: the supplement\'s `NTKERN.VXD` and '
                     'the other VxDs it carries take the place of those of '
                     'the same name (README.md, "Sources").')
            L.append('')
        if not miss:
            L.append('None.')
        else:
            L.append(', '.join('`%s!%s`%s' % (
                r[0], r[1], ' (in %s)' % s.status(r[0], r[1])[12:-1]
                if s.status(r[0], r[1]).startswith('missing (in') else '')
                for r in miss) + '.')
        nd = [r for r in r98 if r[0] == 'ndis.sys'
              and s.status(r[0], r[1]) != 'present']
        if nd:
            L.append('')
            L.append('`ndis.sys` (NDIS, task 14.4): ' + ', '.join(
                '`%s`' % r[1] for r in nd) + '.')
        L.append('')

    # The Windows 9x tables against each other
    L.append('## The Windows 9x tables against each other')
    L.append('')
    L.append('Every name each Windows 9x system registers, per module, is in '
             '[wdm9x.csv](wdm9x.csv) with the file that registers it. Each '
             'pair below counts the names of each module registered by both, '
             'by the first only and by the second only.')
    L.append('')
    L.append('| First | Second | Module | First | Second | Both | First only '
             '| Second only |')
    L.append('|---|---|---|---|---|---|---|---|')
    for x, y in PAIRS:
        if not (systems[x].read and systems[y].read):
            L.append('| %s | %s | - | not read | not read | | | |'
                     % (LABEL[x], LABEL[y]))
            continue
        for m in NINE_X_MODULES:
            a1, b1, both, ox, oy = pair_counts(x, y, m)
            if not a1 and not b1:
                continue
            L.append('| %s | %s | `%s` | %d | %d | %d | %d | %d |' % (
                LABEL[x], LABEL[y], m, len(a1), len(b1), len(both),
                len(ox), len(oy)))
    L.append('')
    if systems['w98fe'].read and systems['w98se'].read:
        L.append('### Windows 98 first edition against Second Edition, by '
                 'name')
        L.append('')
        L.append('The rule "import only what both editions export" '
                 '(`docs/architecture.md`, "Limits") rests on these lists.')
        L.append('')
        for m in NINE_X_MODULES:
            a1, b1, both, ox, oy = pair_counts('w98fe', 'w98se', m)
            if not ox and not oy:
                if a1 or b1:
                    L.append('- `%s`: the same %d names in both.'
                             % (m, len(both)))
                continue
            L.append('- `%s`, in SE and not in FE (%d): %s.' % (
                m, len(oy), ', '.join('`%s`' % n for n in oy) or 'none'))
            L.append('- `%s`, in FE and not in SE (%d): %s.' % (
                m, len(ox), ', '.join('`%s`' % n for n in ox) or 'none'))
        L.append('')
        fe = systems['w98fe']
        miss98 = [r for r in rows if r[2] & on98
                  and fe.status(r[0], r[1]) != 'present']
        missnt = [r for r in rows if not (r[2] & on98)
                  and fe.status(r[0], r[1]) != 'present'
                  and s98.status(r[0], r[1]) == 'present']
        L.append('Of the %d calls the 98-loading binaries import, missing on '
                 '98 FE: %s.' % (
                     sum(1 for r in rows if r[2] & on98),
                     ', '.join('`%s!%s`' % (r[0], r[1]) for r in miss98)
                     or 'none'))
        L.append('')
        L.append('Of the calls only the NT-only binaries import, present on '
                 '98 SE and missing on 98 FE: %s.' % (
                     ', '.join('`%s!%s`' % (r[0], r[1]) for r in missnt)
                     or 'none'))
        L.append('')

    # NDIS 5.0 miniports with a WDM lower edge
    L.append('## NDIS 5.0 miniports with a WDM lower edge, against the '
             'tables')
    L.append('')
    L.append('Task 14.4, as far as files answer it: the imports of real '
             'NDIS 5.0 miniports with a WDM lower edge that load on Windows '
             '98, set against what each system registers or exports. A '
             'reading of files, not of a running system. Every row is in '
             '[ndis-samples.csv](ndis-samples.csv).')
    L.append('')
    L.append('| Binary | Version | Size | SHA-256 | Imports | ' + ' | '.join(
        'missing on %s' % LABEL[c] for c in ndis_cols) + ' |')
    L.append('|---|---|---|---|---|' + '---|' * len(ndis_cols))
    for rel, label, info in samples:
        if info is None:
            L.append('| `%s` (%s) | not read: not found | | | |' % (
                rel, label) + ' |' * len(ndis_cols))
            continue
        mods = {}
        for m, n in info['imports']:
            mods[m] = mods.get(m, 0) + 1
        cells = []
        for c in ndis_cols:
            if not systems[c].read:
                cells.append('not read')
                continue
            miss = [(m, n) for m, n in info['imports']
                    if systems[c].status(m, n) != 'present']
            cells.append('%d' % len(miss))
        L.append('| `%s` (%s) | %s | %d | `%s` | %s | ' % (
            rel, label, info['version'], info['size'], info['sha256'],
            ', '.join('%s %d' % kv for kv in sorted(mods.items()))) +
            ' | '.join(cells) + ' |')
    L.append('')
    for c in ('w98fe', 'w98se', 'w95supp'):
        if not systems[c].read:
            continue
        for rel, label, info in samples:
            if info is None:
                continue
            miss = [(m, n) for m, n in info['imports']
                    if systems[c].status(m, n) != 'present']
            L.append('- On %s, `%s` imports not resolved: %s.' % (
                LABEL[c], rel.split('/')[-1], ', '.join(
                    '`%s!%s`' % k for k in miss) or 'none'))
    L.append('')

    # Wide table counts
    L.append('## Everything Windows 98 SE exports to WDM drivers')
    L.append('')
    L.append('The shim\'s end goal (`docs/architecture.md`, "Limits"): every '
             'name 98 SE registers for `ntoskrnl.exe` and `hal.dll`, one row '
             'each in [wdm98se.csv](wdm98se.csv), with the 98 SE file that '
             'registers it and its status on each system. Counts:')
    L.append('')
    L.append('| Module | 98 SE names | ' + ' | '.join(
        'present on %s' % LABEL[c] for c in wide_cols) + ' |')
    L.append('|---|---|' + '---|' * len(wide_cols))
    for m in ('ntoskrnl.exe', 'hal.dll'):
        ws = [x for x in wide if x[0] == m]
        L.append('| %s | %d | ' % (m, len(ws)) + ' | '.join(
            str(sum(1 for x in ws if x[2][i] == 'present'))
            for i in range(len(wide_cols))) + ' |')
    L.append('')
    for i, c in enumerate(wide_cols):
        if c not in ('nt31', 'nt35', 'nt351', 'nt40', 'w95supp', 'w98fe',
                     'w2k') or not systems[c].read:
            continue
        other = sum(1 for x in wide if x[2][i].startswith('missing (in'))
        L.append('- %s: %d of the 98 SE names missing; among them, '
                 'exported there from the other module: %d.' % (
                     LABEL[c], sum(1 for x in wide if x[2][i] != 'present'),
                     other))
    L.append('')
    # USBD
    L.append('## usbd.sys')
    L.append('')
    L.append('None of the xHCI98 binaries imports `usbd.sys`: its bus driver '
             'is the USB stack, and its UAS driver builds its own requests. '
             'The bus driver of this project gives its clients the USBD '
             'exports where the system has no `usbd.sys` (roadmap, "Learned '
             'from WINUSB and USBNT"); what each system has is in '
             '[usbd.csv](usbd.csv). Counts of named exports:')
    L.append('')
    L.append('| System | usbd.sys |')
    L.append('|---|---|')
    for c in usbd_cols:
        s = systems[c]
        n = len(s.mods.get('usbd.sys', {}))
        L.append('| %s | %s |' % (LABEL[c], n if n else
                                  'no usbd.sys on the media'))
    L.append('')
    write_text(os.path.join(a.out, 'calls.md'), '\n'.join(L))

    # --- README generated parts ------------------------------------------
    readme = os.path.join(a.out, 'README.md')
    R = []
    R.append('| Binary | Role | Version | Size | SHA-256 | Imports |')
    R.append('|---|---|---|---|---|---|')
    for b in bins:
        mods = {}
        for m, n in b['imports']:
            mods[m] = mods.get(m, 0) + 1
        R.append('| `%s` | %s | %s | %d | `%s` | %s |' % (
            b['path'], b['role'], b['version'], b['size'], b['sha256'],
            ', '.join('%s %d' % kv for kv in sorted(mods.items()))))
    R.append('')
    R.append('Same SHA-256 under `98-me/` as under `nt-x86/`: ' + ', '.join(
        '`%s` %s' % (p, 'yes' if ok else 'NO') for p, ok in same) + '.')
    R.append('')
    replace_generated(readme, 'xhci98', '\n'.join(R))

    R = []
    R.append('| xHCI98 binary | Allowlist | Imports | Allowed rows '
             '(release, all) | Imports not allowed | Imports denied | '
             'Allowed rows not imported |')
    R.append('|---|---|---|---|---|---|---|')
    for g in gate:
        R.append('| %s | `%s` | %d | %d | %s | %s | %d |' % (
            g[0], g[1], g[2], g[3],
            ', '.join('`%s!%s`' % k for k in g[4]) or 'none',
            ', '.join('`%s!%s`' % k for k in g[5]) or 'none', g[6]))
    R.append('')
    replace_generated(readme, 'gate', '\n'.join(R))

    R = []
    for c in cols:
        s = systems[c]
        if not s.read:
            R.append('**%s**: not read%s.' % (
                LABEL[c], (': ' + s.reason) if s.reason else ''))
            R.append('')
            continue
        R.append('**%s**, from `%s` (SHA-256 `%s`):' % (
            LABEL[c], s.image[0], s.image[1]))
        R.append('')
        if c == 'w95supp':
            R.append('The supplement\'s files, read from `%s` inside it '
                     '(the VxDs, drivers and INFs; %d files in all):' % (
                         media.SYSTEMS[[x['id'] for x in media.SYSTEMS]
                                       .index(c)]['inner'], len(s.supp)))
            R.append('')
            R.append('| File | Version | Size | SHA-256 |')
            R.append('|---|---|---|---|')
            for n, v, size, h in s.supp:
                if n.lower().endswith(('.vxd', '.sys', '.inf')):
                    R.append('| `%s` | %s | %d | `%s` |' % (
                        n, v or 'none', size, h))
            R.append('')
            R.append('Its VxDs and drivers are read on top of the OSR2 CAB '
                     'set (`win95-osr2-4.00.1111.iso`): each takes the place '
                     'of the file of the same name, and of the module of the '
                     'same name inside `VMM32.VXD` (left out: %s). The '
                     'registering files of the OSR2 set it does not replace '
                     'are read as there.' % (
                         ', '.join('`%s`' % n for n in s.skipped) or 'none'))
            R.append('')
            R.append('| File | Version | Size | SHA-256 | Role |')
            R.append('|---|---|---|---|---|')
        else:
            R.append('| File | Version | Size | SHA-256 | Role |')
            R.append('|---|---|---|---|---|')
        for f, v, size, h, note in s.sources:
            R.append('| `%s` | %s | %d | `%s` | %s |' % (f, v or 'none', size,
                                                       h, note))
        R.append('')
        if c in NINE_X_IDS:
            R.append('Files scanned: %d LE modules of the CAB set. '
                     'Registration sites not decoded: %s.' % (
                         s.scanned, '; '.join(s.problems) or 'none'))
            if s.notes:
                R.append('Not read: ' + '; '.join(s.notes) + '.')
            for n in s.setup_notes:
                name, _, why = n[len('not a cabinet: '):].partition(' ')
                R.append('`%s` of the setup folder is not a cabinet %s: it '
                         'holds no file of the set and is not read as one.'
                         % (name, why))
            where = 'the CAB set or the supplement' if s.supp else \
                'the CAB set'
            for fn in ('ntkern.vxd', 'usbd.sys'):
                R.append('`%s` in %s: %s.' % (
                    fn, where, 'yes' if fn in s.cab_files else 'no'))
            usb = sorted(n for n in s.cab_files if 'usb' in n)
            R.append('Files of %s whose name contains `usb`: %d. '
                     'Files of the image outside it whose file name contains '
                     '`usb` or `ntkern`: %s.' % (
                         where, len(usb), ', '.join('`%s`' % n for n in
                                                    s.image_usb) or 'none'))
            R.append('')
    replace_generated(readme, 'sources', '\n'.join(R))

    R = []
    R.append('Every name the 98-loading binaries import from `ntoskrnl.exe`, '
             '`hal.dll` and `ndis.sys` (%d pairs) checked against the 98 SE '
             'tables: %s.' % (
                 sum(1 for (m, n), u in calls.items() if u & on98 and m in (
                     'ntoskrnl.exe', 'hal.dll', 'ndis.sys')),
                 'all found, each under the module it is imported from'
                 if not unresolved else 'NOT found: ' + ', '.join(unresolved)))
    R.append('')
    R.append('The same check against the ME tables: %s.' % (
        'all found' if not unresolved_me else
        'NOT found: ' + ', '.join(unresolved_me)))
    R.append('')
    R.append('The same check against the 98 FE tables: %s.' % (
        'not read' if not systems['w98fe'].read else
        'all found' if not unresolved_fe else
        'not found: ' + ', '.join('`%s`' % x for x in unresolved_fe)))
    R.append('')
    R.append('| System | Module | Names registered | Registered by |')
    R.append('|---|---|---|---|')
    for c in NINE_X_IDS:
        s = systems[c]
        if not s.read:
            R.append('| %s | not read | | |' % LABEL[c])
            continue
        if not s.mods:
            R.append('| %s | none | 0 | no VxD of the CAB set registers a '
                     'table |' % LABEL[c])
        for m in sorted(s.mods):
            by = {}
            for n, src in s.mods[m].items():
                by[src.split(' ')[0]] = by.get(src.split(' ')[0], 0) + 1
            R.append('| %s | `%s` | %d | %s |' % (
                LABEL[c], m, len(s.mods[m]), ', '.join(
                    '`%s` %d' % kv for kv in sorted(by.items()))))
    R.append('')
    replace_generated(readme, 'ntkern', '\n'.join(R))

    R = []
    R.append('| System | NDIS file | Version | Named exports to PE drivers '
             '| SCSI port names |')
    R.append('|---|---|---|---|---|')
    for c in cols:
        s = systems[c]
        if not s.read:
            continue
        ver = next((x[1] for x in s.sources
                    if x[0].lower() in ('ndis.sys', 'ndis.vxd')), None)
        fn = 'NDIS.SYS' if c in NT_IDS else 'ndis.vxd'
        R.append('| %s | `%s` | %s | %d | %d |' % (
            LABEL[c], fn, ver or 'not on the media',
            len(s.mods.get('ndis.sys', {})),
            len(s.mods.get('scsiport.sys', {}))))
    R.append('')
    replace_generated(readme, 'also', '\n'.join(R))

    R = []
    R.append('| File | ' + ' | '.join(LABEL[c] for c in NINE_X_IDS) + ' |')
    R.append('|---|' + '---|' * len(NINE_X_IDS))
    for fn in FRAMEWORK_FILES:
        cells = []
        for c in NINE_X_IDS:
            st, v, size, h = fw[(c, fn)]
            if st != 'present':
                cells.append(st)
            elif v is None:
                cells.append('present')
            else:
                cells.append(v)
        R.append('| `%s` | ' % fn + ' | '.join(cells) + ' |')
    R.append('')
    replace_generated(readme, 'frameworks', '\n'.join(R))

    print('calls: %d; unresolved on 98 SE: %d' % (len(calls), len(unresolved)))
    for c in cols:
        s = systems[c]
        print(c, {m: len(v) for m, v in s.mods.items()})


if __name__ == '__main__':
    main()
