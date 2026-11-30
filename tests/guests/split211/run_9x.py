"""Unattended absolute tablet and controller recovery readings on 98 SE and ME."""

import argparse
import os
import re
import shutil
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

from evidence import FAULT_OFF, FAULT_REG, fault_checks, finish, flavour, guest_error, ordered, tail

import qemuguest as q
import run_e0
import run_matrix

TARGETS = ((0.22, 0.24), (0.76, 0.68), (0.22, 0.24))
START = re.compile(r'^HT START w=(\d+) h=(\d+)$', re.M)
POSITION = re.compile(r'^HT POS x=(-?\d+) y=(-?\d+)$', re.M)


def active_tablet(mice):
    return any(line.lstrip().startswith('*') and 'HID Tablet' in line for line in mice.splitlines())


def tablet_position(trace, size, target):
    matches = POSITION.findall(trace)
    if not matches:
        return None
    point = tuple(map(int, matches[-1]))
    if all(abs(value - (span - 1) * fraction) <= span * 0.035
           for value, span, fraction in zip(point, size, target)):
        return point
    return None


class Native(run_matrix.Matrix):
    def __init__(self, a):
        super().__init__(a)
        self.samples = []
        self.post_at = None
        self.observed = []
        self.debug = None

    def find_uac1(self):
        return None

    def prepare(self):
        run_e0.Reading.prepare(self)
        medium = Path(self.medium)
        shutil.copyfile(HERE / 'NLEG.BAT', medium / 'E0LEG.BAT')
        if self.a.case == 'tablet':
            shutil.copyfile(self.a.cursor, medium / 'RDCUHIT.EXE')
        else:
            (medium / 'FAULT.TXT').write_bytes(b'inj05\r\n')
            (medium / 'FIRE.REG').write_bytes(FAULT_REG)
            (medium / 'OFF.REG').write_bytes(FAULT_OFF)
            shutil.copyfile(self.a.fault_driver, medium / 'XHQ.SYS')

    def start(self, tag):
        run_matrix.Watch.installed = self.install_seen()
        return run_e0.Reading.start(self, tag)

    def move_tablet(self):
        for _ in range(12):
            txt = tail(self.debug).replace('\r', '')
            size = START.search(txt)
            mice = q.hmp(self.qmp, 'info mice')
            if size and 'HT READY' in txt and active_tablet(mice):
                break
            time.sleep(1)
        else:
            self.note('tablet or guest cursor probe did not become ready: ' + mice.strip())
            return
        size = tuple(map(int, size.groups()))
        previous = self.shot('tablet-before')
        for i, target in enumerate(TARGETS, 1):
            begin = self.debug.stat().st_size
            events = [{'type': 'abs', 'data': {'axis': axis, 'value': round(32767 * fraction)}}
                      for axis, fraction in zip(('x', 'y'), target)]
            q.qmp(self.qmp, 'input-send-event', {'events': events}, timeout=10)
            point = None
            for _ in range(10):
                time.sleep(0.4)
                point = tablet_position(tail(self.debug, begin).replace('\r', ''), size, target)
                if point is not None:
                    break
            mice = q.hmp(self.qmp, 'info mice')
            current = self.shot('tablet-%d' % i)
            pixels, box = q.screen_diff(previous, current) if previous and current else (-1, None)
            previous = current
            self.samples.append(dict(target=target, point=point, size=size, info_mice=mice,
                                     pixels_changed=pixels, box=box,
                                     matched=point is not None and active_tablet(mice)))
            self.note('tablet target %s, guest cursor %s of %s' % (target, point, size))

    def on_line(self, line, watcher):
        if line == 'E0 WANT plug tablet':
            q.qmp(self.qmp, 'device_add', {'driver': 'usb-tablet', 'id': 'regtab', 'bus': 'xh.0', 'port': '2'})
            self.note('tablet plugged: ' + q.hmp(self.qmp, 'info usb').strip())
        elif line == 'E0 WANT absolute tablet':
            self.move_tablet()
        elif line == 'E0 NOTE post-fault-compare':
            if self.post_at is None:
                self.post_at = self.debug.stat().st_size
        else:
            super().on_line(line, watcher)

    def phases(self):
        # Reuse the matrix watchdog for dialogs and its cold boot protocol
        # with deadlines for this queue job's three possible phases.
        run_matrix.Watch.dirs = self.copy_dirs()
        run_matrix.Watch.menu = None
        maximum = 3 if self.a.case == 'fault' else 2
        for number in range(1, maximum + 1):
            tag = 'b%d' % number
            self.serial = os.path.join(self.dir, 'serial-%s.log' % tag)
            self.debug = Path(self.dir, 'debugcon-%s.log' % tag)
            proc = self.start(tag)
            seen, next_look = 0, 0
            started = time.monotonic()
            poweroff = False
            try:
                watcher = run_matrix.Watch(self.qmp, self.layout, '9x', self.shots, self.note)
                watcher.prefix = tag + '-'
                while proc.poll() is None and time.monotonic() - started < self.a.seconds:
                    lines = q.serial_lines(self.serial)
                    for line in lines[seen:]:
                        self.on_line(line, watcher)
                    seen = len(lines)
                    if 'E0 POWEROFF' in lines:
                        poweroff = True
                        self.wait_off(proc, 90)
                        break
                    if time.monotonic() >= next_look:
                        if self.install_seen() or any(line.startswith('E0 BOOT') for line in lines):
                            watcher.look()
                        elif time.monotonic() - started > 30:
                            watcher.escape98()
                        next_look = time.monotonic() + 8
                    time.sleep(1)
            finally:
                exit_code = proc.poll()
                if exit_code is None:
                    self.shot(tag + '-end')
                q.stop_qemu(proc, self.qmp)
            lines = q.serial_lines(self.serial)
            self.observed.append(lines)
            complete = 'E0 END' in lines
            next_boot = any(line.startswith('E0 NEXT ') for line in lines)
            if not poweroff and exit_code is None:
                reason = '%s reached the %d s deadline waiting for E0 POWEROFF' % (tag, self.a.seconds)
                raise RuntimeError(guest_error(reason, lines))
            if exit_code is not None and not complete and not (next_boot and 'E0 POWEROFF' in lines):
                reason = '%s: QEMU exited with code %d before E0 END or a boot handoff' % (tag, exit_code)
                raise RuntimeError(guest_error(reason, lines))
            if complete or not next_boot:
                break

    def checks(self):
        lines = self.observed[-1] if self.observed else []
        checks = {
            'release installer completed': any(line in ('E0 EXIT install 0', 'E0 EXIT install 3')
                                               for boot in self.observed for line in boot),
            'test finished on its reading boot': 'E0 END' in lines and 'E0 CHECK image PASS' in lines,
        }
        if self.a.case == 'tablet':
            checks['the active USB tablet reached all three guest cursor positions'] = (
                len(self.samples) == len(TARGETS) and all(sample['matched'] for sample in self.samples))
        else:
            checks['the guest compared the stick before and after the fault'] = (
                ordered([line.split(' PASS')[0] + ' PASS' if ' PASS' in line else line for line in lines],
                        'E0 CHECK before-write PASS', 'E0 CHECK before-read PASS', 'E0 NOTE fire-inj05',
                        'E0 NOTE post-fault-compare', 'E0 CHECK after-write PASS', 'E0 CHECK after-read PASS',
                        'E0 END'))
            trace = tail(self.debug) if self.debug and self.debug.is_file() else ''
            checks.update(fault_checks(trace, None if self.post_at is None else trace[:self.post_at]))
            got = q.fat_read_file(self.qimg, self.stick, 'AFTER.BIN', self.dir) if 'E0 END' in lines else None
            checks['post-fault write matched in the stick image on the host'] = (
                got == Path(self.medium, 'E0DATA', 'RAND.BIN').read_bytes())
        return checks


def check_inputs(a):
    run_matrix.check_package(a.package)
    driver = Path(a.package, '98-me', 'rdcuxhci.sys')
    flavour(driver, 'release')
    if a.case == 'fault':
        flavour(a.fault_driver, 'qemu')
        driver = a.fault_driver
    elif not Path(a.cursor).is_file():
        raise ValueError('the tablet case needs the class rig cursor probe')
    return q.sha256_file(str(driver))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--guest', required=True, choices=('98se', 'me'))
    p.add_argument('--case', required=True, choices=('tablet', 'fault'))
    p.add_argument('--base', required=True)
    p.add_argument('--package', required=True)
    p.add_argument('--e0cm', required=True)
    p.add_argument('--work', required=True)
    p.add_argument('--cdrom')
    p.add_argument('--cursor', default='')
    p.add_argument('--fault-driver', type=Path)
    p.add_argument('--qemu', default='qemu-system-x86_64')
    p.add_argument('--port', type=int, default=int(os.environ.get('GUESTQ_PORTBASE', '46100')))
    p.add_argument('--layout', choices=('qwerty', 'dvorak'))
    p.add_argument('--seconds', type=int, default=540, help='limit for each boot after poller setup')
    a = p.parse_args()
    if a.case == 'fault' and not a.fault_driver:
        p.error('--case fault requires --fault-driver')
    try:
        sha = check_inputs(a)
        r = Native(a)
        r.prepare()
    except (OSError, ValueError) as exc:
        print('NOT READ %s' % exc, file=sys.stderr)
        return 4
    error = None
    try:
        r.setup_boot()
        r.phases()
    except (OSError, RuntimeError, ValueError, q.QmpError) as exc:
        error = str(exc)
        r.note(error)
    return finish(r.dir, {'guest': a.guest, 'case': a.case, 'boots': r.boots, 'error': error,
                          'driver_sha256': sha, 'tablet': r.samples}, r.checks())


if __name__ == '__main__':
    sys.exit(main())
