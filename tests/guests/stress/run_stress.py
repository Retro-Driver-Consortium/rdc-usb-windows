
"""Run one staged stress leg in the guest queue's port block."""
import argparse
from collections import deque
import json
import os
from pathlib import Path
import re
import shutil
import socket
import subprocess
import sys
import tempfile
import threading
import time

HERE = Path(__file__).resolve().parent
GUESTS = next((p for p in (HERE.parent / 'guests', HERE.parent)
               if (p / 'qemuguest.py').is_file()), HERE.parent)
sys.path.insert(0, str(GUESTS))

import cdm_watch
import crashdump
import dialogs
import guest_stage
from guarded import Watcher, Wizard98
from stress_stream import STALL_S, DebugTimeline, Dispatch, Reader, boot_records, liveness, timed_receipts
from judge import clean_uas_eject, install_ok, judge_leg, modal_detail, pending_tree, read_checks, removal_dirty, ring0_spin
import keyguard
import stall_console
import qemuguest as q
import run_e0 as e0
from setup_guest import SetupGuest
from staging import package, preflight, read_json
from titlerefs import REFS

INSTALL_CONTROLLER = 'qemu-xhci,id=xh,p2=4,p3=0'
CONTAINER = 'bc366062-e070-470a-8ca0-cc4f0cdfa33c'
STEP_LIMITS = {1: 2700, 2: 900, 3: 1500, 4: 600, 5: 1000, 6: 2200, 8: 1500, 9: 1500}
POWEROFF_LIMIT = 300
STALL_RECOVERY_S = 300
STOP_LOOK = 5
DUMP_LIMIT = 900
BLUE_LEFT = 3
# A stop page is confirmed by two consecutive matching captures, 1 s then 5 s
# apart, over at most 12 captures (about a minute).
STOP_TRIES = 12
STOP_GAP = 5
UNMATCHED_DIALOG_LIMIT = 20
KEYS_WAIT_INTERVAL = 60
SCREEN_WAKE_INTERVAL = 20


def devices(controller, behind_hub=True, ich9=False, bulk_only=False):
    xhci = controller == 'xhci'
    hub = ('usb3-hub,id=h3' if xhci else 'usb-hub,id=h2')
    keyboard = '3' if ich9 else ('5.1' if xhci else '1.1')
    specs = {
        'HUB': (f'{hub},bus=xh.0,port=1,tt=single,ports=4,container-id={CONTAINER}',),
        'KBD': (f'usb-kbd,id=kbd,bus=xh.0,port={keyboard},usb_version=1,display=e0vga',),
    }
    storage = {'S1': '1.1' if xhci else '1.2', 'S2': '5.2' if xhci else '1.3',
               'S3': '6' if xhci else '2'}
    if xhci:
        storage['LOADBOT'] = '5.2'
        path = '1.3' if behind_hub else '2'
        if bulk_only:
            specs['BOTSTALL'] = ('usb-bot,id=botstall,bus=xh.0,port=1.3,serial=SDBOTSTALL',
                                 'scsi-hd,id=botstalldisk,bus=botstall.0,drive=botstall')
        else:
            specs['UAS'] = (f'usb-uas,id=uas,bus=xh.0,port={path},serial=SDUAS',
                            'scsi-hd,id=uasdisk,bus=uas.0,drive=uas')
    else:
        specs['UAS'] = ('usb-uas,id=uas,bus=xh.0,port=3,serial=SDUAS',
                        'scsi-hd,id=uasdisk,bus=uas.0,drive=uas')
    for dev, port in storage.items():
        ident = dev.lower()
        specs[dev] = (f'usb-storage,id={ident},bus=xh.0,port={port},drive={ident},removable=on,serial=SD{dev}',)
    return specs


def usb_speed(line):
    text = ''.join(ch if 32 <= ord(ch) < 127 else ' ' for ch in str(line or ''))
    match = re.search(r'speed\s*:?\s*([0-9]+)(?:\.[0-9]+)?\s*mb', text, re.I)
    return int(match[1]) if match else None


def usb_device_line(text, ident):
    return next((line.strip() for line in text.splitlines()
                 if line.rstrip().endswith('ID: ' + ident)), '')


class ShutdownEvents:
    """Listen on the measured boot's separate QMP socket through guest exit."""
    def __init__(self, port):
        self.event = None
        self.sock = socket.create_connection(('127.0.0.1', port), timeout=5)
        self.stream = self.sock.makefile('rwb')
        try:
            self.stream.readline()
            self.stream.write(b'{"execute":"qmp_capabilities"}\r\n')
            self.stream.flush()
            q._answer(self.stream, 'qmp_capabilities', False)
            self.sock.settimeout(None)
        except BaseException:
            self.stream.close()
            self.sock.close()
            raise
        self.thread = threading.Thread(target=self.read, daemon=True)
        self.thread.start()

    def read(self):
        try:
            for line in self.stream:
                event = json.loads(line)
                if event.get('event') == 'SHUTDOWN':
                    self.event = event
        except (OSError, ValueError):
            pass

    def join(self):
        self.thread.join(timeout=5)

    def close(self):
        try:
            self.sock.shutdown(socket.SHUT_RDWR)
        except OSError:
            pass
        self.join()
        self.stream.close()
        self.sock.close()


class StressWizard(Wizard98):
    def look9x(self, screen):
        if not keyguard.text_mode(screen):
            bar = e0.screens.titlebar(screen)
            if bar and (dialogs.template_matches(screen, bar, 'safe-remove')
                        or dialogs.template_matches(screen, bar, 'restart-confirm')):
                return
        super().look9x(screen)


class Reading(SetupGuest, e0.Reading):
    def __init__(self, args, result):
        super().__init__(args)
        self.dir = str(args.work)
        self.shots = str(args.work / 'screens')
        self.medium = str(args.scratch / 'medium')
        self.root = args.work
        if args.settings.get('qemu_img'):
            self.qimg = args.settings['qemu_img']
        self.sticks = {}
        self.result = result
        self.spec = devices(args.sleg, not args.uas_root, getattr(args, 'ich9', False),
                            getattr(args, 'leg_row', {}).get('bulk_only', False))
        self.receipts = self.root / 'host-evidence.jsonl'
        self.tag = 'setup'
        self.load_origin = None
        self.load_boundary = None
        # Retention latches: a stop page, or a navy text page that cannot be read.
        self.bugcheck = None
        self.blue = None
        self.stop_index = 0

    def evidence(self, event, **fields):
        with self.receipts.open('a', encoding='ascii') as file:
            file.write(json.dumps(dict(event=event, boot=self.tag, **fields)) + '\n')

    def load_time(self, at=None):
        origin = getattr(self, 'load_origin', None)
        return {} if origin is None else {
            'elapsed_s': round((time.monotonic() if at is None else at) - origin, 3)
        }

    def load_tail(self, timeline):
        # The reader has drained and closed. Keep driver lines even if the
        # helper produced many more records in the same interval.
        end = self.load_time()['elapsed_s']
        pivot = end if self.load_boundary is None else self.load_boundary
        driver = deque(maxlen=256)
        helper = deque(maxlen=256)
        if timeline.timed.is_file():
            with timeline.timed.open(encoding='latin-1', newline='\n') as source:
                for line in source:
                    stamp, channel, _ = line.split('\t', 2)
                    stamp = float(stamp)
                    if channel == 'driver' and stamp >= pivot - 30:
                        driver.append(line.rstrip('\r\n') + '\n')
                    elif channel == 'helper' and pivot - 30 <= stamp <= pivot + 30:
                        helper.append(line.rstrip('\r\n') + '\n')
        name = f'debugcon-{self.tag}.tail.tsv'
        (self.root / name).write_text(''.join(driver or helper), encoding='latin-1')
        self.evidence('load-debug-tail', path=name, driver_lines=len(driver),
                      helper_lines=0 if driver else len(helper), **self.load_time())

    def prepare(self, candidate):
        Path(self.shots).mkdir()
        medium = Path(self.medium)
        medium.mkdir()
        guest_stage.stage_helper(medium, self.a.settings)
        self.result['steps']['staged_helper_sha256'] = guest_stage.HELPER_SHA256
        self.new_disk('disk.qcow2')
        for name in ('E0SETUP.BAT', 'E0SETUP.CMD', 'E0SETUP.REG', 'E0SETNT.REG', 'USBREAD.VBS'):
            shutil.copyfile(HERE / 'guest' / name, medium / name)
        for name in ('E0OFF.VBS', 'E0SEND.BAT'):
            shutil.copyfile(Path(e0.GUEST_DIR, name), medium / name)
        shutil.copytree(candidate, medium / 'PKG')
        family = '98-me' if self.a.old else 'nt-x86'
        switches = (r'/yes /nopause /notray /usb /to C:\USBTEST /log C:\E0\I.LOG '
                    + ('/noehci ' if self.a.sleg == 'xhci' or getattr(self.a, 'uas', False) else '')
                    + ('/uas' if getattr(self.a, 'uas', self.a.sleg == 'xhci') else '/nouas'))
        if getattr(self.a, 'capture_uas', False):
            guest_stage.batch_file(medium / 'HCDPERF.REG', [
                'REGEDIT4', '',
                r'[HKEY_LOCAL_MACHINE\System\CurrentControlSet\Services\RdcUsb]',
                '"RdcUsbUasPerf"=dword:00000001', '',
            ])
        guest_stage.batch_file(medium / 'USB.CFG', [self.a.guest, family, switches])
        if self.a.sleg == 'ehci' and not self.a.old and self.a.variant != 'inbox':
            shutil.copyfile(guest_stage.ehci_tool(self.a.settings), medium / 'RDCUDEV.EXE')

    def new_disk(self, name):
        self.disk = str(self.a.scratch / name)
        q.new_overlay(self.qimg, self.a.base, q.image_format(self.qimg, self.a.base), self.disk)

    def qemu_args(self, tag):
        args = super().qemu_args(tag)
        args[args.index('-name') + 1] = 'stress-' + self.a.leg
        if '-smp' not in args:
            args += ['-smp', '1']
        else:
            args[args.index('-smp') + 1] = '1'
        if self.a.old:
            args += ['-accel', 'tcg']
        else:
            idx = args.index('-accel')
            del args[idx:idx + 2]
        measured = tag.startswith('stress')
        ctl = 'usb-ehci,id=xh' if self.a.sleg == 'ehci' else 'qemu-xhci,id=xh,p2=4,p3=4'
        if measured and self.a.sleg == 'xhci':
            ctl += ',x-split-ports=on'
        if getattr(self.a, 'ich9', False):
            ctl = 'ich9-usb-ehci1,id=xh,addr=1d.7,multifunction=on'
            for i in range(3):
                args += ['-device', f'ich9-usb-uhci{i+1},masterbus=xh.0,firstport={2*i},addr=1d.{i},multifunction=on']
        args[args.index(INSTALL_CONTROLLER)] = ctl
        settings = self.a.settings
        bios = settings.get('qemu_bios')
        if not bios:
            bin_dir = Path(self.qemu).parent
            bios = next((str(p) for p in (bin_dir / 'pc-bios', bin_dir.parent / 'pc-bios')
                         if p.is_dir()), None)
        if bios:
            args[:0] = ['-L', bios]
        if self.a.cdrom:
            args += ['-drive', 'if=none,id=cd0,media=cdrom,readonly=on,file=' + self.a.cdrom,
                     '-device', 'ide-cd,drive=cd0,bus=ide.1,unit=0']
        if self.a.leg == 'xp-load':
            # Let XP enumerate COM2 during setup, before the measured boot.
            serial = 'file:' + str(self.root / f'xp-load-capture-{tag}.txt') if measured else 'null'
            args += ['-serial', serial]
            if measured:
                for event in ('usb_msd_cmd_*', 'usb_msd_send_status', 'usb_msd_reset',
                              'usb_msd_maxlun', 'usb_msd_fatal_error', 'usb_xhci_port_*', 'usb_hub_*',
                              'usb_xhci_run_noop'):
                    args += ['-trace', event]
                args += ['-D', str(self.root / f'xp-load-trace-{tag}.log')]
        stall = guest_stage.stall_device(getattr(self.a, 'leg_row', {}))
        if measured and (self.a.leg in ('98se-load', '98se-load-clean') or stall):
            trace = 'uas'
            events = ('usb_uas_reset', 'usb_uas_command', 'usb_uas_sense', 'usb_uas_scsi_complete')
            if stall == 'BOTSTALL':
                trace = 'bot'
                events = ('usb_msd_cmd_submit', 'usb_msd_cmd_complete', 'usb_msd_send_status',
                          'usb_msd_reset', 'usb_msd_cmd_cancel')
            for event in (*events, 'scsi_req_parsed_lba'):
                args += ['-trace', event]
            args += ['-D', str(self.root / f'{trace}-trace-{tag}.log')]
            if stall:
                args += ['-msg', 'timestamp=on']
        elif measured and self.a.leg in ('98se-ehci', '98se-xhci', 'xp-ehci', 'xp-xhci'):
            args += q.msd_trace_args(self.root, tag)
        if measured:
            args += ['-qmp', f'tcp:127.0.0.1:{self.qmp + 2},server=on,wait=off']
            for dev, image in self.sticks.items():
                node = {'driver': 'qcow2', 'node-name': dev.lower(),
                        'file': {'driver': 'file', 'filename': str(image)}}
                args += ['-blockdev', json.dumps(node, separators=(',', ':'))]
        return args

    def start(self, tag):
        self.tag = tag
        if tag.startswith('stress') and not q.port_free(self.qmp + 2):
            raise RuntimeError(f'Shutdown event port {self.qmp + 2} is in use')
        proc = super().start(tag)
        try:
            expected = self.a.accel
            actual = q.accelerator(self.qmp)
            if actual != expected:
                raise RuntimeError(f'Accelerator reported {actual or "unread"} instead of {expected}')
        except BaseException:
            try:
                self.last_look(None, str(self.root / 'g.ppm'), proc, tag)
            finally:
                q.stop_qemu(proc, self.qmp)
            raise
        return proc

    def watcher(self, tag, bind=False):
        if self.a.old:
            watcher = StressWizard(self.qmp, self.layout, self.shots, self.note,
                                   'bind' if bind else tag,
                                   [r'C:\USBTEST', r'D:\PKG\98-ME', *self.copy_dirs_9x()[1:]])
            watcher.controller_driver_dir = (r'D:\PKG\98-ME' if self.a.sleg == 'ehci' else r'C:\USBTEST')
        else:
            watcher = Watcher(self.qmp, self.layout, 'xp', self.shots, self.note, any_size_logo=True)
        watcher.prefix = tag + '-'
        watcher.evidence = self.evidence
        return watcher

    def setup(self):
        try:
            self.setup_boot(observe_stop=self.a.guest == 'xp')
        except RuntimeError as exc:
            if not self.a.old or str(exc) != 'the guest did not switch off after the set-up':
                raise
            for prefix in ('serial', 'accel', 'cmdline', 'debugcon', 'qemu'):
                for path in self.root.glob(prefix + '-setup.*'):
                    path.rename(path.with_stem(path.stem + '-first'))
            self.new_disk('disk-setup-retry.qcow2')
            self.note('Retrying 98 SE setup on a fresh overlay after shutdown timeout')
            self.setup_boot()

    def wait_desktop(self, proc, minimum, maximum):
        if self.a.guest != 'xp':
            return super().wait_desktop(proc, minimum, maximum)
        scratch = str(self.root / 'g.ppm')
        began = time.monotonic()
        while proc.poll() is None and time.monotonic() - began < maximum:
            if self.xp_stop(None, scratch, proc, phase='setup'):
                raise RuntimeError('XP stop page during setup')
            if time.monotonic() - began >= minimum and q.settled(self.qmp, scratch, 5):
                return True
            time.sleep(3)
        return proc.poll() is None

    def install(self):
        suffix = 'BAT' if self.a.old else 'CMD'
        guest_stage.batch_file(Path(self.medium, f'E0LEG.{suffix}'),
                               guest_stage.install_batch(self.a.old, self.a.sleg, self.a.leg_row))
        proc = self.start('install')
        watcher = self.watcher('install')
        serial = self.root / 'serial-install.log'
        scratch = str(self.root / 'g.ppm')
        next_look = next_stop_look = time.monotonic()
        deadline = next_look + 1500
        try:
            while time.monotonic() < deadline:
                lines = q.serial_lines(serial)
                self.cd_drive(lines, watcher)
                if 'E0 POWEROFF' in lines:
                    exits = [line for line in lines if line.startswith('E0 EXIT install ')]
                    if not install_ok(lines, self.a.guest, self.a.sleg, self.a.leg_row):
                        raise RuntimeError(f'Candidate installer receipt incomplete or unsuccessful: {exits}')
                    if self.shutdown(proc):
                        raise RuntimeError('XP stop page while the install boot shut down')
                    return
                if proc.poll() is not None:
                    break
                # Have Disk loads the candidate driver in this boot.
                if self.a.guest == 'xp' and time.monotonic() >= next_stop_look:
                    next_stop_look = time.monotonic() + STOP_LOOK
                    if self.xp_stop(None, scratch, proc, phase='install'):
                        raise RuntimeError('XP stop page during the install boot')
                if time.monotonic() >= next_look:
                    if self.a.old and 'E0 BOOT 9x' not in lines:
                        watcher.escape98()
                    else:
                        watcher.look()
                    next_look = time.monotonic() + 5
                time.sleep(0.5)
            raise RuntimeError('Guest did not finish the candidate install boot')
        except keyguard.StopSeen as seen:
            self.xp_stop(None, scratch, proc, first=seen.screen, phase='install')
            raise RuntimeError('XP stop page during the install boot') from None
        finally:
            try:
                self.last_look(None, scratch, proc, 'install')
            finally:
                q.stop_qemu(proc, self.qmp)
                if proc.poll() is not None:
                    e0.stalldump.clear_pending(self.dir, self.tag)

    def cd_drive(self, lines, watcher):
        if self.a.old:
            for line in lines:
                if re.fullmatch(r'E0 CD [A-Z]', line):
                    watcher.set_cd_drive(line[-1])

    def poweroff_regs(self, after, **kwargs):
        if self.tag.startswith('stress'):
            try:
                self.shot(f'poweroff-regs-{self.tag}-{after}', **kwargs)
            except (OSError, q.QmpError, ValueError) as exc:
                self.note(f'Poweroff screen could not be read: {exc}')
        super().poweroff_regs(after, **kwargs)

    def shutdown(self, proc, step=None, monitor=None):
        """Wait for the guest to switch off. True when an XP stop page came instead."""
        scratch = str(self.root / 'g.ppm')
        phase = self.tag + '-shutdown'
        limit = POWEROFF_LIMIT if monitor is None else (305 if self.a.old else 60)
        if self.a.guest == 'xp':
            # The stop look continues until QEMU has really exited.
            deadline = time.monotonic() + limit
            next_look = time.monotonic()
            while proc.poll() is None and time.monotonic() < deadline:
                if time.monotonic() >= next_look:
                    if self.xp_stop(step, scratch, proc, phase=phase, deadline=deadline):
                        return True
                    next_look = time.monotonic() + STOP_LOOK
                time.sleep(max(0, min(0.5, deadline - time.monotonic())))
            off = proc.poll() is not None
        else:
            off = super().wait_off(proc, seconds=limit)
        if off:
            exit_code = proc.poll()
            fields = {}
            if monitor is not None:
                monitor.join()
                fields['qmp_shutdown'] = monitor.event
            self.evidence('shutdown', mode='guest', exit=exit_code, **fields)
            if exit_code != 0:
                raise RuntimeError(f'QEMU exited {exit_code} during shutdown')
            if monitor is not None and (monitor.event or {}).get('data', {}).get('reason') != 'guest-shutdown':
                raise RuntimeError('QEMU exit lacks a guest-shutdown QMP event')
            return False
        name = 'poweroff-' + self.tag
        deadline = time.monotonic() + e0.stalldump.CAPTURE_SECONDS
        screen = self.shot(name, deadline=min(deadline, time.monotonic() + 5))
        if self.xp_stop(step, scratch, proc, first=screen, phase=phase, deadline=deadline):
            return True
        regs = self.samples(name, 8, deadline=deadline)
        if (not self.a.old or screen is None or not ring0_spin(regs, '98se')
                or any(int(ip, 16) >= 0xC0040000 for ip in re.findall(r'\bEIP=([0-9a-fA-F]+)', regs))):
            raise RuntimeError('Guest shutdown timed out without the known 98 SE VMM signature')
        self.evidence('shutdown', mode='FLAKE-0031', screenshot=f'screens/{name}.png',
                      registers=name + '.txt')
        self.result['flakes'].append(f'FLAKE-0031 {self.tag}: VMM spin after guest poweroff request')
        return False

    def samples(self, name, count, *, deadline=None):
        path = self.root / (name + '.txt')
        chunks = []
        for index in range(count):
            if index:
                delay = 0.5 if deadline is None else max(0, min(0.5, deadline - time.monotonic()))
                time.sleep(delay)
            try:
                options = {} if deadline is None else {
                    'transaction_timeout': e0.stalldump.remaining(deadline)}
                sample = q.hmp(self.qmp, 'info registers', timeout=8, **options)
            except (OSError, RuntimeError) as exc:
                chunks.append(f'--- sample {index}\nregister sample unavailable: {exc}')
                break
            chunks.append(f'--- sample {index}\n{sample}')
        text = '\n'.join(chunks)
        path.write_text(text, encoding='ascii', errors='backslashreplace')
        return text

    def hmp(self, command):
        answer = q.hmp(self.qmp, command, timeout=15)
        if answer.strip():
            raise RuntimeError(f'{command}: {answer.strip()}')

    def add(self, dev, *, serial_index=None):
        if dev in self.plugged:
            raise RuntimeError(f'duplicate plug request for {dev}')
        speed = 5000 if self.a.sleg == 'xhci' else 480
        for spec in self.spec[dev]:
            self.hmp('device_add ' + spec)
        ident = re.search(r'\bid=(\w+)', self.spec[dev][0])[1]
        scsi = dev in ('UAS', 'BOTSTALL')
        if scsi:
            self.hmp(f'qom-set /machine/peripheral/{ident} attached true')
        for _ in range(5):
            bus = q.hmp(self.qmp, 'info usb', timeout=8)
            line = usb_device_line(bus, ident)
            if line and (not scsi or usb_speed(line) == speed):
                break
            time.sleep(1)
        else:
            raise RuntimeError(f'{dev} did not attach at the expected USB speed: {line or "not listed"}')
        self.plugged.add(dev)
        stamp = (dict(serial_index=serial_index, **self.load_time())
                 if dev == guest_stage.stall_device(getattr(self.a, 'leg_row', {})) else {})
        self.evidence('plug', device=dev, line=line, **stamp)

    def stall(self, dev, on, *, serial_index=None):
        """Throttle the stalled disk's block backend, or release it."""
        if dev != guest_stage.stall_device(self.a.leg_row) or dev not in self.plugged:
            raise RuntimeError(f'stall request for {dev}, which is not plugged')
        # The BOT trace does not report USB addresses.
        if on and dev == 'BOTSTALL' and self.plugged - {dev, 'HUB', 'KBD'}:
            raise RuntimeError('RIG: BOT stall trace requires one attached USB disk')
        # Reads take 1500 bytes a second: a 64 KiB read outlasts the 20 s timeout of the storage side for
        # about 20 s more. QEMU cannot cancel a throttled request, so its main loop waits for the read it
        # cancelled; the host calls retry through that wait instead of failing on their socket timeout.
        disk = dev.lower() + 'disk'
        limits = dict(bps=0, bps_rd=1500 if on else 0, bps_wr=0, iops=0, iops_rd=0, iops_wr=0)
        try:
            q.patient(on)
            q.qmp(self.qmp, 'block_set_io_throttle', dict(id=disk, **limits), timeout=150.0, transaction_timeout=150.0)
            changed_at = time.time()
        finally:
            q.patient(False)
        block = q.qmp(self.qmp, 'query-block', transaction_timeout=30)
        (self.root / f'query-block-{"stall" if on else "unstall"}.json').write_text(
            json.dumps(block, indent=1), encoding='ascii')
        matches = [row['inserted'] for row in block if row.get('qdev', '').rsplit('/', 1)[-1] == disk
                   and isinstance(row.get('inserted'), dict)]
        if len(matches) != 1 or any(matches[0].get(key) != value for key, value in limits.items()):
            raise RuntimeError(f'RIG: query-block did not confirm the requested limit for {dev}')
        self.evidence('stall' if on else 'unstall', device=dev, serial_index=serial_index,
                      unix_s=time.time() if on else changed_at, **self.load_time())

    def remove(self, dev, serial_index):
        if dev not in self.plugged:
            return
        ident = re.search(r'\bid=(\w+)', self.spec[dev][0])[1]
        if stamp := self.load_time():
            self.evidence('unplug-start', device=dev, serial_index=serial_index, **stamp)
            if self.load_boundary is None:
                self.load_boundary = stamp['elapsed_s']
        self.hmp('device_del ' + ident)
        deadline = time.monotonic() + 20
        while usb_device_line(q.hmp(self.qmp, 'info usb', timeout=8), ident):
            if time.monotonic() > deadline:
                raise RuntimeError(f'QEMU did not remove {dev}')
            time.sleep(1)
        self.plugged.remove(dev)
        self.evidence('unplug', device=dev, serial_index=serial_index, **self.load_time())

    def load_timeout(self, step):
        if step in (8, 9) and getattr(self.a, 'leg_row', {}).get('load_minutes'):
            self.evidence('load-timeout', step=step)

    def capture(self, tag):
        origin = time.monotonic()
        load_capture = self.a.leg in ('98se-load', '98se-load-clean')
        self.load_origin = origin if load_capture or getattr(self.a, 'leg_row', {}).get('storage_stall') else None
        self.load_boundary = None
        timeline = DebugTimeline(self.root, tag, origin)
        archive = self.root / f'helper-{tag}.timed.tsv'
        reader = Reader(self.root / f'serial-{tag}.log', timeline.raw, archive, origin, timeline.write,
                        require_9x_boot=self.a.old)
        stream = Dispatch(reader)
        lines = []
        powered_off = threading.Event()
        state = dict(step=None, cycle=None, began=origin, keys=None, sent={}, ready=None,
                     xp_go=False, cdm=None, go=False, next_key=origin)
        if self.a.variant == 'clean-load':
            state['clean_eject'] = []
        next_look = next_stop_look = origin
        self.xp_quiet_at = origin

        def handle(at, line):
            if line.startswith('E0 '):
                index = len(lines)
                lines.append(line)
                if line == 'E0 POWEROFF':
                    powered_off.set()
                self.handle(line, state, watcher, serial_index=index, received_at=at)

        def active():
            # Asked for every record: a search of the whole log here falls
            # behind the guest once a load leg has written enough of it.
            return not powered_off.is_set()

        monitor = proc = None
        reader.start()
        try:
            if self.load_origin is not None:
                self.tag = tag
                self.evidence('load-clock', unix_s=time.time(), **self.load_time())
            proc = self.start(tag)
            watcher = self.watcher(tag, bind=True)
            monitor = ShutdownEvents(self.qmp + 2)
            while True:
                exited = proc.poll() is not None
                if exited:
                    reader.close()
                gap = stream.advance(handle, active=active)
                now = time.monotonic()
                if gap and (gap[1] is not None or not exited):
                    if not self.capture_stall(tag, state, stream, gap, proc, origin):
                        return False
                    state['began'] += time.monotonic() - now
                    stream.last_at = None  # The queued record closes the episode already recorded.
                    continue
                if powered_off.is_set():
                    if self.shutdown(proc, state['step'], monitor):
                        return False
                    if 'E0 SD ALLDONE' not in lines:
                        detail = next((line[6:] for line in lines if line.startswith('E0 SD RIG STORAGE ')),
                                      'Guest requested shutdown before stress completed')
                        raise RuntimeError(detail)
                    return False
                if exited:
                    raise RuntimeError('Guest exited before its stress shutdown request')
                if proc.poll() is not None:
                    continue  # Drain the closed logs before deciding the guest exited early.
                key_due = state['keys'] and now >= state['next_key']
                console_busy = state.get('stall_input', False)
                look_due = (not console_busy and not state['keys'] and not state['cdm'] and state['step'] not in (5,)
                            and now >= next_look)
                # Look for a stop page right before any key, so a stop page never receives one.
                if not self.a.old and (now >= next_stop_look or key_due or look_due):
                    next_stop_look = now + STOP_LOOK
                    if self.xp_stop(state['step'], watcher.scratch, proc):
                        return False
                if not state['go'] and now - state['began'] > 900:
                    raise RuntimeError('Guest did not reach the stress worker')
                if (self.a.old and not console_busy and state['step'] in (2, 3, 8, 9) and now >= next_look
                        and (not state['keys'] or key_due)
                        and self.disk_error(watcher, state['step'], state.get('forced_detached', False))):
                    return False
                step_end = state['began'] + step_limit(self.a, state['step']) if state['step'] else None
                recovery_end = state.get('stall_recovery_end')
                if recovery_end is not None and step_end is not None and recovery_end <= now and recovery_end < step_end:
                    self.evidence('stall-recovery-timeout', step=3, **self.load_time(now))
                    raise RuntimeError('Stall recovery timed out')
                if step_end is not None and now > step_end:
                    self.load_timeout(state['step'])
                    screenshot = self.shot('step-timeout')
                    if self.xp_stop(state['step'], watcher.scratch, proc, first=screenshot):
                        return False
                    if e0.screens.blue_message(screenshot):
                        classification, _ = self.diagnose_stall(state['step'], proc)
                        if classification in ('MODAL-ERROR', 'XP-STOP'):
                            return False
                    if state['step'] == 5 and screenshot is not None and self.tree_timeout(lines):
                        return False
                    if state['step'] == 3 and getattr(self.a, 'leg_row', {}).get('storage_stall'):
                        self.evidence('stall-step-timeout', step=3, **self.load_time(now))
                    raise RuntimeError(f'Stress step {state["step"]} timed out')
                if key_due:
                    self.press(state, watcher)
                    state['next_key'] = time.monotonic() + 4
                elif state['cdm'] and now >= next_look:
                    self.benchmark(state, watcher, now)
                    next_look = time.monotonic() + 4
                elif look_due:
                    acted = watcher.look()
                    next_look = time.monotonic() + 5
                    if acted:
                        self.xp_quiet_at = time.monotonic()
                    if watcher.restart_requested and state['ready'] is None and self.a.old:
                        if super().wait_off(proc, seconds=90) and proc.poll() == 0:
                            return True
                        raise RuntimeError('Controller wizard restart did not finish')
                    if (not self.a.old and state['ready'] and not state['xp_go']
                            and now - state['ready'] >= 150 and now - self.xp_quiet_at >= 60):
                        screen = q.grab(self.qmp, watcher.scratch)
                        if keyguard.xp_setup_window(screen) == 'XP desktop':
                            self.run_box(r'cmd /c echo go>C:\E0\TREEGO')
                            state['xp_go'] = True
                        else:
                            self.xp_quiet_at = now
                time.sleep(0.25)
        except keyguard.StopSeen as seen:
            # A key was withheld because the screen showed a stop page.
            self.xp_stop(state['step'], watcher.scratch, proc, first=seen.screen)
            return False
        finally:
            try:
                if proc is not None:
                    self.last_look(state['step'], str(self.root / 'g.ppm'), proc, self.tag)
            finally:
                try:
                    self.finish_dialog_step(state)
                finally:
                    try:
                        if monitor is not None:
                            monitor.close()
                    finally:
                        try:
                            if proc is not None:
                                q.stop_qemu(proc, self.qmp)
                                if proc.poll() is not None:
                                    e0.stalldump.clear_pending(self.dir, self.tag)
                        finally:
                            reader.close()
                    if load_capture:
                        self.load_tail(timeline)
                    if archive.exists():
                        summary = liveness(timed_receipts(archive))
                        self.result['steps']['liveness'] = summary
                        if summary['warnings'] or summary['stalled']:
                            self.note(f'Helper liveness: {summary}')
                        # Also surface a reader failure during the final drain.
                        reader.drain()

    def capture_stall(self, tag, state, stream, gap, proc, origin):
        if not self.a.old and proc.poll() is None:
            if self.xp_stop(state['step'], str(self.root / 'g.ppm'), proc, halt_on_blue=True):
                return False
        last_at, resumed_at = gap
        detected = last_at + STALL_S
        step, cycle = state['step'], state['cycle']
        ledger = self.result.get('stall_forensics', {}).get('episodes', [])
        files = [f'helper-{tag}.timed.tsv']
        classification = 'UNKNOWN'
        detail = 'helper traffic resumed before live forensics'
        diagnostic_error = None
        if resumed_at is None:
            resumed_at = stream.resume_at()
        if resumed_at is None:
            deadline = time.monotonic() + STALL_RECOVERY_S
            try:
                classification, detail = self.diagnose_stall(step, proc)
            except (OSError, q.QmpError, RuntimeError, ValueError) as exc:
                diagnostic_error = exc
                detail = f'stall diagnosis interrupted: {exc}'
            if classification == 'XP-STOP' or (diagnostic_error is not None and not self.a.old
                                                and (self.bugcheck or self.blue)):
                return False
            paths = [*(Path(self.shots) / f'freeze-{i}.png' for i in range(2)),
                     *(self.root / name for name in ('freeze-regs.txt', 'freeze-hmp.txt'))]
            if classification == 'MODAL-ERROR':
                paths.extend(self.root / f'freeze-{i}.ocr.txt' for i in range(2))
            resumed_at = stream.resume_at()
            if self.a.old and classification != 'MODAL-ERROR':
                while resumed_at is None and proc.poll() is None and time.monotonic() < deadline:
                    time.sleep(0.25)
                    resumed_at = stream.resume_at()
            for path in paths:
                if path.exists():
                    if resumed_at is not None and classification != 'MODAL-ERROR':
                        saved = path.with_stem(f'{path.stem}-{tag}-stall{len(ledger) + 1}')
                        path.rename(saved)
                        path = saved
                    files.append(path.relative_to(self.root).as_posix())
        recovered = resumed_at is not None and classification != 'MODAL-ERROR' and diagnostic_error is None
        episode = dict(step=step, cycle=cycle, classification=classification, detail=detail,
                       duration_s=round((resumed_at if resumed_at is not None else time.monotonic()) - last_at, 3),
                       detected_host_s=round(detected - origin, 3), recovered=recovered, forensics=files)
        ledger.append(dict(boot=tag, **episode))
        self.result['stall_forensics'] = {'episodes': ledger}
        outcome = 'STALL-RECOVERED' if recovered else 'STALL'
        self.note(f'{outcome} {len(ledger)}: boot={tag} step={step} cycle={cycle} '
                  f'classification={classification} duration_s={episode["duration_s"]} '
                  f'forensics={", ".join(files)}')
        if recovered:
            self.evidence('helper-stall-recovered', **episode)
            return True
        self.load_timeout(step)
        if diagnostic_error is not None:
            raise diagnostic_error
        if classification == 'FREEZE':
            self.evidence('freeze', registers='freeze-regs.txt', step=step)
        elif classification != 'MODAL-ERROR':
            raise RuntimeError('Guest helper silent for at least 30 s without ring-0 freeze proof')
        return False

    def diagnose_stall(self, step, proc):
        names = ['freeze-0', 'freeze-1']
        frames = []
        for index, name in enumerate(names):
            if index:
                time.sleep(5)
            try:
                frame = self.shot(name)
            except (OSError, q.QmpError, RuntimeError):
                frame = None
            if frame is not None and self.xp_stop(step, str(self.root / 'g.ppm'), proc, first=frame,
                                                  halt_on_blue=True):
                return 'XP-STOP', 'XP stop or navy page'
            frames.append(frame)
        regs = self.samples('freeze-regs', 8)
        hmp = {}
        for command in ('info status', 'info irq', 'info pic', 'info usb', 'info qtree'):
            try:
                hmp[command] = q.hmp(self.qmp, command, timeout=8)
            except (OSError, q.QmpError, RuntimeError) as exc:
                hmp[command] = str(exc)
        (self.root / 'freeze-hmp.txt').write_text(
            '\n'.join(f'--- {command}\n{answer}' for command, answer in hmp.items()), encoding='utf-8')
        if proc.poll() is None and self.xp_stop(step, str(self.root / 'g.ppm'), proc, halt_on_blue=True):
            return 'XP-STOP', 'XP stop or navy page'
        if all(e0.screens.blue_message(frame) for frame in frames):
            ocr = []
            for name in names:
                try:
                    body = cdm_watch.content(cdm_watch.ocr_png(Path(self.shots, name + '.png'))).strip()
                except (OSError, ValueError, RuntimeError, subprocess.SubprocessError):
                    body = 'ocr unavailable'
                body = body or 'ocr found no text'
                (self.root / (name + '.ocr.txt')).write_text(body + '\n', encoding='utf-8')
                ocr.append(body)
            detail = modal_detail(ocr)
            self.evidence('modal-error', step=step, screenshots=[f'screens/{name}.png' for name in names],
                          message=detail)
            return 'MODAL-ERROR', detail
        if (ring0_spin(regs, self.a.guest)
                and re.search(r'\bstatus:\s+running\b', hmp['info status'], re.I)):
            return 'FREEZE', 'eight HLT=0 samples in one ring-0 area'
        return 'UNKNOWN', 'no ring-0 freeze or text-mode modal proof'

    def stop_seen(self, screen):
        """The XP stop page's message, or None."""
        if self.a.guest != 'xp' or screen is None:
            return None
        try:
            return dialogs.xp_bugcheck(screen)
        except (ValueError, IndexError):
            return None

    def xp_stop(self, step, scratch, proc, first=None, phase=None, halt_on_blue=False,
                require_screen=False, *, deadline=None):
        """Keep an XP stop page, without a key, until its dump completes.

        The retention latch (self.bugcheck) is set from the first stop frame,
        before any evidence is written, so no later failure can lose the overlay.
        """
        if self.a.guest != 'xp':
            return False
        options = {} if deadline is None else {'deadline': deadline}
        if first is None:
            try:
                first = q.grab(self.qmp, scratch, **options)
            except (OSError, q.QmpError, ValueError):
                if require_screen:
                    raise
                return False
        cause = self.stop_seen(first)
        if not cause:
            if not self.blue_page(first, step, phase):
                return False
            if not self.a.crash_dump or 'dump_screen' in self.blue:
                return halt_on_blue
            # A navy page in no known layout is still a stop: let its dump finish too.
            self.blue['dump_screen'] = self.await_dump(scratch, proc, blue=True, step=step)
            return self.blue['dump_screen']['ended'] != 'left'
        record = dict(boot=self.tag, phase=phase or self.tag, step=step, message=cause,
                      confirmed=False, captures=[], screenshots=[], errors=[])
        self.bugcheck = record
        captures, idents = record['captures'], []

        def keep(screen):
            index = self.stop_index
            self.stop_index = index + 1
            name = f'screens/xp-stop-{index}.png'
            try:
                q.write_png(self.root / name, screen)
            except OSError as exc:
                record['errors'].append(f'{name}: {type(exc).__name__}: {exc}')
                name = None
            captures.append(name)
            try:
                idents.append(dialogs.xp_stop_identity(screen) if name else None)
            except (ValueError, IndexError):
                idents.append(None)

        keep(first)
        read, pair = first, None
        # The first grab can land while the STOP line is still being drawn.
        while len(captures) < STOP_TRIES and proc.poll() is None:
            delay = 1 if len(captures) == 1 else STOP_GAP
            if deadline is not None and time.monotonic() + delay >= deadline:
                break
            time.sleep(delay)
            if deadline is not None and time.monotonic() >= deadline:
                break
            try:
                screen = q.grab(self.qmp, scratch, **options)
            except (OSError, q.QmpError, ValueError) as exc:
                # A failed read uses up its capture slot, so a pair stays consecutive.
                record['errors'].append(f'grab: {type(exc).__name__}: {exc}')
                captures.append(None)
                idents.append(None)
                continue
            keep(screen)
            if self.stop_seen(screen):
                read = screen
            if idents[-1] and idents[-1] == idents[-2]:
                pair = len(captures) - 2
                break
        if pair is not None:
            record['screenshots'] = captures[pair:pair + 2]
            record['confirmed'] = True
        else:
            record['screenshots'] = [name for name in captures if name]
        record['message'] = self.stop_seen(read) or cause
        try:
            record['stop'] = dialogs.xp_stop_parameters(read, lambda crop: cdm_watch.ocr(q, crop, scratch))
        except (OSError, ValueError, RuntimeError, subprocess.TimeoutExpired) as exc:
            record['stop'] = dict(error=f'{type(exc).__name__}: {exc}')
        try:
            self.evidence('xp-stop', phase=record['phase'], step=step, screenshots=record['screenshots'],
                          captures=captures, confirmed=record['confirmed'], message=record['message'],
                          stop=record['stop'], errors=record['errors'])
        except OSError as exc:
            record['errors'].append(f'host-evidence: {type(exc).__name__}: {exc}')
        if self.a.crash_dump:
            record['dump_screen'] = self.await_dump(scratch, proc, step=step)
        return True

    def await_dump(self, scratch, proc, blue=False, step=None):
        """Wait for "dump complete" on the stop page, QEMU's exit or DUMP_LIMIT.

        A read error or a frame without the stop page is counted, never final.
        The dump progress may change between captures. On an unread navy page
        (blue) BLUE_LEFT successive readable frames without it end the wait as
        'left': the guest went on, so it was no stop.
        """
        began = time.monotonic()
        complete, misses, errors, ended, last, away = False, 0, [], 'deadline', None, 0
        page = dialogs.xp_blue_screen if blue else self.stop_seen
        while True:
            if proc.poll() is not None:
                ended = 'exit'
                break
            if time.monotonic() - began >= DUMP_LIMIT:
                break
            try:
                screen = q.grab(self.qmp, scratch)
            except (OSError, q.QmpError, ValueError) as exc:
                errors.append(f'{type(exc).__name__}: {exc}')
            else:
                if blue and self.stop_seen(screen):
                    self.xp_stop(self.blue['step'], scratch, proc, first=screen, phase=self.blue['phase'])
                    ended = 'stop'
                    break
                if dialogs.xp_dump_complete(screen):
                    complete, ended, last = True, 'complete', screen
                    break
                try:
                    shown = page(screen)
                except (ValueError, IndexError):
                    shown = False
                if shown:
                    last, away = screen, 0
                else:
                    misses += 1
                    away += 1
                    if blue and away >= BLUE_LEFT:
                        ended = 'left'
                        break
            time.sleep(STOP_LOOK)
        record = dict(complete=complete, seconds=round(time.monotonic() - began), ended=ended,
                      misses=misses, read_errors=len(errors), errors=errors[-3:], screenshot=None,
                      page='blue' if blue else 'stop')
        if last is not None:
            # The last stop page seen, with the dump progress it showed.
            name = 'screens/xp-blue-dump.png' if blue else 'screens/xp-stop-dump.png'
            try:
                q.write_png(self.root / name, last)
                record['screenshot'] = name
            except OSError as exc:
                record['errors'].append(f'{name}: {type(exc).__name__}: {exc}')
        try:
            self.evidence('xp-stop-dump', step=step, **record)
        except OSError as exc:
            record['errors'].append(f'host-evidence: {type(exc).__name__}: {exc}')
        return record

    def blue_seen(self, screen):
        """True for a navy XP text page, read or not."""
        if self.a.guest != 'xp' or screen is None:
            return False
        try:
            return dialogs.xp_blue_screen(screen)
        except (ValueError, IndexError):
            return False

    def blue_page(self, screen, step, phase):
        """Keep a navy text page that is no known stop layout; true when it is one. It is no verdict."""
        if not self.blue_seen(screen):
            return False
        if self.blue and self.blue['boot'] == self.tag:
            return True
        self.blue = dict(boot=self.tag, phase=phase or self.tag, step=step, screenshot=None)
        name = f'screens/xp-blue-unread-{self.tag}.png'
        try:
            q.write_png(self.root / name, screen)
            self.blue['screenshot'] = name
            self.evidence('xp-blue-unread', phase=self.blue['phase'], step=step, screenshot=name)
        except OSError as exc:
            self.blue['error'] = f'{type(exc).__name__}: {exc}'
        return True

    def last_look(self, step, scratch, proc, phase):
        """Before teardown, one more look for a stop page while QEMU still runs."""
        if self.a.guest != 'xp' or self.bugcheck or proc.poll() is not None:
            return
        try:
            self.xp_stop(step, scratch, proc, phase=phase + '-teardown', require_screen=True)
        except Exception as exc:
            if proc.poll() is None:
                error = f'{phase}: last stop look failed: {exc}'
                try:
                    self.evidence('stop-observer-error', error=error)
                except OSError as receipt_error:
                    raise RuntimeError(f'{error}; could not retain observer error: {receipt_error}') from receipt_error

    def tree_timeout(self, lines):
        """A live guest with an unfinished Tree child can fail the Tree step."""
        mode = pending_tree(lines)
        if mode is None:
            return False
        self.evidence('tree-timeout', mode=mode, screenshot='screens/step-timeout.png')
        return True

    def disk_error(self, watcher, step, forced_detached=False):
        screen = q.grab(self.qmp, watcher.scratch)
        stamp = self.load_time()
        if not dialogs.disk_write_error(screen):
            return False
        if stamp and self.load_boundary is None:
            self.load_boundary = stamp['elapsed_s']
        name = f'disk-write-error-{step}-{time.monotonic_ns()}.png' if forced_detached else f'disk-write-error-{step}.png'
        q.write_png(Path(self.shots, name), screen)
        try:
            drive = dialogs.disk_write_letter(screen, lambda crop: cdm_watch.ocr(q, crop, watcher.scratch))
        except (OSError, ValueError, RuntimeError, subprocess.TimeoutExpired):
            drive = None
        fields = dict(step=step, screenshot='screens/' + name, drive=drive, **stamp)
        self.evidence('disk-error', **fields)
        if not forced_detached:
            return True
        # The archived 98 SE text-mode screen says "Press any key to continue"
        # and has no buttons. Use Escape as the matrix rig does.
        key = 'esc'
        keyguard.arm_verified(self.qmp, 'Disk Write Error after forced UAS detach', key,
                              watcher.scratch, dialogs.disk_write_error)
        try:
            q.send_chord(self.qmp, key)
        except keyguard.Unconfirmed:
            return False
        self.evidence('disk-error-dismissed', **fields)
        return False

    def handle(self, line, state, watcher, serial_index=None, received_at=None):
        if line.startswith('E0 TREE DIALOG RIG '):
            step = {'eject': 4, 'restart': 6}.get(line.split()[4], state['step'])
            self.evidence('tree-dialog-rig', step=step, line=line)
        self.cd_drive([line], watcher)
        if not line.startswith('E0 SD '):
            return
        words = line[6:].split()
        if not words:
            return
        clean_eject = state.get('clean_eject')
        if clean_eject is not None and state.get('step') == 8:
            clean_eject.append(line)
        if words == ['SETTLE']:
            watcher.restart_key = 'alt-n'
            watcher.walk = None
            self.add('HUB')
            self.add('KBD')
            commands = ['info usb', 'info qtree']
            if getattr(self.a, 'ich9', False):
                commands.append('info pci')
            for command in commands:
                raw = q.hmp(self.qmp, command, timeout=8)
                (self.root / (command.replace(' ', '-') + '.txt')).write_text(raw, encoding='utf-8')
            state['ready'] = time.monotonic()
        elif words[0] == 'START':
            state['go'] = True
        elif words[0] == 'STEP':
            number = int(words[1])
            if words[2] == 'BEGIN':
                state['step'] = number
                state['cycle'] = None
                state['began'] = time.monotonic() if received_at is None else received_at
                state['dialog_frames'] = {}
                state['unmatched_dialogs'] = 0
                state['skipped_dialogs'] = 0
            else:
                self.finish_dialog_step(state)
                state['step'] = state['keys'] = state['cycle'] = None
                state.pop('stall_input', None)
                state.pop('stall_recovery_end', None)
        elif words[0] == 'CYCLE':
            state['cycle'] = int(words[1])
        elif words[:2] == ['UASLOAD', 'BEGIN']:
            state['cycle'] = {'buf': 1, 'nb': 2}.get(words[2])
        elif words[:2] == ['UASLOAD', 'END']:
            state['cycle'] = None
        elif words == ['PULL', 'BEGIN', 'UAS'] and (
                (self.a.leg == '98se-load' and state['step'] == 8)
                or (self.a.leg_row.get('uas_surprise') and state['step'] == 3)):
            state['forcing_pull'] = True
        elif words == ['ASK', 'STALL', 'CONSOLE'] and self.a.leg_row.get('storage_stall'):
            console = stall_console.Console(self.qmp, watcher.scratch, self.root / 'screens', self.evidence)
            state['stall_console'] = console
            state['stall_input'] = True
            state['stall_proof_sent'] = console.prove(serial_index)
        elif words == ['STALL', 'CONSOLE', 'KEY', 'x'] and state.get('stall_input'):
            state['stall_proof'] = state['stall_proof_sent']
        elif words == ['STALL', 'RECOVERY', 'BEGIN'] and state.get('stall_released'):
            began = time.monotonic() if received_at is None else received_at
            state['stall_recovery_end'] = began + guest_stage.STALL_COMPARE_LIMIT
        elif words == ['STALL', 'RECOVERY', 'END']:
            state.pop('stall_recovery_end', None)
        elif words[:2] in (['RIG', 'STALL'], ['STALL', 'OUTCOME']):
            state['stall_input'] = False
        elif words in (['ASK', 'STALL', 'LOOK'], ['ASK', 'STALL', 'CHECK']) and state.get('stall_input'):
            released = words[2] == 'CHECK' and state.get('stall_released', False)
            state['stall_console'].look(serial_index, released=released)
        elif words == ['ASK', 'STALL', 'RELEASE'] and state.get('stall_input') and state.get('stall_released'):
            state['stall_console'].batch_key(serial_index, release=True)
        elif (len(words) == 3 and words[:2] in (['ASK', 'STALL'], ['ASK', 'UNSTALL'])
              and words[2] == guest_stage.stall_device(self.a.leg_row)):
            if not state.get('stall_proof'):
                raise RuntimeError('RIG: stall console input proof failed')
            on = words[1] == 'STALL'
            self.stall(words[2], on, serial_index=serial_index)
            state['stall_released'] = not on
            if on:
                state['stall_console'].batch_key(serial_index)
        elif words[:2] == ['ASK', 'PLUG']:
            if words[2] == 'UAS' and state.pop('forced_detached', False):
                self.evidence('forced-replug', serial_index=serial_index, **self.load_time())
            if self.a.old and state['step'] in (2, 3, 8, 9):
                self.evidence('storage-ask', step=state['step'], serial_index=serial_index,
                              frame_index=watcher.n)
            if words[2] == guest_stage.stall_device(self.a.leg_row):
                self.add(words[2], serial_index=serial_index)
            else:
                self.add(words[2])
        elif words[:2] == ['ASK', 'ENSURE']:
            if words[2] not in self.plugged:
                self.add(words[2])
        elif words[:2] == ['ASK', 'UNPLUG']:
            remove = (sorted(self.plugged - {'HUB', 'KBD'}) if words[2] == 'ALL' else [words[2]])
            if clean_eject is not None and 'UAS' in remove:
                if (state['step'] != 8 or not clean_uas_eject(clean_eject)
                        or state['sent'].get('safe-remove') != 'answered'):
                    raise RuntimeError('UAS detach withheld without verified Safely Remove')
            for dev in remove:
                forced = dev == 'UAS' and state.pop('forcing_pull', False)
                if forced and dev not in self.plugged:
                    raise RuntimeError('UAS absent at the forced detach request')
                self.remove(dev, serial_index)
                if forced:
                    state['forced_detached'] = True
        elif words[:2] == ['ASK', 'KEYS']:
            state['keys'] = words[2]
            state['sent'] = {}
            state['next_key'] = 0
        elif words[:2] == ['KEYS', 'DONE']:
            state['keys'] = None
            if words[2] == '6' and self.a.old and self.a.sleg == 'xhci':
                watcher.walk = 'controller'
        elif words[:2] == ['CDM', 'LAUNCH']:
            state['cdm'] = cdm_watch.CDM(q, self.qmp, watcher, time.monotonic())
            state['cdm'].begin(words[2], time.monotonic())
        elif words[:2] == ['CDM', 'EXIT'] and state['cdm']:
            self.evidence('benchmark', step=state['step'], report=state['cdm'].report())
            state['cdm'] = None

    def benchmark(self, state, watcher, now):
        screen = q.grab(self.qmp, watcher.scratch)
        watcher.check_fatal_exception(screen)
        benchmark = state['cdm']
        benchmark.poll(screen, now, e0.screens)
        if benchmark.failed:
            self.evidence('benchmark', step=state['step'], report=benchmark.report())
            raise RuntimeError('CrystalDiskMark or Windows reported a disk error')

    def finish_dialog_step(self, state):
        count = state.pop('skipped_dialogs', 0)
        if count:
            self.evidence('dialog-unmatched-skipped', step=state['step'], count=count)

    def keep_keys_wait(self, state, screen, *, text_mode):
        now = time.monotonic()
        next_at, count = state.get('keys_wait', (now, 0))
        if now < next_at:
            return
        step, command = state['step'], state['keys']
        shot = f'keys-wait-{step}-{self.tag}-{count + 1}.png'
        q.write_png(Path(self.shots, shot), screen)
        self.evidence('keys-no-dialog', step=step, command=command, w=screen.w, h=screen.h,
                      text_mode=text_mode, screenshot='screens/' + shot)
        state['keys_wait'] = now + KEYS_WAIT_INTERVAL, count + 1

    def grab_key_screen(self, state, watcher):
        screen = q.grab(self.qmp, watcher.scratch)
        if screen is not None and keyguard.text_mode(screen) and not any(screen.rgb):
            now = time.monotonic()
            next_at, count = getattr(self, 'screen_wake', (now, 0))
            if now >= next_at:
                # A pointer move can wake the display without activating a dialog.
                q.hmp(self.qmp, 'mouse_move 5 5')
                self.screen_wake = now + SCREEN_WAKE_INTERVAL, count + 1
                self.evidence('screen-wake', step=state['step'], command=state['keys'],
                              w=screen.w, h=screen.h, count=count + 1)
                time.sleep(3)
                screen = q.grab(self.qmp, watcher.scratch)
        if self.stop_seen(screen) or self.blue_seen(screen):
            raise keyguard.StopSeen('XP stop page before a dialog key; no key sent', screen)
        return screen

    def read_dialog(self, state, watcher, screen):
        if screen is None:
            return None, None
        if keyguard.text_mode(screen):
            self.keep_keys_wait(state, screen, text_mode=True)
            return None, None
        step = state['keys']
        match = dialogs.identify(q, screen, watcher.scratch, self.a.guest, step)
        frames = state['dialog_frames']
        name, message = match or ('unmatched', '')
        frame = (step, name, screen.digest())
        if frame not in frames:
            if not match and state.get('unmatched_dialogs', 0) >= UNMATCHED_DIALOG_LIMIT:
                state['skipped_dialogs'] = state.get('skipped_dialogs', 0) + 1
                return None, None
            shot = f'{self.tag}-step-{step}-match-{len(frames)}-{name}.png'
            q.write_png(Path(self.shots, shot), screen)
            frames[frame] = 'screens/' + shot
            if not match:
                state['unmatched_dialogs'] = state.get('unmatched_dialogs', 0) + 1
            self.evidence('dialog-match' if match else 'dialog-unmatched', step=int(step.split('-')[0]), command=step,
                          name=name, screenshot=frames[frame], message=message)
        return match, frames[frame]

    def press(self, state, watcher):
        step = state['keys']
        sent = state['sent']
        if state['step'] != int(step.split('-')[0]):
            return
        if step == '6' and self.a.sleg == 'ehci':
            # The intended refusal is redirected. Never approve an EHCI restart.
            return
        screen = self.grab_key_screen(state, watcher)
        match, screenshot = self.read_dialog(state, watcher, screen)
        if not match:
            if screen is not None and not keyguard.text_mode(screen):
                self.keep_keys_wait(state, screen, text_mode=False)
            return
        name, message = match
        if name in ('safe-remove-done', 'safe-remove-changed') and sent.get('safe-remove') != 'answered':
            return
        if name in sent:
            if name != 'restart-confirm' or sent[name] != 'shift-tab only' or self.a.guest != '98se':
                return
            y, left, _ = e0.screens.titlebar(screen)
            if (y + 309 >= screen.h or left + 358 >= screen.w
                    or screen.px(left + 356, y + 309) != (0, 0, 0)
                    or not e0.screens.face_colour(screen.px(left + 357, y + 309))
                    or screen.px(left + 358, y + 309) != (0, 0, 0)):
                return
        keys = ('shift-tab', 'ret') if name == 'restart-confirm' else ('ret',)
        for index, key in enumerate(keys):
            if index:
                time.sleep(0.25)
                screen = self.grab_key_screen(state, watcher)
                current, screenshot = self.read_dialog(state, watcher, screen)
                if current != match:
                    # Never toggle the default back on a later look.
                    sent[name] = 'stopped' if name in sent else 'shift-tab only'
                    return
            exact = name == 'restart-confirm' and self.a.guest == 'xp'
            keyguard.arm_verified(
                self.qmp, name, key, watcher.scratch,
                lambda live: dialogs.identify(q, live, watcher.scratch, self.a.guest, step) == match
                and (not exact or live.digest() == screen.digest()))
            try:
                q.send_chord(self.qmp, key)
            except keyguard.StopSeen:
                raise
            except keyguard.Unconfirmed:
                if not exact:
                    raise
                if index:
                    sent[name] = 'stopped'
                return
            self.evidence('dialog', step=int(step.split('-')[0]), command=step, name=name, key=key,
                          screenshot=screenshot, message=message)
        sent[name] = 'answered'


def step_limit(args, step):
    if step == 3 and getattr(args, 'leg_row', {}).get('storage_stall'):
        # The overall step includes mounting, the stall, and comparison or probes.
        return 1900
    if step in (8, 9) and getattr(args, 'load', False):
        # Leave room for TCG, CDM, the last pass and storage recovery.
        return STEP_LIMITS[step] + args.leg_row['load_minutes'] * 60 * (3 if args.old else 2)
    return STEP_LIMITS[step]


def options():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('leg')
    parser.add_argument('--stage', type=Path, required=True)
    parser.add_argument('--machine', required=True)
    parser.add_argument('--port', type=int, required=True)
    parser.add_argument('--work', type=Path, required=True)
    parser.add_argument('--sys', type=Path)
    parser.add_argument('--ehci-sys', type=Path)
    ports = parser.add_mutually_exclusive_group()
    ports.add_argument('--uas-root', action='store_true', help='shakedown on root port 2')
    ports.add_argument('--uas-hub', dest='uas_root', action='store_false', help='use the SuperSpeed hub port (default)')
    parser.add_argument('--dry-run', action='store_true')
    return parser.parse_args()


def configure(args, leg):
    site = read_json(args.stage / 'site.json')
    args.settings = site['machines'][args.machine] if 'machines' in site else site
    args.ich9 = os.environ.get('RDCU_STRESS_ICH9') == '1'
    if args.ich9 and args.leg != '98se-ehci':
        raise ValueError('RDCU_STRESS_ICH9 requires 98se-ehci')
    args.guest = leg['os']
    args.old = args.guest in ('98se', 'me')
    args.sleg = leg['controller']
    args.leg_row = leg
    args.variant = leg.get('variant')
    args.uas = not leg.get('bulk_only') and (args.sleg == 'xhci' or leg.get('uas_surprise', False))
    args.capture_uas = args.uas and args.settings.get('capture_uas', False)
    if args.capture_uas:
        leg['required_checks'] = [*leg['required_checks'], 'uas-pump-counters']
    args.load = args.leg.endswith('-load') or args.variant == 'clean-load'
    if args.load:
        minutes = leg.get('load_minutes')
        factor = 3 if args.old else 2
        if type(minutes) is not int or minutes < 30 or leg['max_minutes'] < 110 + 2 * minutes * factor:
            raise ValueError('load_minutes must be an integer >= 30 with room in max_minutes')
    args.crash_dump = leg.get('crash_dump')
    args.layout = None
    overridden = args.leg in args.settings.get('placement_overrides', [])
    placement = args.settings.get('placement', leg['machine']) if overridden else leg['machine']
    if placement != args.machine or not 5900 <= args.port <= 65516:
        raise ValueError('Leg has the wrong queue machine or port block')
    args.accel = q.placement_accel(placement, args.guest, args.leg, args.settings)
    qemu = Path(args.settings['qemu_qhub2'])
    args.qemu = str(qemu / 'qemu-system-x86_64.exe' if qemu.is_dir() else qemu)
    args.base = str(Path(args.settings['bases'], leg['bases'][0]))
    iso = args.settings.get('isos', {}).get(args.guest, leg['bases'][-1])
    args.cdrom = str(Path(args.settings['bases'], iso)) if args.old else None
    args.keep_root = args.seven_zip = args.kd = None
    if not args.old and args.settings.get('run_root'):
        # Any XP stop keeps the overlay, so XP runs live with the run images.
        args.keep_root = Path(args.settings['run_root']) / 'stress-keep'
    if args.crash_dump:
        if args.old or not args.keep_root:
            raise ValueError('a crash dump leg needs an XP guest and site.json run_root')
        args.seven_zip = crashdump.seven_zip(args.settings)
        if not args.seven_zip and not args.dry_run:
            raise ValueError('a crash dump leg needs 7-Zip (site.json tools.7z or 7z on PATH)')
        args.kd = crashdump.debugger(args.settings)
    if not args.dry_run:
        cdm_watch.run_ocr('-Probe')


def verify_base_hashes(args, legs, probes):
    pins = args.settings.get('base_sha256', {})
    if not pins:
        return
    # The same site file serves both gates. The native upgrade manifest
    # supplies the other stock image names, including in a staged stress run.
    upgrade_legs = read_json(GUESTS / 'upgrade' / 'suite.json')['legs']
    configured = {Path(name).name.casefold() for leg in [*legs, *upgrade_legs] for name in leg['bases']}
    configured.update(Path(name).name.casefold() for name in args.settings.get('isos', {}).values())
    measured = {Path(args.base).name.casefold(): probes['base_sha256']}
    if args.cdrom:
        measured[Path(args.cdrom).name.casefold()] = probes['cdrom_sha256']
    for name, digest in pins.items():
        key = name.casefold()
        if key not in configured:
            raise ValueError(f'Unknown stock base or ISO hash pin: {name}')
        if key in measured and digest.lower() != measured[key]:
            raise ValueError(f'Stock base or ISO failed its site hash check: {name}')


def xp_load_capture(work, boot, payload):
    capture = f'xp-load-capture-{boot}.txt'
    trace = f'xp-load-trace-{boot}.log'
    debugcon = f'debugcon-{boot}.log'
    serial = q.serial_lines(work / f'serial-{boot}.log', 'E0 SD XPLOAD ')
    receipts = []
    try:
        with (work / capture).open('rb') as stream:
            if stream.read(2) == b'\r\n':
                header = re.fullmatch(rb'--- capture receipts size=([0-9]+) ---\r\n', stream.readline(128))
                if header:
                    raw = stream.read(min(int(header[1]), 64 * 1024))
                    receipts = [line for line in raw.decode('ascii', errors='replace').split('\r\n')[:-1]
                                if line.startswith('XPLOAD ')]
    except OSError:
        pass
    files = {}
    for name in (capture, trace, debugcon):
        try:
            path = work / name
            info = {'bytes': path.stat().st_size}
            if name != debugcon:
                info['sha256'] = q.sha256_file(path)
            files[name] = info
        except OSError:
            pass
    end = b'\r\n--- XPLOAD EXPORT END ---\r\n'
    complete = False
    if files.get(capture, {}).get('bytes', 0) >= len(end):
        try:
            with (work / capture).open('rb') as stream:
                stream.seek(-len(end), os.SEEK_END)
                complete = stream.read() == end
        except OSError:
            pass
    hashes = {match[1].lower(): match[2].lower() for line in [*serial, *receipts]
              if (match := re.fullmatch(r'(?:E0 SD )?XPLOAD driver_hash (\w+\.sys) sha256=([0-9a-f]{64})',
                                        line, re.I))}
    comparisons = {}
    for path, expected in payload.items():
        if path.lower().endswith('.sys'):
            driver = Path(path).name.lower()
            actual = hashes.get(driver)
            comparisons[driver] = None if actual is None else actual == expected
    return dict(files=files, serial=serial, receipts=receipts, export_complete=complete,
                system_driver_sha256=hashes, matches_candidate=comparisons)


def recovered_steps(episodes, boot, guest_results):
    """Keep the workload result alongside the recovered-stall step verdict."""
    steps = {}
    for episode in episodes:
        step = episode['step']
        if episode['boot'] != boot or step is None or not episode['recovered']:
            continue
        row = steps.setdefault(str(step), dict(status='STALL-RECOVERED', episodes=[], workload=[]))
        row['episodes'].append(episode)
        row['workload'] = [line for line in guest_results if line.startswith(f'E0 SD RESULT {step} ')]
    return steps


def release(reading, args, work, result, tmp):
    """Keep the run folder of any guest that showed a stop or unread blue page, and the disk of every other."""
    # What Windows wrote (setupapi.log, for one) is on the disk alone, and a failed row may ask for it later.
    disks = sorted(str(path) for path in Path(tmp).glob('disk*.qcow2'))
    if disks:
        result['steps']['kept_disks'] = disks
    if reading is not None and (reading.bugcheck or reading.blue):
        retain(reading, args, work, result)
        return
    left = []
    for entry in Path(tmp).iterdir():
        if str(entry) in disks:
            continue
        # This runs while a failure may be on its way out: a file still in use must not take its place.
        try:
            if entry.is_dir() and not entry.is_symlink():
                shutil.rmtree(entry)
            else:
                entry.unlink()
        except OSError as exc:
            left.append(f'{entry.name}: {type(exc).__name__}')
    if not disks and not left:
        try:
            os.rmdir(tmp)
        except OSError as exc:
            left.append(f'{tmp}: {type(exc).__name__}')
    if left:
        result['steps']['not_deleted'] = left


def retain(reading, args, work, result):
    """Never delete a stopped guest's overlay. On a dump leg, copy its dump files out."""
    result['steps']['kept_overlay'] = dict(folder=str(args.scratch), disk=reading.disk)
    if not (getattr(args, 'crash_dump', None) and getattr(args, 'seven_zip', None)):
        return
    dest = work / 'crash-dump'
    try:
        record = crashdump.retrieve(reading.qimg, args.seven_zip, reading.disk, args.scratch, dest)
    except (OSError, ValueError, RuntimeError, subprocess.SubprocessError) as exc:
        record = dict(error=f'{type(exc).__name__}: {exc}')
    kd = getattr(args, 'kd', None)
    if crashdump.PAGEFILE_DUMP in record.get('files', {}):
        # The rig never reboots a stopped guest, so XP writes no minidump: derive one.
        if kd:
            try:
                record['files'][crashdump.MINIDUMP] = crashdump.minidump(
                    kd, dest / crashdump.PAGEFILE_DUMP, dest / crashdump.MINIDUMP,
                    args.settings.get('tools', {}).get('kd_symbols'))
            except (OSError, ValueError, RuntimeError, subprocess.SubprocessError) as exc:
                record['minidump_error'] = f'{type(exc).__name__}: {exc}'
        else:
            record['minidump_error'] = 'no kernel debugger (site.json tools.kd) to derive a minidump'
    result['steps']['crash_dump'] = record
    print('crash dump: ' + json.dumps(record), flush=True)


def main():
    args = options()
    legs = read_json(HERE / 'suite.json')['legs']
    leg = next((row for row in legs if row['id'] == args.leg), None)
    if leg is None:
        print('Unknown stress leg:', args.leg)
        return 4
    work = args.work.resolve()
    args.work = work
    result = dict(leg=args.leg, schema=1, checks={}, flakes=[], rig_error=None,
                  candidate_sha256=None, previous_sha256=None, steps={})
    reading = None
    if not args.dry_run:
        work.mkdir(parents=True, exist_ok=False)
    try:
        configure(args, leg)
        os.environ[q.ACCEL_VAR] = args.accel
        args.scratch = work.parent.parent / 'scratch' / work.name
        if args.dry_run:
            reading = Reading(args, result)
            reading.disk = str(args.scratch / 'disk.qcow2')
            reading.sticks = {dev: args.scratch / (dev.lower() + '.qcow2') for dev in guest_stage.stress_disks(args)}
            plan, _ = q.accel_args(args.qemu, reading.qemu_args('stress'), guest=args.guest)
            print(json.dumps(dict(leg=args.leg, qemu=[args.qemu, *plan], devices=reading.spec,
                                  inputs=str(args.stage / 'inputs'), checks=leg['required_checks'],
                                  variant=args.variant, crash_dump=args.crash_dump,
                                  keep_root=str(args.keep_root) if args.keep_root else None,
                                  seven_zip=args.seven_zip, kd=args.kd,
                                  install=guest_stage.install_batch(args.old, args.sleg, leg))))
            return 0
        if args.uas_root:
            result['rig_error'] = 'Developer run uses the UAS root port'
        tools = args.settings.get('tools', {})
        normal_qemu = args.settings.get('qemu')
        if normal_qemu:
            path = Path(normal_qemu)
            os.environ['PATH'] = str(path.parent if path.is_file() else path) + os.pathsep + os.environ['PATH']
        parent = args.keep_root or args.scratch.parent
        parent.mkdir(parents=args.keep_root is not None, exist_ok=True)
        tmp = tempfile.mkdtemp(prefix=work.name + '-', dir=parent)
        try:
            args.scratch = Path(tmp)
            reading = Reading(args, result)
            for name in ('TEMP', 'TMP', 'TMPDIR'):
                os.environ[name] = str(args.scratch)
            if not Path(args.qemu).is_file() or not Path(args.base).is_file():
                raise ValueError('qhub2 QEMU or the stock base is missing')
            if args.cdrom and not Path(args.cdrom).is_file():
                raise ValueError('Guest setup ISO is missing')
            probes = dict(qemu_sha256=q.sha256_file(args.qemu), base_sha256=q.sha256_file(args.base))
            if args.cdrom:
                probes['cdrom_sha256'] = q.sha256_file(args.cdrom)
            if tools.get('qhub2_sha256') and tools['qhub2_sha256'].lower() != probes['qemu_sha256']:
                raise ValueError('qhub2 executable failed its site hash check')
            verify_base_hashes(args, legs, probes)
            result['steps']['fixture_hashes'] = probes
            keyguard.install(q, e0.screens, REFS)
            # Every key on an XP guest is withheld while a stop page or any navy page is on the screen.
            keyguard.watch_stops(dialogs.xp_stop_or_blue if args.guest == 'xp' else None)
            payload = package(args.stage, args.scratch, result)
            preflight(payload, leg, args, result)
            name, helper, _ = guest_stage.tool_sources(args)
            probes[Path(name).stem.lower() + '_sha256'] = q.sha256_file(helper)
            if args.leg == '98se-load' and (probe := guest_stage.dirty_tool(args.settings)):
                probes['sddirty_sha256'] = q.sha256_file(probe)
            if args.variant == 'clean-load':
                probes['treeleg_sha256'] = q.sha256_file(guest_stage.tree_tool(args.settings))
            if args.guest == 'xp':
                probes['sdready_sha256'] = q.sha256_file(guest_stage.xp_ready_tool(args.settings))
                pin = tools.get('sdready-sha256')
                if pin and probes['sdready_sha256'] != pin.lower():
                    raise ValueError('XP SDREADY.EXE failed its site hash check')
            if args.leg == 'xp-load':
                probes['rdcudev_sha256'] = q.sha256_file(guest_stage.ehci_tool(args.settings))
                pin = tools.get('uasload-xp-capture-sha256')
                if pin and probes['uasload_sha256'] != pin.lower():
                    raise ValueError('XP capture UASLOAD.EXE failed its site hash check')
            reading.prepare(payload)
            reading.setup()
            reading.install()
            guest_stage.stage_stress(reading)
            if reading.capture('stress') and reading.capture('stress-retry'):
                raise RuntimeError('The stress controller wizard asked for another reboot')
        finally:
            release(reading, args, work, result, tmp)
    except Exception as exc:
        result['rig_error'] = f'{type(exc).__name__}: {exc}'
        print(result['rig_error'], flush=True)
        if args.dry_run:
            return 4
    boot = reading.tag if reading else None
    if reading is not None and reading.bugcheck:
        result['steps']['bugcheck'] = reading.bugcheck
    if reading is not None and reading.blue:
        result['steps']['blue_unread'] = reading.blue
    if boot and boot.startswith('stress'):
        result['steps']['stress_boot'] = boot
        lines = boot_records(work, boot)
        result['steps']['guest_results'] = [line for line in lines if line.startswith('E0 SD RESULT ')]
        episodes = result.get('stall_forensics', {}).get('episodes', ())
        if stalls := recovered_steps(episodes, boot, result['steps']['guest_results']):
            result['steps']['stall_verdicts'] = stalls
        if args.guest == 'xp':
            result['steps']['storage_waits'] = [line for line in lines
                                                if line.startswith(('E0 SD READY ', 'E0 SD UNMAPPED ',
                                                                    'E0 SD STORAGE MISS ', 'E0 SD RIG STORAGE '))]
        if args.leg == 'xp-load':
            result['steps']['xp_load_capture'] = xp_load_capture(work, boot, result['steps'].get('payload', {}))
    if args.leg == '98se-load':
        result['removal_dirty'] = removal_dirty(work)
    checks, _, _ = read_checks(leg, work, result['flakes'], result)
    result['checks'] = checks
    (work / 'result.json').write_text(json.dumps(result, indent=2) + '\n', encoding='ascii')
    judged = judge_leg(leg, work, result['candidate_sha256'], result['previous_sha256'])
    print(json.dumps(judged), flush=True)
    return {'PASS': 0, 'FLAKE-PASS': 0, 'FAIL': 1, 'INCOMPLETE': 4}[judged['verdict']]


if __name__ == '__main__':
    sys.exit(main())
