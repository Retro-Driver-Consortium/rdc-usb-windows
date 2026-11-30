#!/usr/bin/env python3
"""Read the file names on a Windows install image and report those that
begin with a given prefix (task 0.9, the collision check of the prefix rdcu).

The image is read with 7-Zip only: it is listed, the containers that hold the
system's files are extracted to a work directory and listed in turn, and the
single-file compressed names (FILE.EX_) are resolved to their expanded names
from their own headers. Nothing from the image is run. Only counts and the
names that match are written; no whole listing is kept.

Run it with python -I, from outside the work directory. See README.md.
"""

import argparse
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys

# Containers this script opens.
ARCHIVE_EXTS = ('.cab', '.wim', '.esd', '.swm')
# Setup files whose name lists give the expanded names of compressed files.
SETUP_LISTS = ('txtsetup.sif', 'layout.inf', 'dosnet.inf')
# Containers seen but not opened; counted so the report can say so.
UNOPENED_EXTS = ('.zip', '.msi', '.iso', '.img', '.ima', '.vhd', '.vhdx')

NAME_RE = re.compile(r"^[A-Za-z0-9_$~!#%&@^(){}'\-]{1,200}\.[A-Za-z0-9_$~!#%&@^(){}'\-]{1,16}$")


def sha256_of(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        while True:
            b = f.read(1 << 22)
            if not b:
                break
            h.update(b)
    return h.hexdigest()


def basename(p):
    return re.split(r'[\\/]', p)[-1]


def run_7z_list(sevenzip, args):
    """Run 7z l -slt; return (entries, error).

    entries: [(archive, path, is_folder)] for every entry listed.
    error: None when 7-Zip exited with code 0, wrote nothing to its
    standard error and reported no open error; else the reason, so that
    the caller never takes a failed listing as a complete one."""
    cmd = [sevenzip, 'l', '-slt', '-sccUTF-8', '-scsUTF-8'] + args
    proc = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                          stdin=subprocess.DEVNULL)
    archive = None
    in_entries = False
    cur = {}
    entries = []
    errors = []

    def flush():
        if in_entries and 'Path' in cur:
            entries.append((archive, cur['Path'], cur.get('Folder') == '+' or
                            cur.get('Attributes', '').startswith('D')))

    for line in proc.stdout.decode('utf-8', 'replace').splitlines():
        if line.startswith('Listing archive: '):
            flush()
            archive = line[len('Listing archive: '):]
            in_entries = False
            cur = {}
            continue
        if line.startswith('Open ERROR:') or (
                line.startswith('ERROR: ') and ('Can not open' in line or 'Cannot open' in line)):
            errors.append(line.strip())
            continue
        if line == '----------':
            in_entries = True
            cur = {}
            continue
        if line == '':
            flush()
            cur = {}
            continue
        if ' = ' in line:
            k, v = line.split(' = ', 1)
            cur[k] = v
    flush()
    err = proc.stderr.decode('utf-8', 'replace').strip()
    if proc.returncode != 0:
        errors.insert(0, '7-Zip exit code %d' % proc.returncode)
    if err:
        errors.append(err.splitlines()[0].strip())
    return entries, ('; '.join(errors) if errors else None)


def compressed_name(path):
    """Expanded name of a single-file compressed file (FILE.EX_), from its
    header: a cabinet (MSCF) gives its file's name, SZDD the missing last
    character, KWAJ its stored name where present. None if not known."""
    try:
        with open(path, 'rb') as f:
            head = f.read(65536)
    except OSError:
        return None
    name = basename(path)
    if head[:4] == b'MSCF' and len(head) >= 36:
        coff = struct.unpack_from('<I', head, 16)[0]
        cfiles = struct.unpack_from('<H', head, 28)[0]
        names = []
        off = coff
        for _ in range(min(cfiles, 64)):
            if off + 16 > len(head):
                break
            end = head.find(b'\0', off + 16)
            if end < 0:
                break
            names.append(head[off + 16:end].decode('latin-1'))
            off = end + 1
        return names or None
    if head[:8] == b'SZDD\x88\xf0\x27\x33' and len(head) >= 10:
        ch = chr(head[9]) if head[9] else ''
        if name.endswith('_'):
            return [name[:-1] + ch] if ch else None
        return None
    if head[:8] == b'KWAJ\x88\xf0\x27\xd1' and len(head) >= 14:
        flags = struct.unpack_from('<H', head, 12)[0]
        off = 14
        if flags & 1:
            off += 4
        if flags & 2:
            off += 2
        if flags & 4:
            if off + 2 > len(head):
                return None
            off += 2 + struct.unpack_from('<H', head, off)[0]
        if flags & 8:
            end = head.find(b'\0', off)
            if end < 0:
                return None
            stem = head[off:end].decode('latin-1')
            off = end + 1
            ext = ''
            if flags & 16:
                end = head.find(b'\0', off)
                if end >= 0:
                    ext = head[off:end].decode('latin-1')
            return [stem + ('.' + ext if ext else '')]
        return None
    return None


def setup_list_names(path):
    """File names in the file sections of TXTSETUP.SIF, LAYOUT.INF, DOSNET.INF."""
    with open(path, 'rb') as f:
        data = f.read()
    if data[:2] in (b'\xff\xfe', b'\xfe\xff'):
        text = data.decode('utf-16', 'replace')
    else:
        text = data.decode('latin-1')
    names = []
    take = False
    for line in text.splitlines():
        s = line.split(';', 1)[0].strip()
        if not s:
            continue
        if s.startswith('['):
            sec = s.strip('[]').lower()
            take = 'files' in sec
            continue
        if not take:
            continue
        parts = re.split(r'[=,]', s)
        for p in parts:
            p = p.strip().strip('"')
            if NAME_RE.match(p):
                names.append(p)
    return names


class Scan:
    def __init__(self, prefix, context):
        self.prefix = prefix.lower()
        self.context = context.lower()
        self.keys = set()
        self.names = set()
        self.hits = {}      # lower name -> set of where
        self.ctx_hits = {}
        self.unopened = {}
        self.errors = []
        self.unresolved = 0
        self.sources = {}

    def add(self, name, where, source, key):
        """Record one name. key identifies the entry, so that an entry seen
        twice (a file of a cabinet set, listed from each cabinet of the set)
        counts once."""
        if not name:
            return
        n = basename(name)
        key = (source,) + tuple(k.lower() for k in key)
        if key in self.keys:
            return
        self.keys.add(key)
        self.sources[source] = self.sources.get(source, 0) + 1
        low = n.lower()
        self.names.add(low)
        if low.startswith(self.prefix):
            self.hits.setdefault(n.upper(), set()).add(where)
        elif low.startswith(self.context):
            self.ctx_hits.setdefault(n.upper(), set()).add(where)


def scan_image(image, sevenzip, work, prefix, context, keep):
    label = os.path.basename(image)
    sc = Scan(prefix, context)
    ex_dir = os.path.join(work, re.sub(r'[^A-Za-z0-9._-]', '_', label))
    os.makedirs(ex_dir, exist_ok=True)

    def not_read(reason):
        shutil.rmtree(ex_dir, ignore_errors=True)
        # A read that failed gives no counts and no hits: an empty hit list
        # here would read as "no name found", which was not read.
        return {'image': label, 'sha256': None, 'not_read': reason}

    to_extract = []
    entries, err = run_7z_list(sevenzip, [image])
    if err:
        return not_read('the listing of the image failed: ' + err)
    if not any(not folder for _, _, folder in entries):
        return not_read('the listing of the image holds no file')
    for arc, path, folder in entries:
        if folder:
            continue
        low = path.lower()
        if os.path.normcase(os.path.abspath(path)) == os.path.normcase(os.path.abspath(image)):
            continue
        sc.add(path, path, 'image', (path,))
        if low.endswith(ARCHIVE_EXTS) or low.endswith('_') or basename(low) in SETUP_LISTS:
            to_extract.append(path)
        elif low.endswith(UNOPENED_EXTS):
            ext = os.path.splitext(low)[1]
            sc.unopened[ext] = sc.unopened.get(ext, 0) + 1

    if to_extract:
        lst = os.path.join(ex_dir, '..', label + '.extract.txt')
        with open(lst, 'w', encoding='utf-8') as f:
            for p in to_extract:
                f.write(p + '\n')
        r = subprocess.run([sevenzip, 'x', '-y', '-bso0', '-bsp0', '-scsUTF-8',
                            '-o' + ex_dir, image, '-i@' + lst],
                           stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                           stderr=subprocess.PIPE)
        os.remove(lst)
        xerr = r.stderr.decode('utf-8', 'replace').strip()
        if r.returncode != 0 or xerr:
            return not_read('the extraction of its containers failed: '
                            '7-Zip exit code %d%s' % (
                                r.returncode,
                                (': ' + xerr.splitlines()[0]) if xerr else ''))

    archives = []
    for p in to_extract:
        fp = os.path.join(ex_dir, p.replace('\\', os.sep))
        if not os.path.isfile(fp):
            sc.errors.append('not extracted: ' + p)
            continue
        low = p.lower()
        if basename(low) in SETUP_LISTS:
            for n in setup_list_names(fp):
                sc.add(n, p, 'setup lists', (p, n))
        if low.endswith('_'):
            exp = compressed_name(fp)
            if exp:
                for n in exp:
                    sc.add(n, p, 'expanded names', (p, n))
            else:
                # Another format (an installer's own compression): the
                # compressed name, already recorded, differs from the
                # expanded one only in its last character.
                sc.unresolved += 1
        elif low.endswith(ARCHIVE_EXTS):
            archives.append((p, fp))

    for p, fp in archives:
        entries, err = run_7z_list(sevenzip, [fp])
        if err:
            # Counted as not opened: whatever names it did list are still
            # recorded, but the container is not claimed as read in full.
            ext = os.path.splitext(p.lower())[1] + ' (not readable by 7z)'
            sc.unopened[ext] = sc.unopened.get(ext, 0) + 1
            sc.errors.append('listing failed: %s: %s' % (p, err))
        elif not any(not folder for _, _, folder in entries):
            ext = os.path.splitext(p.lower())[1] + ' (listed empty)'
            sc.unopened[ext] = sc.unopened.get(ext, 0) + 1
        for arc, path, folder in entries:
            if folder:
                continue
            sc.add(path, p + ' > ' + path, 'in ' + os.path.splitext(p.lower())[1],
                   (p[:len(p) - len(basename(p))], path))

    if not keep:
        shutil.rmtree(ex_dir, ignore_errors=True)

    return {
        'image': label,
        'sha256': None,
        'entries_read': len(sc.keys),
        'distinct_names': len(sc.names),
        'by_source': sc.sources,
        'hits': {k: sorted(v) for k, v in sorted(sc.hits.items())},
        'context_hits': {k: sorted(v) for k, v in sorted(sc.ctx_hits.items())},
        'unopened': sc.unopened,
        'compressed_not_resolved': sc.unresolved,
        'problems': sc.errors[:50],
        'problem_count': len(sc.errors),
    }


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('images', nargs='+', help='install images to read')
    ap.add_argument('--7z', dest='sevenzip', default='7z', help='7-Zip executable')
    ap.add_argument('--work', required=True,
                    help='empty directory for extractions (outside the repository)')
    ap.add_argument('--out', help='write the results as JSON lines to this file')
    ap.add_argument('--prefix', default='rdcu')
    ap.add_argument('--context', default='rdc', help='second, wider prefix reported as context')
    ap.add_argument('--keep', action='store_true', help='keep the extractions')
    ap.add_argument('--no-hash', action='store_true')
    a = ap.parse_args()

    here = os.path.dirname(os.path.abspath(__file__))
    work = os.path.abspath(a.work)
    if os.path.normcase(work).startswith(os.path.normcase(here)):
        sys.exit('the work directory must not hold this script')
    os.makedirs(work, exist_ok=True)

    out = open(a.out, 'a', encoding='utf-8') if a.out else None
    for img in a.images:
        r = scan_image(img, a.sevenzip, work, a.prefix, a.context, a.keep)
        if not a.no_hash:
            r['sha256'] = sha256_of(img)
        line = json.dumps(r, sort_keys=True)
        print(line, flush=True)
        if out:
            out.write(line + '\n')
            out.flush()
    if out:
        out.close()


if __name__ == '__main__':
    main()
