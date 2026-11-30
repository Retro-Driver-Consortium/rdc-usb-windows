"""Run one BOOT feature against an extracted base download."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import re
import secrets
import shutil
import struct
import subprocess
import sys
import time

GUESTS = Path(__file__).resolve().parents[2]
for folder in (GUESTS, GUESTS / 'rdcu-nt', GUESTS / 'ehci', GUESTS / 'f6install',
               GUESTS / 'installer'):
    sys.path.insert(0, str(folder))

import qemuguest as q
import run_rdcu
import run_ehci
import run_f6install as setup
import nt_setup
from ehcibox_rig import load_ehci_screens, msgina_failure
from boot_eval import (conversion_checks, exit_code, guest_result, media_checks,
                       setup_checks, storage_attachment, xhci_attachment)

OS_NUMBER = {'2000': 5, 'xp': 6, '2003': 7, 'xp64': 6, '2003x64': 7}
AMD64 = ('xp64', '2003x64')
IMAGE = {'w2k': 'RDCU2K.IMG', 'xp': 'RDCUXP.IMG', 'w2003': 'RDCU2003.IMG'}
X86 = Path('BOOT/SETUP-NT/X86')
CD_FILES = {'USBD.SY_', 'HIDCLASS.SY_', 'HIDPARSE.SY_', 'USBSTOR.SY_'}
READY_FILES = {'TXTSETUP.OEM', 'RDCUXHCI.SYS', 'RDCUXHCI.CAT', 'RDCUHLPR.SYS',
               'RDCUXHCI.INF'}
LIST_LOG = r'C:\GR1\LIST.LOG'
FLOPPY_BYTES = 1474560
PREP_SECONDS = 600
INPUT_SECONDS = 45
CONVERSION_SECONDS = 175 * 60
RECOVERY_SECONDS = 65 * 60
AMD64_DESKTOP_SECONDS = 2400
PRELOGON_STALL_SECONDS = 600


def verify_package(package):
    sums = {}
    for line in (package / 'SHA256.TXT').read_text(encoding='utf-8-sig').splitlines():
        digest, _, name = line.partition('  ')
        if (not re.fullmatch(r'[a-f0-9]{64}', digest)
                or any(char in name for char in '\\:\0')
                or any(part in ('', '.', '..') for part in name.split('/'))
                or not (package / name).resolve().is_relative_to(package)):
            raise ValueError('invalid package sum: ' + line)
        key = name.upper()
        if key in sums or q.sha256_file(package / name) != digest:
            raise ValueError('duplicate or mismatched package sum: ' + name)
        sums[key] = digest
    inventory = {p.relative_to(package).as_posix().upper()
                 for p in package.rglob('*') if p.is_file()}
    if set(sums) != inventory - {'SHA256.TXT'}:
        raise ValueError('package tree does not match SHA256.TXT')
    return sums


def command(tag, line, log=r'C:\GR1\CMD.LOG'):
    return [line + ' >' + log + ' 2>&1', 'set RC=%ERRORLEVEL%',
            'type ' + log + ' >COM1', '>COM1 echo GR1 RC ' + tag + ' %RC%']


def shell_taskbar(screen):
    """Look for the Start button and a horizontal taskbar on the NT 5 bases."""
    if screen is None or screen.w < 640 or screen.h < 400:
        return False
    for y in range(screen.h - 42, screen.h - 5):
        columns = range(110, screen.w - 150, 16)
        bar, count = Counter(screen.px(x, y) for x in columns).most_common(1)[0]
        if count * 3 < len(columns) * 2:
            continue
        start = screen.px(5, y)
        # Leave room for Start, Quick Launch and task buttons to cover samples.
        if (start[1] > start[0] + 40 and start[1] > start[2] + 40
                and bar[2] > bar[0] + 60 and bar[2] > bar[1] + 25):
            return True
        if (min(bar) >= 224 and max(bar) - min(bar) < 16
                and sum(screen.px(x, y) == bar and screen.px(x, y + 4) != bar
                        for x in columns) * 2 >= len(columns)
                and any(max(screen.px(x, yy)) < 110
                        for yy in range(y + 5, min(y + 22, screen.h))
                        for x in range(12, 55))):
            return True
    return False


def windows2000_logon(screen):
    # Fallback calibrated on the former SP3 base, in case the same
    # classic dialog appears. The recorded SP4 start reached the desktop
    # without this fallback. The crop excludes the input fields.
    if screen is None or (screen.w, screen.h) != (800, 600):
        return False
    width = screen.w * 3
    band = b''.join(screen.rgb[y * width + 196 * 3:y * width + 302 * 3]
                    for y in range(118, 134))
    return hashlib.sha256(band).hexdigest() == 'c269838cfb09d9c3800b3b249fb6b5b344735892b1aba2e3c6dce379ca6dc48e'


def active_prep_run(screen):
    # The English NT 5 bases place Run above Start. Look for the caption's
    # R, foreground colours on both sides of the caption, and the edit field.
    # The classic and Luna captions use different fonts and colours.
    if screen is None or screen.w < 640 or screen.h < 400:
        return False
    classic = ('#####..', '##..##.', '##..##.', '##..##.',
               '#####..', '##.##..', '##..##.', '##...##')
    luna = ('#####..', '##...#.', '##...##', '##...##', '##...#.',
            '#####..', '##..#..', '##..##.', '##...##', '##....#')
    for top in range(screen.h - 245, screen.h - 175):
        if min(screen.px(10, top)) < 224:
            continue
        for glyph, offset in ((classic, 76), (luna, 79)):
            if any(''.join('#' if min(screen.px(x, y)) >= 224 else '.'
                           for x in range(10, 17)) != row
                   for y, row in enumerate(glyph, top)):
                continue
            bright = []
            for x in (90, 250):
                red, green, blue = screen.px(x, top + 5)
                bright.append(blue > red + 40 and blue > green + 30
                              and (glyph == classic or red < 45 and blue >= 180))
            # A white row at the field edges can move with the theme.
            if all(bright) and any(min(screen.px(65, top + row)) >= 240
                                   and min(screen.px(305, top + row)) >= 240
                                   for row in range(offset - 2, offset + 3)):
                return True
    return False


def crop_matches(screen, x, y, width, height, expected):
    stride = screen.w * 3
    start = y * stride + x * 3
    band = b''.join(screen.rgb[row:row + width * 3]
                    for row in range(start, start + height * stride, stride))
    return hashlib.sha256(band).hexdigest() == expected


def windows2000_restart_prompt(screen):
    # The captured English dialog is centered. Sample its active title and
    # restart question away from the cursor and the variable focus rectangle.
    if screen is None or screen.w < 640 or screen.h < 400:
        return False
    x, y = screen.w // 2, screen.h // 2
    return (crop_matches(screen, x - 313, y - 59, 145, 18,
                         'e5d13d12ba0c954832fb10f02928378818348173cd595ae50f6448f5ea35cb3f')
            and crop_matches(screen, x - 250, y + 11, 214, 13,
                             '9930a95628312e199aeb560ded8d8e9b6e1a00152ac38365725f4c71328cc862'))


def server_security_updates(screen):
    # The Server 2003 x64 base opens this centered first-logon page at 1024x768.
    return (screen is not None and (screen.w, screen.h) == (1024, 768)
            and crop_matches(screen, 139, 90, 441, 25,
                             '473fc3b65418c3943e0d1088f01d3e4b6fe42d193681206fd869561653064baf'))


def button_focus_dots(screen, x, y):
    return all(max(screen.px(x + i, y)) < 110 if i % 2 == 0
               else min(screen.px(x + i, y)) >= 120 for i in range(16))


def windows2000_no_focused(screen):
    x, y = screen.w // 2, screen.h // 2
    return button_focus_dots(screen, x + 11, y + 44)


def read_serial(path):
    try:
        data = path.read_bytes()
    except (FileNotFoundError, PermissionError):
        return []
    # A poll may see just part of a UART line. Preserve the original file.
    end = data.rfind(b'\n')
    return data[:end + 1].decode('ascii', errors='replace').splitlines()


def controller_label(args):
    if any(arg.startswith('piix3-usb-uhci,id=prepuhci,') for arg in args) or '-usb' in args:
        return 'PIIX UHCI'
    if any(arg.startswith('qemu-xhci,id=xh,') for arg in args):
        return 'qemu-xhci'
    return 'no USB controller'


class Installed(run_rdcu.Reading):
    def __init__(self, a, sums):
        a.name = a.feature
        a.elevate = None
        a.guest = 'xp' if a.system == '2003' else a.system
        super().__init__(a)
        if a.guest in run_ehci.PROFILES:
            self.p.update(run_ehci.PROFILES[a.guest])
        if a.system == '2003':
            self.p['hw'] = ['-machine', 'pc', '-cpu', 'qemu32', '-m', '1024',
                            '-rtc', 'base=localtime']
        self.layout = a.layout
        self.amd64 = a.system in AMD64
        self.sums = sums
        self.token = secrets.token_hex(8)
        self.sessions = {}
        self.result = {}
        self.output = Path(self.dir)
        self.deadline = float('inf')
        self.apply_dispatched = False

    def batch(self, folder, tag, body, power='off'):
        lines = ['@echo off', '>COM1 echo GR1 BEGIN %s-%s' % (self.token, tag),
                 'ver >COM1'] + body + ['>COM1 echo GR1 END %s-%s' % (self.token, tag)]
        if tag == 'prep':
            lines.append('if not "%RC%"=="0" goto :eof')
        lines.append(r'C:\GR1\RDCUDEV.EXE ' + power)
        (folder / (tag.upper() + '.CMD')).write_bytes(
            ('\r\n'.join(lines) + '\r\n').encode('ascii'))

    def prepare(self):
        self.output.mkdir(parents=True)
        Path(self.shots).mkdir()
        a = self.a
        self.disk = str(self.output / 'disk.qcow2')
        seed = a.prep_overlay
        base_format = q.image_format(self.qimg, a.base)
        if seed:
            # The launcher pins the seed and its original backing image.
            # Rebind only the private copy to this queue host's base path.
            shutil.copyfile(seed, self.disk)
            subprocess.run([self.qimg, 'rebase', '-u', '-f', 'qcow2',
                            '-F', base_format, '-b', str(a.base), self.disk], check=True)
        else:
            q.new_overlay(self.qimg, str(a.base), base_format, self.disk)
        self.medium = str(self.output / 'medium')
        transport = Path(self.medium)
        transport.mkdir()
        shutil.copytree(a.package, transport / 'PKG')
        shutil.copyfile(a.tool, transport / 'RDCUDEV.EXE')
        (transport / ('G' + self.token[:7] + '.TAG')).touch()
        self.result = dict(base=str(a.base), base_sha256=q.sha256_file(a.base),
                           qemu=q.qemu_version(self.qemu), os=a.system,
                           package_sha256=q.sha256_file(a.package / 'SHA256.TXT'),
                           boot_sha256={name: digest for name, digest in self.sums.items()
                                        if name.startswith('BOOT/')
                                        or name in ('INSTALL.BAT', 'TOOLS/RDCUINST/RDCUINST.EXE')},
                           controller={'convert': 'qemu-xhci', 'folder': 'PIIX UHCI',
                                       'floppy': 'PC floppy'}[a.feature])
        if seed:
            self.result['prep_overlay_sha256'] = q.sha256_file(seed)
        init = [r'if not "%SystemDrive%"=="C:" goto :eof', r'md C:\GR1',
                r'copy /y "%~dp0RDCUDEV.EXE" C:\GR1\ >nul']
        if a.feature == 'convert':
            shutil.copyfile(a.probe, transport / 'RDCUREAD.EXE')
            stick = self.output / 'prep-stick'
            stick.mkdir()
            self.prep_marker = 'P' + self.token[:7] + '.TAG'
            (stick / self.prep_marker).touch()
            self.stick = str(self.output / 'prep.qcow2')
            q.make_fat_image(self.qimg, str(stick), self.stick)
            self.stage_convert(transport, init)
        else:
            self.stage_media(transport, init)

    def stage_convert(self, transport, init):
        exe = r'"%~dp0PKG\BOOT\CONVERT\RDCUBOOT.EXE"'
        native = r'"%~dp0PKG\BOOT\CONVERT\X64\RDCUBOOT.EXE"' if self.amd64 else exe
        probe = r'C:\GR1\RDCUREAD.EXE ' + LIST_LOG
        init = init + [r'copy /y "%~dp0RDCUREAD.EXE" C:\GR1\ >nul']
        prep = [r'C:\GR1\RDCUREAD.EXE /prepare %s %d >COM1 2>&1'
                % (self.prep_marker, PREP_SECONDS),
                'set RC=%ERRORLEVEL%', '>COM1 echo GR1 RC prep %RC%']
        if self.a.system == '2003x64':
            prep += ['if not "%RC%"=="0" goto prep_end']
            prep += command('bootcfg', 'bootcfg /raw "/SOS /BOOTLOG" /A /ID 1')
        prep_init = init + [r'if not exist C:\GR1\RDCUREAD.EXE goto :eof']
        if self.a.system == '2003x64':
            prep_init.append(r'C:\GR1\RDCUREAD.EXE /close-startup')
        # Run under the desktop account before the disk can move to USB.
        # Windows 2000 also supplies Windows Script Host.
        saver = ['Set shell = CreateObject("WScript.Shell")']
        for profile in (r'HKEY_USERS\.DEFAULT', 'HKEY_CURRENT_USER'):
            saver.append(r'shell.RegWrite "%s\Control Panel\Desktop\ScreenSaveActive", '
                         r'"0", "REG_SZ"' % profile)
        (transport / 'NOSAVER.VBS').write_bytes(
            ('\r\n'.join(saver) + '\r\n').encode('ascii'))
        prep_init += [r'cscript //nologo "%~dp0NOSAVER.VBS" >COM1 2>&1',
                      'set RC=%ERRORLEVEL%',
                      'if not "%RC%"=="0" (',
                      '    >COM1 echo GR1 PREP SCREEN SAVER WRITE FAILED',
                      '    goto prep_end',
                      ')',
                      '>COM1 echo GR1 PREP READY ' + self.token]
        self.batch(transport, 'prep', prep_init + prep + [':prep_end'], power='restart-clean')
        init += [r'copy /y "%~dp0USB?.CMD" C:\GR1\ >nul']
        convert = command('list', native + ' /convert /list /source:%~dp0PKG', LIST_LOG)
        convert += command('before', probe)
        convert += command('convert', exe + ' /convert /yes /source:%~dp0PKG')
        convert += command('applied', probe)
        self.batch(transport, 'convert', init + convert, power='restart')
        self.batch(transport, 'usb1', [
            r'>C:\GR1\WRITE.TXT echo %s' % self.token,
            'if not errorlevel 1 >COM1 echo GR1 WRITE %s' % self.token,
        ])
        self.batch(transport, 'usb2', [
            r'if exist C:\GR1\WRITE.TXT for /f %%t in (C:\GR1\WRITE.TXT) do >COM1 echo GR1 READ %%t',
        ])
        restore = []
        if self.a.system != '2000':
            # Keep the service children visible when a registry undo stalls.
            for service in (('rdcuxhci',) if self.amd64 else ('rdcuhlpr', 'rdcuxhci')):
                restore.append(r'reg query "HKLM\SYSTEM\CurrentControlSet\Services\%s" /s >COM1 2>&1'
                               % service)
        restore += ['>COM1 echo GR1 RC restore-services 0']
        restore += command('restore', native + ' /restore /yes')
        restore += command('restored', probe)
        self.batch(transport, 'restore', restore, power='restart')
        self.batch(transport, 'resume', restore, power='restart')
        self.batch(transport, 'after', command('after', exe + ' /convert /list /source:%~dp0PKG'))

    def stage_media(self, transport, body):
        a = self.a
        self.members = sorted(p.name.upper() for p in (a.package / X86).iterdir() if p.is_file())
        folder = a.feature == 'folder'
        if folder:
            stick = self.output / 'stick-source'
            stick.mkdir()
            (stick / 'GR1DST.TAG').touch()
            self.stick = str(self.output / 'stick.qcow2')
            q.make_fat_image(self.qimg, str(stick), self.stick)
            body += ['set DST=',
                     r'for %%d in (D E F G H I J) do if exist %%d:\GR1DST.TAG set DST=%%d:\MEDIA',
                     'if not defined DST goto :eof', 'md "%DST%"']
        else:
            self.floppy = self.output / 'write.img'
            data = bytearray((a.package / 'BOOT' / 'IMAGES' / IMAGE[a.target]).read_bytes())
            if len(data) != FLOPPY_BYTES:
                raise ValueError('expected a 1.44 MB packaged image')
            self.expected = hashlib.sha256(data).hexdigest()
            data[100] ^= 1
            self.floppy.write_bytes(data)
            self.before = q.sha256_file(self.floppy)
            body += ['set DST=A:\\']

        install = (r'call "%%~dp0PKG\INSTALL.BAT" /console /boot:disk /bootsys:%s '
                   '/bootmedia:%s /bootdst:%%DST%% /nopause' % (a.target, a.feature))
        body += [r'pushd "%~dp0PKG"']
        body += command('list', install + ' /list')
        if folder:
            body += [r'dir /a /b "%DST%" >C:\GR1\DIR.TXT 2>nul',
                     r'for %%s in (C:\GR1\DIR.TXT) do if %%~zs==0 echo GR1 EMPTY>COM1']
        body += command('write', install + ' /yes')
        if folder:
            body += command('repeat', install + ' /yes')
            body += ['for /f "delims=" %%f in (\'dir /a /b "%DST%"\') do echo GR1 FILE %%f>COM1']
            for name in self.members:
                body += command('fc-' + name,
                                r'fc /b "%%DST%%\%s" "%%~dp0PKG\BOOT\SETUP-NT\X86\%s"' % (name, name))
        self.batch(transport, 'media', body)

    def qemu_args(self, tag):
        args = super().qemu_args(tag)
        if self.a.system == '2000':
            args[args.index('reboot=shutdown')] = 'reboot=reset'
        if tag in ('prep', 'restore', 'resume') or self.a.feature != 'convert':
            idx = next(i for i, value in enumerate(args) if value.startswith('qemu-xhci,'))
            del args[idx - 1:idx + 1]
            if tag == 'prep':
                args += ['-device', 'piix3-usb-uhci,id=prepuhci,addr=0x1.0x2',
                         '-drive', 'if=none,format=qcow2,id=prepstick,file=' + self.stick]
            elif self.a.feature == 'floppy':
                args += ['-drive', 'file=%s,format=raw,if=floppy,index=0' % self.floppy]
            elif self.a.feature == 'folder':
                args += ['-usb', '-drive', 'if=none,format=qcow2,id=stick,file=' + self.stick,
                         '-device', 'usb-storage,drive=stick,removable=on']
        if getattr(self.a, 'cd', None) and (tag == 'prep' or (tag == 'convert' and self.amd64)):
            args += ['-drive', 'file=%s,format=raw,media=cdrom,if=ide,index=2' % self.a.cd]
        if tag.startswith('usb'):
            # Keep hd0's backend but remove both IDE front ends and md0.
            remove = [i for i, value in enumerate(args)
                      if value.startswith(('ide-hd,drive=', 'if=none,id=md0,', 'order=c'))]
            for i in reversed(remove):
                del args[i - 1:i + 1]
            args += ['-device', 'usb-storage,bus=xh.0,port=4,drive=hd0,id=bootdisk,'
                     'removable=off,bootindex=1']
        return args

    def launch_line(self, tag):
        if tag.startswith('usb'):
            return r'cmd /c C:\GR1\%s.CMD' % tag.upper()
        return (r'cmd /c for %%d in (D E F G H I J) do @if exist '
                r'%%d:\G%s.TAG call %%d:\%s.CMD' % (self.token[:7], tag.upper()))

    def start(self, tag):
        for port in (self.qmp, self.vnc + 5900):
            if not q.port_free(port):
                raise RuntimeError('port %d is in use' % port)
        args = self.qemu_args(tag)
        proc = q.start_qemu(self.qemu, args, self.dir, tag, self.qmp, guest=self.a.guest)
        try:
            self.note('boot %s started, pid %d, %s' % (tag, proc.pid, controller_label(args)))
            with (self.output / 'pids.txt').open('a') as out:
                out.write('%d\n' % proc.pid)
        except OSError:
            q.stop_qemu(proc, self.qmp)
            raise
        self.boots.append(tag)
        return proc

    def remaining(self, tag):
        seconds = self.deadline - time.monotonic()
        if seconds <= 0:
            raise RuntimeError(tag + ': conversion leg deadline reached')
        return seconds

    def desktop(self, proc, tag):
        timeout = self.a.desktop_timeout
        deadline = min(self.deadline, time.monotonic() + timeout)
        scratch = self.output / 'g.ppm'
        next_logon = time.monotonic() + self.a.settle
        restart_count = enters = next_wake = 0
        ready = False
        watch_prelogon = tag == 'convert' and self.a.system == '2003x64'
        previous = None
        while proc.poll() is None and time.monotonic() < deadline:
            current = q.grab(self.qmp, str(scratch))
            taskbar = shell_taskbar(current)
            if ready and taskbar:
                return True
            ready = taskbar
            now = time.monotonic()
            if not taskbar and now >= next_wake and load_ehci_screens().xp_boot(current):
                q.send_chord(self.qmp, 'shift')
                self.note('%s: Shift sent for logo on black' % tag)
                next_wake = now + 30
            if watch_prelogon:
                digest = (current.digest() if current and not taskbar
                          and (current.w, current.h) == (1024, 768) else None)
                if digest is None or digest != previous:
                    unchanged_since = now
                elif now - unchanged_since >= PRELOGON_STALL_SECONDS:
                    q.write_png(Path(self.shots) / 'convert-prelogon-stalled.png', current)
                    raise RuntimeError('convert: 1024x768 pre-logon display unchanged for %d seconds'
                                       % PRELOGON_STALL_SECONDS)
                previous = digest
            if self.a.system == '2000' and not taskbar and now >= next_logon:
                if msgina_failure(current):
                    restart_count += 1
                    self.shot('%s-gina-%d' % (tag, restart_count))
                    if restart_count > 5:
                        raise RuntimeError(tag + ': repeated msgina.dll logon failure')
                    q.send_chord(self.qmp, 'ret')
                    self.note('%s: Enter sent to the default Restart button' % tag)
                    next_logon = time.monotonic() + 45
                    enters = 0
                elif enters < 3 and windows2000_logon(current):
                    self.shot('%s-logon-%d' % (tag, enters + 1))
                    q.send_chord(self.qmp, 'ret')
                    self.note('%s: Enter sent at the Windows 2000 logon box' % tag)
                    next_logon = time.monotonic() + 20
                    enters += 1
            time.sleep(5)
        return False

    def wait_serial(self, proc, path, marker, timeout, stop=None):
        until = min(self.deadline, time.monotonic() + timeout)
        while True:
            ended = proc.poll() is not None
            lines = read_serial(path)
            if marker in lines or stop in lines:
                return lines
            if ended or time.monotonic() >= until:
                return None
            time.sleep(2)

    def finish_server_startup(self, proc):
        scratch = str(self.output / 'g.ppm')
        deadline = min(self.deadline, time.monotonic() + 8)
        while proc.poll() is None and time.monotonic() < deadline:
            current = q.grab(self.qmp, scratch)
            if server_security_updates(current):
                break
            time.sleep(1)
        else:
            return
        # Enter is safe only when the captured Finish control has focus.
        if not button_focus_dots(current, 781, 618):
            q.write_png(Path(self.shots) / 'prep-post-setup-security.png', current)
            raise RuntimeError('prep: Post-Setup Security Updates Finish is not focused')
        q.send_chord(self.qmp, 'ret')
        q.write_png(Path(self.shots) / 'prep-post-setup-security.png', current)
        deadline = min(self.deadline, time.monotonic() + 15)
        while proc.poll() is None and time.monotonic() < deadline:
            time.sleep(1)
            current = q.grab(self.qmp, scratch)
            if current is not None and not server_security_updates(current):
                self.note('prep: closed Post-Setup Security Updates with Finish')
                return
        raise RuntimeError('prep: Post-Setup Security Updates did not close')

    def defer_prep_restart(self, screen, scratch):
        q.write_png(Path(self.shots) / 'prep-restart-prompt.png', screen)
        if not windows2000_no_focused(screen):
            q.send_chord(self.qmp, 'tab')
            time.sleep(0.3)
            screen = q.grab(self.qmp, scratch)
        if not windows2000_restart_prompt(screen) or not windows2000_no_focused(screen):
            raise RuntimeError('prep: restart prompt No button did not take focus')
        q.send_chord(self.qmp, 'ret')
        self.note('prep: deferred Windows 2000 device restart with No')
        time.sleep(1)

    def prep_run_box(self, proc, text, capture=None):
        scratch = str(self.output / 'g.ppm')
        deadline = min(self.deadline, time.monotonic() + 15)
        opened = False
        def restart_prompt(screen):
            return self.a.system == '2000' and windows2000_restart_prompt(screen)

        while proc.poll() is None and time.monotonic() < deadline:
            current = q.grab(self.qmp, scratch)
            if restart_prompt(current):
                self.defer_prep_restart(current, scratch)
                opened = active_prep_run(q.grab(self.qmp, scratch))
                continue
            if not opened:
                q.send_chord(self.qmp, 'esc')
                time.sleep(0.2)
                q.send_chord(self.qmp, 'meta_l-r', self.layout)
                time.sleep(1)
                opened = True
                current = q.grab(self.qmp, scratch)
                if restart_prompt(current):
                    continue
            if active_prep_run(current):
                q.send_chord(self.qmp, 'home')
                time.sleep(0.2)
                q.send_chord(self.qmp, 'shift-end')
                time.sleep(0.2)
                current = q.grab(self.qmp, scratch)
                if restart_prompt(current):
                    continue
                if not active_prep_run(current):
                    return False
                q.send_text(self.qmp, text, self.layout)
                focused = q.grab(self.qmp, scratch)
                if restart_prompt(focused):
                    continue
                if not active_prep_run(focused):
                    return False
                q.send_chord(self.qmp, 'ret')
                if capture:
                    q.write_png(capture, focused)
                return True
            time.sleep(1)
        return False

    def launch_guest(self, proc, path, tag):
        marker = 'GR1 BEGIN %s-%s' % (self.token, tag)
        prep = tag == 'prep'
        if prep:
            if self.a.system == '2003x64':
                self.finish_server_startup(proc)
            q.send_chord(self.qmp, 'meta_l-m')
            time.sleep(2)
        other = 'dvorak' if self.layout == 'qwerty' else 'qwerty'
        for layout in (self.layout, other):
            if proc.poll() is not None:
                break
            self.layout = layout
            # Prove the layout and COM1 with a harmless command before any write.
            key = 'GR1 INPUT %s-%s' % (self.token, layout)
            self.remaining(tag)
            proof = 'cmd /c >COM1 echo ' + key
            if prep:
                if not self.prep_run_box(proc, proof):
                    self.shot('%s-focus-%s' % (tag, layout))
                    continue
            else:
                self.run_box(proof)
            if self.wait_serial(proc, path, key, INPUT_SECONDS) is not None:
                self.remaining(tag)
                if tag == 'convert':
                    self.apply_dispatched = True
                line = self.launch_line(tag)
                if prep:
                    if not self.prep_run_box(proc, line, Path(self.shots) / "prep-run-focused.png"):
                        self.shot(tag + '-batch-focus')
                        raise RuntimeError(tag + ': Run lost focus before batch launch')
                else:
                    self.run_box(line)
                if self.wait_serial(proc, path, marker, 120) is not None:
                    self.note('%s: batch started with %s' % (tag, layout))
                    return
                if proc.poll() is None:
                    self.shot(tag + '-batch-missing')
                raise RuntimeError(tag + ': keyboard and COM1 work but no batch start marker')
            if proc.poll() is None:
                self.shot('%s-launch-%s' % (tag, layout))
        raise RuntimeError(tag + ': no keyboard/COM1 proof with either keyboard layout')

    def session(self, tag):
        self.remaining(tag)
        proc = self.start(tag)
        path = self.output / ('serial-' + tag + '.log')
        marker = 'GR1 END %s-%s' % (self.token, tag)
        try:
            if tag in ('prep', 'restore', 'resume') or tag.startswith('usb'):
                tree = q.hmp(self.qmp, 'info qtree')
                self.result.setdefault('qemu_qtree', {})[tag] = tree
                if tag == 'prep':
                    if ('dev: piix3-usb-uhci, id "prepuhci"' not in tree
                            or 'bus: prepuhci.0' not in tree or 'dev: qemu-xhci,' in tree):
                        raise RuntimeError('prep: expected PIIX UHCI without xHCI')
                elif tag in ('restore', 'resume'):
                    if 'bus: main-system-bus' not in tree or 'dev: qemu-xhci,' in tree:
                        raise RuntimeError(tag + ': expected a live device tree without xHCI')
                elif not xhci_attachment(tree, 'xh', 'bootdisk', 'hd0'):
                    raise RuntimeError(tag + ': boot disk missing from live xHCI bus')
            if not self.desktop(proc, tag):
                self.remaining(tag)
                if proc.poll() is None:
                    self.shot(tag + '-no-shell')
                raise RuntimeError(tag + ': Explorer taskbar did not appear')
            if self.a.system == '2000':
                q.qmp(self.qmp, 'set-action', {'reboot': 'shutdown'})
            if tag in ('convert', 'after'):
                watcher = run_rdcu.screens.Watcher(self.qmp, self.layout, 'xp', self.shots, self.note)
                watcher.prefix = tag + '-'
                self.note(watcher.cancel_fnh(3))
            self.shot(tag + '-desktop')
            self.launch_guest(proc, path, tag)
            timeout = max(self.a.timeout, PREP_SECONDS + 60) if tag == 'prep' else self.a.timeout
            until = time.monotonic() + timeout
            lines = None
            if tag == 'prep':
                # PS/2 carries logon and launch. Attach the keyboard before
                # storage can satisfy the native probe and trigger a restart.
                ready = 'GR1 PREP READY ' + self.token
                progress = self.wait_serial(proc, path, ready, INPUT_SECONDS, stop=marker)
                if progress is None:
                    raise RuntimeError('prep: batch did not signal readiness for USB devices')
                if 'GR1 PREP SCREEN SAVER WRITE FAILED' in progress:
                    raise RuntimeError('prep: could not disable the screen saver; see serial-prep.log')
                if marker in progress:
                    raise RuntimeError('prep: batch ended before attachment of the scratch stick')
                q.qmp(self.qmp, 'device_add', {'driver': 'usb-kbd', 'id': 'prepkbd',
                                              'bus': 'prepuhci.0', 'port': '2',
                                              'display': 'rvga', 'usb_version': 1})
                q.qmp(self.qmp, 'device_add', {'driver': 'usb-storage', 'bus': 'prepuhci.0',
                                             'port': '1', 'drive': 'prepstick', 'removable': True})
                tree = q.hmp(self.qmp, 'info qtree')
                self.result['qemu_qtree']['prep-with-stick'] = tree
                self.result['qemu_qtree']['prep-with-keyboard'] = tree
                if not storage_attachment(tree, 'piix3-usb-uhci', 'prepuhci', '', 'prepstick'):
                    raise RuntimeError('prep: scratch stick missing from live UHCI bus')
                if 'dev: usb-kbd, id "prepkbd"' not in tree:
                    raise RuntimeError('prep: keyboard missing from live UHCI tree')
                until = time.monotonic() + timeout
            if lines is None:
                lines = self.wait_serial(proc, path, marker, until - time.monotonic())
            if lines is None:
                self.remaining(tag)
                if proc.poll() is None:
                    self.shot(tag + '-incomplete')
                raise RuntimeError(tag + ': no complete guest serial output')
            self.sessions[tag] = guest_result(lines, self.token + '-' + tag)
            if tag == 'prep':
                prep = exit_code(self.sessions[tag], 'prep')
                if 'GR1 PREP MOUNTED ' + self.prep_marker not in self.sessions[tag]:
                    raise RuntimeError('prep: tagged stick mount was not reported; see serial-prep.log')
                if prep != 0:
                    raise RuntimeError('prep: USB service or driver readiness check failed after mount; '
                                       'see serial-prep.log')
                if self.a.system == '2003x64' and exit_code(self.sessions[tag], 'bootcfg') != 0:
                    raise RuntimeError('prep: bootcfg did not enable boot diagnostics; see serial-prep.log')
            if not self.wait_off(proc, seconds=min(300, self.remaining(tag))) or proc.returncode != 0:
                raise RuntimeError(tag + ': QEMU did not end cleanly after shutdown request')
        finally:
            q.stop_qemu(proc, self.qmp)

    def recover(self):
        self.result['restore_resume_needed'] = None
        self.session('restore')
        code = exit_code(self.sessions['restore'], 'restore')
        if code is not None:
            self.result['restore_resume_needed'] = code == 6
        if code == 6:
            self.note('restore: restarting IDE without xHCI to resume recovery')
            self.session('resume')
            code = exit_code(self.sessions['resume'], 'restore')
        if code == 0:
            self.session('after')

    def go(self):
        overall = time.monotonic() + CONVERSION_SECONDS
        self.prepare()
        errors = (OSError, RuntimeError, ValueError, q.QmpError, subprocess.SubprocessError)
        if self.a.feature == 'convert':
            # Leave time to read the journal even if a USB boot stalls.
            self.deadline = overall - RECOVERY_SECONDS
            try:
                self.session('prep')
                if exit_code(self.sessions['prep'], 'prep') != 0:
                    raise RuntimeError('Windows did not install the USB prerequisites; see serial-prep.log')
                self.session('convert')
                if exit_code(self.sessions['convert'], 'convert') != 3:
                    raise RuntimeError('converter did not commit; see serial-convert.log')
                for tag in ('usb1', 'usb2'):
                    try:
                        self.session(tag)
                    except errors as exc:
                        self.result['usb_error'] = str(exc)
                        raise
            except errors as exc:
                self.result['error'] = str(exc)
            finally:
                code = exit_code(self.sessions.get('convert', []), 'convert')
                if code in (3, 6) or (code is None and self.apply_dispatched):
                    self.deadline = overall
                    try:
                        self.recover()
                    except errors as exc:
                        self.result['restore_error'] = str(exc)
                        self.result.setdefault('error', str(exc))
            checks = conversion_checks(self.sessions, OS_NUMBER[self.a.system], self.token, self.amd64)
            checks['Windows USB prerequisites installed'] = exit_code(self.sessions.get('prep', []), 'prep') == 0
        else:
            try:
                self.session('media')
            except errors as exc:
                self.result['error'] = str(exc)
            hashes = {}
            if self.a.feature == 'floppy':
                hashes = dict(before=self.before, after=q.sha256_file(self.floppy),
                              expected=self.expected)
                self.result['floppy_sha256'] = hashes
            checks = media_checks(self.sessions.get('media', []), self.a.feature,
                                  self.members, **hashes)
        self.result['sessions'] = self.sessions
        return finish(self.output, self.result, checks)


def finish(folder, result, checks):
    passed = all(checks.values()) and 'error' not in result
    result.update(checks=checks, verdict='PASS' if passed else 'FAIL')
    (folder / 'result.json').write_text(json.dumps(result, indent=2) + '\n', encoding='ascii')
    print(json.dumps(result, indent=2), flush=True)
    return 0 if passed else 2


def text_setup(a, sums):
    a.guest = 'xp' if a.system == '2003' else a.system
    a.hash_cd = True
    a.f6_key = 'usb'
    a.mode = 'install'
    a.usb_mb = 4096
    a.choice = 'RDCUXW2K'
    if a.floppy.stat().st_size != FLOPPY_BYTES:
        raise ValueError('expected a 1.44 MB full X86 floppy image')
    files = {name.upper(): data for name, data in setup.packaged_files(a.floppy).items()}
    local = {'TXTSETUP.OEM', 'RDCUXHCI.CAT'}
    shared = {name.split('/')[-1]: digest for name, digest in sums.items()
              if name.startswith('BOOT/SETUP-NT/X86/') and name.split('/')[-1] not in local}
    if set(files) != set(shared) | CD_FILES | local:
        raise ValueError('full X86 floppy inventory differs from ready X86 plus matching CD files')
    if any(hashlib.sha256(files[name]).hexdigest() != digest for name, digest in shared.items()):
        raise ValueError('full X86 floppy driver bytes differ from the package')
    oem = files['TXTSETUP.OEM'].decode('ascii')
    try:
        wanted = setup.f6.resolve_choice(setup.f6.oem_choices(oem), a.choice)
    except SystemExit as exc:
        raise ValueError(str(exc)) from exc
    a.work.mkdir(parents=True, exist_ok=False)
    oem_dir = a.work / 'oem'
    oem_dir.mkdir()
    (oem_dir / 'txtsetup.oem').write_bytes(files['TXTSETUP.OEM'])
    a.oem_from = str(oem_dir)
    run = setup.Install(a)
    try:
        run.prepare()
        run.result.update(media_sha256={n: hashlib.sha256(data).hexdigest() for n, data in files.items()},
                          package_sha256=q.sha256_file(a.package / 'SHA256.TXT'),
                          controller='qemu-xhci', os=a.system)
        try:
            if not q.port_free(run.port):
                raise RuntimeError('QMP port is in use')
            run.proc = q.start_qemu(run.qemu, run.args(), run.dir, 'run', run.port)
            try:
                run.g = setup.ntvm.Qmp(run.port, timeout=60)
                try:
                    tree = run.g.hmp('info qtree')
                    run.result['qemu_qtree'] = tree
                    if not xhci_attachment(tree, 'xhci', 'ustick', 'usbd'):
                        raise RuntimeError('Setup disk missing from live xHCI bus')
                    run.loop1()
                finally:
                    run.g.close()
            finally:
                q.stop_qemu(run.proc, run.port)
        except (OSError, RuntimeError, ValueError, q.QmpError) as exc:
            run.result['error'] = str(exc)
    finally:
        if run.log:
            run.log.close()
    return finish(Path(run.dir), run.result, setup_checks(run.result, wanted))


def probe_machine(path):
    with path.open('rb') as probe:
        dos = probe.read(64)
        if len(dos) == 64 and dos.startswith(b'MZ'):
            offset, = struct.unpack_from('<I', dos, 60)
            if offset >= len(dos):
                probe.seek(offset)
                pe = probe.read(6)
                if len(pe) == 6 and pe.startswith(b'PE\x00\x00'):
                    return struct.unpack_from('<H', pe, 4)[0]
    return None


def preflight(a):
    if a.work.exists():
        raise ValueError('use a fresh work folder for each run: ' + str(a.work))
    if a.feature == 'f6':
        required = [a.cd, a.floppy]
    else:
        required = [a.base, a.tool]
    if a.feature == 'convert':
        required += [a.probe, a.package / 'BOOT/CONVERT/RDCUBOOT.EXE']
        if a.system in AMD64:
            required += [a.package / 'BOOT/CONVERT/X64/RDCUBOOT.EXE']
        if a.cd:
            required.append(a.cd)
        if a.system == '2003x64':
            if not a.prep_overlay:
                raise ValueError('Server 2003 x64 conversion requires --prep-overlay')
            required.append(a.prep_overlay)
    elif a.feature in ('folder', 'floppy'):
        required += [a.package / 'INSTALL.BAT', a.package / 'tools/rdcuinst/RDCUINST.EXE']
    if a.feature != 'convert':
        required += [a.package / X86 / name for name in sorted(READY_FILES)]
    if a.feature == 'floppy':
        required += [a.package / 'BOOT/IMAGES' / IMAGE[a.target]]
    for path in required:
        if not path.is_file():
            raise ValueError('missing input: ' + str(path))
    if a.feature == 'convert':
        machine = 0x8664 if a.system in AMD64 else 0x014c
        if probe_machine(a.probe) != machine:
            raise ValueError('expected a native RDCUREAD PE machine %#06x for %s: %s'
                             % (machine, a.system, a.probe))
    if not shutil.which(a.qemu):
        raise ValueError('QEMU executable not found: ' + a.qemu)
    return verify_package(a.package)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('feature', choices=('convert', 'folder', 'floppy', 'f6', 'ntsetup'))
    parser.add_argument('--system', choices=(*OS_NUMBER, *nt_setup.FAMILIES), required=True)
    parser.add_argument('--target', choices=IMAGE)
    parser.add_argument('--package', type=Path, required=True)
    parser.add_argument('--work', type=Path, required=True)
    parser.add_argument('--qemu', required=True)
    parser.add_argument('--port', type=int, required=True)
    parser.add_argument('--base', type=Path)
    parser.add_argument('--prep-overlay', type=Path,
                        help='required Server 2003 x64 offline seed for this exact backing image')
    parser.add_argument('--tool', type=Path, help='x86 RDCUDEV.EXE for shutdown')
    parser.add_argument('--probe', type=Path, help='native-width RDCUREAD.EXE for conversion')
    parser.add_argument('--cd', type=Path,
                        help='matching Windows installation CD for Setup or conversion prep')
    parser.add_argument('--controller', choices=nt_setup.CONTROLLERS)
    parser.add_argument('--setup-disks', type=Path, nargs='+', default=[],
                        help='Windows NT Setup boot floppies in order')
    parser.add_argument('--floppy', type=Path, help='locally assembled Setup floppy image')
    parser.add_argument('--layout', choices=('dvorak', 'qwerty'))
    parser.add_argument('--settle', type=int, default=120,
                        help='minimum seconds before acting on Windows 2000 logon prompts')
    parser.add_argument('--timeout', type=int)
    parser.add_argument('--desktop-timeout', type=int, help='seconds to wait for the Explorer taskbar')
    parser.add_argument('--stale', type=int, default=900, help='seconds on an unchanged Setup screen')
    a = parser.parse_args()
    if a.layout is None:
        a.layout = 'dvorak' if a.system in ('2000', 'xp64') else 'qwerty'
    if a.timeout is None:
        a.timeout = {'f6': 6000, 'ntsetup': 1800}.get(a.feature, 1200)
    if a.desktop_timeout is None:
        a.desktop_timeout = AMD64_DESKTOP_SECONDS if a.system in AMD64 else a.timeout
    for name in ('package', 'work', 'base', 'tool', 'probe', 'prep_overlay', 'cd', 'floppy'):
        value = getattr(a, name)
        if value is not None:
            setattr(a, name, value.resolve())
    if a.prep_overlay and (a.feature, a.system) != ('convert', '2003x64'):
        parser.error('--prep-overlay requires Server 2003 x64 conversion')
    if a.feature == 'ntsetup':
        if a.system not in nt_setup.FAMILIES or not a.cd or not a.controller:
            parser.error('NT Setup requires --system nt4|nt35|nt351, --cd and --controller')
        if a.system != 'nt4' and not a.setup_disks:
            parser.error('NT 3.5 and 3.51 require --setup-disks in boot order')
        try:
            return nt_setup.run(a, verify_package(a.package), finish)
        except (OSError, RuntimeError, ValueError) as exc:
            parser.exit(4, 'not runnable: %s\n' % exc)
    if a.system not in OS_NUMBER:
        parser.error('this feature requires an installed Windows profile')
    if a.system in AMD64 and a.feature != 'convert':
        parser.error('x64 profiles require installed conversion')
    if a.feature == 'f6':
        if not (a.cd and a.floppy):
            parser.error('F6 requires --cd and --floppy')
    elif not (a.base and a.tool) or (a.feature != 'convert' and not a.target):
        parser.error('installed legs require --base and --tool; media writes require --target')
    elif a.feature == 'convert' and not a.probe:
        parser.error('conversion requires --probe')
    try:
        sums = preflight(a)
        if a.feature == 'f6':
            return text_setup(a, sums)
        return Installed(a, sums).go()
    except (OSError, RuntimeError, ValueError, subprocess.SubprocessError) as exc:
        parser.exit(4, 'not runnable: %s\n' % exc)


if __name__ == '__main__':
    sys.exit(main())
