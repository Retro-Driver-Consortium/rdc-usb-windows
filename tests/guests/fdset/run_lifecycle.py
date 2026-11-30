"""Run task 11.30 lifecycle and amd64 UAS package-file readings."""
import argparse
import json
from pathlib import Path
import shutil
import sys

import run_fdset as fresh
from fdset_eval import plain
from lifecycle_eval import (INTENT, LEGS, SELECTION, WIN9X, evaluate, protocol_blocks,
                            snapshot, status)

sys.path.insert(0, str(fresh.HERE.parent / 'rdcu-nt'))
from run_rdcu import Reading as NtReading

q = fresh.q
X64 = ('764', 'xp64')
BASE_HASHES = {
    'xp': '533887683b6f368cfb6fe5a198b305a6d709ec97f5d3e524ccdffbab01ad236d',
    '98se': fresh.STOCK_98_SHA256,
    'me': '4578c938fb42e9732727039984d4c86ac80d044517e2d1b5afd4a5787749b7b2',
    '2000': '6c77e4f02bcdd251b25f2551646a62a5db8cd6f0b6173b15f29838037ccf32df',
    '764': 'c1a2faf9740cfbd0303890435a23e42cf991bbe66851ba27ac72b6cba7d70e9a',
    'xp64': '68a3c6049d0407e80db9e7e8f10b7a61d0e8f5ce6206d43be79fe1290a799f13',
}
fresh.e0.PROFILES['764'] = dict(fresh.e0.PROFILES['7'])
fresh.e0.PROFILES['xp64'] = dict(fresh.e0.PROFILES['xp'],
                               hw=fresh.e0.PROFILES['7']['hw'])

IN = '%FD%:\\'
SNAP = r'C:\E0\FDSNAP.TXT'
TREE = r'C:\E0\FDTREE.TXT'
STATE = r'C:\E0\FDSTATE.TXT'
SEND = r'call %FD%:\E0SEND.BAT '
CUT_LOG = r'C:\E0\FDCUT.LOG'
CUT_SUMMARY = r'C:\E0\FDCUT.TXT'
CUT_ERROR = r'C:\E0\FDCUT.ERR'
CUT_REPORT = r'C:\E0\FDCUT.PRT'
NT_BASIC = 'rdcuflpn'
STALE_PLAN = ('windows changed the devices while setup waited, so the plan shown is out '
              'of date. run install.bat again to see the new plan.')


class RetryableCut(RuntimeError):
    pass


def legacy_cut_serial_error(transcript):
    # Older helpers aborted before the first checkpoint when COM1 could not open.
    trail = [line for line in transcript.splitlines() if line.startswith(
             ('E0 CUT ', 'E0 FD FAILED', 'E0 POWEROFF', 'E0 LOG-BEGIN cut-failed-log'))]
    if trail != ['E0 CUT launch', 'E0 FD FAILED', 'E0 POWEROFF']:
        return None
    error = protocol_blocks([transcript]).get('cut-error', '').strip()
    if error in ('COM1: 5', 'COM1: 32'):
        return int(error.split()[-1])
    return None


def family(guest):
    return '98-me' if guest in WIN9X else 'nt-x64' if guest in X64 else 'nt-x86'


def lifecycle_script(guest, kind, step):
    old = guest in WIN9X
    tool = 'RDCUIN64.EXE' if guest in X64 else 'RDCUINST.EXE'
    exe = IN + r'PKG\TOOLS\RDCUINST' + '\\' + tool
    wait = 'choice /c:x /t:x,15 /n >NUL' if old else 'ping -n 16 127.0.0.1 >NUL'
    lines = ['@echo off', 'set FD=%1']
    if guest == '98se':
        lines.append(r'for %%d in (D E F G H I J K L M) do if exist %%d:\WIN98\PRECOPY1.CAB echo E0 CD %%d>COM1')

    def snapshot(label, device=False):
        scan = [
            IN + r'FDSNAP.EXE snap >' + SNAP,
            'if errorlevel 1 goto fail',
            SEND + label + '-snap ' + SNAP,
        ]
        if device:
            scan.extend([
                IN + 'FDDEV.EXE tree >' + TREE,
                'if errorlevel 1 goto fail',
                r'cscript //nologo ' + IN + r'FDREAD.VBS %FD% ' + TREE +
                ' uas lifecycle ' + guest + ' ' + family(guest) + ' >' + STATE,
                'if errorlevel 1 goto fail',
                SEND + label + '-state ' + STATE,
                SEND + label + '-tree ' + TREE,
            ])
        return scan

    def pause(_seconds):
        return wait

    if step == 'prime':
        probe = [IN + 'FDDEV.EXE tree >' + TREE, 'if errorlevel 1 goto fail',
                 r'cscript //nologo ' + IN + r'FDREAD.VBS %FD% ' + TREE + ' uas prime >NUL']
        lines += fresh.wait_for('prime', probe, 36, pause, 'FDTREE.TXT')
        lines += ['if "%FDWAIT%"=="1" goto fail', *snapshot('prime', True)]
    elif step == 'trust':
        for store in ('Root', 'TrustedPublisher'):
            lines += ['certutil -f -addstore ' + store + ' ' + IN + r'PKG\NT-X64\rdcutest.cer >NUL',
                      'if errorlevel 1 goto fail']
        lines += ['bcdedit /set testsigning on >NUL', 'if errorlevel 1 goto fail']
    elif step in ('installed', 'result', 'final'):
        lines += [wait]
        if kind in ('update', 'recover', 'cat-present') or step == 'installed':
            probe = [
                IN + 'FDDEV.EXE tree >' + TREE,
                'if errorlevel 1 goto fail',
                r'cscript //nologo ' + IN + r'FDREAD.VBS %FD% ' + TREE +
                ' uas post ' + guest + ' ' + family(guest) + ' >NUL',
            ]
            poll = fresh.wait_for('post', probe, 36, pause, 'FDTREE.TXT')
            poll[-1] = poll[-1].replace('post-poll', step + '-poll')
            lines += poll
            lines += ['if "%FDWAIT%"=="1" goto fail']
        lines += snapshot(step, True)
    elif step == 'bind':
        return fresh.leg_script('98se-uas', 'bind')
    elif step == 'cut':
        lines += ['echo E0 WANT quiet>COM1', wait, wait, wait]
        lines += snapshot('cut-before')
        command = exe + ' /yes /nopause /notray /usb /log ' + CUT_LOG
        if old:
            # Keep the DOS poller independent of the console that will hold Setup.
            lines += ['if exist ' + path + ' goto cut-stale' for path in (
                r'C:\E0\FDCUT.IN', r'C:\E0\FDCUT.RUN', r'C:\E0\FDCUT.STP',
                r'C:\E0\FDCUT.VER', r'C:\E0\FDCUT.BAD', r'C:\E0\FDCUT.OK',
                CUT_SUMMARY, CUT_ERROR, CUT_LOG, CUT_REPORT,
            )]
            lines += [
                'echo E0 CUT launch>COM1',
                'start /m ' + IN + 'FDSNAP.EXE cut-batch "' + command + '"',
                'echo E0 CUT start returned>COM1', 'set FDSTAGE=0', 'set XN=',
                ':cut-poll',
                r'if "%FDSTAGE%"=="0" if exist C:\E0\FDCUT.IN goto cut-entry',
                r'if "%FDSTAGE%"=="1" if exist C:\E0\FDCUT.RUN goto cut-running',
                r'if "%FDSTAGE%"=="2" if exist C:\E0\FDCUT.STP goto cut-stop',
                r'if "%FDSTAGE%"=="3" if exist C:\E0\FDCUT.VER goto cut-verified',
                r'if exist C:\E0\FDCUT.BAD goto cut-fail',
                r'if exist C:\E0\FDCUT.OK goto cut-ready',
                'if "%%XN%%"=="%s" goto cut-timeout' % ('x' * 16),
                wait, 'set XN=%XN%x', 'goto cut-poll',
            ]
            for label, stage, marker in (
                ('entry', 1, 'helper entry'), ('running', 2, 'child running'),
                ('stop', 3, 'suspending child'), ('verified', 4, 'child suspended'),
            ):
                lines += [':cut-' + label, 'echo E0 CUT ' + marker + '>COM1',
                          'set FDSTAGE=%d' % stage, 'goto cut-poll']
            lines += [
                ':cut-ready', 'echo E0 CUT report ready>COM1',
                'type ' + CUT_REPORT + '>COM1', 'goto cut-held',
                ':cut-timeout', 'set FDWHY=helper did not publish a result', 'goto cut-note',
                ':cut-stale', 'set FDWHY=cut output already exists', 'goto cut-note',
                ':cut-noerr', 'set FDWHY=helper failed without a diagnostic', 'goto cut-note',
                ':cut-note', 'echo E0 LOG-BEGIN cut-error>COM1', 'echo %FDWHY%>COM1',
                'if exist ' + CUT_ERROR + ' type ' + CUT_ERROR + '>COM1',
                'echo.>COM1', 'echo E0 LOG-END cut-error>COM1', 'goto cut-log',
                ':cut-fail', 'if not exist ' + CUT_ERROR + ' goto cut-noerr',
            ]
        else:
            lines += ['echo E0 CUT launch>COM1',
                      IN + 'FDSNAP.EXE cut "' + command + '" >' + CUT_SUMMARY + ' 2>' + CUT_ERROR]
        lines.append(SEND + 'cut-error ' + CUT_ERROR)
        if old:
            lines.append(':cut-log')
        lines += ['if exist ' + CUT_LOG + ' ' + SEND + 'cut-failed-log ' + CUT_LOG,
                  'goto fail']
    else:
        if step == 'seed' and (old or guest in ('xp', 'xp64')):
            lines += ['echo E0 WANT quiet>COM1', wait, wait, wait]
        lines += snapshot(step + '-before')
        if guest == '764' and step == 'seed':
            lines += [r'reg query HKLM\SYSTEM\CurrentControlSet\Control /v SystemStartOptions >C:\E0\FDSIGN.TXT',
                      'if errorlevel 1 goto fail',
                      SEND + r'testsigning C:\E0\FDSIGN.TXT']
        switches = '/yes /nopause /notray /usb'
        if step == 'seed' and (kind == 'uninstall' or (kind == 'untick' and not old)):
            switches += ' /drv:' + ('rdcurtsm' if old else NT_BASIC)
        if step == 'change' and kind == 'untick':
            switches += ' /nouas'
            if not old:
                switches += ' /nodrv:' + NT_BASIC
        if step == 'change' and kind == 'uninstall':
            switches = '/uninstall /yes /nopause'
        if step in ('change', 'repeat') and kind == 'update':
            exe = exe.replace('PKG\\', 'NEW\\')
        log, summary = r'C:\E0\FDOP.LOG', r'C:\E0\FDOP.TXT'
        if guest == '2000' and step == 'seed':
            lines += ['echo E0 PNP WAIT>COM1', IN + 'FDSNAP.EXE pnp-quiet',
                      'if errorlevel 1 goto fail', 'echo E0 PNP QUIET>COM1']
        lines += [
            r'if exist ' + log + ' del ' + log,
            exe + ' ' + switches + ' /log ' + log + ' >' + summary,
            'call ' + IN + 'E0EXIT.BAT ' + step,
        ]
        lines += [SEND + step + '-log ' + log, SEND + step + '-summary ' + summary,
                  *snapshot(step + '-after')]
    if old:
        shutdown = 'rundll32.exe shell32.dll,SHExitWindowsEx 5'
    elif guest == '2000':
        shutdown = r'cscript //nologo C:\E0\E0OFF.VBS'
    else:
        shutdown = 'shutdown -s -f -t 0'
    lines += ['echo E0 FD %s END>COM1' % step, 'goto off',
              ':fail', 'echo E0 FD FAILED>COM1',
              ':off', 'echo E0 POWEROFF>COM1', shutdown]
    if old and step == 'cut':
        lines.append(':cut-held')
    return lines


class Lifecycle(fresh.Reading):
    def prepare(self):
        super().prepare()
        medium = Path(self.medium)
        shutil.copyfile(self.a.snap, medium / 'FDSNAP.EXE')
        shutil.copyfile(self.a.dev or self.a.e0cm, medium / 'FDDEV.EXE')
        if self.a.new_package:
            shutil.copytree(self.a.new_package, medium / 'NEW')
        if self.a.guest == 'me':
            self.native = Path(self.dir, 'native.raw')
            with self.native.open('wb') as image:
                image.truncate(16 * 1024 * 1024)

    def boot_menu(self):
        return NtReading.boot_menu(self)

    def start(self, tag):
        proc = super().start(tag)
        if self.a.guest == '764':
            try:
                for _ in range(6):
                    if proc.poll() is not None:
                        break
                    fresh.time.sleep(3)
                    self.boot_menu()
            except BaseException:
                q.stop_qemu(proc, self.qmp)
                raise
        return proc

    def fixture_boot(self, tag):
        step = tag.split('-retry')[0]
        return self.read_phase(step) or (self.a.leg == '98se-untick' and step == 'change')

    def qemu_args(self, tag):
        args = super().qemu_args(tag)
        if self.a.guest == 'me':
            # Use ME's native stack to supply USBNTMAP before the UAS disk.
            args += ['-device', 'piix3-usb-uhci,id=native',
                     '-drive', 'if=none,id=fdnative,format=raw,file=' + str(self.native),
                     '-device', 'usb-storage,bus=native.0,drive=fdnative,serial=FDME01']
        if self.a.leg == '98se-untick' and tag.split('-retry')[0] in ('change', 'result'):
            # Reboot with the UAS disk unplugged so the old nodes are stale.
            # Leave the controller and Bulk-Only disk attached.
            for i in range(len(args) - 2, -1, -1):
                if args[i] == '-device' and args[i + 1].startswith(
                        ('usb-uas,id=fduas,', 'scsi-hd,bus=fduas.0,')):
                    del args[i:i + 2]
        return args

    def initial_9x_phase(self, step):
        return step in ('prime', 'seed', 'change', 'repeat', 'cut', 'resume')

    def prebatch_restart_9x(self, step):
        return self.a.guest == 'me' and self.a.operation == 'recover' and step == 'resume'

    def phase_copy_dirs_9x(self, step):
        dirs = super().phase_copy_dirs_9x(step)
        if self.a.guest == 'me':
            dirs += [r'C:\WINDOWS\OPTIONS\INSTALL']
        if step in ('change', 'repeat') and self.a.operation == 'update':
            dirs = [r'D:\NEW\98-ME', *dirs]
        return dirs

    def phase_script(self, step):
        return lifecycle_script(self.a.guest, self.a.operation, step)

    def phase_marker(self, step):
        return ('E0 BIND END' if step == 'bind' else
                'E0 CUT UAS INTENT' if step == 'cut' else 'E0 FD %s END' % step)

    def phase_requests_cut(self, step):
        return step == 'cut'

    def cancel_controller_wizards(self, step):
        return self.a.guest == '2000' and step == 'seed'

    def read_phase(self, step):
        return step in ('installed', 'result', 'final')

    def allow_host_end(self, step, lines):
        return (step != 'bind' or fresh.exit_code(lines, 'bind') == 0) and 'E0 FD FAILED' not in lines and not any(
            line.startswith('E0 LOG-MISSING ') for line in lines)

    def run_phase(self, step):
        if self.cancel_controller_wizards(step):
            return self.run_2000_seed()
        deadline = fresh.time.monotonic() + self.a.timeout
        resume_restart = self.prebatch_restart_9x(step)
        retries = ()
        if resume_restart:
            retries = ('resume-retry',)
        elif self.is_9x() and step in ('bind', 'installed', 'result', 'final'):
            retries = (step + '-retry', step + '-retry-2')
        for tag in (step, *retries):
            if fresh.time.monotonic() >= deadline:
                break
            outcome = self.phase(step, tag, deadline)
            if outcome == 'cut-timeout':
                raise RetryableCut(tag + ': silent cut timeout')
            if self.a.guest == 'me' and step == 'cut' and outcome == 'incomplete':
                serial = Path(self.dir, 'serial-' + tag + '.log')
                if serial.is_file():
                    code = legacy_cut_serial_error(serial.read_text(encoding='latin-1'))
                    if code is not None:
                        raise RetryableCut('%s: helper could not open COM1 at entry (error %d)' %
                                           (tag, code))
            if outcome != 'restart':
                return outcome == 'complete'
            if resume_restart:
                if tag != step:
                    self.note(tag + ': Windows requested a second restart before resume')
                    return False
                self.note(tag + ': Windows restarted before resume; continuing on the same overlay')
            self.restarts.append(self.boots.pop())
        return False

    def run_2000_seed(self):
        for tag in ('seed', 'seed-retry'):
            if self.phase('seed', tag, fresh.time.monotonic() + self.a.timeout) != 'complete':
                return False
            serial = Path(self.dir, 'serial-' + tag + '.log')
            outcome = seed_result(serial, self.a.seed_image_hash)
            if outcome == 'complete':
                return True
            if outcome != 'stale' or tag == 'seed-retry':
                self.note(tag + ': invalid seed evidence (' + outcome + ')')
                return False
            self.note(tag + ': Setup refused the stale plan with no changes; retrying once')
            self.restarts.append(self.boots.pop())
        return False


def seed_result(serial, digest):
    lines = q.serial_lines(serial)
    if (lines.count('E0 PNP WAIT') != 1 or lines.count('E0 PNP QUIET') != 1 or
            lines.index('E0 PNP WAIT') >= lines.index('E0 PNP QUIET') or
            lines[-2:] != ['E0 FD seed END', 'E0 POWEROFF'] or
            any(line.startswith(('E0 PNP ERROR ', 'E0 FD FAILED', 'E0 LOG-MISSING '))
                for line in lines)):
        return 'invalid'
    exits = [i for i, line in enumerate(lines) if line.startswith('E0 EXIT seed ')]
    if len(exits) != 1 or exits[0] <= lines.index('E0 PNP QUIET'):
        return 'invalid'
    blocks = protocol_blocks([serial.read_bytes().decode('latin-1')])
    log = plain(blocks.get('seed-log', ''))
    before = snapshot(blocks.get('seed-before-snap', ''))
    after = snapshot(blocks.get('seed-after-snap', ''))
    if not (before and after and blocks.get('seed-summary', '').strip()):
        return 'invalid'
    if (status(lines, 'seed', log, ('4',)) and before == after and
            STALE_PLAN in ' '.join(' '.join(log).split()) and 'no changes were made.' in log):
        return 'stale'
    if not status(lines, 'seed', log, ('0', '3')) or INTENT in after:
        return 'invalid'
    # Live binding and the system driver image are read on the installed boot.
    selection = after.get(SELECTION, '').split(' ', 5)
    if len(selection) == 6 and selection[5].startswith('c:\\rdcusb\\'):
        inf = 'tool' + selection[5][len('c:\\rdcusb'):]
        if (inf.endswith('\\rdcuas.inf') and selection[4] == digest and
                after.get(('file', inf)) == selection[3] and
                after.get(('file', inf[:-3] + 'sys')) == digest and
                ('file', r'drivers\rdcuxhci.sys') in after):
            return 'complete'
    return 'invalid'


def run_steps(reading):
    reading.prepare()
    reading.setup_boot()
    for step in lifecycle_steps(reading.a.guest, reading.a.operation):
        if not reading.run_phase(step):
            raise RuntimeError(step + ' did not complete')


def lifecycle_steps(guest, operation):
    steps = {'764': ['trust'], 'me': ['prime']}.get(guest, [])
    steps += ['cut', 'resume'] if operation == 'recover' else ['seed']
    if guest in WIN9X:
        steps.append('bind')
    if operation in ('update', 'untick', 'uninstall'):
        steps += ['installed', 'change']
    steps.append('result')
    if operation == 'update':
        steps += ['repeat', 'final']
    return steps


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--leg', required=True, choices=LEGS)
    for arg in ('base', 'qemu', 'work', 'e0cm', 'snap', 'package', 'package-manifest'):
        parser.add_argument('--' + arg, required=True, type=Path)
    for arg in ('new-package', 'new-manifest', 'dev', 'cdrom'):
        parser.add_argument('--' + arg, type=Path)
    parser.add_argument('--package-manifest-sha256', required=True)
    parser.add_argument('--new-manifest-sha256')
    parser.add_argument('--port', required=True, type=int)
    parser.add_argument('--timeout', type=int, default=1500)
    parser.add_argument('--check', action='store_true')
    a = parser.parse_args(argv)
    a.guest, a.operation = LEGS[a.leg]
    a.kind, a.layout, a.fdwiz = 'uas', None, None
    if not 5900 <= a.port <= 65534 or a.timeout < 1:
        parser.error('invalid port or timeout')
    if a.guest in X64 and not a.dev:
        parser.error('x64 requires the native RDCUDEV.EXE')
    if a.guest == '98se' and not a.cdrom:
        parser.error('98 SE requires its installation CD')
    for arg in ('base', 'qemu', 'e0cm', 'snap', 'dev', 'cdrom'):
        path = getattr(a, arg)
        if path is not None:
            if not path.is_file():
                parser.error('missing input ' + str(path))
            setattr(a, arg, str(path.resolve()))
    if not Path(a.qemu).with_name('qemu-img.exe').is_file() and not shutil.which('qemu-img'):
        parser.error('qemu-img is missing')
    rel = 'USBDRV/uas/' + family(a.guest) + '/rdcuas.sys'
    catalog = a.package / 'USBDRV/uas/nt-x64/rdcuas.cat'
    try:
        build = fresh.verify_package(a.package, a.package_manifest, a.package_manifest_sha256)
        if q.sha256_file(a.base) != BASE_HASHES[a.guest]:
            raise ValueError('base hash differs from the staging record')
        hashes = [q.sha256_file(a.package / rel)]
        required = ['USBDRV/uas/' + family(a.guest) + '/rdcuas.inf']
        if a.guest in WIN9X:
            required += ['USBDRV/uas/98-me/' + name for name in ('rdcuasio.inf', 'rdcuasio.pdr')]
            if a.guest == '98se':
                required += ['98-me/' + name for name in
                             ('rdcumsc.inf', 'rdcumsc.sys', 'rdcumsio.inf', 'rdcumsio.pdr')]
            if a.operation == 'uninstall':
                required += ['USBDRV/storage/98-me/rdcurtsm.inf', '98-me/rdcumsc.sys']
        if a.operation in ('untick', 'uninstall') and a.guest in ('2000', 'xp'):
            required.append('nt-x86/rdcuflpn.inf')
        if a.operation == 'update':
            if not (a.new_package and a.new_manifest and a.new_manifest_sha256):
                raise ValueError('update requires a second pinned package')
            fresh.verify_package(a.new_package, a.new_manifest, a.new_manifest_sha256)
            hashes.append(q.sha256_file(a.new_package / rel))
            if hashes[0] == hashes[1]:
                raise ValueError('update image must differ')
        if a.guest in X64:
            if a.operation == 'cat-missing' and catalog.exists():
                raise ValueError('missing-catalog package still has rdcuas.cat')
            if a.operation == 'cat-empty' and catalog.stat().st_size != 0:
                raise ValueError('empty-catalog package has nonempty rdcuas.cat')
            if a.operation == 'cat-present' and catalog.stat().st_size == 0:
                raise ValueError('present-catalog package has empty rdcuas.cat')
            if not (a.package / 'nt-x64/rdcutest.cer').stat().st_size:
                raise ValueError('missing public test certificate')
            required += ['nt-x64/' + name for name in ('rdcuxhci.cat', 'cm/rdcucm.cat',
                         'cm/rdcucmf.cat', 'cm/tbnet/rdcunet.cat')]
        for name in required:
            if not (a.package / name).stat().st_size:
                raise ValueError('empty package dependency ' + name)
        installers = ['RDCUIN64.EXE' if a.guest in X64 else 'RDCUINST.EXE']
        for package in (a.package, a.new_package):
            if package:
                for name in installers:
                    if not (package / 'tools/rdcuinst' / name).is_file():
                        raise ValueError('missing installer ' + name)
    except (OSError, ValueError, KeyError, TypeError) as exc:
        parser.error(str(exc))
    if a.check:
        print('Inputs verified for %s with %s at %s' % (a.leg, *build))
        return 0

    a.seed_image_hash = hashes[0]
    reading = Lifecycle(a)
    folder = Path(reading.dir)
    folder.mkdir(parents=True)
    operation = a.operation
    error = None
    cut_retry = None
    try:
        try:
            run_steps(reading)
        except RetryableCut as exc:
            if a.guest != 'me':
                raise
            reading.note(str(exc))
            archive = folder.with_name(folder.name + '-cut-attempt-1')
            folder.rename(archive)
            cut_retry = archive.name
            reading = Lifecycle(a)
            folder.mkdir()
            reading.note('cut: retrying once with a fresh overlay, setup and prime; first attempt in ' +
                         cut_retry)
            run_steps(reading)
    except Exception as exc:
        error = str(exc)
        reading.note(error)

    evidence = folder / 'logs'
    evidence.mkdir()
    serial = reading.all_lines()
    transcripts = [path.read_bytes().decode('latin-1') for tag in reading.boots
                   if (path := folder / ('serial-' + tag + '.log')).is_file()]
    blocks = protocol_blocks(transcripts)
    for name, body in blocks.items():
        (evidence / (name + '.txt')).write_text(body, encoding='latin-1')
    checks = evaluate(a.leg, blocks, serial, hashes)
    checks['every completed QEMU phase exited zero'] = bool(reading.qemu_runs) and all(
        boot['exit_code'] == 0 for boot in reading.qemu_runs)
    verdict = 'incomplete' if error else 'pass' if all(checks.values()) else 'fail'
    result = dict(leg=a.leg, verdict=verdict, error=error, checks=checks,
                  image_hashes=hashes, installer_build=build, boots=reading.boots,
                  qemu_runs=reading.qemu_runs, restarts=reading.restarts, cut_retry=cut_retry)
    (folder / 'result.json').write_text(json.dumps(result, indent=2) + '\n', encoding='ascii')
    summary = [a.leg + ': ' + verdict] + [
        '%s %s' % ('PASS' if passed else 'FAIL', key) for key, passed in checks.items()]
    (folder / 'summary.txt').write_text('\n'.join(summary) + '\n', encoding='ascii')
    for line in summary:
        reading.note(line)
    for line in serial:
        if line.startswith('E0 CUT ERROR '):
            reading.note(line)
    for name, body in blocks.items():
        if name.endswith(('-log', '-summary')):
            for line in plain(body):
                if any(term in line for term in ('rdcuas', 'rdcurtsm', 'recover', 'remove',
                                                 'rdcuflp', 'continuing', 'exit ')):
                    reading.note(name + ': ' + line)
        if name == 'cut-error':
            for line in body.splitlines():
                reading.note(name + ': ' + line)
    return {'pass': 0, 'incomplete': 1, 'fail': 2}[verdict]


if __name__ == '__main__':
    sys.exit(main())
