"""The 16-bit exports of Windows 95 the device install helper imports.

    python -I scripts/gap/win16exports.py --media <folder of images>
        --work <empty folder> --out docs/gap-analysis [--sevenzip <path to 7z>]

Design record 0057, step 5 (roadmap tasks 19.2 and 25.7): RDCUDI.EXE, a
16-bit Windows program, binds every routine it calls by ordinal in SETUPX,
KERNEL and USER (scripts/imports/rdcudi.exe-win16.allow), and a system
whose module lacks one refuses to load it. Also read the installed COMMCTRL
for the property-page provider (record 0095): its cabinet name is KOMMCTRL.DLL.
For those four files on Windows 95's first release and OSR2 and on Windows 98
first edition (FILES), read
each ordinal the file's entry table defines and the name its name tables
give it (scripts/gap/ne.py), and writes two tables into --out:

  win16-exports.csv        module,name,<one column per system>: for each
                           module (its NE module name in lower case, as
                           scripts/check-imports.ps1's NE reader names an
                           import's module) and each ordinal any system
                           defines (#n), the name that system's file gives
                           it ("-" for an ordinal with no name), else
                           "missing".
  win16-exports-files.csv  every copy found: system, file, size, SHA-256,
                           where on the image it came from, and whether it
                           is the copy read.

scripts/check-imports.ps1 holds the lists scripts/imports/systems-win16.list
names to the first table, each row's ordinal and the name its notes give.

An image is found and checked as extract.py finds and checks it (media.py:
its name or an earlier one, else its size and SHA-256). Each file is taken
from the cabinets the system is installed from, WIN95_<n>.CAB, BASE<n>.CAB, WIN98_<n>.CAB and
PRECOPY<n>.CAB of the setup folder; MINI.CAB, which holds other builds of
KRNL386.EXE and USER.EXE, is listed in the files table and not read (it is
setup's own starting set, inferred). Two read copies that differ stop the
image. Nothing is run from the media; 7-Zip only unpacks. A read that fails
is never taken as an absence: a file not found, a 7-Zip call that fails or
a file that is no NE image stops the script with the reason, and no table
is written. --work is emptied of what the script puts there when it ends.
"""

import argparse
import csv
import hashlib
import os
import re
import shutil
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import extract  # noqa: E402
import media  # noqa: E402
import ne  # noqa: E402

FILES = ['SETUPX.DLL', 'KRNL386.EXE', 'USER.EXE', 'KOMMCTRL.DLL']

SYSTEMS = ['w95rtm', 'w95', 'w98fe']

READ_CABS = re.compile(r'^(WIN(?:95|98)_\d+|BASE\d+|PRECOPY\d+)\.CAB$', re.IGNORECASE)


def label(ident):
    for i, text in media.COLUMNS:
        if i == ident:
            return text
    raise extract.ReadError('no column label for %s in media.py' % ident)


def system_entry(ident):
    for s in media.SYSTEMS:
        if s['id'] == ident:
            return s
    raise extract.ReadError('no system %s in media.py' % ident)


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for block in iter(lambda: f.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def read_system(a, ident):
    s = system_entry(ident)
    if s['kind'] != '9x':
        raise extract.ReadError('%s is of kind %s, not read here'
                                % (ident, s['kind']))
    image = extract.find_image(a.media, s)
    if image is None:
        raise extract.ReadError('image %s not found' % s['image'])
    h = extract.sha256(image)
    if h != s['sha256']:
        raise extract.ReadError('%s has SHA-256 %s, expected %s'
                                % (s['image'], h, s['sha256']))
    out = os.path.join(a.work, ident)
    raw = os.path.join(out, 'raw')
    os.makedirs(raw)
    what = os.path.basename(image)
    extract.run7z(a.sevenzip, ['x', '-y', '-o' + raw, image,
                               s['setup_dir'] + '\\*'], what)
    setup = None
    for n in os.listdir(raw):
        if n.lower() == s['setup_dir'].lower():
            setup = os.path.join(raw, n)
    if setup is None:
        raise extract.ReadError('no %s folder extracted from %s'
                                % (s['setup_dir'], what))
    cabs = sorted(n for n in os.listdir(setup) if n.lower().endswith('.cab'))
    found = {}
    files = []
    for cab in cabs:
        cabpath = os.path.join(setup, cab)
        with open(cabpath, 'rb') as f:
            if f.read(4) != b'MSCF':
                continue
        cwhat = '%s of %s' % (cab, what)
        held = set()
        for p in extract.list7z(a.sevenzip, cabpath, cwhat):
            base = p.replace('/', '\\').split('\\')[-1].upper()
            if base in FILES:
                held.add(base)
        for m in sorted(held):
            tmp = os.path.join(out, 'cabtmp')
            if os.path.isdir(tmp):
                shutil.rmtree(tmp)
            extract.run7z(a.sevenzip, ['e', '-y', '-o' + tmp, cabpath, m],
                          cwhat)
            names = os.listdir(tmp)
            if len(names) != 1:
                raise extract.ReadError('%s in %s expanded to %d files'
                                        % (m, cwhat, len(names)))
            src = os.path.join(tmp, names[0])
            where = '%s\\%s, %s' % (s['setup_dir'].upper(), cab.upper(), m)
            digest = sha256_file(src)
            read = READ_CABS.match(cab) is not None
            # A file the cabinet set spans (7-Zip lists it from each
            # cabinet of the chain) is one row: its first cabinet.
            seen = [r for r in files if r[1] == m and r[3] == digest and
                    r[5] == ('read' if read else 'not read')]
            if not seen:
                files.append([label(ident), m, os.path.getsize(src), digest,
                              where, 'read' if read else 'not read'])
            if read:
                if m in found:
                    if digest != found[m][2]:
                        raise extract.ReadError('%s differs between %s and %s'
                                                % (m, found[m][1], where))
                else:
                    dst = os.path.join(out, m)
                    shutil.move(src, dst)
                    found[m] = (dst, where, digest)
            shutil.rmtree(tmp)
    shutil.rmtree(raw)
    exports = {}
    for m in FILES:
        if m not in found:
            raise extract.ReadError('%s not found on %s' % (m, what))
        try:
            module, table = ne.Ne(found[m][0]).exports()
        except (ne.NeError, IndexError, ValueError) as e:
            raise extract.ReadError('%s of %s: %s' % (m, ident, e))
        if not table:
            raise extract.ReadError('%s of %s exports nothing' % (m, ident))
        exports[module.lower()] = table
    print('%s: read from %s' % (ident, what))
    return files, exports


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--media', required=True)
    ap.add_argument('--work', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--sevenzip', default='7z')
    ap.add_argument('--system', choices=SYSTEMS, action='append',
                    help='read only the named system (repeat to select more)')
    a = ap.parse_args()
    systems = a.system or SYSTEMS
    if os.path.isdir(a.work) and os.listdir(a.work):
        sys.exit('--work %s is not empty' % a.work)
    os.makedirs(a.work, exist_ok=True)
    columns = [label(i) for i in systems]
    allfiles = []
    per = {}
    try:
        for ident in systems:
            files, exports = read_system(a, ident)
            allfiles.extend(files)
            per[label(ident)] = exports
    except extract.ReadError as e:
        sys.exit('not read: %s; no table written' % e)
    finally:
        for n in os.listdir(a.work):
            shutil.rmtree(os.path.join(a.work, n), ignore_errors=True)
    modules = sorted(set(m for c in columns for m in per[c]))
    rows = []
    for m in modules:
        ords = set()
        for c in columns:
            ords |= set(per[c].get(m, {}).keys())
        for o in sorted(ords):
            cells = []
            for c in columns:
                t = per[c].get(m, {})
                cells.append('missing' if o not in t else (t[o] or '-'))
            rows.append([m, '#%d' % o] + cells)
    with open(os.path.join(a.out, 'win16-exports.csv'), 'w', newline='',
              encoding='ascii') as f:
        w = csv.writer(f, lineterminator='\r\n')
        w.writerow(['module', 'name'] + columns)
        w.writerows(rows)
    with open(os.path.join(a.out, 'win16-exports-files.csv'), 'w',
              newline='', encoding='ascii') as f:
        w = csv.writer(f, lineterminator='\r\n')
        w.writerow(['system', 'file', 'size', 'sha256', 'from', 'use'])
        w.writerows(allfiles)
    print('%d rows, %d files' % (len(rows), len(allfiles)))


if __name__ == '__main__':
    main()
