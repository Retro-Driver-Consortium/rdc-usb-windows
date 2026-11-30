"""The exports of the class framework files of other systems (task 14.1).

    python -I scripts/gap/frameworkexports.py --media <folder of images>
        --work <empty folder outside the repository> --out <csv file>
        [--sevenzip <path to 7z>] [--only <id>[,<id>...]]

For each system named by --only (default w98fe, wme, w2k, w2ksp1, w2ksp3,
w2ksp4, xprtm, xpsp3) this finds the image as extract.py does, takes the
class framework files out of it (the files of the Windows 9x CAB set; for
Windows 2000 and XP, the files of the I386 folder, then those of the
driver cache's cabinets in the order I386\\DRVINDEX.INF gives, the
service pack's cabinet before DRIVER.CAB where one is integrated), reads
each one's export table with pe.py, and writes one row for every export:
system, file, version, size, SHA-256, source, ordinal, name, forwarder.  A
file the system does not carry gets no row and is listed as "absent" on
standard output; a file with no export table gets no row and is listed as
"no exports"; a file of the I386 folder whose cabinet copy differs is
listed too.
Only names and ordinals are written; nothing extracted is tracked or run.
A failed read stops that system and is reported, never taken as an
absence.
"""

import argparse
import hashlib
import os
import shutil
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import extract  # noqa: E402
import media  # noqa: E402
import pe  # noqa: E402

# The files whose exports the 98 SE table already carries
# (docs/gap-analysis/framework-exports.csv), and the files of that sample
# that export nothing there, read here too so that a system's answer is
# complete for the same list.
FILES = ['hidclass.sys', 'hidparse.sys', 'ks.sys', 'portcls.sys',
         'stream.sys', 'usbcamd.sys', 'usbd.sys', 'wmilib.sys',
         'ccport.sys', 'redbook.sys', 'hidusb.sys', 'usbhub.sys',
         'uhcd.sys', 'openhci.sys', 'usbccgp.sys', 'usbstor.sys',
         'usbaudio.sys', 'wdmaud.sys', 'sysaudio.sys', 'usbprint.sys',
         'usbscan.sys', 'usbser.sys']


def sha256(path):
    with open(path, 'rb') as f:
        return hashlib.sha256(f.read()).hexdigest()


def collect_9x(sz, image, system, out):
    extract.extract_9x(sz, image, system, out)
    folder = os.path.join(out, 'files')
    return {n: (os.path.join(folder, n), 'CAB set')
            for n in os.listdir(folder)}


def read_drvindex(path):
    """The driver cache's index, I386\\DRVINDEX.INF: the cabinets in the
    order its CabFiles line gives them, each as (file name of the cabinet,
    set of the lower-case file names its section lists)."""
    with open(path, 'rb') as f:
        text = f.read().decode('latin-1')
    sections = {}
    cur = None
    for line in text.splitlines():
        line = line.split(';', 1)[0].strip()
        if not line:
            continue
        if line.startswith('[') and line.endswith(']'):
            cur = sections.setdefault(line[1:-1].strip().lower(), [])
        elif cur is not None:
            cur.append(line)
    order = None
    for line in sections.get('version', []):
        k, _, v = line.partition('=')
        if k.strip().lower() == 'cabfiles':
            order = [t.strip().lower() for t in v.split(',') if t.strip()]
    if not order:
        raise extract.ReadError('no CabFiles line in DRVINDEX.INF')
    names = {}
    for line in sections.get('cabs', []):
        k, _, v = line.partition('=')
        names[k.strip().lower()] = v.strip()
    cabs = []
    for tag in order:
        if tag not in names or tag not in sections:
            raise extract.ReadError('DRVINDEX.INF names cabinet %s without '
                                    'its [Cabs] entry or its section' % tag)
        cabs.append((names[tag], {n.lower() for n in sections[tag]}))
    return cabs


def collect_nt(sz, image, system, out, report):
    """The files of the I386 folder, then those of the driver cache's
    cabinets in the order I386\\DRVINDEX.INF gives (on an image with a
    service pack integrated, the service pack's cabinet before
    DRIVER.CAB), a cabinet's copy taken only where DRVINDEX.INF lists the
    file in that cabinet's section.  A file in the folder is taken from
    the folder; where a cabinet also holds it, a copy that differs is
    reported.  The source is returned with each file."""
    ident = system['id']
    raw = os.path.join(out, 'raw')
    os.makedirs(raw, exist_ok=True)
    members = ['I386\\' + f[:-1].upper() + '?' for f in FILES]
    members += ['I386\\DRVINDEX.INF', 'I386\\DRIVER.CAB', 'I386\\SP?.CAB']
    extract.run7z(sz, ['e', '-y', '-o' + raw, image] + members,
                  os.path.basename(image))
    found = {}
    onraw = {n.lower(): os.path.join(raw, n) for n in os.listdir(raw)}
    if 'drvindex.inf' not in onraw:
        raise extract.ReadError('no I386\\DRVINDEX.INF in %s'
                                % os.path.basename(image))
    cabs = read_drvindex(onraw['drvindex.inf'])
    for name in sorted(os.listdir(raw)):
        low = name.lower()
        if low == 'drvindex.inf' or low.endswith('.cab'):
            continue
        src = os.path.join(raw, name)
        if name.endswith('_'):
            dst = extract.expand_compressed(sz, src, out)
            found[os.path.basename(dst).lower()] = (dst, 'I386')
        else:
            dst = os.path.join(out, name.upper())
            shutil.copy2(src, dst)
            found[low] = (dst, 'I386')
    for cabname, listed in cabs:
        cab = onraw.get(cabname.lower())
        if cab is None:
            raise extract.ReadError('no I386\\%s in %s, which DRVINDEX.INF '
                                    'names' % (cabname,
                                               os.path.basename(image)))
        want = [f for f in FILES if f in listed]
        if not want:
            continue
        label = cabname.upper()
        cabout = os.path.join(out, 'cab-' + label)
        os.makedirs(cabout, exist_ok=True)
        extract.run7z(sz, ['e', '-y', '-o' + cabout, cab] + want,
                      label + ' of ' + os.path.basename(image))
        got = {n.lower(): os.path.join(cabout, n) for n in os.listdir(cabout)}
        for f in want:
            if f not in got:
                raise extract.ReadError('%s lists %s in DRVINDEX.INF but '
                                        'does not hold it' % (label, f))
            if f not in found:
                found[f] = (got[f], label)
            elif found[f][1] == 'I386' and sha256(found[f][0]) != \
                    sha256(got[f]):
                report.append('%s: %s in I386 differs from its copy in %s '
                              '(the I386 copy taken)' % (ident, f, label))
    shutil.rmtree(raw)
    return found


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--media', required=True)
    ap.add_argument('--work', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--sevenzip', default='7z')
    ap.add_argument('--only', default='w98fe,wme,w2k,w2ksp1,w2ksp3,w2ksp4,'
                    'xprtm,xpsp3')
    a = ap.parse_args()
    systems = {s['id']: s for s in media.SYSTEMS + media.FRAMEWORK_EXTRA}
    rows = []
    report = []
    for ident in a.only.split(','):
        s = systems[ident]
        image = extract.find_image(a.media, s)
        if image is None:
            report.append('%s: image not found' % ident)
            continue
        if extract.sha256(image) != s['sha256']:
            report.append('%s: SHA-256 of %s differs' % (ident, image))
            continue
        out = os.path.join(a.work, ident)
        os.makedirs(out, exist_ok=True)
        try:
            if s['kind'] == '9x':
                files = collect_9x(a.sevenzip, image, s, out)
            else:
                files = collect_nt(a.sevenzip, image, s, out, report)
        except extract.ReadError as e:
            report.append('%s: not read: %s' % (ident, e))
            continue
        for fn in FILES:
            got = files.get(fn)
            p = got[0] if got else None
            if p is None:
                report.append('%s: %s absent' % (ident, fn))
                continue
            x = pe.Pe(p)
            ver = x.version() or ''
            _, ex = x.exports()
            if not ex:
                report.append('%s: %s no exports (version %s, %d bytes)'
                              % (ident, fn, ver, os.path.getsize(p)))
                continue
            for ordv, name, fwd in sorted(ex):
                rows.append((s['label'], fn, ver, os.path.getsize(p),
                             sha256(p), got[1], ordv, name or '', fwd or ''))
    with open(a.out, 'w', newline='\r\n', encoding='ascii') as f:
        f.write('system,file,version,size,sha256,source,ordinal,name,forwarder\n')
        for r in rows:
            f.write(','.join(str(c) for c in r) + '\n')
    print('\n'.join(report))
    print('%d rows' % len(rows))


if __name__ == '__main__':
    main()
