r"""Builds the two-processor NT 4.0 base (nt40-mps2.img) from the one-processor base, on the host, no guest.

  python mkmpsbase.py --base <nt40 base.img> --media <folder with HALMPS.DLL NTKRNLMP.EXE NTDLL.DLL KERNEL32.DLL WIN32K.SYS
        from the I386 folder of the NT 4.0 CD, expanded> --out <new.img>

A uniprocessor install holds uniprocessor NTDLL.DLL, KERNEL32.DLL and WIN32K.SYS (the CD's are the multiprocessor ones);
the multiprocessor kernel refuses them (STOP c0000249), and the running system cannot replace NTDLL.DLL (Session Manager has
it mapped), so the files are written into the FAT16 partition of a copy of the image with mtools under WSL. The result
boots the MPS multiprocessor HAL and kernel by default; boot.ini has no uniprocessor entry, because the multiprocessor
user-mode files do not run on the uniprocessor kernel. Every written file is read back and compared.
"""
import argparse
import hashlib
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

OFFSET = 32256
ARC = r'multi(0)disk(0)rdisk(0)partition(1)\WINNT'
FILES = (('HALMPS.DLL', 'halmps.dll'), ('NTKRNLMP.EXE', 'ntkrnlmp.exe'), ('NTDLL.DLL', 'ntdll.dll'),
         ('KERNEL32.DLL', 'kernel32.dll'), ('WIN32K.SYS', 'win32k.sys'))


def wsl(path):
    p = Path(path).resolve().as_posix()
    return '/mnt/' + p[0].lower() + p[2:]


def run(*args):
    r = subprocess.run(['wsl', '-e'] + list(args), capture_output=True)
    if r.returncode:
        sys.exit('failed: %s\n%s' % (' '.join(args), r.stderr.decode(errors='replace')))
    return r.stdout


def sha(data):
    return hashlib.sha256(data).hexdigest()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for k in ('base', 'media', 'out'):
        p.add_argument('--' + k, required=True)
    a = p.parse_args()
    out = Path(a.out)
    if out.exists():
        sys.exit('refusing to overwrite ' + a.out)
    shutil.copyfile(a.base, out)
    img = '%s@@%d' % (wsl(out), OFFSET)
    sys32 = '::/WINNT/system32/'
    media = Path(a.media)
    for src, dst in FILES:
        run('mcopy', '-o', '-m', '-i', img, wsl(media / src), sys32 + dst)
    want_boot = ('[boot loader]\r\ntimeout=5\r\ndefault=' + ARC + '\r\n[operating systems]\r\n'
                 + ARC + '="Windows NT Workstation Version 4.00 (MPS multiprocessor HAL)" /KERNEL=NTKRNLMP.EXE /HAL=HALMPS.DLL\r\n').encode('ascii')
    # A private temporary file: nothing next to <out> is created, overwritten or deleted.
    with tempfile.TemporaryDirectory() as tmp:
        boot = Path(tmp) / 'boot.ini'
        boot.write_bytes(want_boot)
        run('mattrib', '-i', img, '-r', '-s', '-h', '::/boot.ini')
        run('mcopy', '-o', '-i', img, wsl(boot), '::/boot.ini')
        run('mattrib', '-i', img, '+r', '+s', '+h', '::/boot.ini')
    bad = 0
    for src, dst in FILES:
        got = run('mcopy', '-i', img, sys32 + dst, '-')
        want = (media / src).read_bytes()
        ok = sha(got) == sha(want)
        bad += not ok
        print('%s %s %s' % ('OK  ' if ok else 'DIFF', dst, sha(got)))
    listing = run('mdir', '-i', img, sys32).decode('latin-1').lower().splitlines()
    for _, dst in FILES:
        stem, ext = dst.split('.')
        n = sum(1 for l in listing if l.split()[:2] == [stem, ext] or (l.startswith(dst + ' ') or (' ' + dst + ' ') in l))
        if n != 1:
            print('DIFF %s listed %d times' % (dst, n))
            bad += 1
    got_boot = run('mcopy', '-i', img, '::/boot.ini', '-')
    ok = got_boot == want_boot
    bad += not ok
    print('%s boot.ini %s' % ('OK  ' if ok else 'DIFF', sha(got_boot)))
    if bad:
        sys.exit(1)
    print('IMAGE %s %s' % (out, sha(out.read_bytes())))


main()
