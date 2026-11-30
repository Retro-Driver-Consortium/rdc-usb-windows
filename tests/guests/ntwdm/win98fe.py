"""Windows 98 first edition installed on an empty disk, headless, by Setup's
batch mode, for the reference readings of the WDM shim's test driver on
Windows 98 first edition (docs/testing/ntwdm-win98-reference.md).

  python win98fe.py setup  --src WIN98 --bootimg BOOT.IMG --sys SYS.COM
                           --keys KEYS.CSV --image NAME --dir DIR --port N
  python win98fe.py resume --dir DIR --port N
  python win98fe.py finish --dir DIR

WIN98 holds the files of the first edition's CD folder WIN98, extracted
beforehand. The first edition's retail CD carries no boot image, so the
disk is made bootable from a copy of another MS-DOS 7.1 boot floppy, BOOT.IMG
(the Windows 98 SE CD's boot image), and its SYS.COM (from that floppy's
EBD.CAB): the copy's CONFIG.SYS and AUTOEXEC.BAT are replaced so that it
boots once, writes the standard master boot code (FDISK /MBR, the partition
table kept) and the system (SYS C:), and reports on COM1. Setup then runs
from C: and replaces the system files with the first edition's own.

The disk (DIR\\disk.img, raw, 1,000 MB in whole cylinders of 255 heads and
63 sectors): one FAT16 partition at sector 63, type 0x0E, holding the CD
folder as C:\\WIN98, C:\\HIMEM.SYS from the floppy, a CONFIG.SYS and an
AUTOEXEC.BAT that runs C:\\WIN98\\SETUP C:\\MSBATCH.INF once, and
C:\\MSBATCH.INF. The product key is read inside this process from the row
of KEYS.CSV whose "image" column is NAME and written only into that file on
the disk; it is never printed or logged. `finish` deletes C:\\MSBATCH.INF
and Setup's copy C:\\WINDOWS\\MSBATCH.INF and zeroes every free cluster
and the slack of every file, so that no deleted copy stays on the disk;
Windows itself keeps the product id in its registry.

The machine is the reading's (wdm98.py's start: vm9x.MACHINE, no network,
standard VGA, isa-debugcon, the disk on IDE 0), so that the readings find
no new hardware. QEMU is left running after `setup` and `resume` for the
rest of Setup, driven by hand with vm9x.py --port N keys and shot; its PID
is in DIR\\qemu.pid. Python 3 with pyfatfs; qemu-system-x86_64 on PATH, or
--qemu.
"""

import argparse
import csv
import glob
import os
import shutil
import struct
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'rdcu-9x'))
import vm9x  # noqa: E402
from pyfatfs.PyFat import PyFat  # noqa: E402
from pyfatfs.PyFatFS import PyFatFS  # noqa: E402

HEADS, SPT, START = 255, 63, 63

BATCH = [
    '[Setup]',
    'Express=1',
    'InstallDir="C:\\WINDOWS"',
    'InstallType=1',
    'EBD=0',
    'ChangeDir=0',
    'OptionalComponents=1',
    'Network=0',
    'CCP=0',
    'CleanBoot=0',
    'Display=0',
    'DevicePath=0',
    'NoDirWarn=1',
    'PenWinWarning=0',
    'Uninstall=0',
    'VRC=0',
    'NoPrompt2Boot=1',
    'TimeZone="Greenwich"',
    '@KEY@',
    '',
    '[NameAndOrg]',
    'Name="RDC"',
    'Org="RDC"',
    'Display=0',
    '',
    # Without names that differ, Setup stops for them even with no network.
    '[Network]',
    'ComputerName="RDC98"',
    'Workgroup="WORKGROUP"',
    'Display=0',
    '',
]

# The floppy's CD driver lines and files are dropped; JO.SYS too, which on
# the CD's image offers to boot from the hard disk instead.
FLOPPY_DROP = ['JO.SYS', 'EBD.CAB', 'ASPI2DOS.SYS', 'ASPI4DOS.SYS', 'ASPI8DOS.SYS',
               'ASPI8U2.SYS', 'ASPICD.SYS', 'BTCDROM.SYS', 'BTDOSM.SYS', 'FLASHPT.SYS',
               'OAKCDROM.SYS', 'MSCDEX.EXE', 'FINDCD.EXE', 'EXTRACT.EXE']

CONFIG = b'DEVICE=C:\\HIMEM.SYS\r\nFILES=40\r\nBUFFERS=20\r\n'
AUTOEXEC = (b'@ECHO OFF\r\nIF EXIST C:\\WINDOWS\\WIN.COM GOTO DONE\r\n'
            b'C:\\WIN98\\SETUP C:\\MSBATCH.INF /IS /IQ /IW\r\n:DONE\r\n')


def chs(lba):
    c, r = divmod(lba, HEADS * SPT)
    h, s = divmod(r, SPT)
    if c > 1023:
        c, h, s = 1023, HEADS - 1, SPT - 1
    return bytes([h, ((c >> 2) & 0xC0) | (s + 1), c & 0xFF])


def read_key(keys, image):
    with open(keys, newline='', encoding='utf-8', errors='replace') as f:
        for row in csv.DictReader(f):
            if row.get('image', '').strip() == image:
                return row.get('key', '').strip()
    raise SystemExit('no row for that image in the key file')


def make_disk(path, mb, src, files):
    total = mb * 2048 // (HEADS * SPT) * (HEADS * SPT)
    psize = total - START
    tmp = path + '.part'
    with open(tmp, 'wb') as f:
        f.truncate(psize * 512)
    pf = PyFat()
    pf.mkfs(tmp, PyFat.FAT_TYPE_FAT16, size=psize * 512, label='WIN98')
    pf.close()
    with open(tmp, 'r+b') as f:
        bs = bytearray(f.read(512))
        bs[0x15] = 0xF8
        struct.pack_into('<HHI', bs, 0x18, SPT, HEADS, START)
        bs[0x24] = 0x80
        f.seek(0)
        f.write(bs)
    fs = PyFatFS(tmp)
    fs.makedirs('/WIN98', recreate=True)
    for p in sorted(glob.glob(os.path.join(src, '*'))):
        if os.path.isfile(p):
            with open(p, 'rb') as s:
                fs.writebytes('/WIN98/' + os.path.basename(p).upper(), s.read())
    for n, data in files.items():
        fs.writebytes(n, data)
    fs.close()
    # The partition table alone; the boot code is written by FDISK /MBR.
    mbr = bytearray(512)
    mbr[440:444] = b'RDC8'
    mbr[446:462] = bytes([0x80]) + chs(START) + bytes([0x0E]) + chs(total - 1) + \
        struct.pack('<II', START, psize)
    mbr[510:512] = b'\x55\xaa'
    with open(path, 'wb') as out, open(tmp, 'rb') as s:
        out.write(mbr)
        out.write(b'\0' * (START - 1) * 512)
        shutil.copyfileobj(s, out, 1 << 20)
        out.truncate(total * 512)
    os.remove(tmp)


def make_floppy(path, bootimg, syscom):
    shutil.copyfile(bootimg, path)
    os.chmod(path, 0o644)
    fs = PyFatFS(path)
    for n in FLOPPY_DROP:
        if fs.exists('/' + n):
            fs.remove('/' + n)
    fs.writebytes('/CONFIG.SYS', b'DEVICE=A:\\HIMEM.SYS\r\nFILES=40\r\nBUFFERS=20\r\n')
    with open(syscom, 'rb') as s:
        fs.writebytes('/SYS.COM', s.read())
    fs.writebytes('/AUTOEXEC.BAT', b'@ECHO OFF\r\nA:\\FDISK.EXE /MBR\r\nA:\\SYS.COM C:\r\n'
                  b'ECHO RD SYSDONE>COM1\r\n')
    himem = fs.readbytes('/HIMEM.SYS')
    fs.close()
    return himem


def start(a, tag, floppy=None):
    d = a.dir
    args = list(vm9x.MACHINE) + [
        '-name', 'rdcuw98fe-' + tag, '-nic', 'none',
        '-vga', 'none', '-device', 'VGA,id=rdvga,addr=0x2',
        '-display', 'none', '-vnc', '127.0.0.1:%d' % (a.port + 1 - 5900),
        '-qmp', 'tcp:127.0.0.1:%d,server=on,wait=off' % a.port,
        '-monitor', 'none', '-parallel', 'none',
        '-serial', 'file:' + os.path.join(d, 'serial-%s.log' % tag),
        '-chardev', 'file,id=dbg,path=' + os.path.join(d, 'debugcon-%s.log' % tag),
        '-device', 'isa-debugcon,iobase=0xe9,chardev=dbg',
        '-drive', 'if=none,id=hd0,format=raw,file=' + os.path.join(d, 'disk.img'),
        '-device', 'ide-hd,drive=hd0,bus=ide.0,unit=0']
    if getattr(a, 'icount', None) is not None:
        args += ['-icount', 'shift=%d' % a.icount]
    if floppy:
        args += ['-drive', 'if=floppy,index=0,format=raw,file=' + floppy, '-boot', 'order=a']
    else:
        args += ['-boot', 'order=c']
    out = open(os.path.join(d, 'qemu-%s.out' % tag), 'wb')
    flags = 0x00000008 | 0x00000200 if os.name == 'nt' else 0
    p = subprocess.Popen([a.qemu] + args, stdout=out, stderr=subprocess.STDOUT,
                         stdin=subprocess.DEVNULL, creationflags=flags)
    with open(os.path.join(d, 'qemu.pid'), 'a') as f:
        f.write('%s %d\n' % (tag, p.pid))
    print('started %s pid %d' % (tag, p.pid), flush=True)
    return p


def wait_serial(path, text, limit):
    t = time.time()
    while time.time() - t < limit:
        if os.path.exists(path):
            with open(path, 'rb') as f:
                if text in f.read():
                    return True
        time.sleep(2)
    return False


def setup(a):
    d = a.dir
    if os.path.exists(os.path.join(d, 'disk.img')):
        raise SystemExit('%s holds a disk already' % d)
    os.makedirs(os.path.join(d, 'screens'), exist_ok=True)
    flop = os.path.join(d, 'sysfd.img')
    himem = make_floppy(flop, a.bootimg, a.sys)
    key = read_key(a.keys, a.image)
    lines = [('ProductKey="%s"' % key) if l == '@KEY@' else l for l in BATCH]
    batch = ('\r\n'.join(lines) + '\r\n').encode('ascii')
    key = lines = None
    make_disk(os.path.join(d, 'disk.img'), a.mb, a.src,
              {'/HIMEM.SYS': himem, '/CONFIG.SYS': CONFIG, '/AUTOEXEC.BAT': AUTOEXEC,
               '/MSBATCH.INF': batch})
    batch = None
    p = start(a, 'sys', flop)
    ok = wait_serial(os.path.join(d, 'serial-sys.log'), b'RD SYSDONE', 300)
    time.sleep(3)
    vm9x.qmp(a.port, 'quit', allow_error=True)
    p.wait(30)
    os.remove(flop)
    if not ok:
        raise SystemExit('SYS C: did not report; see serial-sys.log')
    start(a, 'setup')


def finish(a):
    disk = os.path.join(a.dir, 'disk.img')
    off = START * 512
    part = disk + '.part'
    # pyfatfs opens a file system image, not a disk: the partition is
    # worked on in place through a view written back after.
    with open(disk, 'rb') as f, open(part, 'wb') as o:
        f.seek(off)
        shutil.copyfileobj(f, o, 1 << 20)
    fs = PyFatFS(part)
    for p in ('/MSBATCH.INF', '/WINDOWS/MSBATCH.INF'):
        if fs.exists(p):
            fs.remove(p)
    slack = []
    bpc = fs.fs.bytes_per_cluster
    for p in fs.walk.files('/'):
        e = fs._get_dir_entry(p)
        if e.filesize and e.filesize % bpc:
            last = list(fs.fs.get_cluster_chain(e.get_cluster()))[-1]
            slack.append((fs.fs.get_data_cluster_address(last) + e.filesize % bpc,
                          bpc - e.filesize % bpc))
    fs.close()
    with open(part, 'r+b') as f:
        bs = f.read(512)
        bps, spc, res, nfat, nroot = struct.unpack_from('<HBHBH', bs, 11)
        tot = struct.unpack_from('<H', bs, 19)[0] or struct.unpack_from('<I', bs, 32)[0]
        fatsz = struct.unpack_from('<H', bs, 22)[0]
        f.seek(res * bps)
        fat = f.read(fatsz * bps)
        data = (res + nfat * fatsz + nroot * 32 // bps) * bps
        nclus = (tot - data // bps) // spc
        zero = bytes(spc * bps)
        n = 0
        for c in range(2, nclus + 2):
            if struct.unpack_from('<H', fat, c * 2)[0] == 0:
                f.seek(data + (c - 2) * spc * bps)
                f.write(zero)
                n += 1
        for adr, ln in slack:
            f.seek(adr)
            f.write(bytes(ln))
    with open(part, 'rb') as s, open(disk, 'r+b') as f:
        f.seek(off)
        shutil.copyfileobj(s, f, 1 << 20)
    os.remove(part)
    print('%d free clusters zeroed' % n)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--qemu', default=os.environ.get('RDCU_QEMU', 'qemu-system-x86_64'))
    sub = ap.add_subparsers(dest='cmd', required=True)
    s = sub.add_parser('setup')
    for o in ('--src', '--bootimg', '--sys', '--keys', '--image', '--dir'):
        s.add_argument(o, required=True)
    s.add_argument('--port', type=int, required=True)
    s.add_argument('--mb', type=int, default=1000)
    s = sub.add_parser('resume')
    s.add_argument('--dir', required=True)
    s.add_argument('--port', type=int, required=True)
    s.add_argument('--icount', type=int, help='QEMU -icount shift=N, the guest clock slowed')
    s = sub.add_parser('finish')
    s.add_argument('--dir', required=True)
    a = ap.parse_args()
    a.dir = os.path.abspath(a.dir)
    if a.cmd == 'setup':
        setup(a)
    elif a.cmd == 'resume':
        n = 1
        while os.path.exists(os.path.join(a.dir, 'serial-resume%d.log' % n)):
            n += 1
        start(a, 'resume%d' % n)
    else:
        finish(a)


if __name__ == '__main__':
    sys.exit(main())
