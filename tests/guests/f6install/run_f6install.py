"""Windows 2000 and XP installed onto a disk behind the USB controller
(README.md), roadmap task 8.3's "install onto a USB disk": text-mode Setup
with the F6 floppy sees no disk but the one on the `qemu-xhci`, puts the
system on it, restarts, and the machine starts again from that disk with
rdcuxhci.sys as its boot driver.

  python run_f6install.py --guest 2000|xp|xp64 --cd <CD.iso> --floppy <f6.img>
         --oem-from <the package folder> [--choice RDCUXW2K|RDCUXHCI]
         [--usb-mb 4096] [--boot-minutes 8] --work <folder> [--port N]
         [--qemu <exe>]

The rig is tests/guests/f6/run_f6.py's, imported, not edited: its machines,
its screen readers, its keys to the USB keyboard alone and its answers to
the F6 screens. What differs: the only disk is a blank one on the
controller (no IDE disk, no stick); after the F6 screens the list of
partitions is answered with Enter on the unpartitioned space of the USB
disk, the format question with Enter, and the file copy is waited out until
Setup says it will restart. Stage 2 then starts the same disk with the CD
and the floppy gone and reads, for --boot-minutes, whether the machine
stops with a STOP screen, whether the screen goes on changing, and (with
the qemu flavour's port 0xE9 trace) whether rdcuxhci.sys started.

Without --stage3, graphical-mode Setup is not driven, and a run ends where
the first start from the disk has shown the system loading.

With --stage3 (design record 0058, section 10, step 3) graphical Setup is
driven to the desktop: the run's copy of the floppy gets an answer file,
WINNT.SIF (answer_file), beside the packaged files, which stay as they
are; stage 2 becomes graphical Setup's session up to its restart, with the
product key read from the user's key file (--keys, --key-image) inside
this process and typed when the screen stands still; stage 3 is the
second start from the disk to the desktop and an orderly shutdown; the
legs persist and replug add stage 4, the start after a shutdown whose
value was set to 3 by hand. Each session's port 0xE9 trace is then judged
by ustor_check.py.

  python run_f6install.py ... --stage3 --keys <key file> --key-image <its
         image column> [--leg f6|persist|replug|none]
"""

import argparse
import csv
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'f6'))
sys.path.insert(0, os.path.join(HERE, '..'))
sys.path.insert(0, os.path.join(HERE, '..', 'nt'))
sys.path.insert(0, HERE)
import run_f6 as f6        # noqa: E402
import qemuguest as q      # noqa: E402
import ntvm                # noqa: E402
import floppy              # noqa: E402
import rfb                 # noqa: E402
import ustor_check         # noqa: E402

DISPLAY = f6.DISPLAY

# The values the persist and replug legs read and set, and the file the
# third start's RunOnce runs (C: is the USB disk, the only one).
USBSTOR_KEY = r'HKLM\SYSTEM\CurrentControlSet\Services\usbstor'
RUNONCE_KEY = r'HKLM\Software\Microsoft\Windows\CurrentVersion\RunOnce'
STAGE4_CMD = r'C:\rdcu4.cmd'
LEGS = ('f6', 'persist', 'replug', 'none')


def answer_file(guest, leg):
    """WINNT.SIF for graphical Setup, from tests/guests/bases/baseimg.py's
    WINNT_SIF: no product key (it is typed); AutoPartition 0 and FileSystem
    LeaveAlone, so text mode still shows the list of partitions and the
    format question the rig answers; unsigned drivers installed without a
    question; the first logon (and for persist and replug the second)
    automatic, as Administrator with no password. The first logon's
    GuiRunOnce writes the system's version line to COM1, the rig's sign
    that the desktop was reached; on XP it also writes reg's answer for
    usbstor's Start to COM1 and shuts down, and for persist and replug sets
    Start to 3 first and leaves a RunOnce file for the next logon that
    does the same reading and shuts down. Windows 2000 has no reg.exe or
    shutdown.exe: its leg is f6 alone and the rig shuts it down by keys."""
    xp = guest != '2000'
    runs = ['cmd /c ver > COM1']
    if xp:
        query = 'cmd /c reg query %s /v Start > COM1' % USBSTOR_KEY
        runs.append(query)
        if leg in ('persist', 'replug'):
            runs += ['reg add %s /v Start /t REG_DWORD /d 3 /f' % USBSTOR_KEY,
                     query,
                     'cmd /c echo ver^>COM1>%s' % STAGE4_CMD,
                     'cmd /c echo reg query %s /v Start^>COM1>>%s' % (USBSTOR_KEY, STAGE4_CMD),
                     'cmd /c echo shutdown -s -t 20 >>%s' % STAGE4_CMD,
                     'reg add %s /v rdcu4 /d %s /f' % (RUNONCE_KEY, STAGE4_CMD),
                     'shutdown -r -t %d' % (150 if leg == 'replug' else 20)]
        else:
            runs.append('shutdown -s -t 20')
    text = """[Data]
AutoPartition=0
MsDosInitiated="0"
UnattendedInstall="Yes"

[Unattended]
UnattendMode=FullUnattended
OemSkipEula=Yes
OemPreinstall=No
FileSystem=LeaveAlone
WaitForReboot=No
NoWaitAfterTextMode=1
NoWaitAfterGUIMode=1
DriverSigningPolicy=Ignore
NonDriverSigningPolicy=Ignore
UnattendSwitch=Yes

[GuiUnattended]
AdminPassword=*
EncryptedAdminPassword=No
AutoLogon=Yes
AutoLogonCount=%d
OEMSkipRegional=1
OemSkipWelcome=1
TimeZone=85

[UserData]
FullName="RDC"
OrgName="RDC"
ComputerName=RDCUSB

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
""" % (2 if leg in ('persist', 'replug') else 1)
    text += ''.join('"%s"\n' % r for r in runs)
    return text.replace('\n', '\r\n').encode('ascii')


def floppy_layout(img):
    """The floppy's BPB, held to tests/guests/nt/floppy.py's layout (a
    1.44 MB FAT12 disk with one sector a cluster), else ValueError."""
    sector, per, reserved, fats, root, sectors, _, fat_sectors = struct.unpack_from('<HBHBHHBH', img, 11)
    want = (floppy.SECTOR, floppy.PER_CLUSTER, floppy.RESERVED, floppy.FATS, floppy.ROOT_ENTRIES,
            floppy.SECTORS, floppy.FAT_SECTORS)
    if (sector, per, reserved, fats, root, sectors, fat_sectors) != want:
        raise ValueError('the floppy is not a 1.44 MB FAT12 disk of the layout expected')


def add_root_file(image, name, data):
    """A file added to the root directory of a floppy image in place: a
    free directory entry, free clusters, both FATs. Every other byte of
    the image is left as it was, the packaged files' among them."""
    with open(image, 'rb') as f:
        img = bytearray(f.read())
    floppy_layout(img)
    _, ents = floppy.entries(image)
    if any(n.upper() == name.upper() for n, _, _, _ in ents):
        raise ValueError('%s is on the floppy already' % name)
    S = floppy.SECTOR
    clusters = floppy.SECTORS - floppy.DATA_START

    def fat_get(c):
        o = floppy.RESERVED * S + c * 3 // 2
        v = img[o] | (img[o + 1] << 8)
        return (v >> 4) if c & 1 else (v & 0xFFF)

    def fat_set(c, val):
        for k in range(floppy.FATS):
            o = (floppy.RESERVED + k * floppy.FAT_SECTORS) * S + c * 3 // 2
            v = img[o] | (img[o + 1] << 8)
            v = ((v & 0x000F) | (val << 4)) if c & 1 else ((v & 0xF000) | val)
            img[o] = v & 0xFF
            img[o + 1] = (v >> 8) & 0xFF

    need = (len(data) + S - 1) // S
    free = [c for c in range(2, 2 + clusters) if fat_get(c) == 0][:need]
    if len(free) < need:
        raise ValueError('no room on the floppy for %s' % name)
    for i, c in enumerate(free):
        fat_set(c, free[i + 1] if i + 1 < len(free) else 0xFFF)
        o = (floppy.DATA_START + c - 2) * S
        img[o:o + S] = data[i * S:(i + 1) * S].ljust(S, b'\0')
    root = floppy.ROOT_START * S
    for i in range(floppy.ROOT_ENTRIES):
        e = root + i * 32
        if img[e] in (0, 0xE5):
            break
    else:
        raise ValueError('no free root directory entry')
    ent = bytearray(32)
    ent[0:11] = floppy.name83(name)
    ent[11] = 0x20
    struct.pack_into('<HHHI', ent, 22, 12 << 11, (15 << 9) | (1 << 5) | 1, free[0] if free else 0, len(data))
    img[e:e + 32] = ent
    with open(image, 'wb') as f:
        f.write(img)


def packaged_files(image):
    """{name: bytes} of every file in the floppy's root."""
    _, ents = floppy.entries(image)
    return dict((n.upper(), floppy.get(image, n)) for n, _, _, _ in ents)


def read_key(path, image):
    """The product key of the key file's row whose image column is image:
    read here and handed only to the typing; never printed, logged or
    written (tests/guests/bases/README.md, "The product key")."""
    with open(path, newline='', encoding='utf-8', errors='replace') as f:
        for row in csv.DictReader(f):
            if row.get('image', '').strip() == image:
                k = row.get('key', '').strip()
                if k:
                    return k
    raise SystemExit('no key for that image in the key file')


# The keys of each try at the product key page, in order, '*' standing for
# the key's letters and digits: Enter first (a message that the answer
# file lacks the key, where Setup shows one), then the key and Enter; a
# second try with the boxes emptied first (focus in the first box: Tab to
# the last, End, Backspace back through all five, as baseimg.py's
# typekey --clear does), without that Enter, which on the page itself
# would be refused as an empty key; a third with both.
CLEAR = ['tab'] * 4 + ['end'] + ['backspace'] * 30
KEY_TRIES = (['ret', '*', 'ret'], CLEAR + ['*', 'ret'], ['ret'] + CLEAR + ['*', 'ret'])


def caret_only(a, b):
    """Whether screen b is screen a but for a text caret: the same size,
    and what differs (if anything) no more than 4 pixels wide and 64
    pixels in all. The key page's first box blinks its caret, so a screen
    digest never stands still there (the first smoke run of this stage sat
    at the empty key page for over two hours)."""
    n, box = q.screen_diff(a, b)
    if n < 0:
        return False
    if n == 0:
        return True
    return n <= 64 and box[2] - box[0] < 4


def key_presses(attempt, chars):
    """The PS/2 key names of try number attempt (0, 1 or 2) with the key's
    characters chars."""
    out = []
    for k in KEY_TRIES[attempt]:
        if k == '*':
            out += [c.lower() for c in chars]
        else:
            out.append(k)
    return out


def setup_verdict(reset, reason, unread, traced):
    """Stage 2's verdict under --stage3, graphical Setup's session: (verdict,
    why). reset: the guest restarted by itself; reason: the SHUTDOWN
    event's reason, None when the time ran out; unread: screens not read;
    traced: the trace names rdcuxhci."""
    if reason is None:
        return 'FAIL', 'Setup did not end within the time given'
    if not reset:
        return 'FAIL', 'Setup ended with %s, not a restart' % reason
    if unread:
        return 'NOT READ', '%d screen(s) could not be read: a STOP screen may have been missed' % unread
    if not traced:
        return 'NOT READ', 'the trace has no line naming rdcuxhci'
    return 'PASS', None


def desktop_verdict(desktop, reason, unread):
    """Stage 3's and 4's verdict: the desktop reached (the logon's line on
    COM1) and the session ended by the guest itself, a shutdown or a
    restart (an orderly end: the shutdown request was sent)."""
    if reason is None:
        return 'FAIL', 'the session did not end within the time given'
    if not desktop:
        return 'FAIL', 'the desktop was not reached (no logon line on COM1)'
    if reason not in ('guest-shutdown', 'guest-reset'):
        return 'FAIL', 'the session ended with %s, not by the guest' % reason
    if unread:
        return 'NOT READ', '%d screen(s) could not be read' % unread
    return 'PASS', None


def leg_judges(leg):
    """(trace, judge) for each check of a leg's traces (ustor_check.py)."""
    if leg == 'f6':
        return [('e9-stage2.log', 'setup'), ('e9-stage3.log', 'next')]
    if leg in ('persist', 'replug'):
        return [('e9-stage2.log', 'setup'), ('e9-stage3.log', 'next'), ('e9-stage3.log', leg),
                ('e9-stage4.log', 'next')]
    return []


def overall(stages, judged):
    """PASS when every stage and every judge passed; FAIL when one failed;
    else NOT READ."""
    vs = list(stages) + list(judged)
    if vs and all(v == 'PASS' for v in vs):
        return 'PASS'
    return 'FAIL' if 'FAIL' in vs else 'NOT READ'


class EvQmp(ntvm.Qmp):
    """ntvm.Qmp keeping the events that arrive between answers."""
    def cmd(self, name, **args):
        if not hasattr(self, 'events'):
            self.events = []
        self.f.write((json.dumps({"execute": name, "arguments": args}) + "\n").encode())
        self.f.flush()
        while True:
            line = self.f.readline()
            if not line:
                raise RuntimeError("QMP closed")
            r = json.loads(line)
            if 'event' in r:
                self.events.append(r)
                continue
            if "error" in r:
                raise RuntimeError("%s: %s" % (name, r["error"]))
            if "return" in r:
                return r["return"]

    def shutdown_reason(self):
        for e in getattr(self, 'events', []):
            if e.get('event') == 'SHUTDOWN':
                return (e.get('data') or {}).get('reason', 'unknown')
        return None


def stop_blue(scr):
    """Whether a screen is a STOP screen drawn in a graphics mode, as 2000
    and XP draw it after the boot screen (white text on (0, 0, 128) on
    XP): at least 80 percent of a 4-pixel grid dark blue, no red or
    green above 0x20 and blue at least 0x60. Windows' own blue screens
    while it starts (the setup background, the logon) carry red and green."""
    if scr is None or not scr.w or not scr.h:
        return False
    total = blue = 0
    for y in range(0, scr.h, 4):
        for x in range(0, scr.w, 4):
            r, g, b = scr.px(x, y)
            total += 1
            if r <= 0x20 and g <= 0x20 and b >= 0x60:
                blue += 1
    return blue * 5 >= total * 4


def keep_dump(folder, k, ppm, scr):
    """Keep stage 2's dump number k, read from the PPM file ppm into scr,
    and return the name of the file in folder that holds those pixels:
    stage2-k.png written from scr; where that cannot be written, a copy of
    the PPM as stage2-k.ppm; where that cannot be made either, the PPM
    itself, which the next dump writes over."""
    name = 'stage2-%03d.png' % k
    try:
        q.write_png(os.path.join(folder, name), scr)
        return name
    except (OSError, ValueError):
        pass
    name = 'stage2-%03d.ppm' % k
    try:
        shutil.copyfile(ppm, os.path.join(folder, name))
        return name
    except OSError:
        return os.path.basename(ppm)


def stage2_verdict(changed, traced, unread):
    """Stage 2's verdict when no STOP screen was seen, from the count of
    distinct screen dumps, whether the trace names rdcuxhci, and the count
    of dumps that could not be taken or read (a STOP screen could have
    been missed in one): (verdict, why)."""
    if unread:
        return 'NOT READ', '%d screen dump(s) could not be taken or read: a STOP screen may have been missed' % unread
    if changed < 2:
        return 'FAIL', 'the screen did not change and no STOP screen was seen'
    if traced:
        return 'PASS', None
    return 'NOT READ', 'the screen changed, but the trace has no line naming rdcuxhci'


def install_screen(rows):
    """What the install part of text-mode Setup shows, by its words: one of
    'format' (the format question), 'formatting', 'listing', 'copying',
    'restart' (the end of text mode), 'partitions', or None."""
    t = ' '.join(r.strip() for r in rows if r.strip())
    if 'To restart your computer, press ENTER' in t or 'Setup will restart your computer' in t:
        return 'restart'
    if 'Setup is copying files' in t:
        return 'copying'
    if 'Setup is creating a list of files' in t:
        return 'listing'
    if 'Please wait while Setup formats the partition' in t or 'Setup is formatting' in t:
        return 'formatting'
    if ('Format the partition using' in t or 'Leave the current file system intact' in t) and \
            'ENTER=Continue' in t:
        return 'format'
    if 'The following list shows the existing partitions' in t:
        return 'partitions'
    return None


def usb_only_disks(disks):
    """The listed disks that are not on atapi."""
    return [d for d in disks if 'atapi' not in d.lower()]


class Install(f6.Run):
    def prepare(self):
        a = self.a
        self.choices = []
        oem = os.path.join(a.oem_from, 'txtsetup.oem') if a.oem_from else None
        if oem and os.path.exists(oem):
            with open(oem, 'r', errors='replace') as f:
                self.choices = f6.oem_choices(f.read())
        self.want = f6.resolve_choice(self.choices, a.choice)
        if os.path.exists(self.dir):
            raise SystemExit('%s exists: give a new --work' % self.dir)
        os.makedirs(self.dir)
        self.log = open(os.path.join(self.dir, 'host.log'), 'a')
        self.disk = os.path.join(self.dir, 'usbdisk.qcow2')
        subprocess.run([self.qimg, 'create', '-f', 'qcow2', self.disk, '%dM' % a.usb_mb],
                       check=True, capture_output=True)
        self.note('USB disk: empty, %d MB' % a.usb_mb)
        self.floppy = os.path.join(self.dir, 'f6.img')
        shutil.copyfile(a.floppy, self.floppy)
        self.result.update(floppy_sha256=q.sha256_file(self.floppy), cd=os.path.basename(a.cd),
                           qemu=q.qemu_version(self.qemu), usb_mb=a.usb_mb, mode='install',
                           cd_sha256=q.sha256_file(a.cd) if a.hash_cd else 'not computed', base=None)
        if getattr(a, 'stage3', False):
            # The floppy as packaged, with WINNT.SIF beside its files: every
            # packaged file is read back after the addition and must be
            # byte for byte what it was.
            before = packaged_files(self.floppy)
            add_root_file(self.floppy, 'WINNT.SIF', answer_file(a.guest, a.leg))
            after = packaged_files(self.floppy)
            same = all(after.get(n) == b for n, b in before.items())
            self.result.update(stage3=True, leg=a.leg, floppy_with_sif_sha256=q.sha256_file(self.floppy),
                               floppy_files=sorted(before), floppy_files_unchanged=same)
            self.note('WINNT.SIF added to the floppy (leg %s); packaged files unchanged: %s' % (a.leg, same))
            if not same:
                raise SystemExit('the floppy changed in its packaged files')
            if a.leg == 'replug':
                sdir = os.path.join(self.dir, 'stickfiles')
                os.makedirs(sdir)
                with open(os.path.join(sdir, 'RDCU.TXT'), 'w') as f:
                    f.write('rdcu replug stick\n')
                self.stick = os.path.join(self.dir, 'stick.qcow2')
                q.make_fat_image(self.qimg, sdir, self.stick)
                shutil.rmtree(sdir)

    def args(self):
        p = self.p
        # Stage 1: CD first, the floppy in A:, the only disk on the controller.
        return p['hw'] + [
            '-display', 'none', '-vga', 'none', '-device', '%s,id=%s' % (p['vga'], DISPLAY),
            '-rtc', 'base=localtime', '-net', 'none', '-no-reboot',
            '-qmp', 'tcp:127.0.0.1:%d,server=on,wait=off' % self.port,
            '-drive', 'file=%s,media=cdrom,if=ide,index=2,readonly=on' % os.path.abspath(self.a.cd),
            '-drive', 'file=%s,format=raw,if=floppy,index=0' % self.floppy,
            '-device', 'qemu-xhci,id=xhci,p2=4,p3=4',
            '-device', 'usb-kbd,bus=xhci.0,port=1,display=%s,id=ukbd' % DISPLAY,
            '-drive', 'file=%s,format=qcow2,if=none,id=usbd' % self.disk,
            '-device', 'usb-storage,bus=xhci.0,port=4,drive=usbd,id=ustick,removable=off',
            '-chardev', 'file,id=dbg,path=%s' % os.path.join(self.dir, 'e9.log'),
            '-device', 'isa-debugcon,iobase=0xe9,chardev=dbg',
            '-boot', 'order=dc',
        ]

    def args2(self):
        """Stage 2: the same disk, started from; no CD, no floppy."""
        p = self.p
        return p['hw'] + [
            '-display', 'none', '-vga', 'none', '-device', '%s,id=%s' % (p['vga'], DISPLAY),
            '-rtc', 'base=localtime', '-net', 'none', '-no-reboot',
            '-qmp', 'tcp:127.0.0.1:%d,server=on,wait=off' % self.port,
            '-device', 'qemu-xhci,id=xhci,p2=4,p3=4',
            '-device', 'usb-kbd,bus=xhci.0,port=1,display=%s,id=ukbd' % DISPLAY,
            '-drive', 'file=%s,format=qcow2,if=none,id=usbd' % self.disk,
            '-device', 'usb-storage,bus=xhci.0,port=4,drive=usbd,id=ustick,removable=off,bootindex=1',
            '-chardev', 'file,id=dbg,path=%s' % os.path.join(self.dir, 'e9-stage2.log'),
            '-device', 'isa-debugcon,iobase=0xe9,chardev=dbg',
        ]

    def args_s(self, stage):
        """--stage3's sessions from the disk: stage 2 (graphical Setup, the
        CD attached for the files it copies), 3 and 4. Each also has its
        serial port in a file (the logon's lines), the VNC server the
        screens are read from (rfb.py; the QMP port's next one), and stays
        stopped at the guest's own shutdown or restart (-no-shutdown with
        -no-reboot), so that the SHUTDOWN event's reason is read before
        QEMU is quit. Replug's second stick is added from QMP (replug)."""
        p = self.p
        args = p['hw'] + [
            '-display', 'none', '-vga', 'none', '-device', '%s,id=%s' % (p['vga'], DISPLAY),
            '-vnc', '127.0.0.1:%d' % (self.port + 1 - 5900),
            '-rtc', 'base=localtime', '-net', 'none', '-no-reboot', '-no-shutdown',
            '-qmp', 'tcp:127.0.0.1:%d,server=on,wait=off' % self.port,
            '-serial', 'file:%s' % os.path.join(self.dir, 'serial-stage%d.log' % stage),
            '-device', 'qemu-xhci,id=xhci,p2=4,p3=4',
            '-device', 'usb-kbd,bus=xhci.0,port=1,display=%s,id=ukbd' % DISPLAY,
            '-drive', 'file=%s,format=qcow2,if=none,id=usbd' % self.disk,
            '-device', 'usb-storage,bus=xhci.0,port=4,drive=usbd,id=ustick,removable=off,bootindex=1',
            '-chardev', 'file,id=dbg,path=%s' % os.path.join(self.dir, 'e9-stage%d.log' % stage),
            '-device', 'isa-debugcon,iobase=0xe9,chardev=dbg',
        ]
        if stage == 2:
            args += ['-drive', 'file=%s,media=cdrom,if=ide,index=2,readonly=on' % os.path.abspath(self.a.cd)]
        return args

    def session(self, stage, loop):
        """One QEMU from the disk for --stage3's stage number stage, read by
        loop; True when the stage passed."""
        time.sleep(3)
        self.proc = q.start_qemu(self.qemu, self.args_s(stage), self.dir, 'stage%d' % stage, self.port)
        self.note('stage %d: QEMU started from the USB disk, pid %d' % (stage, self.proc.pid))
        try:
            self.g = EvQmp(self.port, timeout=60)
            loop(stage)
        finally:
            try:
                self.g.close()
            except Exception:
                pass
            q.stop_qemu(self.proc, self.port)
        return self.result.get('stage%d' % stage) == 'PASS'

    # -- the run
    def go(self):
        self.prepare()
        code = 1
        stage3 = getattr(self.a, 'stage3', False)
        try:
            self.proc = q.start_qemu(self.qemu, self.args(), self.dir, 'run', self.port)
            self.note('stage 1: QEMU started, pid %d' % self.proc.pid)
            try:
                self.g = ntvm.Qmp(self.port, timeout=60)
                ok = self.loop1()
            finally:
                try:
                    self.g.close()
                except Exception:
                    pass
                q.stop_qemu(self.proc, self.port)
            if ok and stage3:
                if self.session(2, self.loop_setup) and self.session(3, self.loop_desktop) and \
                        self.a.leg in ('persist', 'replug'):
                    self.session(4, self.loop_desktop)
            elif ok:
                time.sleep(3)
                self.proc = q.start_qemu(self.qemu, self.args2(), self.dir, 'stage2', self.port)
                self.note('stage 2: QEMU started from the USB disk, pid %d' % self.proc.pid)
                try:
                    self.g = ntvm.Qmp(self.port, timeout=60)
                    self.loop2()
                finally:
                    try:
                        self.g.close()
                    except Exception:
                        pass
                    q.stop_qemu(self.proc, self.port)
        finally:
            for name in ('e9.log', 'e9-stage2.log', 'e9-stage3.log', 'e9-stage4.log'):
                e9 = os.path.join(self.dir, name)
                if os.path.exists(e9):
                    with open(e9, 'rb') as f:
                        lines = f.read().decode('ascii', 'replace').splitlines()
                    bad = f6.e9_flagged(lines)
                    self.result[name[:-4] + '_lines'] = len(lines)
                    self.result[name[:-4] + '_flagged_count'] = len(bad)
                    self.result[name[:-4] + '_flagged'] = bad[:50]
            r = self.result
            if not stage3:
                r['verdict'] = 'PASS' if r.get('stage1') == 'PASS' and r.get('stage2') == 'PASS' else (
                    'FAIL' if 'FAIL' in (r.get('stage1'), r.get('stage2')) else 'NOT READ')
                stages = 'stage 1 %s, stage 2 %s' % (r.get('stage1'), r.get('stage2'))
            else:
                names = ['stage1', 'stage2', 'stage3'] + (['stage4'] if self.a.leg in ('persist', 'replug') else [])
                judged = []
                r['ustor'] = []
                for trace, judge in leg_judges(self.a.leg):
                    p = os.path.join(self.dir, trace)
                    if os.path.exists(p):
                        v, why = ustor_check.JUDGES[judge](ustor_check.read([p]))
                    else:
                        v, why = 'NOT READ', ['no %s' % trace]
                    r['ustor'].append(dict(trace=trace, judge=judge, verdict=v, reasons=why))
                    judged.append(v)
                r['verdict'] = overall([r.get(n, 'NOT READ') for n in names], judged)
                stages = ', '.join('%s %s' % (n, r.get(n)) for n in names) + \
                    ', trace judges %s' % (' '.join(judged) or 'none')
            with open(os.path.join(self.dir, 'result.json'), 'w') as f:
                json.dump(r, f, indent=1)
            self.note('VERDICT %s (%s)' % (r['verdict'], stages))
            code = 0 if r['verdict'] == 'PASS' else 1
        return code

    def loop1(self):
        """Setup's screens to its restart. True when it restarted."""
        a = self.a
        t0 = time.time()
        last = None
        same_since = time.time()
        f6_sent = False
        boot_key = 0
        moves = 0
        seen = set()
        copying_since = None
        phases = []
        self.result['stage1'] = 'NOT READ'

        def once(tag):
            if tag in seen:
                return False
            seen.add(tag)
            return True

        def restarted_alone():
            # Under --stage3 the answer file lets text mode restart by
            # itself at its end: QEMU gone after the file copy (-no-reboot)
            # is that restart.
            if not getattr(a, 'stage3', False) or 'copying' not in phases:
                return False
            t = time.time()
            while self.proc.poll() is None and time.time() - t < 15:
                time.sleep(1)
            if self.proc.poll() is not None:
                self.step('text-mode-restarted', phases=phases, seconds=round(time.time() - t0))
                self.result['copy_seconds'] = round(time.time() - copying_since) if copying_since else None
                self.result['stage1'] = 'PASS'
                return True
            return False

        while time.time() - t0 < a.timeout:
            try:
                st = self.g.cmd('query-status')
            except (RuntimeError, OSError) as e:
                self.note('QEMU gone: %s' % e)
                if restarted_alone():
                    return True
                break
            if st.get('status') not in ('running', 'paused'):
                self.note('guest status: %s' % st.get('status'))
                if restarted_alone():
                    return True
                break
            try:
                cells = self.read()
            except (RuntimeError, OSError) as e:
                self.note('screen not read: %s' % e)
                if restarted_alone():
                    return True
                break
            rows = f6.rows_text(cells)
            text = '\n'.join(rows)
            if text != last:
                last = text
                same_since = time.time()
                if install_screen(rows) not in ('copying',) or once('copying-kept'):
                    self.keep(rows)
            stale = time.time() - same_since
            if f6.has(rows, ['STOP:']) or f6.has(rows, ['*** STOP']):
                self.step('stop-screen', rows=[r for r in rows if r.strip()][:12])
                self.result['stage1'] = 'FAIL'
                return False
            if f6.has(rows, ['Press any key to boot from CD']) and boot_key < 3 and not f6_sent:
                boot_key += 1
                self.ps2('ret')
                self.step('boot-from-cd', key='ps2 ret')
                time.sleep(2)
                continue
            if f6.has(rows, ['Press F6 if you need to install a third party SCSI']) and not f6_sent:
                self.usb(['f6'])
                f6_sent = True
                self.step('f6', key='usb')
                continue
            if f6.has(rows, ['Setup could not determine the type of one or more mass storage']) or \
                    (f6.has(rows, ['To specify additional SCSI adapters', 'press S']) and
                     not f6.has(rows, ['RDC USB'])):
                if once('S1') or stale > 20:
                    self.usb(['s'])
                    self.step('specify', key='usb s')
                    same_since = time.time()
                time.sleep(2)
                continue
            if f6.has(rows, ['Manufacturer-supplied hardware support disk']) or \
                    (f6.has(rows, ['Please insert the disk labeled']) and f6.has(rows, ['into Drive A'])):
                if once('disk:' + text) or stale > 20:
                    self.usb(['ret'])
                    self.step('floppy', key='usb ret')
                    same_since = time.time()
                time.sleep(2)
                continue
            if f6.has(rows, ['You have chosen to configure a SCSI Adapter']) or \
                    f6.has(rows, ['Select the SCSI Adapter you want from the following list']):
                hl = f6.selected_rows(cells)
                names = [d for _, d in self.choices] or ['RDC USB']
                where = f6.choice_rows(rows, names)
                want = self.want
                listed = [rows[i].strip() for i in sorted(set(v for v in where.values() if v is not None))]
                if want is not None and where.get(want) is None:
                    self.step('choice-missing', listed=listed, wanted=want)
                    self.result['stage1'] = 'FAIL'
                    return False
                if want is None or where[want] in hl:
                    if once('choose') or stale > 20:
                        self.usb(['ret'])
                        self.step('choice', listed=listed, wanted=want, key='usb ret')
                        same_since = time.time()
                else:
                    moves += 1
                    if moves > 2 * len(names) + 2:
                        self.step('choice-not-highlighted', listed=listed, wanted=want)
                        self.result['stage1'] = 'FAIL'
                        return False
                    self.usb(['down'] if not hl or where[want] > min(hl) else ['up'])
                time.sleep(1.5)
                continue
            if f6.has(rows, ['Setup will load support for the following mass storage device']):
                listed = [r.strip() for r in rows if 'RDC' in r]
                if listed and (once('load:' + text) or stale > 20):
                    self.usb(['ret'])
                    self.step('load-support', listed=listed, key='usb ret')
                    self.result['loaded'] = listed
                    same_since = time.time()
                time.sleep(2)
                continue
            if f6.has(rows, ['Welcome to Setup']) and f6.has(rows, ['press R']):
                if once('welcome') or stale > 30:
                    self.usb(['ret'])
                    self.step('welcome', key='usb ret')
                    same_since = time.time()
                time.sleep(2)
                continue
            if f6.has(rows, ['F8=I agree']):
                if once('eula') or stale > 30:
                    self.usb(['f8'])
                    self.step('licence', key='usb f8')
                    same_since = time.time()
                else:
                    self.usb(['pgdn'])
                time.sleep(2)
                continue
            if f6.has(rows, ["ESC=Don't Repair"]) or f6.has(rows, ['To continue installing a fresh copy']):
                if once('norepair') or stale > 30:
                    self.usb(['esc'])
                    self.step('no-repair', key='usb esc')
                    same_since = time.time()
                time.sleep(2)
                continue
            kind = install_screen(rows)
            if kind == 'partitions':
                if once('partitions'):
                    disks = f6.partition_disks(rows)
                    other = usb_only_disks(disks)
                    self.result['usb_disks'] = other
                    self.step('partitions', disks=disks, usb_disks=other,
                              lines=[r.strip() for r in rows if r.strip()][:30])
                    if not other:
                        self.result['stage1'] = 'FAIL'
                        return False
                    self.usb(['ret'])
                    self.step('install-on-listed', key='usb ret (the highlighted unpartitioned space)')
                    same_since = time.time()
                elif stale > 60:
                    self.usb(['ret'])
                    same_since = time.time()
                time.sleep(2)
                continue
            if kind == 'format':
                if once('format') or stale > 60:
                    self.step('format-question', lines=[r.strip() for r in rows if r.strip()][:14],
                              key='usb ret (the first, highlighted choice)')
                    self.usb(['ret'])
                    same_since = time.time()
                time.sleep(2)
                continue
            if kind in ('formatting', 'listing', 'copying'):
                if not phases or phases[-1] != kind:
                    phases.append(kind)
                    self.step('setup-' + kind, seconds=round(time.time() - t0))
                    if kind == 'copying':
                        copying_since = time.time()
                time.sleep(5)
                continue
            if kind == 'restart':
                self.step('text-mode-complete', phases=phases, seconds=round(time.time() - t0),
                          lines=[r.strip() for r in rows if r.strip()][:10])
                self.result['copy_seconds'] = round(time.time() - copying_since) if copying_since else None
                try:
                    self.usb(['ret'])
                except (RuntimeError, OSError) as e:
                    self.note('QEMU ended while Enter was sent: %s' % e)
                # The restart ends QEMU (-no-reboot): seen, or the stage fails.
                gone = False
                t = time.time()
                while time.time() - t < 120:
                    try:
                        st = self.g.cmd('query-status')
                        if st.get('status') not in ('running', 'paused'):
                            gone = True
                            break
                    except (RuntimeError, OSError):
                        gone = True
                        break
                    time.sleep(2)
                self.result['stage1'] = 'PASS' if gone and 'copying' in phases else 'FAIL'
                if not gone:
                    self.result['stage1_why'] = 'Setup did not restart within 120 s of Enter'
                return self.result['stage1'] == 'PASS'
            if stale > a.stale:
                self.step('no-answer', rows=[r for r in rows if r.strip()][:25])
                self.result['stage1'] = 'FAIL'
                return False
            time.sleep(1.5)
        self.result['stage1'] = 'FAIL'
        self.note('stage 1: time-out')
        return False

    def loop2(self):
        """The start from the USB disk: for --boot-minutes, the STOP screen
        looked for, the screen's changes counted, the trace's lines
        counted."""
        a = self.a
        t0 = time.time()
        digests = []
        unread = []
        self.result['stage2'] = 'NOT READ'
        e9 = os.path.join(self.dir, 'e9-stage2.log')
        n = 0
        while time.time() - t0 < a.boot_minutes * 60:
            try:
                st = self.g.cmd('query-status')
            except (RuntimeError, OSError) as e:
                self.note('stage 2: QEMU gone: %s' % e)
                self.result['stage2'] = 'FAIL'
                self.result['stage2_why'] = 'QEMU ended before the time was up (a restart or a power-off)'
                return
            if st.get('status') not in ('running', 'paused'):
                self.result['stage2'] = 'FAIL'
                self.result['stage2_why'] = 'guest status %s' % st.get('status')
                return
            try:
                rows = f6.rows_text(self.read())
            except (RuntimeError, OSError):
                rows = []
            if f6.has(rows, ['STOP:']) or f6.has(rows, ['*** STOP']):
                self.keep(rows)
                self.step('stop-screen-stage2', rows=[r for r in rows if r.strip()][:12])
                self.result['stage2'] = 'FAIL'
                self.result['stage2_why'] = 'a STOP screen'
                return
            n += 1
            if n % 6 == 0:
                # One PPM dump per 30 s, kept as the numbered PNG made from
                # the same pixels: the screen judged is the screen kept.
                # 2000 and XP draw their STOP screen in a graphics mode,
                # where the text read above sees nothing, so it is judged
                # by its colour as well (stop_blue).
                name = 'stage2-%03d.png' % (n // 6)
                ppm = os.path.join(self.dir, 'stage2.ppm')
                try:
                    self.g.cmd('screendump', filename=os.path.abspath(ppm), format='ppm')
                    scr = q.read_ppm(ppm)
                except (RuntimeError, OSError, ValueError) as e:
                    unread.append('%s: %s' % (name, e))
                    scr = None
                if scr is not None:
                    digests.append(scr.digest())
                    name = keep_dump(self.dir, n // 6, ppm, scr)
                    if stop_blue(scr):
                        self.step('stop-screen-stage2', graphical=True, shot=name)
                        self.result['stage2'] = 'FAIL'
                        self.result['stage2_why'] = ('a STOP screen (graphics mode; its code, read by eye, '
                                                     'is in %s)' % name)
                        return
            time.sleep(5)
        lines = 0
        if os.path.exists(e9):
            with open(e9, 'rb') as f:
                lines = len(f.read().decode('ascii', 'replace').splitlines())
        changed = len(set(digests))
        self.step('stage2-read', minutes=a.boot_minutes, screens=len(digests), distinct_screens=changed,
                  e9_lines=lines, dumps_unread=unread)
        self.result['stage2_distinct_screens'] = changed
        self.result['stage2_e9_lines'] = lines
        traced = False
        if os.path.exists(e9):
            with open(e9, 'rb') as f:
                traced = b'rdcuxhci' in f.read()
        self.result['stage2_trace_names_driver'] = traced
        verdict, why = stage2_verdict(changed, traced, len(unread))
        self.result['stage2'] = verdict
        if why:
            self.result['stage2_why'] = why

    # -- --stage3's sessions
    def screen_now(self):
        """The screen, read over VNC into memory (rfb.py): a q.Screen."""
        w, h, rgb = rfb.grab(self.port + 1)
        return q.Screen(w, h, rgb)

    def ended(self):
        """The SHUTDOWN event's reason once the guest has stopped
        (-no-shutdown), else None; 'gone' when QEMU itself went."""
        try:
            st = self.g.cmd('query-status')
        except (RuntimeError, OSError):
            return self.g.shutdown_reason() or 'gone'
        if st.get('status') in ('running', 'paused'):
            return None
        return self.g.shutdown_reason() or st.get('status')

    def type_key(self, attempt):
        """One try at the product key page (KEY_TRIES), from the PS/2
        keyboard. The key is read here and goes nowhere but the key
        presses; only the count of its characters is recorded."""
        chars = [c for c in read_key(self.a.keys, self.a.key_image) if c.isalnum()]
        n = len(chars)
        try:
            for k in key_presses(attempt, chars):
                self.g.hmp('sendkey %s' % k)
                time.sleep(0.15)
        finally:
            chars = None
        self.step('product-key', attempt=attempt + 1, characters=n)

    def loop_setup(self, stage):
        """Graphical Setup's session (stage 2 under --stage3), until the
        guest restarts by itself. A screen every 10 s, read into memory;
        until the key is first typed one in three is kept as
        stage2-NNN.png, after it none is written. A STOP screen (by its
        colour, stop_blue) fails the stage. A screen that has not changed,
        but for a caret (caret_only), for --key-static seconds is taken to be the product key page: a
        try of KEY_TRIES, at most three."""
        a = self.a
        t0 = time.time()
        self.result['stage2'] = 'NOT READ'
        unread = []
        tries = 0
        keep = True
        ref = None
        same_since = time.time()
        n = 0
        reason = None
        while time.time() - t0 < a.setup_minutes * 60:
            reason = self.ended()
            if reason:
                break
            n += 1
            try:
                scr = self.screen_now()
            except (rfb.RfbError, OSError) as e:
                unread.append('screen %d: %s' % (n, e))
                scr = None
            if scr is not None:
                # Still: the screen as it was when it last changed, but for
                # a blinking caret (caret_only).
                if ref is None or not caret_only(ref, scr):
                    ref = scr
                    same_since = time.time()
                if keep and n % 3 == 1:
                    name = 'stage2-%03d.png' % (n // 3 + 1)
                    try:
                        q.write_png(os.path.join(self.dir, name), scr)
                    except (OSError, ValueError):
                        name = None
                else:
                    name = None
                if stop_blue(scr):
                    self.step('stop-screen-stage2', graphical=True, shot=name)
                    self.result['stage2'] = 'FAIL'
                    self.result['stage2_why'] = 'a STOP screen (its code, read by eye, in %s)' % (
                        name or 'no kept screen: the key had been typed')
                    return
                if time.time() - same_since >= a.key_static and tries < len(KEY_TRIES):
                    keep = False
                    self.type_key(tries)
                    tries += 1
                    same_since = time.time()
            time.sleep(10)
        self.result['stage2_seconds'] = round(time.time() - t0)
        self.result['stage2_key_tries'] = tries
        self.result['stage2_end'] = reason
        e9 = os.path.join(self.dir, 'e9-stage2.log')
        traced = False
        if os.path.exists(e9):
            with open(e9, 'rb') as f:
                traced = b'rdcuxhci' in f.read()
        self.result['stage2_trace_names_driver'] = traced
        self.step('stage2-read', seconds=self.result['stage2_seconds'], end=reason, key_tries=tries,
                  screens_unread=unread[:20])
        verdict, why = setup_verdict(reason == 'guest-reset', reason, len(unread), traced)
        self.result['stage2'] = verdict
        if why:
            self.result['stage2_why'] = why

    def replug(self):
        """The second stick plugged on root port 3, unplugged and plugged
        again, with time between for the guest to take each. Its image is
        a block node added once (blockdev-add, as tests/guests/run_e0.py
        does), which a device_del leaves in place for the second plug; a
        -drive's backend would go with the device."""
        self.g.cmd('blockdev-add', **{'node-name': 'stk2', 'driver': 'qcow2',
                                      'file': {'driver': 'file', 'filename': self.stick}})
        dev = dict(driver='usb-storage', bus='xhci.0', port='3', drive='stk2', id='ustk2')
        self.g.cmd('device_add', **dev)
        self.step('stick-plugged')
        time.sleep(40)
        self.g.cmd('device_del', id='ustk2')
        self.step('stick-unplugged')
        time.sleep(30)
        self.g.cmd('device_add', **dev)
        self.step('stick-plugged-again')
        time.sleep(40)

    def loop_desktop(self, stage):
        """The start from the disk after Setup (stage 3), or after a
        shutdown whose value was set by hand (stage 4), to the desktop and
        the guest's own shutdown. The desktop is reached when the logon's
        version line is on COM1. A screen every 10 s, one in three kept as
        stageN-NNN.png; a STOP screen fails the stage. A logon box that
        stands for a minute, 8 minutes after the start with no logon line,
        gets Enter (no password), at most three times. Windows 2000 is
        shut down from the desktop by Alt+F4 and Enter; XP shuts itself
        down (GuiRunOnce, RunOnce), and gets the ACPI power button once
        when it has not 5 minutes after the logon."""
        a = self.a
        tag = 'stage%d' % stage
        t0 = time.time()
        self.result[tag] = 'NOT READ'
        serial = os.path.join(self.dir, 'serial-%s.log' % tag)
        unread = []
        desktop_at = None
        enters = 0
        downs = 0
        plugged = False
        last = None
        same_since = time.time()
        n = 0
        reason = None
        while time.time() - t0 < a.desktop_minutes * 60:
            reason = self.ended()
            if reason:
                break
            n += 1
            try:
                scr = self.screen_now()
            except (rfb.RfbError, OSError) as e:
                unread.append('screen %d: %s' % (n, e))
                scr = None
            name = None
            if scr is not None:
                d = scr.digest()
                if d != last:
                    last = d
                    same_since = time.time()
                if n % 3 == 1:
                    name = '%s-%03d.png' % (tag, n // 3 + 1)
                    try:
                        q.write_png(os.path.join(self.dir, name), scr)
                    except (OSError, ValueError):
                        name = None
                if stop_blue(scr):
                    self.step('stop-screen-' + tag, graphical=True, shot=name)
                    self.result[tag] = 'FAIL'
                    self.result[tag + '_why'] = 'a STOP screen (its code, read by eye, in %s)' % name
                    return
            text = ''
            if os.path.exists(serial):
                with open(serial, 'rb') as f:
                    text = f.read().decode('ascii', 'replace')
            if desktop_at is None and '[Version 5.' in text:
                desktop_at = time.time()
                self.step('desktop-' + tag, seconds=round(desktop_at - t0))
            if desktop_at is None:
                if time.time() - t0 > 480 and time.time() - same_since > 60 and enters < 3:
                    self.ps2('ret')
                    enters += 1
                    self.step('logon-enter', attempt=enters)
                    same_since = time.time()
            else:
                if stage == 3 and a.leg == 'replug' and not plugged:
                    plugged = True
                    self.replug()
                since = time.time() - desktop_at
                if a.guest == '2000' and since > 60 + 90 * downs and downs < 3:
                    self.ps2('alt-f4')
                    time.sleep(5)
                    self.ps2('ret')
                    downs += 1
                    self.step('shut-down-keys', attempt=downs)
                elif a.guest != '2000' and since > 300 and downs == 0:
                    self.g.cmd('system_powerdown')
                    downs = 1
                    self.step('power-button', why='no shutdown 5 minutes after the logon')
            time.sleep(10)
        text = ''
        if os.path.exists(serial):
            with open(serial, 'rb') as f:
                text = f.read().decode('ascii', 'replace')
        self.result[tag + '_serial'] = [l.strip() for l in text.splitlines() if l.strip()][:40]
        self.result[tag + '_seconds'] = round(time.time() - t0)
        self.result[tag + '_end'] = reason
        self.step(tag + '-read', seconds=self.result[tag + '_seconds'], end=reason,
                  desktop=desktop_at is not None, screens_unread=unread[:20])
        verdict, why = desktop_verdict(desktop_at is not None, reason, len(unread))
        self.result[tag] = verdict
        if why:
            self.result[tag + '_why'] = why


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--guest', required=True, choices=sorted(f6.PROFILES))
    ap.add_argument('--cd', required=True, help='the install CD, only read')
    ap.add_argument('--floppy', required=True, help='the F6 floppy image (copied into the run folder)')
    ap.add_argument('--oem-from', help='the package folder whose txtsetup.oem names the choices')
    ap.add_argument('--choice', help='the txtsetup.oem option to take')
    ap.add_argument('--usb-mb', type=int, default=4096, help='the size of the USB disk (default 4096)')
    ap.add_argument('--boot-minutes', type=int, default=8, help='how long stage 2 is read (default 8)')
    ap.add_argument('--work', required=True)
    ap.add_argument('--qemu', default=os.environ.get('RDCU_QEMU64', 'qemu-system-x86_64'))
    ap.add_argument('--port', type=int, default=48780)
    ap.add_argument('--timeout', type=int, default=6000, help='seconds for text mode (default 6000)')
    ap.add_argument('--stale', type=int, default=900, help='seconds of one unanswered screen before giving up')
    ap.add_argument('--hash-cd', action='store_true')
    ap.add_argument('--stage3', action='store_true',
                    help='graphical Setup to the desktop and the starts after it (design record 0058)')
    ap.add_argument('--leg', choices=LEGS, default='f6',
                    help='with --stage3: which trace judges apply (none: the stages alone)')
    ap.add_argument('--keys', help='with --stage3: the user\'s key file (read, never printed)')
    ap.add_argument('--key-image', help='with --stage3: the key file\'s image column for this CD')
    ap.add_argument('--setup-minutes', type=int, default=150, help='graphical Setup\'s time (default 150)')
    ap.add_argument('--desktop-minutes', type=int, default=30, help='each later start\'s time (default 30)')
    ap.add_argument('--key-static', type=int, default=120,
                    help='seconds of one unchanged screen taken as the product key page (default 120)')
    a = ap.parse_args()
    if a.stage3 and not (a.keys and a.key_image):
        ap.error('--stage3 needs --keys and --key-image')
    if a.stage3 and a.guest == 'xp64':
        ap.error('--stage3 is for 2000 and 32-bit XP (record 0058, question 1253)')
    if a.stage3 and a.guest == '2000' and a.leg in ('persist', 'replug'):
        ap.error('Windows 2000 has no reg.exe or shutdown.exe: its leg is f6 or none')
    a.mode = 'install'
    a.base = None
    a.f6_key = 'usb'
    a.blank = None
    a.fat_blank = False
    return Install(a).go()


if __name__ == '__main__':
    sys.exit(main())
