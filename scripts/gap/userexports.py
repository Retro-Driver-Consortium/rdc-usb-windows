"""User-mode exports for the installer and boot converter.

    python -I scripts/gap/userexports.py --media <folder of images>
        --work <empty folder> --out docs/gap-analysis [--sevenzip <path to 7z>]
        [--server2003-x86 <installation ISO> <verified SHA-256>]

Design record 0057, section 8 (roadmap task 11.15, question 1191): for the
seven modules the installer's x86 programs import from (MODULES), the names
and ordinals each exports on NT 3.1, 3.5, 3.51, 4.0 with Service Pack 1 and
Windows 95's first release and OSR2. Design record 0002 section 9.8 extends
the table for the boot converter to 98 SE, ME, Windows 2000, XP x86 and the
x86 SysWOW64 payloads of XP x64 and Server 2003 x64. Supply matching media
with --server2003-x86 for the native Server 2003 x86 column. Writes two
tables into the existing --out folder:

  user-exports.csv        module,name,<one column per system>: for each
                          module and each name it exports on any system read
                          (an ordinal as #n), the module (in lower case) on
                          each system that exports it, else "missing".  An
                          export forwarded to another module counts as
                          exported; the forwarder is not followed.
  user-exports-files.csv  every file read: system, file, version, size,
                          SHA-256 and where on the image it came from.

The same two files with the stem user-exports-amd64 hold the native amd64
modules from XP x64 and Server 2003 x64. The two x64 systems include NTDLL
in both sets. scripts/check-imports.ps1 checks the x86 and amd64 lists
against their corresponding tables.

An image is found and checked as extract.py finds and checks it (media.py:
its name or an earlier one, else its size and SHA-256).  NT: the module's
I386\\<name>.DL_ (or .DLL), expanded.  Windows 95: every cabinet of the
setup folder is listed, and each module is taken from the cabinets that
hold it; two copies that differ stop the image, so that no table is made
from a copy setup does not install.  Nothing is run from the media; 7-Zip
only unpacks.  A read that fails is never taken as an absence: a module not
found, a 7-Zip call that fails or a file that is no PE image stops the
script with the reason, and no table is written.  --work is emptied of what
the script puts there when it ends.
"""

import argparse
import csv
import hashlib
import os
import shutil
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import extract  # noqa: E402
import media  # noqa: E402
import pe  # noqa: E402

MODULES = ['KERNEL32.DLL', 'USER32.DLL', 'GDI32.DLL', 'ADVAPI32.DLL',
           'SHELL32.DLL', 'COMCTL32.DLL', 'COMDLG32.DLL']

SYSTEMS = ['nt31', 'nt35', 'nt351', 'nt40', 'w95rtm', 'w95',
           'w98fe', 'w98se', 'wme', 'w2k', 'xprtm', 'xpsp3']
X64_MEDIA = [
    ('XP x64', 'winxp-pro-sp2-vl-x64.iso', 628168704,
     'ace108a116ed33ddbfd6b7e2c5f21bcef9b3ba777ca9a8052730138341a3d67d'),
    ('Server 2003 x64', 'ws2003-std-x64-en.iso', 621092864,
     '86d26ed95ec1278198076c0b564f3753d549cf8a3dfed41d14f4c2b321d79b48'),
]


def label(ident):
    for i, text in media.COLUMNS + [('xprtm', 'XP x86')]:
        if i == ident:
            return text
    raise extract.ReadError('no column label for %s in media.py' % ident)


def system_entry(ident):
    for s in media.SYSTEMS + media.FRAMEWORK_EXTRA:
        if s['id'] == ident:
            return s
    raise extract.ReadError('no system %s in media.py' % ident)


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for block in iter(lambda: f.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def read_nt(sz, image, out, folder="I386", prefix="", modules=MODULES):
    """Each module from I386; returns {module: (path, where)}."""
    raw = os.path.join(out, 'raw')
    os.makedirs(raw)
    members = [folder + '\\' + prefix + m[:-1] + '?' for m in modules]
    extract.run7z(sz, ['e', '-y', '-o' + raw, image] + members,
                  os.path.basename(image))
    found = {}
    for name in sorted(os.listdir(raw)):
        src = os.path.join(raw, name)
        if name.endswith('_'):
            dst = extract.expand_compressed(sz, src, out)
        else:
            dst = os.path.join(out, name.upper())
            shutil.copy2(src, dst)
        module = name.upper()
        if module.endswith('_'):
            module = module[:-1] + 'L'
        if not module.startswith(prefix) or module[len(prefix):] not in modules:
            raise extract.ReadError('unexpected media member %s' % name)
        module = module[len(prefix):]
        if module in found:
            raise extract.ReadError('repeated media member for %s' % module)
        found[module] = (dst, folder + '\\' + name.upper())
    shutil.rmtree(raw)
    return found


def read_9x(sz, image, system, out):
    """Each module from the setup folder's cabinets; returns
    {module: (path, where)}; two different copies stop the image."""
    raw = os.path.join(out, 'raw')
    os.makedirs(raw)
    what = os.path.basename(image)
    extract.run7z(sz, ['x', '-y', '-o' + raw, image,
                       system['setup_dir'] + '\\*'], what)
    setup = None
    for n in os.listdir(raw):
        if n.lower() == system['setup_dir'].lower():
            setup = os.path.join(raw, n)
    if setup is None:
        raise extract.ReadError('no %s folder extracted from %s'
                                % (system['setup_dir'], what))
    cabs = sorted(n for n in os.listdir(setup) if n.lower().endswith('.cab'))
    if not cabs:
        raise extract.ReadError('no CAB in %s of %s'
                                % (system['setup_dir'], what))
    found = {}
    for cab in cabs:
        cabpath = os.path.join(setup, cab)
        with open(cabpath, 'rb') as f:
            if f.read(4) != b'MSCF':
                continue
        cwhat = '%s of %s' % (cab, what)
        held = []
        for p in extract.list7z(sz, cabpath, cwhat):
            base = p.replace('/', '\\').split('\\')[-1].upper()
            if base in MODULES:
                held.append(base)
        for m in sorted(set(held)):
            tmp = os.path.join(out, 'cabtmp')
            if os.path.isdir(tmp):
                shutil.rmtree(tmp)
            extract.run7z(sz, ['e', '-y', '-o' + tmp, cabpath, m], cwhat)
            names = os.listdir(tmp)
            if len(names) != 1:
                raise extract.ReadError('%s in %s expanded to %d files'
                                        % (m, cwhat, len(names)))
            src = os.path.join(tmp, names[0])
            where = '%s\\%s, %s' % (system['setup_dir'].upper(), cab.upper(), m)
            if m in found:
                if sha256_file(src) != sha256_file(found[m][0]):
                    raise extract.ReadError(
                        '%s differs between %s and %s'
                        % (m, found[m][1], where))
            else:
                dst = os.path.join(out, m)
                shutil.move(src, dst)
                found[m] = (dst, where)
            shutil.rmtree(tmp)
    shutil.rmtree(raw)
    return found


def read_system(a, ident):
    s = system_entry(ident)
    image = extract.find_image(a.media, s)
    if image is None:
        raise extract.ReadError('image %s not found' % s['image'])
    h = extract.sha256(image)
    if h != s['sha256']:
        raise extract.ReadError('%s has SHA-256 %s, expected %s'
                                % (s['image'], h, s['sha256']))
    out = os.path.join(a.work, ident)
    os.makedirs(out)
    if s['kind'] == 'nt':
        found = read_nt(a.sevenzip, image, out)
    elif s['kind'] == '9x':
        found = read_9x(a.sevenzip, image, s, out)
    else:
        raise extract.ReadError('%s is of kind %s, not read here'
                                % (ident, s['kind']))
    return read_modules(found, label(ident), image, 0x14c, MODULES)


def read_modules(found, column, image, machine, modules):
    files = []
    exports = {}
    for m in modules:
        if m not in found:
            raise extract.ReadError('%s not found on %s'
                                    % (m, os.path.basename(image)))
        path, where = found[m]
        try:
            img = pe.Pe(path)
            _, table = img.exports()
        except (pe.PeError, IndexError, ValueError) as e:
            raise extract.ReadError('%s of %s: %s' % (m, column, e))
        if img.machine != machine:
            raise extract.ReadError('%s of %s: machine %#x, expected %#x'
                                    % (m, column, img.machine, machine))
        if not table:
            raise extract.ReadError('%s of %s exports nothing' % (m, column))
        names = set()
        for ordinal, name, _fwd in table:
            names.add('#%d' % ordinal)
            if name:
                names.add(name)
        exports[m] = names
        files.append((column, m, img.version() or '',
                      os.path.getsize(path), sha256_file(path),
                      os.path.basename(image) + ': ' + where))
    print('%s: read from %s' % (column, os.path.basename(image)))
    return files, exports


def row_order(name):
    if name.startswith('#'):
        return (1, int(name[1:]), '')
    return (0, 0, name)


def write_tables(out, stem, columns, per, files):
    rows = []
    modules = sorted({m for exports in per.values() for m in exports})
    for m in modules:
        names = set()
        for exports in per.values():
            names.update(exports.get(m, ()))
        for name in sorted(names, key=row_order):
            rows.append([m.lower(), name] +
                        [m.lower() if name in per[c].get(m, ()) else 'missing'
                         for c in columns])
    for suffix, header, table in [
            ('.csv', ['module', 'name'] + columns, rows),
            ('-files.csv', ['system', 'file', 'version', 'size', 'sha256', 'from'], files)]:
        with open(os.path.join(out, stem + suffix), 'w', newline='', encoding='ascii') as f:
            w = csv.writer(f, lineterminator='\r\n')
            w.writerow(header)
            w.writerows(table)
    print('%s: %d rows, %d files' % (stem, len(rows), len(files)))


def read_x64(a, label, name, size, checksum, wow):
    image = extract.find_image(a.media, {'image': name, 'size': size, 'sha256': checksum})
    if image is None or extract.sha256(image) != checksum:
        raise extract.ReadError('matching media not found for %s' % label)
    folder, prefix, machine = ('I386', 'W', 0x14c) if wow else ('AMD64', '', 0x8664)
    if wow:
        label += ' WOW64'
    out = os.path.join(a.work, label)
    modules = MODULES + ['NTDLL.DLL']
    found = read_nt(a.sevenzip, image, out, folder, prefix, modules)
    return read_modules(found, label, image, machine, modules)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--media', required=True)
    ap.add_argument('--work', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--sevenzip', default='7z')
    ap.add_argument('--server2003-x86', nargs=2, metavar=('ISO', 'SHA256'))
    a = ap.parse_args()
    if os.path.isdir(a.work) and os.listdir(a.work):
        sys.exit('--work %s is not empty' % a.work)
    os.makedirs(a.work, exist_ok=True)
    tables = {arch: ({}, []) for arch in ('x86', 'amd64')}

    def add(arch, name, read):
        per, files = tables[arch]
        read_files, per[name] = read
        files.extend(read_files)

    try:
        for ident in SYSTEMS:
            add('x86', label(ident), read_system(a, ident))
        if a.server2003_x86:
            image, checksum = a.server2003_x86
            if extract.sha256(image) != checksum.lower():
                raise extract.ReadError('Server 2003 x86 media SHA-256 mismatch')
            out = os.path.join(a.work, 'server2003-x86')
            label_2003 = 'Server 2003 x86'
            add('x86', label_2003,
                read_modules(read_nt(a.sevenzip, image, out), label_2003, image,
                             0x14c, MODULES))
        for spec in X64_MEDIA:
            add('x86', spec[0] + ' WOW64', read_x64(a, *spec, wow=True))
            add('amd64', spec[0], read_x64(a, *spec, wow=False))
    except (extract.ReadError, OSError) as e:
        sys.exit('not read: %s; no table written' % e)
    finally:
        for n in os.listdir(a.work):
            shutil.rmtree(os.path.join(a.work, n), ignore_errors=True)
    for arch, (per, files) in tables.items():
        stem = 'user-exports' if arch == 'x86' else 'user-exports-amd64'
        write_tables(a.out, stem, list(per), per, files)


if __name__ == '__main__':
    main()
