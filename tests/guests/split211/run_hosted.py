"""Unattended storage unplug and controller recovery under rdc-winwdm."""

import argparse
import importlib
import os
import shutil
import struct
import subprocess
import sys
import time
from itertools import groupby
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from evidence import FAULT_OFF, FAULT_REG, FIRE, GUESTS, fault_checks, finish, flavour, guest_error, ordered, tail

import qemuguest as q
from screens import blue_message, same_but_cursor

CASE = 'msc-stick'
CUT_DOUBLINGS = 11
CUT_BYTES = (64 << 10) << CUT_DOUBLINGS
CUT_MIN = 256 << 10
COMPLETE = 'RIG END'
FINAL_WAIT = ('RIG FINAL WAIT ENTER', 'RIG FINAL WAIT RETURN', 'RIG FINAL WAIT OK')
FINAL_WAIT_FAILED = 'RIG FINAL WAIT FAILED'
W95_FAULT_HELPER = 'RDCU95F.EXE'


def load_hosted(path):
    if not path.is_file():
        raise ValueError('class rig file is missing: ' + str(path))
    sys.path.insert(0, str(path.resolve().parent))
    return importlib.import_module('run_clswdm')


def guest_batch(rig, w95, case):
    """Use the class rig's installation and NT volume scan on the two hosts."""
    if w95:
        data, output = r'C:\ST', r'C:\ST\FC.TXT'
        wait = r'choice /c:x /t:x,{} /n >NUL'
        lines = ['@echo off', r'if exist C:\ST\DONE.TXT goto end', r'echo x>C:\ST\DONE.TXT']
    else:
        data, output = 'A:', r'A:\FC.TXT'
        wait = r'a:\hostctl hold NUL {} >NUL'
        lines = rig.nt_run_cmd(CASE).splitlines()
        lines = lines[:lines.index('echo ST BEGIN >COM1')]
    lines += ['echo.>COM1', 'echo RIG BEGIN>COM1']

    def scan(label, letters, target):
        return ['set N=', ':' + label, 'set S=',
                'for %%d in (' + letters + r') do if exist %%d:\TESTDATA.BIN set S=%%d',
                'if not "%S%"=="" goto ' + target,
                'if "%N%"=="xxxxxxxxxxxxxxxxxx" goto failed',
                wait.format(10), 'set N=%N%x', 'goto ' + label, ':' + target]

    def compare(source, destination, tag):
        lines = ['fc /b %s %s >%s' % (source, destination, output)]
        if w95:
            lines += ['find "no differences" %s >NUL' % output]
        return lines + ['if errorlevel 1 goto failed', 'echo RIG %s OK>COM1' % tag]

    def w95_step(command, tag):
        return [
            r'if exist C:\ST\STEP.OK del C:\ST\STEP.OK',
            r'if exist C:\ST\STEP.OK goto failed',
            'echo RIG %s ENTER>COM1' % tag,
            r'start /w /m C:\ST\%s %s' % (W95_FAULT_HELPER, command),
            'echo RIG %s RETURN>COM1' % tag,
            r'if exist C:\ST\STEP.OK goto ' + command + 'ok',
            'echo RIG %s FAILED>COM1' % tag,
            'goto failed',
            ':' + command + 'ok',
        ]

    def w95_find(command, tag):
        return ['set S=', r'if exist C:\ST\VOL.BAT del C:\ST\VOL.BAT'] + w95_step(command, tag) + [
            r'if not exist C:\ST\VOL.BAT goto failed', r'call C:\ST\VOL.BAT',
            'if "%S%"=="" goto failed',
            f'echo RIG {tag} LETTER %S%>COM1']

    letters = 'D E F G H I J K L M N' if w95 else 'C D E F G H I J K L M N O P'
    w95_fault = w95 and case == 'fault'
    lines += w95_find('base', 'BASE PROBE') if w95_fault else scan('findbase', letters, 'gotbase')
    lines += ['set L=%S%']
    lines += compare(data + r'\TESTDATA.BIN', r'%S%:\TESTDATA.BIN', 'BASE')
    if case == 'unplug':
        # Grow the floppy's 64 KiB seed on the IDE disk so the run has
        # the same drive ordering as the class rig on both guests.
        if not w95:
            lines += [r'md C:\ST 2>NUL']
        source = data + r'\RAND.BIN'
        for i in range(CUT_DOUBLINGS):
            dest = r'C:\ST\BIG%d.BIN' % (i % 2)
            lines += [r'if exist %s del %s' % (dest, dest),
                      'copy /b %s+%s %s >NUL' % (source, source, dest),
                      'if not exist %s goto failed' % dest]
            source = dest
        lines += [
            'echo RIG CUT BEGIN>COM1',
            r'copy /b ' + source + r' %S%:\CUT.BIN >NUL',
            'echo RIG COPY RETURNED>COM1',
            'set N=',
            ':gone',
            r'if not exist %L%:\TESTDATA.BIN goto goneok',
            'if "%N%"=="xxxxxxxxxxxxxxxxxx" goto failed',
            wait.format(5), 'set N=%N%x', 'goto gone', ':goneok',
            'echo RIG GONE>COM1',
        ]
        # On 95 an empty drive can raise a critical error. The class rig
        # checks and waits on the stick's own drive letter after a pull.
        lines += scan('findagain', '%L%' if w95 else letters, 'gotagain')
    elif w95_fault:
        lines += ['echo RIG FIRE>COM1']
        lines += w95_step('arm', 'ARM') + w95_step('delay', 'DELAY') + w95_step('clear', 'CLEAR')
        lines += w95_find('post', 'VOLUME PROBE')
    else:
        lines += ['echo RIG FIRE>COM1', r'start /wait regedit.exe /s A:\FIRE.REG',
                  wait.format(60), r'start /wait regedit.exe /s A:\OFF.REG']
        lines += scan('findagain', letters, 'gotagain')
    lines += ['echo RIG POST>COM1']
    lines += compare(data + r'\TESTDATA.BIN', r'%S%:\TESTDATA.BIN', 'READ')
    lines += [r'copy /b ' + data + r'\RAND.BIN %S%:\AFTER.BIN >NUL']
    lines += compare(data + r'\RAND.BIN', r'%S%:\AFTER.BIN', 'WRITE')
    if w95_fault:
        lines += w95_step('settle', 'FINAL WAIT') + ['echo RIG FINAL WAIT OK>COM1']
    else:
        lines += [wait.format(30)]
    lines += ['goto done', ':failed', 'echo RIG FAIL>COM1', ':done']
    if not w95:
        lines += [r'a:\hostctl tree > a:\tree.txt', r'a:\hostctl log > a:\log.txt',
                  r'echo DONE > a:\done.txt']
    lines += ['echo RIG END>COM1', ':end', '']
    if not w95:
        # The NT class rig uses the floppy to signal DONE. Keep the live
        # markers there as well, since NT's serial output can lose lines.
        marked = []
        for line in lines:
            marked.append(line)
            if line.startswith('echo RIG '):
                marked.append(line.replace('>COM1', r'>>A:\MARKS.TXT'))
        lines = marked
    return '\r\n'.join(lines).encode('ascii')


def hosted_media(a, rig, fl, ww, pkg, run):
    """Extend the staged class rig media with this run's batch and registry files."""
    if a.guest == '95-osr2':
        boot, data = rig.w95_media(ww, fl, str(pkg), a.boot, CASE, str(run))
        batch = 'STRUN.BAT'
    else:
        boot, data = None, str(run / 'floppy.img')
        rig.nt_floppy(fl, str(pkg), CASE, data, str(run))
        batch = 'RUN.CMD'
    stage = run / 'floppy-files'
    (stage / batch).write_bytes(guest_batch(rig, a.guest == '95-osr2', a.case))
    if a.case == 'fault':
        if boot:
            # The run boot has no floppies.
            shutil.copyfile(pkg / W95_FAULT_HELPER, stage / W95_FAULT_HELPER)
            fs = ww.Fat12(Path(boot).read_bytes())
            fs.delete('AUTOEXEC.BAT')
            lines = rig.w95_autoexec(CASE).splitlines()
            index = lines.index(r"COPY B:\RAND.BIN C:\ST\RAND.BIN") + 1
            lines.insert(index, r'COPY B:\%s C:\ST\%s' % (W95_FAULT_HELPER, W95_FAULT_HELPER))
            fs.add('AUTOEXEC.BAT', rig.crlf('\n'.join(lines) + '\n'))
            Path(boot).write_bytes(fs.img)
        else:
            (stage / 'FIRE.REG').write_bytes(FAULT_REG)
            (stage / 'OFF.REG').write_bytes(FAULT_OFF)
    fl.make(data, sorted(str(p) for p in stage.iterdir()), label='CLSWDM')
    return boot, data


def stick_device(args):
    for i in range(1, len(args)):
        if args[i - 1] == '-device' and args[i].startswith('usb-storage,id=dev1,'):
            return i
    raise ValueError('The class rig arguments lack the dev1 USB storage device.')


def cut_args(args):
    """Keep the throttled block node open through device_del and device_add."""
    node = next((i for i, value in enumerate(args) if value.startswith('driver=qcow2,node-name=stk,')), None)
    if node is None:
        raise ValueError('The class rig arguments lack the stk QCOW2 backing node.')
    dev = stick_device(args)
    args[dev] = args[dev].replace('drive=stk,', 'drive=cutblk,')
    args[node + 1:node + 1] = [
        '-object', 'throttle-group,id=cutrate,x-bps-write=262144',
        '-blockdev', 'driver=throttle,node-name=cutblk,file=stk,throttle-group=cutrate',
    ]
    return args


def writes(monitor):
    for row in monitor.cmd('query-blockstats', **{'query-nodes': True}):
        if row.get('node-name') == 'stk':
            return row['stats']['wr_bytes']
    raise RuntimeError('the stick backing node has no QMP write counters')


def attached(monitor):
    return any(item['name'] == 'dev1' for item in monitor.cmd('qom-list', path='/machine/peripheral'))


def plug(monitor, node, serial):
    monitor.cmd('device_add', driver='usb-storage', id='dev1', bus='x1.0', drive=node,
                removable=True, serial=serial)
    return attached(monitor)


def hosted_echo(trace):
    """Detect traces with both DbgPrint and direct writes to E9."""
    pairs = singles = 0
    for line, run in groupby(trace.splitlines(keepends=True)):
        # The count under test must not be evidence for the echo mode.
        if line.lower().startswith('rdcuxhci:') and not FIRE.search(line):
            count = sum(1 for _ in run)
            pairs += count // 2
            singles += count % 2
    return pairs > 0 and pairs >= 3 * singles


def hosted_trace(trace, echoed=None):
    if echoed is None:
        echoed = hosted_echo(trace)
    if not echoed:
        return trace
    lines = trace.splitlines(keepends=True)
    output = []
    i = 0
    while i < len(lines):
        line = lines[i]
        output.append(line)
        i += 1
        if i < len(lines) and line == lines[i] and line.lower().startswith('rdcuxhci:'):
            i += 1
    return ''.join(output)


def floppy_markers(fl, image):
    try:
        text = fl.get(image, 'MARKS.TXT').decode('ascii', 'replace')
    except (KeyError, OSError, ValueError):
        return []
    complete = text.rpartition('\n')[0]
    return [line.rstrip() for line in complete.splitlines() if line.startswith('RIG ')]


class Storage:
    def __init__(self, g, read_markers, debug, say, unplug, stick_serial, final_wait=()):
        self.g, self.read_markers, self.debug, self.say = g, read_markers, debug, say
        self.unplug, self.stick_serial = unplug, stick_serial
        self.final_wait = final_wait
        self.before = writes(g.q) if unplug else None
        self.cut_bytes = None
        self.removed = self.replugged = False
        self.post_at = None
        self.lines = []

    def observe(self):
        lines = self.read_markers()
        if len(lines) >= len(self.lines):
            self.lines = lines
        if not self.unplug and 'RIG POST' in self.lines and self.post_at is None:
            self.post_at = self.debug.stat().st_size

    def poll(self):
        self.observe()
        if self.unplug and 'RIG CUT BEGIN' not in self.lines and self.cut_bytes is None:
            self.before = writes(self.g.q)
        if self.unplug and 'RIG CUT BEGIN' in self.lines and self.cut_bytes is None:
            amount = writes(self.g.q) - self.before
            if 'RIG COPY RETURNED' in self.read_markers():
                raise RuntimeError('the copy returned before the monitor could cut it')
            if amount >= CUT_BYTES:
                raise RuntimeError('the copy reached its full length before the monitor could cut it')
            if amount >= CUT_MIN:
                self.g.q.cmd('device_del', id='dev1')
                self.cut_bytes = amount
                self.say('device_del during copy after %d block bytes' % amount)
        if self.cut_bytes is not None and not self.removed:
            self.removed = not attached(self.g.q)
        if self.removed and not self.replugged and 'RIG GONE' in self.lines:
            self.replugged = plug(self.g.q, 'cutblk', self.stick_serial)
            self.say('device_add after the guest reported the volume gone')
        return COMPLETE in self.lines

    def checks(self, ended, readback):
        checks = storage_checks(self.lines, ended, readback, self.unplug, self.cut_bytes,
                                self.removed, self.replugged, self.final_wait)
        if not self.unplug:
            trace = tail(self.debug)
            echoed = hosted_echo(trace)
            prefix = None if self.post_at is None else hosted_trace(trace[:self.post_at], echoed)
            checks.update(fault_checks(hosted_trace(trace, echoed), prefix))
        return checks


def stick_readback(qimg, stick, work, expected):
    try:
        got = q.fat_read_file(qimg, stick, 'AFTER.BIN', str(work), strict=True)
    except (OSError, ValueError, IndexError, struct.error, subprocess.CalledProcessError) as exc:
        return {'status': 'unreadable', 'error': str(exc)}
    if got is None:
        return {'status': 'absent'}
    return {'status': 'matched' if got == expected else 'mismatched', 'bytes': len(got)}


def storage_checks(lines, ended, readback, unplug, cut_bytes, removed, replugged, final_wait=()):
    middle = ('RIG CUT BEGIN', 'RIG COPY RETURNED', 'RIG GONE') if unplug else ('RIG FIRE',)
    compares = ('RIG BEGIN', 'RIG BASE OK', *middle, 'RIG POST', 'RIG READ OK', 'RIG WRITE OK')
    checks = {
        'guest reached both compares and finished on the same boot': ended and 'RIG FAIL' not in lines
        and FINAL_WAIT_FAILED not in lines and ordered(lines, *compares, *final_wait, COMPLETE),
        'post-test write matched in the stick image on the host': readback['status'] == 'matched',
    }
    if final_wait:
        checks['guest reported both compares in order'] = ordered(lines, *compares)
    if unplug:
        checks['the monitor removed the stick during the copy and replugged it after volume removal'] = (
            cut_bytes is not None and CUT_MIN <= cut_bytes < CUT_BYTES and removed and replugged)
    return checks


def nt_start(ww, a, guest):
    session = ww.NtRun(argparse.Namespace(run=a.work, system='nt40'))
    session.g = guest
    for label, before, after, keys in (
        ('boot', 60, 420, [('ctrl-alt-delete', 3), ('alt-u', 1)]),
        ('logon', 30, 300, [('ret', 3), ('ctrl-esc', 2), ('r', 2)]),
        ('cmd', 5, 60, []),
    ):
        session.settle(label, before, after, 3)
        problem = session.dead(label)
        if problem:
            raise RuntimeError(problem)
        for key, pause in keys:
            guest.q.key(key, pause)
        if label == 'boot':
            guest.q.type('Administrator')
            guest.q.key('ret')
        elif label == 'logon':
            guest.q.type('cmd\n')
    guest.q.type('a:\\run\n')
    session.shot('typed')


def poll_storage(a, work, test):
    g = test.g
    deadline = time.monotonic() + a.seconds
    next_look, blue, shots = 0, None, 0
    startup_shot = time.monotonic() + 45 if a.guest == '95-osr2' else None
    while time.monotonic() < deadline and g.p.poll() is None:
        if test.poll():
            status = g.q.cmd('query-status')['status']
            if status != 'running':
                raise RuntimeError('QEMU reported %s at %s.' % (status, COMPLETE))
            return
        if a.guest == '95-osr2' and test.cut_bytes is not None and not test.replugged and time.monotonic() >= next_look:
            # The write error can switch Windows 95 to a text screen.
            # Reuse the matrix's two-look recognition of that screen.
            scratch = str(work / 'screen.ppm')
            g.q.cmd('screendump', filename=scratch)
            screen = q.read_ppm(scratch)
            if blue_message(screen):
                if same_but_cursor(blue, screen):
                    shots += 1
                    q.write_png(str(work / ('write-message-%d.png' % shots)), screen)
                    g.q.key('esc')
                    screen = None
                blue = screen
            else:
                blue = None
            next_look = time.monotonic() + 2
        if startup_shot and time.monotonic() >= startup_shot:
            if 'RIG BEGIN' not in test.lines:
                g.shot(str(work / 'waiting-for-logon.png'))
            startup_shot = None
        time.sleep(0.25)
    exit_code = g.p.poll()
    if exit_code is None:
        reason = 'Reached the %d s deadline waiting for %s' % (a.seconds, COMPLETE)
        test.say(reason)
        g.shot(str(work / 'run-timeout.png'))
    else:
        reason = 'QEMU exited with code %d while waiting for %s' % (exit_code, COMPLETE)
    test.observe()
    raise RuntimeError(guest_error(reason, test.lines))


def run(a):
    rig = load_hosted(a.clswdm)
    fl, ntvm, ww = rig.load_windows(str(GUESTS.parents[1]))
    w95 = a.guest == '95-osr2'
    kind = 'w95' if w95 else 'nt'
    hashes, missing = rig.check_package(a.package, kind, CASE)
    if missing:
        raise ValueError('hosted package lacks ' + ', '.join(missing))
    source = a.fault_driver if a.case == 'fault' else Path(a.package, 'rdcuxhci.sys')
    flavour(source, 'qemu' if a.case == 'fault' else 'release')
    if w95 and not Path(a.boot).is_file():
        raise ValueError('Windows 95 needs the class rig boot floppy')
    work = Path(a.work).resolve()
    work.mkdir(parents=True)
    pkg = work / 'pkg'
    pkg.mkdir()
    for name in hashes:
        shutil.copyfile(source if name == 'rdcuxhci.sys' else Path(a.package, name), pkg / name)
    hashes['rdcuxhci.sys'] = q.sha256_file(str(source))
    if w95 and a.case == 'fault':
        helper = Path(a.package, W95_FAULT_HELPER)
        shutil.copyfile(helper, pkg / helper.name)
        hashes[helper.name] = q.sha256_file(str(helper))
    qimg = ww.qemu_img_for(a.qemu)
    disk = str(work / 'disk.qcow2')
    ww.overlay(qimg, a.base, disk)
    boot, data = hosted_media(a, rig, fl, ww, pkg, work)
    stick = rig.stick_image(qimg, CASE, str(work))
    ended = False
    error = None
    test = None
    guest_closed = True
    try:
        serial = work / 'run-serial.log'
        if w95:
            drive = ['-drive', 'file=' + disk + ',format=qcow2,if=ide,index=0']
            setup = drive + ['-drive', 'file=' + boot + ',format=raw,if=floppy,index=0',
                             '-drive', 'file=' + data + ',format=raw,if=floppy,index=1', '-boot', 'a']
            if not ww.w95_boot(a, str(work), 'setup', setup, 600, lambda s, d: b'##DONE##' in s):
                raise RuntimeError('DOS setup did not complete')
            debug = work / 'run-debugcon.log'
            # Avoid an empty default CD drive in the DOS box's volume scan.
            args = ww.W95_ARGS + ['-nodefaults'] + drive + ['-boot', 'c', '-device', 'qemu-xhci,id=x1,addr=0x5']
            args += rig.stick_args(stick)
            args += ['-serial', 'file:' + str(serial), '-debugcon', 'file:' + str(debug)]
        else:
            debug = work / 'debugcon.log'
            args = rig.nt_qemu_args(ntvm, 'nt40', CASE, disk, data, str(work), rig.ports(a.port), stick)
            args[args.index('-serial') + 1] = 'file:' + str(serial)
        if a.case == 'unplug':
            args = cut_args(args)
        if w95:
            # As in the native matrix, let SeaBIOS finish before exposing a
            # device through xHCI on a 9x start. Keep the backing node open.
            device = stick_device(args)
            del args[device - 1:device + 1]
        serial.touch()
        debug.touch()
        g = ww.Guest(a.qemu, args, str(work), a.port, 'run')
        guest_closed = False
        try:
            g.q.s.settimeout(15)
            if w95:
                time.sleep(15)
                if not plug(g.q, 'cutblk' if a.case == 'unplug' else 'stk', rig.STICK_SERIAL):
                    raise RuntimeError('the initial stick did not attach')
            else:
                nt_start(ww, a, g)

            def say(message):
                ww.say(str(work), message)

            def markers():
                return q.serial_lines(serial, 'RIG ') if w95 else floppy_markers(fl, data)

            final_wait = FINAL_WAIT if w95 and a.case == 'fault' else ()
            test = Storage(g, markers, debug, say, a.case == 'unplug', rig.STICK_SERIAL, final_wait)
            poll_storage(a, work, test)
            ended = True
        finally:
            try:
                g.shot(str(work / 'run-final.png'))
            finally:
                g.quit()
                guest_closed = True
            if not w95:
                ww.NtRun(argparse.Namespace(run=a.work, system='nt40')).collect(data)
    except (OSError, RuntimeError, ValueError, subprocess.SubprocessError, q.QmpError) as exc:
        error = str(exc)
    if error:
        ww.say(str(work), error)
    if guest_closed:
        readback = stick_readback(qimg, stick, work, rig.data_files(CASE)['RAND.BIN'])
    else:
        readback = {'status': 'unreadable', 'error': 'QEMU closure was not confirmed'}
    ww.say(str(work), 'AFTER.BIN: ' + readback['status'])
    checks = test.checks(ended, readback) if test else {'guest command started': False}
    return finish(work, {'guest': a.guest, 'case': a.case, 'sha256': hashes, 'error': error,
                         'stick_readback': readback, 'guest_markers': test.lines if test else [],
                         'cut_bytes': test.cut_bytes if test else None}, checks)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--guest', required=True, choices=('95-osr2', 'nt40'))
    p.add_argument('--case', required=True, choices=('unplug', 'fault'))
    p.add_argument('--clswdm', required=True, type=Path)
    p.add_argument('--base', required=True)
    p.add_argument('--package', required=True)
    p.add_argument('--work', required=True)
    p.add_argument('--qemu', default='qemu-system-i386')
    p.add_argument('--port', type=int, default=int(os.environ.get('GUESTQ_PORTBASE', '46100')))
    p.add_argument('--boot', default='')
    p.add_argument('--fault-driver', type=Path)
    p.add_argument('--seconds', type=int, default=1500, help='limit for the guest regression after startup')
    a = p.parse_args()
    if a.case == 'fault' and not a.fault_driver:
        p.error('--case fault requires --fault-driver')
    try:
        return run(a)
    except (OSError, ValueError) as exc:
        print('NOT READ %s' % exc, file=sys.stderr)
        return 4


if __name__ == '__main__':
    sys.exit(main())
