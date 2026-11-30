"""Base guest images of Windows 98 SE and Windows 2000 for the EHCI driver's
readings (design record 0015, section 9.2), made from the install CD by
each system's own unattended Setup, headless, and their smoke start. See
README.md.

  baseimg.py disk98    --src WIN98 --out DISK.raw [--mb 2048]
  baseimg.py floppy98  --boot BOOT.IMG --out FLOPPY.img
  baseimg.py floppy2k  --out FLOPPY.img
  baseimg.py start     --disk DISK --dir DIR --port N --tag TAG
                       --system 98|2000 [--floppy IMG] [--cdrom ISO]
                       [--boot once=a|once=d] [--ich9] [--medium FOLDER]
  baseimg.py typekey   --keys KEYS.CSV --image NAME --port N
  baseimg.py keycheck  --keys KEYS.CSV --image NAME --disk DISK
  baseimg.py scrub     --disk DISK.raw
  baseimg.py finish    --disk DISK.raw --out BASE.qcow2

The shot, keys, type, run, ukeys, utype, plug, unplug, hmp and quit
commands of ../rdcu-9x/vm9x.py drive a guest started here (the same QMP
and VNC ports). Python 3 standard library only; qemu-system-i386 and
qemu-img on PATH, or RDCU_QEMU naming qemu-system-i386.

The product key. Neither answer file carries one: Setup stops at its
product key page, and typekey reads the key from the user's key file (the
row whose "image" column is NAME) inside its own process and sends it to
the guest as key presses over QMP. It is never printed, logged, written to
a file or put on a command line. keycheck counts, without showing it, how
often the key's characters appear in a disk image, as a check that no
answer file or log copy of it was left.
"""

import argparse
import csv
import hashlib
import json
import os
import shutil
import socket
import struct
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'nt'))
sys.path.insert(0, os.path.join(HERE, '..', 'rdcu-9x'))
import floppy  # noqa: E402
import vm9x  # noqa: E402

# 98 SE: vm9x.py's machine (xHCI98's 98 SE and ME launchers, reading E0).
# 2000: the profile 2000 of ../rdcu-nt/run_rdcu.py, the machine xHCI98's
# 2000 image runs on (Standard PC HAL: no ACPI, no local APIC).
MACHINES = {
    '98': ['-machine', 'pc', '-cpu', 'pentium3', '-m', '256',
           '-vga', 'none', '-device', 'VGA,id=rdvga,addr=0x2'],
    '2000': ['-machine', 'pc,acpi=off', '-cpu', 'pentium3,-apic', '-m', '512',
             '-rtc', 'base=localtime',
             '-vga', 'none', '-device', 'cirrus-vga,id=rdvga,addr=0x2'],
}

# The ICH9 set of record 0015, section 9.2: the EHCI at 00:1D.7 with its
# three UHCI companions at 00:1D.0 to 1D.2, as the EHCI branch's
# vm9x.py --controller ich9 gives it. The EHCI's id is xh, so that
# vm9x.py's plug puts a device on its bus.
ICH9 = ['-device', 'ich9-usb-ehci1,id=xh,addr=1d.7,multifunction=on',
        '-device', 'ich9-usb-uhci1,masterbus=xh.0,firstport=0,addr=1d.0,multifunction=on',
        '-device', 'ich9-usb-uhci2,masterbus=xh.0,firstport=2,addr=1d.1,multifunction=on',
        '-device', 'ich9-usb-uhci3,masterbus=xh.0,firstport=4,addr=1d.2,multifunction=on']


# ---------------------------------------------------------------- 98 SE disk

SPT = 63


def bios_heads(sectors):
    """The heads SeaBIOS's LBA translation gives a disk of this size (QEMU
    picks that translation for a disk over 1024 cylinders)."""
    sect = sectors // SPT
    h = sect // 1024
    for n in (16, 32, 64, 128):
        if h <= n:
            return n
    return 255


def chs(lba, heads):
    c, r = divmod(lba, heads * SPT)
    h, s = divmod(r, SPT)
    if c > 1023:
        c, h, s = 1023, heads - 1, SPT - 1
    else:
        s += 1
    return bytes([h, s | ((c >> 2) & 0xC0), c & 0xFF])


def name83(name):
    base = name.upper()
    stem, _, ext = base.partition('.')
    if not stem or len(stem) > 8 or len(ext) > 3 or '.' in ext:
        raise ValueError('not an 8.3 name: ' + name)
    return stem.ljust(8).encode('ascii') + ext.ljust(3).encode('ascii')


def dirent(n83, attr, cluster, size):
    e = bytearray(32)
    e[0:11] = n83
    e[11] = attr
    # A fixed time stamp, so that the disk depends on the files alone.
    day = (19 << 9) | (4 << 5) | 23
    struct.pack_into('<HHHHHHHI', e, 14, 12 << 11, day, day, 0, 12 << 11, day, cluster, size)
    return e


def disk98(a):
    """A raw disk: an MBR with one active FAT16 partition and no boot code
    (FDISK /MBR on the setup floppy writes it), the partition holding the
    CD's WIN98 folder as C:\\WIN98, so that Setup runs from the hard disk
    and Windows finds its own files there afterwards."""
    total_mb = a.mb
    sectors = total_mb * 2048
    heads = bios_heads(sectors)
    cyl = sectors // (heads * SPT)
    end = cyl * heads * SPT                      # whole cylinders
    start = SPT
    psize = end - start
    spc = 64                                     # 32 KB clusters
    rsv, nfat, nroot = 1, 2, 512
    clusters = 0
    fatsz = 1
    while True:
        data = psize - rsv - nfat * fatsz - nroot * 32 // 512
        clusters = data // spc
        need = ((clusters + 2) * 2 + 511) // 512
        if need <= fatsz:
            break
        fatsz = need
    if not 4085 <= clusters < 65525:
        raise SystemExit('%d clusters: not a FAT16 size; choose another --mb' % clusters)
    files = []
    for n in sorted(os.listdir(a.src)):
        p = os.path.join(a.src, n)
        if os.path.isfile(p):
            files.append((name83(n), p))
    bpc = spc * 512
    fat = [0xFFF8, 0xFFFF]
    nxt = [2]

    def alloc(nbytes):
        n = max(1, (nbytes + bpc - 1) // bpc)
        first = nxt[0]
        for i in range(n):
            fat.append(first + i + 1 if i < n - 1 else 0xFFFF)
        nxt[0] += n
        return first, n

    sub_bytes = (len(files) + 2) * 32
    sub_first, _ = alloc(sub_bytes)
    placed = []
    for n83, p in files:
        size = os.path.getsize(p)
        if size:
            first, _ = alloc(size)
        else:
            first = 0
        placed.append((n83, p, first, size))
    if nxt[0] - 2 > clusters:
        raise SystemExit('the files do not fit')
    root = bytearray(nroot * 32)
    root[0:11] = b'WIN98      '
    root[11] = 0x08
    root[32:64] = dirent(b'WIN98      ', 0x10, sub_first, 0)
    sub = bytearray(((sub_bytes + bpc - 1) // bpc) * bpc)
    sub[0:32] = dirent(b'.          ', 0x10, sub_first, 0)
    sub[32:64] = dirent(b'..         ', 0x10, 0, 0)
    for i, (n83, p, first, size) in enumerate(placed):
        sub[(i + 2) * 32:(i + 3) * 32] = dirent(n83, 0x20, first, size)
    bs = bytearray(512)
    bs[0:3] = b'\xEB\x3C\x90'
    bs[3:11] = b'MSWIN4.1'
    tot16 = psize if psize < 0x10000 else 0
    struct.pack_into('<HBHBHHBHHHII', bs, 11, 512, spc, rsv, nfat, nroot, tot16, 0xF8,
                     fatsz, SPT, heads, start, psize if not tot16 else 0)
    struct.pack_into('<BBBI', bs, 36, 0x80, 0, 0x29, 0x52444339)
    bs[43:54] = b'NO NAME    '
    bs[54:62] = b'FAT16   '
    bs[62:64] = b'\xEB\xFE'
    bs[510:512] = b'\x55\xAA'
    mbr = bytearray(512)
    mbr[440:444] = b'RDC9'
    mbr[446:462] = bytes([0x80]) + chs(start, heads) + bytes([0x06]) + chs(end - 1, heads) + \
        struct.pack('<II', start, psize)
    mbr[510:512] = b'\x55\xAA'
    fatb = bytearray(fatsz * 512)
    for i, v in enumerate(fat):
        struct.pack_into('<H', fatb, i * 2, v)
    part = start * 512
    datao = part + (rsv + nfat * fatsz) * 512 + nroot * 32
    with open(a.out, 'wb') as f:
        f.truncate(sectors * 512)
        f.write(mbr)
        f.seek(part)
        f.write(bs)
        for k in range(nfat):
            f.seek(part + (rsv + k * fatsz) * 512)
            f.write(fatb)
        f.seek(part + (rsv + nfat * fatsz) * 512)
        f.write(root)
        f.seek(datao + (sub_first - 2) * bpc)
        f.write(sub)
        for n83, p, first, size in placed:
            if size:
                f.seek(datao + (first - 2) * bpc)
                with open(p, 'rb') as s:
                    shutil.copyfileobj(s, f, 1 << 20)
    print(json.dumps({'disk_mb': total_mb, 'heads': heads, 'spt': SPT, 'cylinders': cyl,
                      'partition_start': start, 'partition_sectors': psize,
                      'cluster_bytes': bpc, 'clusters': clusters, 'fat_sectors': fatsz,
                      'files': len(files)}, indent=1))


# ---------------------------------------------------------------- floppies

# Setup's batch file for 98 SE (MSBATCH.INF, the form of the Windows 98
# Resource Kit's Batch 98 tool), with no product key: Setup stops at its
# key page and typekey types it there.
MSBATCH = """[BatchSetup]
Version=3.0 (32-bit)

[Version]
Signature = "$CHICAGO$"
AdvancedINF=2.5

[Setup]
Express=1
InstallDir="C:\\WINDOWS"
InstallType=1
EBD=0
ShowEula=0
ChangeDir=0
OptionalComponents=1
Network=0
System=0
CCP=0
CleanBoot=0
Display=0
DevicePath=0
NoDirWarn=1
TimeZone="Greenwich"
Uninstall=0
VRC=0
NoPrompt2Boot=1

[System]
Locale=L0409
SelectedKeyboard=KEYBOARD_00000409

[NameAndOrg]
Name="RDC"
Org="RDC"
Display=0

[Network]
ComputerName="RDC98"
Workgroup="WORKGROUP"
Display=0
"""

CONFIG98 = 'DEVICE=A:\\HIMEM.SYS\r\nFILES=40\r\nBUFFERS=20\r\n'
# FDISK /MBR writes the boot code the disk was made without; SMARTDRV is
# what 98 SE Setup asks for when it runs from MS-DOS; then Setup, from the
# hard disk, with the batch file. /IS: no ScanDisk. /IE: no startup disk
# page. /IM: no memory check.
AUTOEXEC98 = ('@ECHO OFF\r\nA:\\FDISK.EXE /MBR\r\nC:\\WIN98\\SMARTDRV.EXE\r\n'
              'C:\\WIN98\\SETUP.EXE A:\\MSBATCH.INF /IS /IE /IM\r\n')

# Kept from the CD's boot floppy: the system and what the batch above runs.
# Left out: JO.SYS (its "boot from CD or hard disk" menu), the CD drivers,
# EBD.CAB and the rest.
KEEP98 = ['IO.SYS', 'MSDOS.SYS', 'COMMAND.COM', 'HIMEM.SYS', 'FDISK.EXE']


def floppy98(a):
    work = a.out + '.files'
    os.makedirs(work, exist_ok=True)
    paths = []
    for n in KEEP98:
        p = os.path.join(work, n)
        try:
            data = floppy.get(a.boot, n)
        except KeyError:
            raise SystemExit('%s not on the boot floppy' % n)
        with open(p, 'wb') as f:
            f.write(data)
        paths.append(p)
    for n, text in (('CONFIG.SYS', CONFIG98), ('AUTOEXEC.BAT', AUTOEXEC98),
                    ('MSBATCH.INF', MSBATCH.replace('\n', '\r\n'))):
        p = os.path.join(work, n)
        with open(p, 'wb') as f:
            f.write(text.encode('ascii'))
        paths.append(p)
    # IO.SYS first and contiguous from the first data cluster, as the boot
    # sector loads it; the CD floppy's own boot sector, whose BPB is the
    # standard 1.44 MB one floppy.py writes.
    floppy.make(a.out, paths, label='RDC98SET')
    with open(a.boot, 'rb') as f:
        boot = f.read(512)
    with open(a.out, 'r+b') as f:
        mine = f.read(512)
        if boot[11:24] != mine[11:24]:
            raise SystemExit('the boot floppy is not a standard 1.44 MB FAT12 image')
        f.seek(0)
        f.write(boot)
        # IO.SYS and MSDOS.SYS hidden, system and read-only, as SYS leaves them
        f.seek(floppy.ROOT_START * 512 + 32 + 11)
        f.write(b'\x07')
        f.seek(floppy.ROOT_START * 512 + 64 + 11)
        f.write(b'\x07')
    shutil.rmtree(work)
    print('written %s' % a.out)


# Windows 2000's answer file, WINNT.SIF on a floppy read by Setup started
# from the CD, with no product key (typekey types it at Setup's page).
# The disk is partitioned and formatted by Setup itself (AutoPartition, FAT
# kept: FAT32 on this size, readable on the host). The administrator's
# password is empty and the first logon is automatic; the copy of the
# answer file Setup keeps is deleted at that logon.
WINNT_SIF = """[Data]
AutoPartition=1
MsDosInitiated="0"
UnattendedInstall="Yes"

[Unattended]
UnattendMode=FullUnattended
OemSkipEula=Yes
OemPreinstall=No
TargetPath=\\WINNT
FileSystem=LeaveAlone
WaitForReboot=No
NoWaitAfterTextMode=1
NoWaitAfterGUIMode=1

[GuiUnattended]
AdminPassword=*
EncryptedAdminPassword=No
AutoLogon=Yes
AutoLogonCount=1
OEMSkipRegional=1
OemSkipWelcome=1
TimeZone=85

[UserData]
FullName="RDC"
OrgName="RDC"
ComputerName=RDC2K

[Display]
BitsPerPel=16
Xresolution=800
YResolution=600

[RegionalSettings]
LanguageGroup=1

[Identification]
JoinWorkgroup=WORKGROUP

[Networking]
InstallDefaultComponents=Yes

[GuiRunOnce]
"cmd /c del /f %SystemRoot%\\system32\\$winnt$.inf"
"""


def floppy2k(a):
    work = a.out + '.files'
    os.makedirs(work, exist_ok=True)
    p = os.path.join(work, 'WINNT.SIF')
    with open(p, 'wb') as f:
        f.write(WINNT_SIF.replace('\n', '\r\n').encode('ascii'))
    floppy.make(a.out, [p], label='RDC2KSIF')
    shutil.rmtree(work)
    print('written %s' % a.out)


# ---------------------------------------------------------------- QEMU

def default_qemu():
    q = os.environ.get('RDCU_QEMU')
    if q:
        return q
    return shutil.which('qemu-system-i386') or 'qemu-system-i386'


def start(a):
    d = os.path.abspath(a.dir)
    os.makedirs(d, exist_ok=True)
    fmt = 'qcow2' if a.disk.lower().endswith('.qcow2') else 'raw'
    args = list(MACHINES[a.system]) + [
        '-name', 'rdcbase-' + a.tag, '-nic', 'none',
        '-display', 'none', '-vnc', '127.0.0.1:%d' % (a.port + 1 - 5900),
        '-qmp', 'tcp:127.0.0.1:%d,server=on,wait=off' % a.port,
        '-monitor', 'none', '-parallel', 'none',
        '-serial', 'file:' + os.path.join(d, 'serial-%s.log' % a.tag),
        '-drive', 'if=none,id=hd0,format=%s,file=%s' % (fmt, os.path.abspath(a.disk)),
        '-device', 'ide-hd,drive=hd0,bus=ide.0,unit=0']
    if a.medium:
        args += ['-drive', 'if=none,id=md0,format=raw,snapshot=on,file=fat:16:' + os.path.abspath(a.medium),
                 '-device', 'ide-hd,drive=md0,bus=ide.0,unit=1']
    if a.cdrom:
        args += ['-drive', 'if=none,id=cd0,media=cdrom,readonly=on,file=' + os.path.abspath(a.cdrom),
                 '-device', 'ide-cd,drive=cd0,bus=ide.1,unit=0']
    if a.floppy:
        args += ['-drive', 'if=floppy,index=0,format=raw,file=' + os.path.abspath(a.floppy)]
    if a.ich9:
        args += ICH9
    args += ['-boot', (a.boot + ',order=c') if a.boot else 'order=c']
    for port in (a.port, a.port + 1):
        s = socket.socket()
        try:
            s.bind(('127.0.0.1', port))
        except OSError:
            raise SystemExit('port %d is in use' % port)
        finally:
            s.close()
    with open(os.path.join(d, 'cmdline-%s.txt' % a.tag), 'w') as f:
        f.write(subprocess.list2cmdline([a.qemu] + args) + '\n')
    out = open(os.path.join(d, 'qemu-%s.out' % a.tag), 'wb')
    flags = 0x00000008 | 0x00000200 if os.name == 'nt' else 0
    p = subprocess.Popen([a.qemu] + args, stdout=out, stderr=subprocess.STDOUT,
                         stdin=subprocess.DEVNULL, creationflags=flags)
    with open(os.path.join(d, 'qemu.pid'), 'a') as f:
        f.write('%s %d\n' % (a.tag, p.pid))
    t = time.time()
    while time.time() - t < 600:
        try:
            vm9x.qmp(a.port, 'query-status', timeout=5)
            break
        except Exception:
            if p.poll() is not None:
                raise SystemExit('QEMU ended at start; see qemu-%s.out' % a.tag)
            time.sleep(1)
    print('started %s pid %d, QMP %d, VNC %d' % (a.tag, p.pid, a.port, a.port + 1))


# ---------------------------------------------------------------- the key

def read_key(path, image):
    with open(path, newline='', encoding='utf-8', errors='replace') as f:
        for row in csv.DictReader(f):
            if row.get('image', '').strip() == image:
                k = row.get('key', '').strip()
                if k:
                    return k
    raise SystemExit('no key for that image in the key file')


def typekey(a):
    """The key's letters and digits, without its dashes: both Setups' key
    pages are five boxes that move on by themselves after five characters."""
    k = read_key(a.keys, a.image)
    chars = [c for c in k if c.isalnum()]
    k = None
    if a.clear:
        # A second try after Setup refused what arrived, with the focus in
        # the first box: Tab four times to the last box, then Backspace,
        # which on 2000's page empties a box and then moves back to the box
        # before it, until all five are empty and the focus is in the first.
        for kk in ['tab'] * 4 + ['end'] + ['backspace'] * 30:
            vm9x.send_codes(a.port, [kk])
            time.sleep(0.1)
    for c in chars:
        vm9x.send_codes(a.port, vm9x.char_codes(c.upper()))
        time.sleep(a.gap)
    n = len(chars)
    chars = None
    print('typed %d characters' % n)


def keycheck(a):
    """How often the key appears in the disk (raw, or qcow2 converted to a
    temporary raw file next to it), with and without its dashes, in ASCII
    and UTF-16; the count only."""
    k = read_key(a.keys, a.image)
    forms = set()
    for s in (k, k.replace('-', '')):
        for v in (s.upper(), s.lower()):
            forms.add(v.encode('ascii'))
            forms.add(v.encode('utf-16-le'))
    k = None
    path = a.disk
    tmp = None
    if path.lower().endswith('.qcow2'):
        tmp = path + '.keycheck.raw'
        subprocess.run([qemu_img(), 'convert', '-U', '-O', 'raw', path, tmp], check=True)
        path = tmp
    counts = 0
    try:
        longest = max(len(x) for x in forms)
        with open(path, 'rb') as f:
            prev = b''
            while True:
                b = f.read(1 << 24)
                if not b:
                    break
                buf = prev + b
                for x in forms:
                    i = buf.find(x)
                    while i >= 0:
                        if i + len(x) > len(prev):
                            counts += 1
                        i = buf.find(x, i + 1)
                prev = buf[-(longest - 1):]
    finally:
        forms = None
        if tmp:
            os.remove(tmp)
    print('the key appears %d times' % counts)


# ---------------------------------------------------------------- scrub

class Fat:
    """The first MBR partition of a raw disk, FAT16 or FAT32, read-only
    walking of its directory tree."""

    def __init__(self, f):
        self.f = f
        f.seek(0)
        mbr = f.read(512)
        self.start = struct.unpack_from('<I', mbr, 0x1c6)[0] * 512
        f.seek(self.start)
        bs = f.read(512)
        bps, spc, rsv, nfat, nroot = struct.unpack_from('<HBHBH', bs, 11)
        fatsz = struct.unpack_from('<H', bs, 22)[0]
        self.fat32 = fatsz == 0
        if self.fat32:
            fatsz = struct.unpack_from('<I', bs, 36)[0]
            self.rootclus = struct.unpack_from('<I', bs, 44)[0]
        total = struct.unpack_from('<H', bs, 19)[0] or struct.unpack_from('<I', bs, 32)[0]
        fato = self.start + rsv * bps
        f.seek(fato)
        self.fat = f.read(fatsz * bps)
        self.rooto = fato + nfat * fatsz * bps
        self.nroot = nroot
        self.datao = self.rooto + nroot * 32
        self.bpc = spc * bps
        self.nclus = (self.start + total * bps - self.datao) // self.bpc
        self.eoc = 0x0FFFFFF8 if self.fat32 else 0xFFF8

    def next(self, c):
        if self.fat32:
            return struct.unpack_from('<I', self.fat, c * 4)[0] & 0x0FFFFFFF
        return struct.unpack_from('<H', self.fat, c * 2)[0]

    def chain(self, c):
        out = []
        while 2 <= c < self.eoc and len(out) <= self.nclus:
            out.append(c)
            c = self.next(c)
        return out

    def read_chain(self, c):
        b = bytearray()
        for x in self.chain(c):
            self.f.seek(self.datao + (x - 2) * self.bpc)
            b += self.f.read(self.bpc)
        return bytes(b)

    def files(self):
        """(cluster chain, size, is a directory) of every entry."""
        out = []

        def walk(raw):
            for i in range(0, len(raw) - 31, 32):
                e = raw[i:i + 32]
                if e[0] == 0:
                    break
                if e[0] == 0xE5 or e[11] == 0x0F or e[11] & 0x08 or e[0:2] in (b'. ', b'..'):
                    continue
                c = struct.unpack_from('<H', e, 26)[0]
                if self.fat32:
                    c |= struct.unpack_from('<H', e, 20)[0] << 16
                ch = self.chain(c)
                out.append((ch, struct.unpack_from('<I', e, 28)[0], bool(e[11] & 0x10)))
                if e[11] & 0x10:
                    walk(self.read_chain(c))

        if self.fat32:
            walk(self.read_chain(self.rootclus))
        else:
            self.f.seek(self.rooto)
            walk(self.f.read(self.nroot * 32))
        return out


def scrub(a):
    """Zeroes every free cluster and the bytes after each file's end in its
    last cluster, so that no deleted or overwritten copy of what Setup read
    (the key typed into it among them) stays on the disk outside the files
    Windows keeps. The guest must be shut down."""
    with open(a.disk, 'r+b') as f:
        v = Fat(f)
        files = v.files()
        zero = bytes(v.bpc)
        n = 0
        for c in range(2, v.nclus + 2):
            if v.next(c) == 0:
                f.seek(v.datao + (c - 2) * v.bpc)
                f.write(zero)
                n += 1
        s = 0
        for ch, size, isdir in files:
            if isdir or not ch:
                continue
            if size == 0:
                tail_from, last = 0, ch[0]
            else:
                if (size + v.bpc - 1) // v.bpc != len(ch):
                    continue                     # a chain that does not fit its size: left alone
                tail_from, last = size % v.bpc, ch[-1]
                if tail_from == 0:
                    continue
            f.seek(v.datao + (last - 2) * v.bpc + tail_from)
            f.write(bytes(v.bpc - tail_from))
            s += 1
    print('%d free clusters and the slack of %d files zeroed' % (n, s))


# ---------------------------------------------------------------- finish

def qemu_img():
    q = default_qemu()
    for n in ('qemu-img.exe', 'qemu-img'):
        p = os.path.join(os.path.dirname(q), n)
        if os.path.exists(p):
            return p
    return 'qemu-img'


def sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''):
            h.update(b)
    return h.hexdigest()


def finish(a):
    if os.path.exists(a.out):
        raise SystemExit('%s exists already' % a.out)
    if a.disk.lower().endswith('.qcow2'):
        subprocess.run([qemu_img(), 'convert', '-O', 'qcow2', a.disk, a.out], check=True)
    else:
        subprocess.run([qemu_img(), 'convert', '-f', 'raw', '-O', 'qcow2', a.disk, a.out], check=True)
    os.chmod(a.out, 0o444)
    print(json.dumps({'image': os.path.basename(a.out), 'bytes': os.path.getsize(a.out),
                      'sha256': sha256(a.out)}, indent=1))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    s = sub.add_parser('disk98')
    s.add_argument('--src', required=True, help="the CD's WIN98 folder, extracted")
    s.add_argument('--out', required=True)
    s.add_argument('--mb', type=int, default=2048)
    s = sub.add_parser('floppy98')
    s.add_argument('--boot', required=True, help="the CD's El Torito boot floppy image")
    s.add_argument('--out', required=True)
    s = sub.add_parser('floppy2k')
    s.add_argument('--out', required=True)
    s = sub.add_parser('start')
    s.add_argument('--disk', required=True)
    s.add_argument('--dir', required=True)
    s.add_argument('--port', type=int, required=True)
    s.add_argument('--tag', required=True)
    s.add_argument('--system', choices=sorted(MACHINES), required=True)
    s.add_argument('--floppy')
    s.add_argument('--cdrom')
    s.add_argument('--boot', choices=['once=a', 'once=d'])
    s.add_argument('--ich9', action='store_true', help='the ICH9 EHCI with its three UHCI companions')
    s.add_argument('--medium', help='a folder as a FAT16 disk on IDE 0 slave (writes discarded)')
    s.add_argument('--qemu', default=default_qemu())
    s = sub.add_parser('typekey')
    s.add_argument('--keys', required=True)
    s.add_argument('--image', required=True)
    s.add_argument('--port', type=int, required=True)
    s.add_argument('--gap', type=float, default=0.15, help='seconds between characters')
    s.add_argument('--clear', action='store_true', help='empty the five boxes first')
    s = sub.add_parser('keycheck')
    s.add_argument('--keys', required=True)
    s.add_argument('--image', required=True)
    s.add_argument('--disk', required=True)
    s = sub.add_parser('scrub')
    s.add_argument('--disk', required=True, help='a raw disk, the guest shut down')
    s = sub.add_parser('finish')
    s.add_argument('--disk', required=True)
    s.add_argument('--out', required=True)
    a = ap.parse_args()
    {'disk98': disk98, 'floppy98': floppy98, 'floppy2k': floppy2k, 'start': start,
     'typekey': typekey, 'keycheck': keycheck, 'scrub': scrub, 'finish': finish}[a.cmd](a)


if __name__ == '__main__':
    sys.exit(main())
