"""Run one Task 11.30 reading on a disposable QEMU overlay."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent), str(HERE.parent / 'settle-flap')]
import run_e0 as e0
from run_settle import HUB, SETUP_OFF_ERROR, Wizard98, exit_code
from fdset_eval import CASES, basic_gate_observed, evaluate, future_basic_checks, native_uas_started

q = e0.q
NUSB_BRANCH = 'wt/wi1130-nusbline'
PACKAGE_BRANCHES = ('wt/wi1130-stage', 'wt/wi1130-fix', 'wt/wi1130-stage2',
                    NUSB_BRANCH, 'wt/wi1130-combo')
INSTALLER = 'tools/rdcuinst/RDCUINST.EXE'
STOCK_98_SHA256 = '4fe54dfbb5df04cf8f3968e4a68a8279a503840b9df7f5c424ef1513d6e1c3c9'
# Both hashes are from the round 1 staging record G1-base-sha256.txt.
NUSB_98_SHA256 = '827f89f593c70f0cc310dd3a73b8c8f5c4ddebfb45c2ed5aed4fb876150d56ee'
NUSB_98_CD_SHA256 = 'c048c31e414e3fe4fec1cdbba42c62452f7df5e9f3afd62464823de4def7f584'
WIZARD_SHOTS = {'E0 WIZARD COMPONENTS': 'components', 'E0 WIZARD SUMMARY': 'summary'}
RESTART_BOOTS = {
    'native': ('native-retry', 'native-retry-2'),
    'bind': ('bind-retry',),
    'boot-check': ('boot-check-retry', 'boot-check-retry-2'),
}


def batch(path, lines):
    path.write_bytes(('\r\n'.join(lines) + '\r\n').encode('ascii'))


def read_steps(label, arguments, tree_name='FDTREE.TXT'):
    script = r'%FD%:\FDREAD.VBS'
    tree = 'C:\\E0\\' + tree_name
    run = r'cscript //nologo ' + script + ' %FD% ' + tree + ' ' + arguments
    return [
        *([r'%FD%:\E0CM.EXE tree >' + tree] if label == 'before' else []),
        run + r' >C:\E0\FDSTATE.TXT',
        r'call %FD%:\E0SEND.BAT ' + label + r'-state C:\E0\FDSTATE.TXT',
        r'call %FD%:\E0SEND.BAT ' + label + '-tree ' + tree,
    ]


def setupapi_steps(label, kind, tree, guest):
    log = r'%windir%\setupapi.log' if guest == 'xp' else r'%windir%\INF\setupapi.dev.log'
    output = r'C:\E0\FDSETUP.TXT'
    return [
        rf'cscript //nologo %FD%:\FDREAD.VBS %FD% C:\E0\{tree} {kind} setupapi "{log}" >{output}',
        rf'call %FD%:\E0SEND.BAT {label}-setupapi {output}',
    ]


def wait_for(step, probe, retries, wait, output, interval=10):
    return [
        'set XN=', ':' + step + 'find', *probe,
        'if not errorlevel 1 goto ' + step + 'ok',
        'if "%%XN%%"=="%s" goto %sfail' % ('x' * retries, step),
        wait(interval), 'set XN=%XN%x', 'goto ' + step + 'find',
        ':' + step + 'fail', 'set FDWAIT=1', 'echo E0 EXIT ' + step + ' 1 >COM1',
        'goto ' + step + 'save',
        ':' + step + 'ok', 'set FDWAIT=0', 'echo E0 EXIT ' + step + ' 0 >COM1',
        ':' + step + 'save',
        r'call %FD%:\E0SEND.BAT ' + step + '-poll C:\\E0\\' + output,
    ]


def wait_for_fixture(step, kind, retries, wait, interval=10, guest=''):
    # Keep the registry values from the native NUSB poll even if it times out.
    nusb_native = kind == 'nusb-kept' and step == 'native'
    registry = r'C:\E0\FDREG.TXT'
    phase = 'native-report' if nusb_native else step
    probe = [
        r'%FD%:\E0CM.EXE tree >C:\E0\FDPOLL.TXT',
        'if errorlevel 1 goto treefail',
        r'if not exist C:\E0\FDPOLL.TXT goto treefail',
        r'cscript //nologo %FD%:\FDREAD.VBS %FD% C:\E0\FDPOLL.TXT ' +
        ' '.join((kind, phase, guest)).rstrip() + ' >' + (registry if nusb_native else 'NUL'),
    ]
    lines = wait_for(step, probe, retries, wait, 'FDPOLL.TXT', interval)
    if nusb_native:
        lines.append(r'call %FD%:\E0SEND.BAT native-poll-state ' + registry)
    return lines


def leg_script(leg, phase):
    guest, kind = CASES[leg]
    old = guest == '98se'
    # The expanded counter and its limit must both fit in COMMAND.COM's line.
    retries, interval = (44, 15) if old else (36, 10)
    lines = ['@echo off', 'set FD=%1']
    if old:
        lines += [r'for %%d in (D E F G H I J K L M) do if exist %%d:\WIN98\PRECOPY1.CAB echo E0 CD %%d>COM1']
    def wait(seconds):
        return ('choice /c:x /t:x,%d /n >NUL' % seconds if old else
                'ping -n %d 127.0.0.1 >NUL' % (seconds + 1))

    if phase == 'install':
        if kind == 'own':
            # Add only a match for the emulator. The sections and driver are XP's.
            lines += [r'copy /y %FD%:\FDOWN.INF %windir%\INF\FDOWN.INF >NUL',
                      'if errorlevel 1 goto copyfail']
        if old or guest == 'xp':
            # Give the watcher time to dismiss the initial controller wizard.
            lines += ['echo E0 WANT quiet>COM1', wait(45)]
        if kind == 'nusb-kept':
            lines += [
                *read_steps('before', kind),
                r'cscript //nologo %FD%:\FDREAD.VBS %FD% C:\E0\FDTREE.TXT nusb-kept native >NUL',
                'if errorlevel 1 goto nusblost',
            ]
        if kind == 'own':
            lines += ['echo E0 WANT native>COM1',
                      *wait_for_fixture('native', kind, retries, wait, interval),
                      'if "%FDWAIT%"=="1" goto poweroff']
        if old:
            lines += [
                'echo E0 WIZARD BEGIN>COM1',
                r'%FD%:\FDWIZ.EXE %FD%:\PKG\TOOLS\RDCUINST\RDCUWIZ.EXE' +
                (' screens' if kind == 'nusb-kept' else '') + r' >C:\E0\FDWIZ.TXT',
                'if errorlevel 1 goto wizfail',
                r'call %FD%:\E0SEND.BAT wizard C:\E0\FDWIZ.TXT',
                'echo E0 WIZARD END>COM1',
                (r'find /i "wizard-storage-visible=0" C:\E0\FDWIZ.TXT >NUL'
                 if kind == 'nusb-kept' else
                 r'find /i "No USB storage driver found;" C:\E0\FDWIZ.TXT >NUL'),
                ('if errorlevel 1 goto nusbfailed' if kind == 'nusb-kept' else
                 'if errorlevel 1 goto stockfail'),
            ]
        if kind != 'nusb-kept':
            lines += read_steps('before', kind)
        if not old:
            lines += setupapi_steps('before', kind, 'FDTREE.TXT', guest)
        if kind == 'own':
            lines += [
                r'%FD%:\PKG\TOOLS\RDCUINST\RDCUINST.EXE /list /nopause /notray /usb'
                r' /log C:\E0\FDLIST.LOG >C:\E0\FDLIST.TXT',
                r'call %FD%:\E0SEND.BAT native-default C:\E0\FDLIST.TXT',
            ]
        switches = '/yes /nopause /notray /usb'
        # Keep the Basic observations independent of the UAS transaction.
        if kind in ('nouas', 'own', 'none'):
            switches += ' /nouas'
        if kind == 'own':
            switches += ' /drv:rdcuflpn'
        lines += [
            r'%FD%:\PKG\TOOLS\RDCUINST\RDCUINST.EXE ' + switches +
            r' /log C:\E0\FD.LOG >C:\E0\FDPLAN.TXT',
            *['if errorlevel %d goto rc%d' % (n, n) for n in (5, 4, 3, 2, 1)],
            'goto rc0',
        ]
        for n in range(6):
            lines += [':rc%d' % n, 'echo E0 EXIT install %d >COM1' % n, 'goto saved']
        lines += [
            ':saved',
            r'call %FD%:\E0SEND.BAT install-log C:\E0\FD.LOG',
            r'call %FD%:\E0SEND.BAT install-summary C:\E0\FDPLAN.TXT',
            'echo E0 INSTALL END>COM1',
            'goto poweroff',
        ]
        if kind == 'own':
            lines += [':copyfail', 'echo E0 FDOWN COPY FAILED>COM1', 'goto poweroff']
        if old:
            lines += [
                ':wizfail',
                r'call %FD%:\E0SEND.BAT wizard C:\E0\FDWIZ.TXT',
                'echo E0 WIZARD FAILED>COM1',
                'goto poweroff',
                ':stockfail', 'echo E0 STOCK STORAGE NOT CONFIRMED>COM1', 'goto poweroff',
            ]
        if kind == 'nusb-kept':
            lines += [':nusbfailed', 'echo E0 NUSB STORAGE BOX VISIBLE>COM1', 'goto poweroff']
            lines += [':nusblost', 'echo E0 NUSB BINDING LOST>COM1', 'goto poweroff']
    elif phase == 'native':
        lines += [
            *wait_for_fixture('native', kind, retries, wait, interval),
            'if "%FDWAIT%"=="1" goto poweroff',
            'echo E0 NATIVE END>COM1', 'goto poweroff',
        ]
    elif phase == 'bind':
        probe = [rf'%FD%:\E0CM.EXE find "{HUB}" >C:\E0\FDHUB.TXT',
                 'if errorlevel 2 goto treefail']
        lines += wait_for('bind', probe, retries, wait, 'FDHUB.TXT', interval)
        lines += ['echo E0 BIND END>COM1', 'goto poweroff']
    else:
        lines += wait_for_fixture('post', kind, retries, wait, interval, guest)
        lines += read_steps('after', kind, 'FDPOLL.TXT')
        if not old:
            lines += setupapi_steps('after', kind, 'FDPOLL.TXT', guest)
        lines += ['echo E0 END>COM1', 'goto poweroff']

    if phase != 'install' or kind == 'own':
        scan = 'FDHUB.TXT' if phase == 'bind' else 'FDPOLL.TXT'
        lines += [
            ':treefail',
            'echo E0 TREE FAILED>COM1',
            rf'call %FD%:\E0SEND.BAT tree-error C:\E0\{scan}',
        ]
    lines += [
        ':poweroff',
        'echo E0 POWEROFF>COM1',
        ('rundll32.exe shell32.dll,SHExitWindowsEx 5' if old else 'shutdown -s -f -t 0'),
        ':end',
    ]
    return lines


class Reading(e0.Reading):
    def __init__(self, args):
        super().__init__(args)
        self.restarts = []
        self.qemu_runs = []
        self.setup_process = None

    def find_uac1(self):
        return None

    def prepare(self):
        os.makedirs(self.shots)
        self.base_format = q.image_format(self.qimg, self.a.base)
        self.new_disk('disk.qcow2')
        self.medium = os.path.join(self.dir, 'medium')
        os.makedirs(self.medium)
        for item in Path(e0.GUEST_DIR).iterdir():
            if item.suffix.lower() in ('.bat', '.cmd', '.vbs', '.reg'):
                shutil.copy(item, self.medium)
        shutil.copy(self.a.e0cm, Path(self.medium, 'E0CM.EXE'))
        if self.a.fdwiz:
            shutil.copy(self.a.fdwiz, Path(self.medium, 'FDWIZ.EXE'))
        shutil.copy(HERE / 'FDREAD.VBS', self.medium)
        shutil.copy(HERE / 'FDOWN.INF', self.medium)
        shutil.copytree(self.a.package, Path(self.medium, 'PKG'))
        self.storage = Path(self.dir, 'fixture.raw')
        with self.storage.open('wb') as image:
            image.truncate(1474560 if self.a.kind in ('own', 'none') else 16 * 1024 * 1024)
        if self.a.guest == '98se':
            self.bot = Path(self.dir, 'bot.raw')
            with self.bot.open('wb') as image:
                image.truncate(16 * 1024 * 1024)

    def new_disk(self, filename):
        self.disk = os.path.join(self.dir, filename)
        q.new_overlay(self.qimg, self.a.base, self.base_format, self.disk)
        self.note('%s over %s (%s)' % (filename, self.a.base, self.base_format))

    def is_9x(self):
        return self.p['family'] == '9x'

    def setup_boot(self):
        if not self.is_9x():
            return self.setup_attempt()
        folder, shots = self.dir, self.shots
        for attempt in (1, 2):
            self.dir = os.path.join(folder, 'setup-%d' % attempt)
            self.shots = os.path.join(self.dir, 'screens')
            count = len(self.boots)
            try:
                os.makedirs(self.shots)
                self.setup_attempt()
                return
            except RuntimeError as exc:
                if attempt == 2 or str(exc) != SETUP_OFF_ERROR:
                    raise
            finally:
                del self.boots[count:]
                self.dir, self.shots = folder, shots
            self.note('setup-1: shutdown timed out; retrying with a fresh overlay')
            self.new_disk('disk-setup-retry.qcow2')

    def setup_attempt(self):
        self.setup_process = None
        try:
            super().setup_boot()
        finally:
            self.record_qemu('setup', self.setup_process)

    def start(self, tag):
        proc = super().start(tag)
        if tag == 'setup':
            self.setup_process = proc
        accel = q._read(Path(self.dir, 'accel-' + tag + '.txt')).strip()
        self.note('%s: accelerator %s' % (tag, accel or 'unavailable'))
        return proc

    def fixture_boot(self, tag):
        return tag in ('install', 'boot-check', *RESTART_BOOTS['boot-check'])

    def record_qemu(self, tag, proc, before_cleanup=None, host_ended=False):
        stderr = Path(self.dir, 'qemu-' + tag + '.err')
        code = proc.poll() if proc is not None else None
        run = dict(boot=tag, directory=Path(self.dir).name, exit_code=code,
                   exit_before_cleanup=before_cleanup, host_ended=host_ended, stderr=stderr.name)
        self.qemu_runs.append(run)
        self.note('%s: QEMU exit %s (before cleanup: %s), stderr %s' %
                  (tag, code, before_cleanup, stderr.name))
        for line in q._read(stderr).splitlines()[-12:]:
            self.note('%s stderr: %s' % (tag, line[:500]))

    def qemu_args(self, tag):
        a = super().qemu_args(tag)
        kind = self.a.kind
        native_boot = tag in ('native', *RESTART_BOOTS['native'])
        for i, (option, value) in enumerate(zip(a, a[1:])):
            if option == '-name':
                a[i + 1] = 'fdset-' + self.a.leg
            if option == '-device' and value.startswith('qemu-xhci,'):
                if kind == 'nusb-kept' and (tag == 'setup' or native_boot):
                    # Let the native hardware wizard search Windows' own
                    # INFs with no unserved xHCI controller in its queue.
                    del a[i:i + 2]
                else:
                    a[i + 1] = 'qemu-xhci,id=xh,p2=4,p3=4'
                break
        else:
            raise RuntimeError('E0 QEMU arguments have no qemu-xhci device')
        if self.a.cdrom:
            a += ['-drive', 'if=none,id=cd0,media=cdrom,readonly=on,file=' + self.a.cdrom,
                  '-device', 'ide-cd,drive=cd0,bus=ide.1,unit=0']
        if kind == 'own':
            a += ['-device', 'piix3-usb-uhci,id=native']
        if kind == 'nusb-kept' and tag != 'setup':
            a += ['-device', 'piix3-usb-uhci,id=native,addr=0x5']
            if native_boot or tag == 'install':
                return a + self.bot_args('native.0', 1)
        if not self.fixture_boot(tag):
            return a
        if tag == 'install' and kind != 'own':
            return a
        a += ['-drive', 'if=none,id=fddisk,format=raw,file=' + str(self.storage)]
        if kind in ('own', 'none'):
            if tag == 'boot-check':
                bus = 'native.0' if kind == 'own' else 'xh.0'
                a += ['-device', 'usb-ufi,id=fdufi,bus=%s,port=1,drive=fddisk,serial=FDUFI01' % bus]
        else:
            a += ['-device', 'usb-uas,id=fduas,bus=xh.0,port=3,serial=FDUAS01',
                  '-device', 'scsi-hd,bus=fduas.0,scsi-id=0,lun=0,drive=fddisk,serial=FDUAS01']
            if self.a.guest == '98se':
                a += self.bot_args('xh.0', 4)
        return a

    def bot_args(self, bus, port):
        return ['-drive', 'if=none,id=fdbot,format=raw,file=' + str(self.bot),
                '-device', 'usb-storage,id=fdbotusb,bus=%s,port=%d,drive=fdbot,serial=FDBOT01'
                % (bus, port)]

    def run_phase(self, step):
        deadline = time.monotonic() + self.a.timeout
        retries = RESTART_BOOTS.get(step, ()) if self.a.guest == '98se' else ()
        for tag in (step, *retries):
            if time.monotonic() >= deadline:
                break
            outcome = self.phase(step, tag, deadline)
            if outcome != 'restart':
                return outcome == 'complete'
            # Only the completed attempt supplies verdict evidence.
            self.restarts.append(self.boots.pop())
            self.note(tag + ': wizard restarted Windows')
        return False

    def phase_script(self, step):
        return leg_script(self.a.leg, step)

    def phase_marker(self, step):
        return {'native': 'E0 NATIVE END', 'install': 'E0 INSTALL END', 'bind': 'E0 BIND END',
                'boot-check': 'E0 END'}[step]

    def phase_requests_cut(self, step):
        return False

    def cancel_controller_wizards(self, step):
        return False

    def allow_host_end(self, step, lines):
        if step == 'native':
            # The install boot checks that the native binding survived.
            return exit_code(lines, 'native') == 0
        return step == 'boot-check' and exit_code(lines, 'post') == 0

    def read_phase(self, step):
        return step == 'boot-check'

    def initial_9x_phase(self, step):
        return step == 'install'

    def prebatch_restart_9x(self, step):
        return False

    def phase_copy_dirs_9x(self, step):
        if step == 'native':
            return ['', r'C:\WINDOWS\OPTIONS\CABS', r'C:\WINDOWS\SYSTEM32\DRIVERS',
                    r'C:\WINDOWS\SYSTEM\IOSUBSYS', r'C:\WINDOWS\SYSTEM']
        return self.copy_dirs_9x() + [r'D:\PKG\98-ME', r'C:\WINDOWS\SYSTEM\IOSUBSYS']

    def phase(self, step, tag, deadline):
        ext = 'BAT' if self.is_9x() else 'CMD'
        batch(Path(self.medium, 'E0LEG.' + ext), self.phase_script(step))
        try:
            proc = self.start(tag)
        except Exception:
            self.record_qemu(tag, None)
            raise
        serial = Path(self.dir, 'serial-' + tag + '.log')
        old = self.is_9x()
        prebatch_restart = old and self.prebatch_restart_9x(step)
        if old:
            watcher = Wizard98(self.qmp, self.layout, self.shots, self.note,
                               tag,
                               self.phase_copy_dirs_9x(step))
            if step == 'native' or self.read_phase(step):
                watcher.restart_key = 'ret'
            if step == 'native':
                # Wizard98 inserts the CD at index 1. On first UHCI binding
                # Windows needs UHCD.SYS from the CD before it can see BOT.
                watcher.copy_typed = 1
        else:
            watcher = e0.screens.Watcher(self.qmp, self.layout, self.p['watch'],
                                         self.shots, self.note,
                                         any_size_logo=(self.a.guest in ('2000', 'xp', 'xp64')))
        watcher.prefix = tag + '-'
        marker = self.phase_marker(step)
        wants_cut = self.phase_requests_cut(step)
        cancel_wizards = self.cancel_controller_wizards(step)
        if cancel_wizards:
            # Still answer signing dialogs, but never walk a hardware wizard.
            watcher.fnh = False

        def cut_ready(lines):
            return (lines.count(marker) == 1 and 'E0 POWEROFF' not in lines and
                    'E0 FD FAILED' not in lines and not cut_failed(lines))

        def cut_failed(lines):
            return any(line.startswith(('E0 CUT ERROR ', 'E0 LOG-BEGIN cut-error',
                                        'E0 LOG-BEGIN cut-failed-log')) for line in lines)

        seen = 0
        next_look = 0
        preview = False
        preview_shots = []
        end_from_host = False
        host_ended = False
        cut = False
        expired = False
        try:
            while proc.poll() is None and time.monotonic() < deadline:
                lines = q.serial_lines(serial)
                for index, line in enumerate(lines[seen:], seen):
                    if old and line.startswith('E0 CD '):
                        watcher.set_cd_drive(line[-1])
                    if (line == 'E0 WANT quiet' and not cancel_wizards and
                            self.a.guest in ('2000', 'xp', 'xp64')):
                        self.note('initial wizard: ' + watcher.cancel_fnh(2))
                    if line in ('E0 WIZARD BEGIN', 'E0 WIZARD END'):
                        preview = line.endswith('BEGIN')
                    # If a later marker is already present, this page may have gone.
                    if preview and line in WIZARD_SHOTS and index == len(lines) - 1:
                        name = tag + '-nusb-' + WIZARD_SHOTS[line]
                        screen = self.shot(name)
                        if screen is None:
                            raise RuntimeError('could not capture ' + line)
                        preview_shots.append(line)
                        self.note('wizard screenshot: ' + name + '.png')
                    if line == 'E0 WANT native':
                        q.qmp(self.qmp, 'device_add', {
                            'driver': 'usb-ufi', 'id': 'fdufi', 'bus': 'native.0',
                            'port': '1', 'drive': 'fddisk', 'serial': 'FDUFI01'})
                seen = len(lines)
                if wants_cut and cut_ready(lines):
                    q.qmp(self.qmp, 'quit', timeout=5.0)
                    cut = proc.wait(timeout=15) == 0
                    break
                if 'E0 POWEROFF' in lines:
                    if not self.wait_off(proc) and old:
                        # A completed poll has already sent its evidence over serial.
                        end_from_host = (lines[-2:] == [marker, 'E0 POWEROFF'] and
                                         self.allow_host_end(step, lines))
                    break
                if not preview and time.monotonic() >= next_look:
                    if prebatch_restart:
                        watcher.restart_key = 'alt-n' if lines else 'ret'
                    if prebatch_restart and not lines:
                        watcher.escape98(allow_restart=True)
                    elif old and self.initial_9x_phase(step) and 'E0 BOOT 9x' not in lines:
                        watcher.escape98()
                    elif not watcher.look() and cancel_wizards:
                        result = watcher.cancel_fnh(1)
                        if result != 'no wizard open (0 cancelled)':
                            self.note(tag + ': controller wizard: ' + result)
                    next_look = time.monotonic() + 5
                time.sleep(0.5)
            else:
                expired = proc.poll() is None and time.monotonic() >= deadline
        except (OSError, q.QmpError) as exc:
            self.note('%s: QMP interrupted: %s' % (tag, exc))
            try:
                proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                raise RuntimeError(tag + ': QMP failed while QEMU was still running') from exc
        finally:
            before_cleanup = proc.poll()
            try:
                if before_cleanup is None:
                    try:
                        self.shot(tag + '-end')
                    except (OSError, q.QmpError) as exc:
                        self.note('%s: final screenshot unavailable: %s' % (tag, exc))
                    if end_from_host:
                        before_cleanup = proc.poll()
                        if before_cleanup is None:
                            q.qmp(self.qmp, 'quit', timeout=5.0)
                            host_ended = proc.wait(timeout=15) == 0
                            if host_ended:
                                self.note(tag + ': guest did not switch off; QEMU ended by the host')
            finally:
                try:
                    q.stop_qemu(proc, self.qmp)
                finally:
                    self.record_qemu(tag, proc, before_cleanup, host_ended)

        lines = q.serial_lines(serial)
        self.note('%s: serial markers %s' % (tag, ', '.join(
            line for line in lines if line.startswith('E0 EXIT ') or line in (marker, 'E0 POWEROFF'))))
        missing_poll = tuple('E0 LOG-MISSING ' + poll + '-poll '
                             for poll in ('bind', 'native', 'post'))
        if ('E0 TREE FAILED' in lines or any(line.startswith(missing_poll) for line in lines)):
            raise RuntimeError(step + ': could not read the live device tree')
        if wants_cut:
            if expired and marker not in lines and not cut_failed(lines) and not any(
                    line in ('E0 FD FAILED', 'E0 POWEROFF') for line in lines):
                self.note('%s: silent cut timeout; serial %s; screen %s-end.png' %
                          (tag, serial.name, tag))
                self.note('%s: serial trail %s' % (tag, ', '.join(lines[-16:]) or '(empty)'))
                return 'cut-timeout'
            return 'complete' if cut and cut_ready(lines) else 'incomplete'
        if (before_cleanup == 0 or host_ended) and 'E0 POWEROFF' in lines and marker in lines:
            if (step == 'install' and self.a.kind == 'nusb-kept' and
                    preview_shots != list(WIZARD_SHOTS)):
                raise RuntimeError('could not capture both 98 SE Components and Summary screenshots')
            return 'complete'
        if (before_cleanup == 0 and old and watcher.restart_requested and
                'E0 POWEROFF' not in lines and (not prebatch_restart or not lines)):
            return 'restart'
        return 'incomplete'


def verify_package(package, manifest_path, manifest_sha256):
    payload = manifest_path.read_bytes()
    if hashlib.sha256(payload).hexdigest() != manifest_sha256:
        raise ValueError('package manifest SHA-256 differs from the approved build')
    manifest = json.loads(payload.decode('ascii'))
    branch = manifest.get('branch')
    commit = manifest.get('commit', '')
    if (branch not in PACKAGE_BRANCHES or len(commit) != 40 or
            any(c not in '0123456789abcdef' for c in commit)):
        raise ValueError('package manifest must identify a full build commit on ' +
                         ' or '.join(PACKAGE_BRANCHES))
    files = {p.relative_to(package).as_posix(): p for p in package.rglob('*') if p.is_file()}
    expected = manifest['files']
    if files.keys() != expected.keys():
        names = sorted(files.keys() ^ expected.keys())
        raise ValueError('package file list differs from package manifest: ' + ', '.join(names))
    for name, path in files.items():
        if q.sha256_file(path) != expected[name]:
            raise ValueError('package file differs from package manifest: ' + name)
    return branch, commit


def print_evidence(note, logs):
    for label in ('before-state', 'after-state', 'before-setupapi', 'after-setupapi',
                  'install-summary', 'install-log', 'native-default', 'wizard'):
        lines = logs.get(label, '').splitlines()
        if not lines:
            continue
        if label.endswith('-state'):
            selected = lines
        elif label.endswith('-setupapi'):
            selected = [line for line in lines if line.startswith(
                ('Devnode: ', 'Hardware IDs: ', 'Compatible IDs: ', 'SetupAPI log missing'))]
        else:
            selected = [line for line in lines if any(term in line.lower() for term in
                        ('rdcuas', 'rdcuflpn', 'usb drivers:', 'usb storage', 'nusb',
                         'staged rdcuxhci', 'wizard-screenshot-error='))]
        for line in selected:
            note('%s: %s' % (label, line))


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--leg', choices=CASES, required=True)
    for name in ('base', 'package', 'package-manifest', 'e0cm', 'work', 'qemu'):
        ap.add_argument('--' + name, required=True)
    ap.add_argument('--package-manifest-sha256', required=True,
                    help='expected SHA-256 of the approved package manifest')
    ap.add_argument('--cdrom')
    ap.add_argument('--fdwiz')
    ap.add_argument('--layout', choices=('qwerty', 'dvorak'))
    ap.add_argument('--port', type=int, required=True)
    ap.add_argument('--timeout', type=int, default=1500, help='seconds per phase, including restart boots')
    ap.add_argument('--check', action='store_true', help='verify inputs without starting a guest')
    a = ap.parse_args()
    a.guest, a.kind = CASES[a.leg]
    if not 5900 <= a.port <= 65534:
        ap.error('port must leave room for QMP and VNC between 5900 and 65535')
    for name in ('base', 'package_manifest', 'e0cm', 'qemu', 'cdrom', 'fdwiz'):
        value = getattr(a, name)
        if value:
            path = Path(value)
            if not path.is_file():
                ap.error('input file missing: ' + str(path))
            setattr(a, name, str(path.resolve()))
    package = Path(a.package).resolve()
    if not package.is_dir():
        ap.error('package directory missing: ' + str(package))
    a.package = str(package)
    if not Path(a.qemu).with_name('qemu-img.exe').is_file() and not shutil.which('qemu-img'):
        ap.error('qemu-img is missing next to QEMU and on PATH')
    required = [INSTALLER]
    family = '98-me' if a.guest == '98se' else 'nt-x86'
    required += [f'USBDRV/uas/{family}/{name}' for name in ('rdcuas.inf', 'rdcuas.sys')]
    if a.guest == '98se':
        if not a.cdrom or not a.fdwiz:
            ap.error('98 SE legs require the 98 SE CD and FDWIZ.EXE')
        required.append('tools/rdcuinst/RDCUWIZ.EXE')
        required += ['98-me/' + name for name in
                     ('rdcumsc.inf', 'rdcumsc.sys',
                      'rdcumsio.inf', 'rdcumsio.pdr')]
        required += ['USBDRV/uas/98-me/' + name for name in ('rdcuasio.inf', 'rdcuasio.pdr')]
    if a.kind in ('own', 'none'):
        required.append('nt-x86/rdcuflpn.inf')
    for name in required:
        if not (package / name).is_file():
            ap.error('package file missing: ' + name)
    try:
        if a.guest == '98se':
            nusb = a.kind == 'nusb-kept'
            expected = NUSB_98_SHA256 if nusb else STOCK_98_SHA256
            label = 'NUSB 3.3' if nusb else 'stock'
            actual = q.sha256_file(a.base)
            if actual != expected:
                ap.error('98 SE %s base SHA-256 mismatch: %s' % (label, actual))
            print('98 SE %s base SHA-256 %s' % (label, actual), flush=True)
            if nusb and q.sha256_file(a.cdrom) != NUSB_98_CD_SHA256:
                ap.error('98 SE CD SHA-256 mismatch')
        branch, commit = verify_package(package, Path(a.package_manifest),
                                        a.package_manifest_sha256)
        if a.kind == 'nusb-kept' and branch != NUSB_BRANCH:
            ap.error('98se-nusb-kept requires the NUSB storage build')
        if a.kind in ('own', 'none'):
            probe = subprocess.run([a.qemu, '-device', 'usb-ufi,help'], capture_output=True)
            if probe.returncode or b'usb-ufi options' not in probe.stdout + probe.stderr:
                ap.error('the Basic legs need the QEMU build with usb-ufi')
    except (OSError, ValueError, KeyError, TypeError) as exc:
        ap.error(str(exc))
    if a.check:
        print('Inputs verified for %s with %s at %s' % (a.leg, branch, commit))
        return 0
    reading = Reading(a)
    folder = Path(reading.dir)
    folder.mkdir(parents=True)
    error = None
    try:
        reading.note('Task 11.30 emulator reading ' + a.leg)
        reading.note('package from %s at %s' % (branch, commit))
        reading.prepare()
        reading.setup_boot()
        if a.kind == 'nusb-kept' and (not reading.run_phase('native') or
                                      exit_code(reading.all_lines(), 'native') != 0):
            raise RuntimeError('Bulk-Only fixture did not start on NUSB before installation')
        if not reading.run_phase('install'):
            lines = reading.all_lines()
            if 'E0 STOCK STORAGE NOT CONFIRMED' in lines:
                raise RuntimeError('98 SE wizard did not report clean storage before installation')
            if 'E0 FDOWN COPY FAILED' in lines:
                raise RuntimeError('XP native fixture INF copy failed')
            if 'E0 WIZARD FAILED' in lines:
                raise RuntimeError('could not read the 98 SE wizard through Summary')
            if 'E0 NUSB STORAGE BOX VISIBLE' in lines:
                raise RuntimeError('98 SE wizard did not confirm the storage box was hidden')
            if 'E0 NUSB BINDING LOST' in lines:
                raise RuntimeError('Bulk-Only fixture lost its NUSB binding on the install boot')
            if exit_code(lines, 'native') == 1:
                raise RuntimeError('XP native UFI did not bind through FDOWN.INF before installation')
            raise RuntimeError('install phase did not complete and switch off')
        if a.guest == '98se':
            if not reading.run_phase('bind'):
                raise RuntimeError('98 SE controller binding boot did not complete and switch off')
            if exit_code(reading.all_lines(), 'bind') != 0:
                raise RuntimeError('98 SE controller did not enumerate its root hub before poweroff')
        if not reading.run_phase('boot-check'):
            raise RuntimeError('post-restart phase did not complete and switch off')
    except Exception as exc:
        error = '%s: %s' % (type(exc).__name__, exc)
        reading.note(error)
    logs = reading.logs()
    evidence = folder / 'logs'
    evidence.mkdir()
    for name, body in logs.items():
        if name.split('#')[0] in ('before-state', 'after-state', 'before-tree',
                                  'after-tree', 'install-log', 'install-summary', 'wizard',
                                  'before-setupapi', 'after-setupapi',
                                  'bind-poll', 'native-default', 'native-poll', 'native-poll-state',
                                  'post-poll', 'tree-error'):
            (evidence / (name + '.txt')).write_text(body, encoding='latin-1')
    checks = evaluate(a.leg, logs, reading.all_lines())
    verdict = 'incomplete' if error else 'pass' if all(checks.values()) else 'fail'
    gate = basic_gate_observed(a.leg, logs)
    future = future_basic_checks(logs) if a.kind == 'none' else {}
    inbox_started = native_uas_started(logs) if a.kind == 'excluded' else None
    result = dict(leg=a.leg, base=a.base, package=a.package, qemu=a.qemu,
                  boots=reading.boots, restarts=reading.restarts, qemu_runs=reading.qemu_runs,
                  verdict=verdict, error=error, checks=checks,
                  package_branch=branch, package_commit=commit,
                  setup_attempts=sorted(p.name for p in folder.glob('setup-*') if p.is_dir()),
                  basic_reading_gate_observed=gate,
                  future_basic_checks=future,
                  native_uaspstor_started=inbox_started,
                  installer_sha256=q.sha256_file(package / INSTALLER))
    (folder / 'result.json').write_text(json.dumps(result, indent=2) + '\n', encoding='ascii')
    summary = ([a.leg + ': ' + verdict] + ([error] if error else []) +
        (['XP Basic INF staging blocked by the installer reading gate'] if gate else []) +
        ['%s %s' % ('PASS' if ok else 'FAIL', key) for key, ok in checks.items()] +
        ['FUTURE %s %s' % ('OBSERVED' if ok else 'MISSING', key) for key, ok in future.items()] +
        (['INBOX UASPStor start: ' + ('observed' if inbox_started else 'not observed')]
         if inbox_started is not None else []))
    (folder / 'summary.txt').write_text('\n'.join(summary) + '\n', encoding='ascii')
    for line in summary:
        reading.note(line)
    print_evidence(reading.note, logs)
    return {'pass': 0, 'incomplete': 1, 'fail': 2}[verdict]


if __name__ == '__main__':
    sys.exit(main())
