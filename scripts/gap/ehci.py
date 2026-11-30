"""Whether each Windows 2000 image carries the EHCI driver (fact F2).

    python -I scripts/gap/ehci.py --media <folder of images> --work <dir>
        [--sevenzip <path to 7z>]

For each image of media.W2K_EHCI: whether usbehci.sys, usbport.sys and
usbhub20.sys are in I386 (as compressed files, *.SY_) and in each CAB of
I386 that holds drivers (DRIVER.CAB and any SP*.CAB); for each copy found,
its version resource, size and SHA-256.  Prints one Markdown table.  Every
7-Zip call is checked (exit code, standard error, an empty listing): an
image whose read fails is "not read: <reason>", never "absent".  Nothing
read is run.  --work is emptied per image; use a folder outside this
repository.
"""

import argparse
import os
import shutil
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import extract  # noqa: E402
import media  # noqa: E402
import pe  # noqa: E402

FILES = ('usbehci.sys', 'usbport.sys', 'usbhub20.sys')


def describe(path):
    return '%s, %d bytes, SHA-256 `%s`' % (
        pe.file_version_any(path) or 'no version', os.path.getsize(path),
        extract.sha256(path))


def read_image(sz, image, work):
    label = os.path.basename(image)
    listed = extract.list7z(sz, image, label)
    i386 = [p for p in listed if p.upper().startswith('I386\\')
            and '\\' not in p[5:]]
    if not i386:
        raise extract.ReadError('no I386 folder in %s' % label)
    names = dict((p[5:].lower(), p) for p in i386)
    cabs = sorted(n for n in names
                  if n == 'driver.cab' or (n.startswith('sp') and
                                           n.endswith('.cab')))
    want = [names[n] for n in cabs] + [
        names[f[:-1] + '_'] for f in FILES if f[:-1] + '_' in names]
    raw = os.path.join(work, 'raw')
    os.makedirs(raw)
    if want:
        extract.run7z(sz, ['e', '-y', '-o' + raw, image] + want, label)
    row = {}
    for f in FILES:
        comp = f[:-1] + '_'
        if comp in names:
            src = os.path.join(raw, os.path.basename(names[comp]))
            out = os.path.join(work, 'i386-' + f)
            os.makedirs(out)
            got = extract.expand_compressed(sz, src, out)
            row[('I386', f)] = describe(got)
        else:
            row[('I386', f)] = 'absent'
    for c in cabs:
        cab = os.path.join(raw, os.path.basename(names[c]))
        inside = set(p.replace('/', '\\').split('\\')[-1].lower()
                     for p in extract.list7z(sz, cab, c + ' of ' + label))
        for f in FILES:
            if f in inside:
                out = os.path.join(work, c + '-' + f)
                extract.run7z(sz, ['e', '-y', '-o' + out, cab, f],
                              c + ' of ' + label)
                got = [n for n in os.listdir(out) if n.lower() == f]
                if not got:
                    raise extract.ReadError('%s listed in %s but not '
                                            'extracted' % (f, c))
                row[(c.upper(), f)] = describe(os.path.join(out, got[0]))
            else:
                row[(c.upper(), f)] = 'absent'
    return [c.upper() for c in cabs], row


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--media', required=True)
    ap.add_argument('--work', required=True)
    ap.add_argument('--sevenzip', default='7z')
    a = ap.parse_args()
    print('| Image | SHA-256 | Where | ' + ' | '.join('`%s`' % f for f in FILES)
          + ' |')
    print('|---|---|---|' + '---|' * len(FILES))
    for e in media.W2K_EHCI:
        work = os.path.join(a.work, e['id'])
        if os.path.isdir(work):
            shutil.rmtree(work)
        os.makedirs(work)
        image = extract.find_image(a.media, e)
        try:
            if image is None:
                raise extract.ReadError('image %s not found' % e['image'])
            h = extract.sha256(image)
            if h != e['sha256']:
                raise extract.ReadError('SHA-256 %s, expected %s'
                                        % (h, e['sha256']))
            cabs, row = read_image(a.sevenzip, image, work)
        except extract.ReadError as err:
            print('| `%s` (%s) | | not read: %s |' % (e['image'], e['label'],
                                                    err) + ' |' * len(FILES))
            continue
        finally:
            shutil.rmtree(work, ignore_errors=True)
        for where in ['I386'] + cabs:
            print('| `%s` (%s) | `%s` | %s | ' % (e['image'], e['label'], h,
                                                  where if where != 'I386'
                                                  else '`I386\\*.SY_`') +
                  ' | '.join(row[(where, f)] for f in FILES) + ' |')


if __name__ == '__main__':
    main()
