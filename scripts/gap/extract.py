"""Extract the kernel, HAL and export-driver files the gap analysis reads.

    python -I scripts/gap/extract.py --media <folder of images> --out <dir>
        [--sevenzip <path to 7z>] [--only <id>[,<id>...]]
        [--w2kddk <installed Windows 2000 DDK folder>]
        [--w98ddk <folder holding the Windows 98 SE DDK's win98se_ddk.exe>]

An image is found anywhere under --media by its file name (or an earlier
name listed in media.py), else as the file of its size whose SHA-256 is
the one in media.py; a file found by name is checked against that SHA-256
too.  Each system's files go to <out>/<id>/, each kit's headers to
<out>/ddk/<kit id>/.  Nothing extracted is run; 7-Zip only unpacks.  Use
an --out folder outside this repository.

A read that fails is never taken as an absence.  Every 7-Zip call is
checked: a non-zero exit code, any text on its standard error, or a
listing with no file where files are expected stops that image.  Its
folder is then removed and <out>/<id>.not-read.txt holds the reason,
which analyze.py prints as "not read: <reason>".
"""

import argparse
import hashlib
import os
import shutil
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import media  # noqa: E402

NINE_X_EXT = ('.vxd', '.386', '.pdr', '.mpd', '.sys')


class ReadError(Exception):
    """A read of an image or a container that did not complete."""


def sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for chunk in iter(lambda: f.read(1 << 20), b''):
            h.update(chunk)
    return h.hexdigest()


def find_image(root, entry):
    """Path of the image of a media.py entry, or None."""
    names = [entry['image']] + entry.get('names', [])
    same_size = []
    for dirpath, _, files in os.walk(root):
        for n in files:
            p = os.path.join(dirpath, n)
            if n in names:
                return p
            try:
                if os.path.getsize(p) == entry['size']:
                    same_size.append(p)
            except OSError:
                pass
    for p in same_size:
        if sha256(p) == entry['sha256']:
            return p
    return None


def run7z(sz, args, what):
    """Run 7-Zip; return its standard output, or raise ReadError."""
    try:
        r = subprocess.run([sz] + args, stdout=subprocess.PIPE,
                           stderr=subprocess.PIPE, stdin=subprocess.DEVNULL)
    except OSError as e:
        raise ReadError('7-Zip could not be started for %s: %s' % (what, e))
    out = r.stdout.decode('latin-1', 'replace')
    err = r.stderr.decode('latin-1', 'replace').strip()
    if r.returncode != 0:
        raise ReadError('7-Zip exit code %d on %s%s' % (
            r.returncode, what, (': ' + err.splitlines()[0]) if err else ''))
    if err:
        raise ReadError('7-Zip reported an error on %s: %s'
                        % (what, err.splitlines()[0]))
    return out


def list7z(sz, path, what):
    """File paths in an archive (folders left out), from 7z l -slt.

    Raises ReadError when the listing fails or holds no file."""
    out = run7z(sz, ['l', '-slt', path], what)
    files = []
    started = False
    cur = {}

    def flush():
        if started and 'Path' in cur and cur.get('Folder') != '+' and \
                not cur.get('Attributes', '').startswith('D'):
            files.append(cur['Path'])

    for line in out.splitlines():
        if line == '----------':
            started = True
            cur = {}
            continue
        if not line.strip():
            flush()
            cur = {}
            continue
        if ' = ' in line:
            k, v = line.split(' = ', 1)
            cur[k] = v
    flush()
    if not files:
        raise ReadError('the listing of %s holds no file' % what)
    return files


def expand_compressed(sz, src, outdir):
    """Expand one SZDD or single-file CAB; return the path written."""
    tmp = outdir + '.tmp'
    if os.path.isdir(tmp):
        shutil.rmtree(tmp)
    os.makedirs(tmp)
    run7z(sz, ['e', '-y', '-o' + tmp, src], os.path.basename(src))
    names = os.listdir(tmp)
    if len(names) != 1:
        raise ReadError('%s expanded to %d files, not one'
                        % (os.path.basename(src), len(names)))
    base = os.path.basename(src)
    # SZDD keeps the last character of the name in its header; 7-Zip
    # writes it back.  Take the stem from the compressed name.
    inner = names[0]
    final = (base[:-1] + inner[-1]).upper() if base.endswith('_') else inner
    dst = os.path.join(outdir, final)
    shutil.move(os.path.join(tmp, inner), dst)
    shutil.rmtree(tmp)
    return dst


def extract_nt(sz, image, system, out):
    raw = os.path.join(out, 'raw')
    os.makedirs(raw, exist_ok=True)
    run7z(sz, ['e', '-y', '-o' + raw, image] + system['members'],
          os.path.basename(image))
    for name in sorted(os.listdir(raw)):
        src = os.path.join(raw, name)
        if name.endswith('_'):
            expand_compressed(sz, src, out)
        else:
            shutil.copy2(src, os.path.join(out, name.upper()))
    shutil.rmtree(raw)
    for need in ('NTOSKRNL.EXE', 'HAL.DLL'):
        if not os.path.exists(os.path.join(out, need)):
            raise ReadError('%s not extracted from %s'
                            % (need, os.path.basename(image)))


def _listing_file(path, names):
    with open(path, 'w', newline='\r\n') as f:
        for n in sorted(set(names)):
            f.write(n + '\n')


def extract_9x(sz, image, system, out):
    raw = os.path.join(out, 'raw')
    os.makedirs(raw, exist_ok=True)
    label = os.path.basename(image)
    pat = system['setup_dir'] + '\\*'
    run7z(sz, ['x', '-y', '-o' + raw, image, pat], label)
    # The image's own file list, for what it does or does not carry
    # outside the setup CABs (a USB supplement, for one).
    names = [p.lower() for p in list7z(sz, image, label)]
    _listing_file(os.path.join(out, 'image-listing.txt'), names)
    setup = None
    for n in os.listdir(raw):
        if n.lower() == system['setup_dir'].lower():
            setup = os.path.join(raw, n)
    if setup is None:
        raise ReadError('no %s folder extracted from %s'
                        % (system['setup_dir'], label))
    cabs = sorted(n for n in os.listdir(setup) if n.lower().endswith('.cab'))
    if not cabs:
        raise ReadError('no CAB in %s of %s' % (system['setup_dir'], label))
    allfiles = os.path.join(out, 'files')
    os.makedirs(allfiles, exist_ok=True)
    listing = []
    not_cab = []
    for cab in cabs:
        # 7-Zip opens a CAB together with the volumes it continues into;
        # each file is taken from the first CAB that yields it.
        what = '%s of %s' % (cab, label)
        tmp = os.path.join(out, 'cabtmp')
        if os.path.isdir(tmp):
            shutil.rmtree(tmp)
        cabpath = os.path.join(setup, cab)
        with open(cabpath, 'rb') as f:
            magic = f.read(4)
        if magic != b'MSCF':
            # Named .cab but not a cabinet (ME's CATALOG.CAB is signed
            # catalog data): it holds no file of the set.  Recorded, so
            # that the report says so; not read as a cabinet.
            not_cab.append('%s (first bytes %s)' % (cab, magic.hex()))
            continue
        for p in list7z(sz, cabpath, what):
            listing.append(p.replace('/', '\\').split('\\')[-1].lower())
        run7z(sz, ['e', '-y', '-o' + tmp, cabpath]
              + ['*' + e for e in NINE_X_EXT], what)
        if os.path.isdir(tmp):
            for n in os.listdir(tmp):
                dst = os.path.join(allfiles, n.lower())
                if not os.path.exists(dst):
                    shutil.move(os.path.join(tmp, n), dst)
            shutil.rmtree(tmp)
    if not os.listdir(allfiles):
        raise ReadError('no VxD or driver file extracted from the CAB set '
                        'of %s' % label)
    _listing_file(os.path.join(out, 'cab-listing.txt'), listing)
    with open(os.path.join(out, 'setup.txt'), 'w', newline='\r\n') as f:
        f.write('%d CAB files in %s\n' % (len(cabs), system['setup_dir']))
        for n in not_cab:
            f.write('not a cabinet: %s\n' % n)
    shutil.rmtree(raw)


def extract_supp(sz, image, system, out, base_out):
    """A supplement on top of a base system's CAB set.

    The supplement is a self-extractor holding a self-extractor; 7-Zip
    opens both.  The base system's extracted files are copied, then the
    supplement's files of the CAB-set extensions are put over them;
    overrides.txt names those, so that analyze.py leaves out the module
    of the same name inside the base's VMM32.VXD container.
    """
    base_files = os.path.join(base_out, 'files')
    if not os.path.isdir(base_files):
        raise ReadError('its base system %s was not read' % system['base'])
    label = os.path.basename(image)
    outer = os.path.join(out, 'outer')
    run7z(sz, ['x', '-y', '-o' + outer, image], label)
    inner_exe = None
    for n in os.listdir(outer):
        if n.lower() == system['inner'].lower():
            inner_exe = os.path.join(outer, n)
    if inner_exe is None:
        raise ReadError('%s not found in %s' % (system['inner'], label))
    names = list7z(sz, inner_exe, system['inner'] + ' of ' + label)
    inner = os.path.join(out, 'inner')
    run7z(sz, ['x', '-y', '-o' + inner, inner_exe],
          system['inner'] + ' of ' + label)
    got = sorted(os.listdir(inner))
    if len(got) != len([n for n in names if '\\' not in n]):
        raise ReadError('%s of %s: %d files listed, %d extracted' % (
            system['inner'], label, len(names), len(got)))
    shutil.copytree(base_files, os.path.join(out, 'files'))
    over = []
    with open(os.path.join(out, 'supplement.txt'), 'w',
              newline='\r\n') as f:
        for n in got:
            p = os.path.join(inner, n)
            f.write('%s\t%d\t%s\n' % (n, os.path.getsize(p), sha256(p)))
            if n.lower().endswith(NINE_X_EXT):
                shutil.copy2(p, os.path.join(out, 'files', n.lower()))
                over.append(n.lower())
    _listing_file(os.path.join(out, 'overrides.txt'), over)
    for n in ('cab-listing.txt', 'image-listing.txt'):
        shutil.copy2(os.path.join(base_out, n), os.path.join(out, n))
    shutil.rmtree(outer)


def not_read(out_root, ident, reason):
    with open(os.path.join(out_root, ident + '.not-read.txt'), 'w',
              newline='\r\n') as f:
        f.write(reason + '\n')
    print('%s: not read: %s' % (ident, reason))


def extract_kit(sz, media_dir, w2kddk, w98ddk, kit, out):
    dst = os.path.join(out, 'ddk', kit['id'])
    stale = os.path.join(out, 'ddk', kit['id'] + '.not-read.txt')
    if os.path.exists(stale):
        os.remove(stale)
    if os.path.isdir(dst):
        shutil.rmtree(dst)
    os.makedirs(dst)
    try:
        _extract_kit(sz, media_dir, w2kddk, w98ddk, kit, dst)
    except ReadError as e:
        shutil.rmtree(dst, ignore_errors=True)
        not_read(os.path.join(out, 'ddk'), kit['id'], str(e))


def _check_headers(kit, dst):
    for name, want in kit.get('sha256_files', {}).items():
        h = sha256(os.path.join(dst, name))
        if h != want:
            raise ReadError('%s has SHA-256 %s, expected %s' % (name, h, want))


def _extract_kit(sz, media_dir, w2kddk, w98ddk, kit, dst):
    if kit.get('installed') == 'w2kddk':
        if not w2kddk:
            raise ReadError('no --w2kddk folder given')
        for m in kit['members']:
            src = os.path.join(w2kddk, *m.split('\\'))
            if not os.path.isfile(src):
                raise ReadError('%s not found in the installed kit' % m)
            shutil.copy2(src, os.path.join(dst, os.path.basename(src)))
        _check_headers(kit, dst)
        print('%s: copied from the installed kit' % kit['id'])
        return
    if kit.get('installed') == 'w98ddk':
        # The kit's own installer, read as an archive: 7-Zip opens the
        # self-extractor and the CABs inside it.  Nothing is run.
        if not w98ddk:
            raise ReadError('no --w98ddk folder given')
        exe = os.path.join(w98ddk, kit['installer'])
        if not os.path.isfile(exe):
            raise ReadError('%s not found' % kit['installer'])
        h = sha256(exe)
        if h != kit['sha256']:
            raise ReadError('%s has SHA-256 %s, expected %s'
                            % (kit['installer'], h, kit['sha256']))
        tmp = dst + '.tmp'
        if os.path.isdir(tmp):
            shutil.rmtree(tmp)
        run7z(sz, ['x', '-y', '-o' + tmp, exe, kit['cab']], kit['installer'])
        cab = os.path.join(tmp, *kit['cab'].split('\\'))
        if not os.path.isfile(cab):
            raise ReadError('%s not in %s' % (kit['cab'], kit['installer']))
        for member, name in kit['cab_members']:
            run7z(sz, ['e', '-y', '-o' + tmp, cab, member],
                  kit['cab'] + ' of ' + kit['installer'])
            src = os.path.join(tmp, member)
            if not os.path.isfile(src):
                raise ReadError('%s not in %s' % (member, kit['cab']))
            shutil.copy2(src, os.path.join(dst, name))
        shutil.rmtree(tmp)
        _check_headers(kit, dst)
        with open(os.path.join(dst, 'image.txt'), 'w', newline='\r\n') as f:
            f.write('%s\t%s\n' % (kit['installer'], h))
        print('%s: extracted from %s' % (kit['id'], kit['installer']))
        return
    image = find_image(media_dir, kit)
    if image is None:
        raise ReadError('image %s not found' % kit['image'])
    h = sha256(image)
    if h != kit['sha256']:
        raise ReadError('%s has SHA-256 %s, expected %s'
                        % (kit['image'], h, kit['sha256']))
    run7z(sz, ['e', '-y', '-o' + dst, image] + kit['members'],
          os.path.basename(image))
    for m in kit['members']:
        if not os.path.isfile(os.path.join(dst, m.split('\\')[-1])):
            raise ReadError('%s not extracted from %s'
                            % (m, os.path.basename(image)))
    _check_headers(kit, dst)
    with open(os.path.join(dst, 'image.txt'), 'w', newline='\r\n') as f:
        f.write('%s\t%s\n' % (os.path.basename(image), h))
    print('%s: extracted from %s' % (kit['id'], os.path.basename(image)))


def extract_system(a, s):
    out = os.path.join(a.out, s['id'])
    stale = os.path.join(a.out, s['id'] + '.not-read.txt')
    if os.path.exists(stale):
        os.remove(stale)
    if os.path.isdir(out):
        shutil.rmtree(out)
    image = find_image(a.media, s)
    if image is None:
        raise ReadError('image %s not found' % s['image'])
    h = sha256(image)
    if h != s['sha256']:
        raise ReadError('%s has SHA-256 %s, expected %s'
                        % (s['image'], h, s['sha256']))
    os.makedirs(out)
    if s['kind'] == 'nt':
        extract_nt(a.sevenzip, image, s, out)
    elif s['kind'] == '9x':
        extract_9x(a.sevenzip, image, s, out)
    elif s['kind'] == 'supp':
        extract_supp(a.sevenzip, image, s, out,
                     os.path.join(a.out, s['base']))
    else:
        raise ReadError('unknown kind %s' % s['kind'])
    with open(os.path.join(out, 'image.txt'), 'w', newline='\r\n') as f:
        f.write('%s\t%s\n' % (os.path.basename(image), h))
    print('%s: extracted from %s' % (s['id'], os.path.basename(image)))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--media', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--sevenzip', default='7z')
    ap.add_argument('--only', default='')
    ap.add_argument('--w2kddk', default='')
    ap.add_argument('--w98ddk', default='')
    a = ap.parse_args()
    os.makedirs(os.path.join(a.out, 'ddk'), exist_ok=True)
    only = set(x for x in a.only.split(',') if x)
    for s in media.SYSTEMS:
        if only and s['id'] not in only:
            continue
        try:
            extract_system(a, s)
        except ReadError as e:
            shutil.rmtree(os.path.join(a.out, s['id']), ignore_errors=True)
            not_read(a.out, s['id'], str(e))
    for k in media.KITS:
        if only and k['id'] not in only:
            continue
        extract_kit(a.sevenzip, a.media, a.w2kddk, a.w98ddk, k, a.out)


if __name__ == '__main__':
    main()
