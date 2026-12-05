"""Task 11.40-R. Run one measured installer leg on a fresh overlay."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import os
import re
from pathlib import Path
import shutil
import sys
import threading
import time

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import run_e0 as e0
import settle_eval as ev
from rig98 import rig98_plan

q = e0.q
KBD = {'driver': 'usb-kbd', 'id': 'settlekbd', 'bus': 'xh.0',
       'port': '1', 'display': 'e0vga'}
INTERVAL = 2.0
# Leg d (issue 0050's reconnect loop, record 0225): one transition every
# 0.15 s, a connect about every 0.3 s as the reported machine's device did.
FAST_INTERVAL = 0.15
QMP_TIMEOUT = 10.0
UNPLUG_TIMEOUT = 30.0
FLAP_ATTEMPTS = 3
BOOT_TIMEOUT = {'xp': 900, '98se': 1500}
SETUP_OFF_ERROR = 'the guest did not switch off after the set-up'
HUB = r'USB\RDCUXHCI_ROOT_HUB'


def wait_for_node(step, node, output, attempts, wait):
    return [
        'set XN=', ':' + step + 'find',
        rf'%XC%:\E0CM.EXE find "{node}" >C:\E0\{output}',
        'if not errorlevel 1 goto ' + step + 'ok',
        'if "%%XN%%"=="%s" goto %sfail' % ('x' * attempts, step),
        wait(10), 'set XN=%XN%x', 'goto ' + step + 'find',
        ':' + step + 'fail', 'echo E0 EXIT ' + step + ' 1 >COM1',
        r'%XC%:\E0CM.EXE tree >C:\E0\TREE.TXT',
        r'call %XC%:\E0SEND.BAT ' + step + r'-tree C:\E0\TREE.TXT',
        'echo E0 PREFLIGHT FAILED>COM1', 'goto end',
        ':' + step + 'ok', 'set XN=', 'echo E0 EXIT ' + step + ' 0 >COM1',
    ]


def scripts(guest, leg, journal=False):
    """The E0 poller runs one phase per boot on both command interpreters."""
    nt = guest == 'xp'
    suffix = 'CMD' if nt else 'BAT'
    poweroff = ('shutdown -s -f -t 0' if nt else
                'rundll32.exe shell32.dll,SHExitWindowsEx 5')
    def wait(seconds):
        if nt:
            return 'ping -n %d 127.0.0.1 >NUL' % (seconds + 1)
        return 'choice /c:x /t:x,%d /n >NUL' % seconds
    program = r'%XC%:\PKG\TOOLS\RDCUINST\RDCUINST.EXE /yes /nopause /notray'
    if nt:
        program += ' /drv:rdcuflpn' if journal else ' /nodrv:rdcuflpn'
    else:
        program += ' /nostorage'
    worker = program + (' /allowunsteady' if leg == 'b' else '')
    batch = [
        '@echo off', 'set XC=%1',
        *([] if nt else [r'for %%d in (D E F G H I J K L M) do if exist %%d:\WIN98\PRECOPY1.CAB echo E0 CD %%d>COM1']),
        r'if exist %XC%:\SFMEAS.ON goto measured',
        *([] if nt else [r'if exist %XC%:\SFBIND.ON goto bind']),
        'echo E0 WANT quiet>COM1', wait(30),
        'echo E0 RUN prime>COM1',
        program + r' /log C:\E0\PRIME.LOG >C:\E0\PRIME.TXT',
        r'call %XC%:\E0EXIT.BAT prime',
        r'call %XC%:\E0SEND.BAT prime-screen C:\E0\PRIME.TXT',
        r'call %XC%:\E0SEND.BAT prime-log C:\E0\PRIME.LOG',
        *([r'call A:\WFJREAD.CMD >C:\E0\WFJREG.TXT 2>&1',
           r'call %XC%:\E0SEND.BAT prime-journal C:\E0\WFJREG.TXT'] if journal else []),
        'echo E0 POWEROFF>COM1', poweroff, 'goto end',
    ]
    if not nt:
        batch += [
            ':bind',
            'echo E0 WANT bind>COM1',
            wait(30),
            *wait_for_node('bind', HUB, 'HUB.TXT', 66, wait),
            r'call %XC%:\E0SEND.BAT bind-hub C:\E0\HUB.TXT',
            wait(30), 'echo E0 POWEROFF>COM1', poweroff, 'goto end',
        ]
    batch += [
        ':measured', 'echo E0 WANT warm>COM1',
        *wait_for_node('warm', r'HID\VID_0627&PID_0001', 'HID.TXT', 5 if nt else 66, wait),
        r'call %XC%:\E0SEND.BAT warm-hid C:\E0\HID.TXT',
        *[r'if exist C:\E0\TEST.%s del C:\E0\TEST.%s' % (ext, ext)
          for ext in (('RC', 'LOG', 'TXT') if nt else ('LOG', 'TXT'))],
    ]
    log_arg = r' /log C:\E0\TEST.LOG'
    if nt:
        batch += [
            'echo E0 WANT flap>COM1' if leg != 'c' else 'echo E0 WANT quiet-control>COM1',
            wait(8), 'echo E0 RUN measured>COM1',
            r'cscript //nologo %XC%:\SFWATCH.VBS %XC%:\SFRUN.CMD %XC%>COM1',
            'if errorlevel 1 echo E0 RELAY FAILED>COM1',
            r'type C:\E0\TEST.RC>COM1',
        ]
    else:
        # The HID node can be visible before Windows finishes the wizard.
        batch += [
            wait(30),
            r'%XC%:\E0CM.EXE settle-run C:\E0\TEST ' + worker + '>COM1',
            'if errorlevel 1 echo E0 RELAY FAILED>COM1',
        ]
    batch += [
        r'call %XC%:\E0SEND.BAT install-screen C:\E0\TEST.TXT',
        r'call %XC%:\E0SEND.BAT install-log C:\E0\TEST.LOG',
        *([r'call A:\WFJREAD.CMD >C:\E0\WFJREG.TXT 2>&1',
           r'call %XC%:\E0SEND.BAT install-journal C:\E0\WFJREG.TXT'] if journal else []),
        'echo E0 END>COM1', 'echo E0 POWEROFF>COM1', poweroff, ':end'
    ]
    if not nt:
        return {'E0LEG.BAT': batch}
    run = ['@echo off', 'set XC=%1', worker + log_arg + r' >C:\E0\TEST.TXT']
    run += ['if errorlevel %d goto rc%d' % (code, code) for code in range(6, 0, -1)]
    run += ['goto rc0']
    for code in range(7):
        run += [':rc%d' % code, r'echo E0 EXIT measured %s >C:\E0\TEST.RC' %
                (code if code < 6 else '6-or-more'), 'goto end']
    run += [':end']
    return {'E0LEG.CMD': batch, 'SFRUN.CMD': run}


class Flap(threading.Thread):
    def __init__(self, port, delay=0):
        super().__init__()
        self.port = port
        self.delay = delay
        self.done = threading.Event()
        self.events = []
        self.failures = 0
        self.error = None

    def keyboard_present(self):
        devices = q.qmp(self.port, 'qom-list', {'path': '/machine/peripheral'},
                        timeout=QMP_TIMEOUT)
        return any(dev['name'] == KBD['id'] for dev in devices)

    def change(self, op, retry):
        adding = op == 'add'
        # A timed-out command may have completed. Read back the state before
        # sending it again so a retry does not get stuck on a missing/used ID.
        if retry and self.keyboard_present() == adding:
            return True
        if self.done.is_set():
            return False
        q.qmp(self.port, 'device_' + op, KBD if adding else {'id': KBD['id']},
              timeout=QMP_TIMEOUT)
        if adding or INTERVAL < 1.0:
            # A USB device is unplugged at once; the fast loop reads nothing back.
            return True
        # device_del acknowledges the request before hot-unplug frees the ID.
        limit = time.monotonic() + UNPLUG_TIMEOUT
        while not self.done.is_set():
            if not self.keyboard_present():
                return True
            if time.monotonic() >= limit:
                raise q.QmpError('device_del left the keyboard on the bus')
            self.done.wait(0.25)
        return False

    def run(self):
        consecutive = 0
        if self.delay and self.done.wait(self.delay):
            return
        try:
            while not self.done.is_set():
                op = 'add' if len(self.events) % 2 else 'del'
                try:
                    if not self.change(op, retry=consecutive > 0):
                        return
                except (OSError, q.QmpError, ValueError) as exc:
                    self.failures += 1
                    consecutive += 1
                    if self.done.is_set():
                        return
                    if consecutive >= FLAP_ATTEMPTS:
                        raise RuntimeError('QMP %s failed after %d attempts: %s' %
                                           (op, consecutive, exc)) from exc
                    self.done.wait(0.5)
                    continue
                self.events.append([time.monotonic(), op])
                consecutive = 0
                self.done.wait(INTERVAL)
        except Exception as exc:
            self.error = str(exc)

    def stop(self):
        self.done.set()
        self.join()


def exit_code(lines, step):
    prefix = 'E0 EXIT ' + step + ' '
    values = [line[len(prefix):] for line in lines if line.startswith(prefix)]
    return int(values[0]) if len(values) == 1 and values[0].isdigit() else None


class Wizard98(e0.screens.Watcher):
    def __init__(self, port, layout, shots, note, tag, copy_dirs):
        super().__init__(port, layout, '9x', shots, note)
        self.walk = 'controller' if tag in ('bind', 'bind-retry') else None
        self.restart_key = 'ret' if self.walk else 'alt-n'
        self.restarted = False
        # The controller wizard can block startup before COM1 reports the
        # ISO. This fixture has C: (Windows), D: (stage) and E: (ISO).
        # The staged RDC driver file is requested before Windows' USBD.SYS.
        self.copy_dirs = list(copy_dirs)
        self.copy_dirs.insert(1, '')
        self.set_cd_drive('E')

    def set_cd_drive(self, letter):
        folder = letter + r':\WIN98'
        if folder != self.setup_media_dir:
            self.copy_typed = min(self.copy_typed, 1)
        self.copy_dirs[1] = self.setup_media_dir = folder

    def look9x(self, screen):
        kind = e0.screens.dialog98(screen, recognize_restart=True, recognize_insert_disk=True)
        if kind == 'restart' and self.restart_key == 'ret' and self.last == screen.digest():
            self.restarted = True
        if self.walk and kind == 'wizard':
            bar = e0.screens.titlebar(screen)
            if rig98_plan.first_page('98se', screen.px, bar) == 'other':
                digest = screen.digest()
                if self.last != digest:
                    self.last = digest
                    return
                name = self.keep(screen, self.walk)
                self.log('9x %s wizard: selecting source (%s)' % (self.walk, name))
                if self.walk == 'controller':
                    steps = rig98_plan.DRIVER_STEPS['98se'][:-1]
                else:
                    steps = rig98_plan.HID_STEPS['98se'][:-2]
                for kind, value, delay in steps:
                    if kind == 't':
                        q.send_text(self.port, r'C:\RDCUSB', self.layout)
                    else:
                        q.send_chord(self.port, value, self.layout)
                    time.sleep(delay)
                self.walk = None
                self.last = None
                self.same = 0
                return
        super().look9x(screen)


class Reading(e0.Reading):
    def __init__(self, args):
        super().__init__(args)
        self.flap = None
        self.setup_completed = False
        self.retries = {}
        self.measured_look_error = None
        self.bind_restarted = False
        self.launched = False
        self.run_at = self.first_at = self.first = None

    def prepare(self):
        os.makedirs(self.shots)
        self.base_format = q.image_format(self.qimg, self.a.base)
        self.new_disk('disk.qcow2')
        self.medium = os.path.join(self.dir, 'medium')
        os.makedirs(self.medium)
        for item in Path(e0.GUEST_DIR).iterdir():
            if item.suffix.upper() in ('.BAT', '.CMD', '.VBS', '.REG'):
                shutil.copy(item, self.medium)
        shutil.copy(self.a.e0cm, os.path.join(self.medium, 'E0CM.EXE'))
        shutil.copytree(self.a.prime_package or self.a.package, os.path.join(self.medium, 'PKG'))
        if self.a.guest == 'xp':
            shutil.copy(HERE / 'guest' / 'SFWATCH.VBS', self.medium)
        for name, lines in scripts(self.a.guest, self.a.leg, bool(self.a.floppy)).items():
            Path(self.medium, name).write_bytes(('\r\n'.join(lines) + '\r\n').encode('ascii'))

    def new_disk(self, filename):
        self.disk = os.path.join(self.dir, filename)
        q.new_overlay(self.qimg, self.a.base, self.base_format, self.disk)
        self.note('%s over %s (%s)' % (filename, self.a.base, self.base_format))

    def setup_boot(self):
        if self.a.guest != '98se':
            return super().setup_boot()

        # If Windows hangs at shutdown, start clean instead of using a
        # possibly dirty overlay. Keep both attempts' setup evidence.
        folder, shots = self.dir, self.shots
        for attempt in (1, 2):
            self.dir = os.path.join(folder, 'setup-%d' % attempt)
            self.shots = os.path.join(self.dir, 'screens')
            os.makedirs(self.shots)
            count = len(self.boots)
            try:
                super().setup_boot()
            except RuntimeError as exc:
                if attempt == 2 or str(exc) != SETUP_OFF_ERROR:
                    raise
            else:
                return
            finally:
                del self.boots[count:]
                self.dir, self.shots = folder, shots
            self.retries['setup_retry'] = {'first_folder': 'setup-1',
                                           'first_error': SETUP_OFF_ERROR,
                                           'retry_folder': 'setup-2'}
            self.note('setup-1: shutdown timed out; retrying on a fresh overlay')
            self.new_disk('disk-setup-retry.qcow2')

    def wait_off(self, proc):
        off = super().wait_off(proc)
        if not off and self.boots[-1] == 'setup' and self.a.guest == '98se':
            try:
                self.shot('setup-shutdown-timeout')
            except (OSError, q.QmpError) as exc:
                self.note('setup shutdown screen unavailable: %s' % exc)
        return off

    def qemu_args(self, tag):
        args = super().qemu_args(tag)
        args[args.index('-name') + 1] = 'settle-' + self.a.guest + '-' + self.a.leg
        if self.a.cdrom:
            args += ['-drive', 'if=none,id=cd0,media=cdrom,readonly=on,file=' + self.a.cdrom,
                     '-device', 'ide-cd,drive=cd0,bus=ide.1,unit=0']
        if self.a.floppy:
            args += ['-drive', 'if=floppy,format=raw,readonly=on,file=' + self.a.floppy]
        return args

    def boot(self, tag):
        # The host selects the phase after the previous QEMU has closed
        # the staging medium. A guest restart cannot advance the phase.
        if tag.startswith('bind'):
            (Path(self.medium) / 'SFBIND.ON').touch()
        elif tag.startswith('measured'):
            (Path(self.medium) / 'SFMEAS.ON').touch()
        proc = self.start(tag)
        nt = self.a.guest == 'xp'
        measured = tag.startswith('measured')
        serial = os.path.join(self.dir, 'serial-' + tag + '.log')
        seen = 0
        booted = False
        watcher_pool = ThreadPoolExecutor(max_workers=1)
        look_job = None
        try:
            watcher = (e0.screens.Watcher(self.qmp, self.layout, 'xp', self.shots, self.note)
                       if nt else Wizard98(self.qmp, self.layout, self.shots, self.note, tag,
                                           self.copy_dirs_9x()))
            watcher.prefix = tag + '-'
            started = time.monotonic()
            last_look = started
            while proc.poll() is None and time.monotonic() - started < self.a.timeout:
                lines = q.serial_lines(serial)
                for line in lines[seen:]:
                    if line.startswith('E0 BOOT'):
                        booted = True
                    elif not nt and line.startswith('E0 CD '):
                        watcher.set_cd_drive(line[-1])
                    elif line == 'E0 WANT quiet' and nt:
                        self.note('before initial install: ' + watcher.cancel_fnh(2))
                    elif line == 'E0 WANT warm':
                        q.qmp(self.qmp, 'device_add', KBD)
                        if not nt:
                            watcher.walk = 'hid'
                        self.note('keyboard added on xh.0 port 1 for enumeration')
                    elif nt and line == 'E0 WANT flap':
                        self.flap = Flap(self.qmp, delay=1.0 if tag == 'measured-retry' else 0)
                        self.flap.start()
                    elif line == 'E0 LAUNCHED measured':
                        self.launched = True
                        self.note('guest: ' + line)
                    elif line == 'E0 RUN measured':
                        self.run_at = time.monotonic()
                        if not nt:
                            self.note('guest: ' + line)
                            if self.a.leg != 'c' and not any(
                                    tail.startswith(('E0 FIRST ', 'E0 EXIT measured '))
                                    or tail == 'E0 RELAY FAILED' for tail in lines[seen:]):
                                self.flap = Flap(self.qmp)
                                self.flap.start()
                    elif line.startswith('E0 FIRST '):
                        self.first_at = time.monotonic()
                        self.first = line.split()[2]
                        if self.flap:
                            self.flap.done.set()
                        self.note('guest: ' + line)
                    elif self.flap and (line.startswith('E0 EXIT measured ') or
                                        line in ('E0 RELAY FAILED', 'E0 POWEROFF')):
                        self.flap.done.set()
                seen = len(lines)
                if 'E0 POWEROFF' in lines:
                    return self.wait_off(proc)
                if self.flap and self.flap.error:
                    raise RuntimeError(self.flap.error)
                # On the measured boot a wizard walk must not delay
                # processing the COM1 markers that start and stop the flap.
                now = time.monotonic()
                if now - last_look > 5:
                    look = None
                    if not booted and tag == 'prime' and not nt:
                        look = watcher.escape98
                    elif not booted and nt and now - started > 90:
                        def look():
                            self.note('before poller: ' + watcher.cancel_fnh(2))
                    elif booted or not nt:
                        look = watcher.look
                    if look is not None:
                        if not measured:
                            look()
                        elif look_job is None or look_job.done():
                            if look_job is not None:
                                look_job.result()
                            look_job = watcher_pool.submit(look)
                    last_look = now
                if 'E0 PREFLIGHT FAILED' in lines:
                    return False
                time.sleep(0.1 if self.flap and not self.first else 0.5)
            off = proc.poll() is not None
            if tag == 'bind':
                self.bind_restarted = off and watcher.restarted
            return off
        finally:
            if self.flap:
                self.flap.stop()
            try:
                if proc.poll() is None:
                    self.shot(tag + '-end')
            finally:
                try:
                    q.stop_qemu(proc, self.qmp)
                finally:
                    watcher_pool.shutdown()
                    if look_job is not None:
                        exc = look_job.exception()
                        if exc is not None:
                            self.measured_look_error = '%s watcher: %s: %s' % (
                                tag, type(exc).__name__, exc)

    def bind_controller(self):
        for tag in ('bind', 'bind-retry'):
            if self.boot(tag):
                lines = self.all_lines()
                if (exit_code(lines, 'bind') == 0 and 'E0 LOG-END bind-hub' in lines
                        and 'E0 POWEROFF' in q.serial_lines(os.path.join(self.dir, 'serial-' + tag + '.log'))):
                    return
            if tag != 'bind' or not self.bind_restarted:
                break
            self.boots.pop()
            self.note('checking the 98 SE root hub after the controller restart')
        raise RuntimeError('98 SE did not finish binding the xHCI root hub')

    def measure(self):
        for tag in ('measured', 'measured-retry'):
            off = self.boot(tag)
            lines = self.all_lines()
            if 'E0 RELAY FAILED' in lines:
                raise RuntimeError('the guest first-settle relay failed')
            if not off or 'E0 END' not in lines:
                if exit_code(lines, 'warm') == 1:
                    raise RuntimeError('Windows did not enumerate the keyboard HID node')
                if self.a.guest == '98se':
                    if not self.launched:
                        raise RuntimeError('98 SE stopped before the measured installer launched')
                    if self.run_at is None:
                        raise RuntimeError('98 SE stopped before the measured installer wrote its log')
                raise RuntimeError('measured boot stopped or timed out before evidence capture')
            if tag != 'measured' or not self.retry_pending():
                return
            folder = Path(self.dir) / 'first-measured'
            folder.mkdir()
            self.save(None, folder)
            self.retries['pending_retry'] = {'first_folder': folder.name,
                                             'first_exit': exit_code(lines, 'measured')}
            self.boots.pop()
            self.flap = self.run_at = self.first_at = self.first = None
            self.note('first settle hit the pending-install gate; retrying with a shifted flap')

    def retry_pending(self):
        return (self.a.guest == 'xp' and self.a.leg in 'ab' and self.first is None
                and exit_code(self.all_lines(), 'measured') == 4
                and ev.pending_first(self.logs().get('install-log', '')))

    def save(self, error, folder=None):
        logs = self.logs()
        if folder is None:
            folder = Path(self.dir)
        log_dir = folder / 'logs'
        log_dir.mkdir(exist_ok=True)
        for name, content in logs.items():
            (log_dir / (name.replace('#', '_') + '.txt')).write_text(content, encoding='latin-1')
        lines = self.all_lines()
        rec = {'guest': self.a.guest, 'leg': self.a.leg, 'base': self.a.base,
               'package': self.a.package, 'layout': self.layout, 'qemu': q.qemu_version(self.qemu),
               'setup_completed': self.setup_completed, 'prime_exit': exit_code(lines, 'prime'),
               'bind_exit': exit_code(lines, 'bind'),
               'exit': exit_code(lines, 'measured'),
               'first': self.first, 'run_at': self.run_at, 'first_at': self.first_at,
               'flaps': self.flap.events if self.flap else [], 'ended': 'E0 END' in lines,
               'flap_cycles': len(self.flap.events) // 2 if self.flap else 0,
               'flap_failures': self.flap.failures if self.flap else 0,
               'error': error or (self.flap.error if self.flap else None)}
        if getattr(self.a, 'prime_package', None):
            rec['prime_package'] = self.a.prime_package
            rec['floppy'] = self.a.floppy
        rec.update(self.retries)
        if self.measured_look_error:
            rec['measured_look_error'] = self.measured_look_error
        if self.a.guest == '98se':
            rec['launched'] = self.launched
        (folder / 'result.json').write_text(json.dumps(rec, indent=2) + '\n', encoding='ascii')


def journal_failures(leg, logs):
    prime = logs.get('prime-journal', '')
    installed = logs.get('install-journal', '')
    log = logs.get('install-log', '')
    selection = re.compile(r'(?im)^\s*Selection\s+REG_SZ\s+'
                           r'(2 C [0-9a-f]{8} [0-9a-f]{64} C:\\RDCUSB\\CLASS\\rdcuflpn\.inf)\s*$')
    prior = selection.search(prime)
    current = selection.search(installed)
    errors = []
    if not prior or 'WFJ InstallDir absent' not in prime or 'WFJ Intent absent' not in prime:
        errors.append('prime did not prove the earlier unanchored copy-only Selection')
    if leg == 'a':
        if (not prior or not current or prior[1] != current[1] or
                'WFJ InstallDir absent' not in installed or 'WFJ Intent absent' not in installed):
            errors.append('default stop did not preserve the prime journal')
    else:
        if 'rdcuflpn: journal begin: recovered InstallDir for Selection:' not in log:
            errors.append('measured install did not log journal recovery')
        if (not prior or not current or prior[1].split()[2] == current[1].split()[2] or
                prior[1].split()[3] != current[1].split()[3] or
                not re.search(r'(?im)^\s*InstallDir\s+REG_SZ\s+C:\\RDCUSB\s*$', installed) or
                'WFJ InstallDir present' not in installed or 'WFJ Intent absent' not in installed):
            errors.append('measured install did not prove a fresh commit of the same CLASS INF')
    return errors


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--guest', choices=('xp', '98se'), required=True)
    parser.add_argument('--leg', choices=('a', 'b', 'c', 'd'), required=True)
    parser.add_argument('--interval', type=float,
                        help='seconds between QMP transitions (default 2.0; leg d 0.15)')
    for name in ('base', 'package', 'work', 'e0cm', 'qemu'):
        parser.add_argument('--' + name, required=True)
    parser.add_argument('--prime-package', help='earlier XP installer proof package')
    parser.add_argument('--floppy', help='read-only FAT12 image containing WFJREAD.CMD')
    parser.add_argument('--port', type=int, required=True)
    parser.add_argument('--cdrom')
    parser.add_argument('--layout', choices=('qwerty', 'dvorak'))
    parser.add_argument('--timeout', type=int, help='seconds per install boot (XP 900, 98 SE 1500)')
    args = parser.parse_args()
    global INTERVAL
    INTERVAL = args.interval or (FAST_INTERVAL if args.leg == 'd' else INTERVAL)
    if args.guest == '98se' and not args.cdrom:
        parser.error('98 SE needs --cdrom for Windows and HID setup files')
    if bool(args.prime_package) != bool(args.floppy) or (args.floppy and args.guest != 'xp'):
        parser.error('--prime-package and --floppy must be supplied together for XP')
    if args.timeout is None:
        args.timeout = BOOT_TIMEOUT[args.guest]
    reading = Reading(args)
    reading.prepare()
    error = None
    try:
        reading.setup_boot()
        reading.setup_completed = True
        if not reading.boot('prime') or exit_code(reading.all_lines(), 'prime') not in ev.SUCCESS:
            raise RuntimeError('initial install did not finish successfully')
        if args.guest == '98se':
            reading.bind_controller()
        if args.prime_package:
            pkg = Path(reading.medium, 'PKG')
            shutil.rmtree(pkg)
            shutil.copytree(args.package, pkg)
        reading.measure()
    except Exception as exc:
        error = str(exc)
        reading.note('stopped: ' + error)
    reading.save(error)
    settle = ev.check(Path(reading.dir))
    if not args.floppy:
        return settle
    failures = journal_failures(args.leg, reading.logs())
    if args.leg in 'bcd' and exit_code(reading.all_lines(), 'measured') not in ev.SUCCESS:
        failures.append('measured install did not complete')
    Path(reading.dir, 'journal-check.json').write_text(
        json.dumps({'pass': not failures, 'failures': failures}, indent=2) + '\n',
        encoding='ascii')
    for failure in failures:
        print('journal: ' + failure)
    return settle or int(bool(failures))


if __name__ == '__main__':
    raise SystemExit(main())
