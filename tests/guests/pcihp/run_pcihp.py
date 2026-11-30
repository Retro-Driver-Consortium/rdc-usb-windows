"""Exercise Windows xHCI PnP through QEMU's PCIe hotplug slot."""

import argparse
import json
import os
from pathlib import Path
import secrets
import shutil
import subprocess
import sys
import time

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import qemuguest as q
import screens

PORT_ID = 'hpport'
XHCI = {'driver': 'qemu-xhci', 'id': 'hcx', 'bus': PORT_ID, 'addr': '0x0',
        'p2': 4, 'p3': 0}
KEYBOARD = {'driver': 'usb-kbd', 'id': 'hpkbd', 'bus': 'hcx.0',
            'port': '1', 'display': 'hpvga'}
PACKAGE_FILES = ('rdcuxhci.inf', 'rdcuxhci.sys', 'rdcuhlpr.sys')
EMPTY = 'PCIHP STATE 0 0 0 0 0'
STARTED = 'PCIHP STATE 1 1 1 1 1'


def pci_has_device(buses, device):
    for bus in buses:
        for node in bus.get('devices', []):
            if node.get('qdev_id') == device:
                return True
            bridge = node.get('pci_bridge')
            if bridge and pci_has_device([bridge], device):
                return True
    return False


def qemu_args(work, port, phase):
    args = ['-machine', 'q35,usb=off', '-cpu', 'qemu64', '-smp', '2', '-m', '2048',
            '-accel', 'tcg,thread=multi', '-nic', 'none', '-rtc', 'base=localtime',
            '-vga', 'none', '-device', 'VGA,id=hpvga,addr=0x2',
            '-display', 'none', '-monitor', 'none', '-parallel', 'none',
            '-qmp', 'tcp:127.0.0.1:%d,server=on,wait=off' % port,
            '-serial', 'file:' + str(work / ('serial-%s.log' % phase)),
            '-action', 'reboot=shutdown',
            '-global', 'ICH9-LPC.acpi-pci-hotplug-with-bridge-support=on',
            '-device', 'pcie-root-port,id=%s,addr=0x1c.0,chassis=20,slot=20,mem-reserve=4M' % PORT_ID,
            '-drive', 'if=none,id=hd,format=qcow2,file=' + str(work / 'guest.qcow2'),
            '-drive', 'if=none,id=md,format=raw,snapshot=on,file=fat:16:' + str(work / 'medium'),
            '-device', 'piix3-ide,id=pide,addr=0x1e.0',
            '-device', 'ide-hd,drive=hd,bus=pide.0,unit=0,bootindex=0',
            '-device', 'ide-hd,drive=md,bus=pide.0,unit=1']
    if phase == 'install':
        args += ['-device', ','.join([XHCI['driver']] + [
            '%s=%s' % (key, value) for key, value in XHCI.items() if key != 'driver'])]
    return args


def medium_command(mode):
    return (r'cmd /c for %d in (d e f g) do @if exist %d:\PCIHP.CMD '
            r'call %d:\PCIHP.CMD ' + mode)


def preflight(a, qimg):
    for path in (a.base, a.qemu, qimg, a.probe, HERE / 'guest' / 'PCIHP.CMD',
                 *(a.package / 'nt-x86' / name for name in PACKAGE_FILES)):
        if not path.is_file():
            raise FileNotFoundError(path)
    if not 1 <= a.port <= 65535 or not q.port_free(a.port):
        raise ValueError('invalid or busy QMP port %d' % a.port)
    fmt = q.image_format(str(qimg), str(a.base))
    version = q.qemu_version(str(a.qemu))
    if not version:
        raise RuntimeError('QEMU version unavailable')
    print('%s | base %s (%s) | QMP %d' % (version, a.base, fmt, a.port), flush=True)
    if a.preflight:
        required = [('pcie-root-port', 'mem-reserve'), ('qemu-xhci', 'p2'),
                    ('piix3-ide', 'addr'), ('usb-kbd', 'display'),
                    ('ICH9-LPC', 'acpi-pci-hotplug-with-bridge-support')]
        for device, prop in required:
            output = subprocess.run([str(a.qemu), '-device', device + ',help'],
                                    capture_output=True, text=True, check=True).stdout
            if prop + '=' not in output:
                raise RuntimeError('QEMU lacks %s.%s' % (device, prop))
        print('Preflight passed. No guest was started.')
    return fmt


class Reading:
    def __init__(self, a):
        self.a = a
        self.work = a.work
        self.port = a.port
        self.proc = None
        self.serial = None
        self.steps = []
        self.shots = self.work / 'screens'

    def note(self, message):
        print(message, flush=True)
        with (self.work / 'host.log').open('a', encoding='ascii', errors='backslashreplace') as f:
            print(message, file=f)

    def done(self, step):
        self.steps.append(step)
        self.note(step)

    def boot(self, phase):
        self.serial = self.work / ('serial-%s.log' % phase)
        self.proc = q.start_qemu(str(self.a.qemu), qemu_args(self.work, self.port, phase),
                                self.work, phase, self.port)

    def shot(self, name):
        q.shot(self.port, str(self.shots / (name + '.png')), str(self.work / 'screen.ppm'))

    def lines(self):
        return q.serial_lines(self.serial, 'PCIHP ')

    def wait(self, why, limit, condition):
        deadline = time.monotonic() + limit
        while time.monotonic() < deadline:
            if condition():
                return
            if self.proc.poll() is not None:
                raise RuntimeError('QEMU exited while waiting for ' + why)
            time.sleep(2)
        raise RuntimeError('timed out waiting for ' + why)

    def marker(self, line, after=0, limit=180):
        self.wait(line, limit, lambda: line in self.lines()[after:])

    def pci_present(self):
        return pci_has_device(q.qmp(self.port, 'query-pci'), XHCI['id'])

    def desktop(self):
        deadline = time.monotonic() + self.a.boot_wait
        while time.monotonic() < deadline:
            if self.proc.poll() is not None:
                raise RuntimeError('QEMU exited while booting Windows')
            time.sleep(2)
        self.wait('a settled Windows screen', self.a.boot_max - self.a.boot_wait,
                  lambda: q.settled(self.port, str(self.work / 'screen.ppm'), 8))
        self.shot('desktop-' + self.serial.stem)

    def run_box(self, text, usb=False):
        chord = q.console_chord if usb else q.send_chord
        send = q.console_text if usb else q.send_text
        route = (self.port, KEYBOARD['display']) if usb else (self.port,)
        chord(*route, 'meta_l-r', self.a.layout)
        time.sleep(3)
        chord(*route, 'ctrl-a', self.a.layout)
        send(*route, text, self.a.layout)
        chord(*route, 'ret', self.a.layout)

    def start_install_command(self, text):
        q.send_chord(self.port, 'esc', self.a.layout)
        q.send_chord(self.port, 'meta_l', self.a.layout)
        time.sleep(5)
        q.send_text(self.port, text, self.a.layout)
        time.sleep(3)
        q.send_chord(self.port, 'ctrl-shift-ret', self.a.layout)

    def launch_guest(self, mode, marker, *, elevated=False):
        text = medium_command(mode)
        send = self.start_install_command if elevated else self.run_box
        next_attempt = time.monotonic()
        attempts = 0

        def acknowledged():
            nonlocal next_attempt, attempts
            lines = self.lines()
            if 'PCIHP IMAGE MISMATCH' in lines:
                raise RuntimeError('driver bytes after cold boot differ from package or are missing')
            if marker in lines:
                return True
            if time.monotonic() >= next_attempt:
                self.note('Windows %s command attempt %d' % (mode, attempts + 1))
                if not elevated:
                    q.send_chord(self.port, 'esc', self.a.layout)
                send(text)
                attempts += 1
                next_attempt = time.monotonic() + 55
            if elevated:
                q.send_chord(self.port, 'alt-y', self.a.layout)
            return False

        self.wait(marker, 200, acknowledged)

    def wait_off(self):
        rc = self.proc.wait(timeout=180)
        if rc != 0:
            raise RuntimeError('QEMU exited with code %d' % rc)
        self.proc = None

    def install(self):
        self.boot('install')
        self.desktop()
        self.launch_guest('install', 'PCIHP INSTALLING', elevated=True)
        watcher = screens.Watcher(self.port, self.a.layout, 'nt6', self.shots, self.note)

        def accepted():
            lines = self.lines()
            if 'PCIHP INSTALLED' in lines:
                return True
            for line in lines:
                if line.startswith('PCIHP PNPUTIL ') and line.split()[-1] not in ('0', '3010'):
                    raise RuntimeError(line)
            watcher.look()
            return False

        self.wait('package installation', 360, accepted)
        self.wait_off()
        self.done('Package installed and Windows shut down for cold boot')

    def cycle(self, number):
        before = len(self.lines())
        q.qmp(self.port, 'device_add', XHCI)
        self.wait('PCI function addition', 60, self.pci_present)
        self.marker(STARTED, before)
        self.done('Cycle %d: PCI controller and RDC root hub started, image loaded' % number)

        before = len(self.lines())
        q.qmp(self.port, 'device_add', KEYBOARD)
        token = secrets.token_hex(6)
        expected = 'PCIHP KEY ' + token
        text = r'cmd /c echo %s>"%%TEMP%%\PCIHP.KEY"' % token
        for _ in range(3):
            time.sleep(15)
            if expected in self.lines()[before:]:
                break
            self.run_box(text, usb=True)
        self.marker(expected, before, limit=30)
        self.done('Cycle %d: USB keyboard returned %s' % (number, token))

        before = len(self.lines())
        q.qmp(self.port, 'device_del', {'id': XHCI['id']})
        self.wait('PCI function ejection', 180, lambda: not self.pci_present())
        self.marker(EMPTY, before)
        self.done('Cycle %d: PCI function and root hub gone, driver image unloaded' % number)

    def run(self):
        result = {'passed': False, 'steps': self.steps}
        self.shots.mkdir()
        try:
            self.install()
            self.boot('hotplug')
            self.desktop()
            self.launch_guest('read', 'PCIHP READY')
            self.marker('PCIHP IMAGE VERIFIED', limit=10)
            self.done('Installed driver bytes match the package after cold boot')
            if self.pci_present():
                raise RuntimeError('xHCI is already present in QEMU before device_add')
            self.marker(EMPTY)
            self.done('Windows booted without the controller, its root hub or driver image')
            for number in (1, 2):
                self.cycle(number)
            self.run_box(r'cmd /c type nul >"%TEMP%\PCIHP.OFF"')
            self.marker('PCIHP POWEROFF', limit=45)
            self.wait_off()
            self.done('Windows shut down')
            result['passed'] = True
        except (OSError, RuntimeError, ValueError, q.QmpError, subprocess.SubprocessError) as exc:
            result['error'] = str(exc)
            self.note('FAIL: ' + str(exc))
            if self.proc is not None and self.proc.poll() is None:
                try:
                    self.shot('failure')
                except (OSError, RuntimeError, ValueError, q.QmpError):
                    pass
        finally:
            try:
                if self.proc is not None:
                    q.stop_qemu(self.proc, self.port)
            finally:
                (self.work / 'result.json').write_text(json.dumps(result, indent=2) + '\n', encoding='ascii')
        return 0 if result['passed'] else 1


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('base', 'package', 'probe', 'work', 'qemu'):
        p.add_argument('--' + name, type=lambda value: Path(value).resolve(), required=True)
    p.add_argument('--port', type=int, default=os.environ.get('GUESTQ_PORTBASE', '48970'))
    p.add_argument('--layout', choices=('dvorak', 'qwerty'), default='dvorak')
    p.add_argument('--boot-wait', type=int, default=240,
                   help='minimum seconds before checking screen stability')
    p.add_argument('--boot-max', type=int, default=900,
                   help='maximum seconds per boot to wait for a settled screen')
    p.add_argument('--preflight', action='store_true')
    a = p.parse_args()
    if not 0 <= a.boot_wait < a.boot_max:
        p.error('boot waits must satisfy 0 <= --boot-wait < --boot-max')
    qimg = a.qemu.with_name('qemu-img' + a.qemu.suffix)
    try:
        fmt = preflight(a, qimg)
        if a.preflight:
            return 0
        a.work.mkdir(parents=True)
        medium = a.work / 'medium'
        (medium / 'PKG').mkdir(parents=True)
        shutil.copyfile(HERE / 'guest' / 'PCIHP.CMD', medium / 'PCIHP.CMD')
        shutil.copyfile(a.probe, medium / 'PCIPROBE.EXE')
        for name in (*PACKAGE_FILES, 'rdcuxhci.cat'):
            source = a.package / 'nt-x86' / name
            if source.is_file():
                shutil.copyfile(source, medium / 'PKG' / name)
        q.new_overlay(str(qimg), str(a.base), fmt, str(a.work / 'guest.qcow2'))
        return Reading(a).run()
    except (OSError, RuntimeError, ValueError, subprocess.SubprocessError) as exc:
        print('PCIHP: ' + str(exc), file=sys.stderr)
        return 1


if __name__ == '__main__':
    sys.exit(main())
