"""EHCI topology and QMP devices shared by the installer readings.
The pollers, unplug protocol and keyboard input remain the parent rigs'.
"""
from functools import lru_cache
import hashlib
import importlib.util
import os
from pathlib import Path
import re
import subprocess
import tempfile
import time
import qemuguest as q


@lru_cache(maxsize=1)
def load_ehci_screens():
    # run_rdcu has its own screens.py. Load the direct EHCI watcher by
    # path, only when an acting NT leg needs it.
    spec = importlib.util.spec_from_file_location(
        'ehcibox_screens', Path(__file__).resolve().parents[1] / 'screens.py')
    screens = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(screens)
    return screens


def msgina_failure(screen):
    # Match the text in the SP3 base's 800x600 User Interface Failure box.
    # The crop leaves out the mouse cursor over Restart.
    if screen is None or (screen.w, screen.h) != (800, 600):
        return False
    width = screen.w * 3
    band = b''.join(screen.rgb[y * width + 434 * 3:y * width + 521 * 3]
                    for y in range(175, 190))
    return hashlib.sha256(band).hexdigest() == '3e0b64806052f176fe400488cf2de9a7c95aa39bdddf8864afefff7bfeffddc8'


def xp_boot_artifacts(qimg, seven_zip, disk, results):
    """Read the XP system volume offline after QEMU closes the overlay."""
    results = Path(results)
    results.mkdir(parents=True, exist_ok=True)
    # 7-Zip can read a standalone QCOW2's NTFS volume, but cannot follow
    # a backing file. Convert the whole chain to a temporary standalone image.
    fd, image = tempfile.mkstemp(prefix='xp-disk-', suffix='.qcow2', dir=results.parent)
    os.close(fd)
    try:
        for args in (
                [qimg, 'convert', '-f', 'qcow2', '-O', 'qcow2', disk, image],
                [seven_zip, 'x', '-y', '-o' + str(results), image,
                 'boot.ini', 'WINDOWS/ntbtlog.txt', 'WINDOWS/MEMORY.DMP', 'WINDOWS/Minidump/*.dmp']):
            p = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
            if p.returncode:
                raise RuntimeError('%s exit %d: %s' % (args[0], p.returncode, p.stdout.strip()))
    finally:
        os.unlink(image)
    return sorted(str(path.relative_to(results)) for path in results.rglob('*') if path.is_file())


def topology(alone):
    if alone:
        return ['-device', 'usb-ehci,id=xh,addr=0xa']
    # tests/guests/ehci/run_ehci.py:91-94, same masterbus and firstport.
    return ['-device', 'ich9-usb-ehci1,id=xh,addr=1d.7,multifunction=on',
            '-device', 'ich9-usb-uhci1,masterbus=xh.0,firstport=0,addr=1d.0,multifunction=on',
            '-device', 'ich9-usb-uhci2,masterbus=xh.0,firstport=2,addr=1d.1,multifunction=on',
            '-device', 'ich9-usb-uhci3,masterbus=xh.0,firstport=4,addr=1d.2,multifunction=on']


class EhciMachine:
    def ehci_mode(self):
        return bool(getattr(self.a, 'ehci_box', False) or getattr(self.a, 'ehci_refuse', False))

    def qemu_args(self, tag):
        return self.ehci_args(super().qemu_args(tag))

    def on_line(self, line, watcher):
        prefix = line.partition(' ')[0] + ' '
        for stage in ('before-enable', 'after-enable'):
            if line == prefix + 'WANT ehci-port ' + stage and self.ehci_mode() and self.a.ehci_alone:
                self.note('guest: ' + line)
                self.read_enable_port(prefix, stage)
                return
        super().on_line(line, watcher)

    def read_enable_port(self, prefix, stage):
        boot = self.boots[-1]
        path = Path(self.dir, 'ehci-%s-%s.txt' % (boot, stage))
        serial = Path(self.dir, 'serial-%s.log' % boot)
        try:
            usb = q.hmp(self.qmp, 'info usb', timeout=5)
        except (OSError, q.QmpError) as exc:
            usb = 'unread: ' + str(exc)
        try:
            portsc = self.read_portsc()
        except (OSError, q.QmpError, ValueError, StopIteration) as exc:
            portsc = 'unread: ' + (str(exc) or 'no EHCI BAR 0')
        timing = ''
        if stage == 'before-enable' and any(
                line == prefix + 'NOTE enabling-ehci' for line in q.serial_lines(str(serial), prefix)):
            timing = 'Enable began during or before capture. Timing is uncertain.\n'
        path.write_text(timing + 'QMP info usb\n' + usb.rstrip() +
                        '\nEHCI port 3 PORTSC\n' + portsc + '\n', encoding='ascii', errors='backslashreplace')
        self.note('EHCI %s: %s' % (stage, path.name))

    def read_portsc(self):
        buses = q.qmp(self.qmp, 'query-pci', timeout=5)
        bar = next(r for bus in buses if bus['bus'] == 0 for dev in bus['devices']
                   if (dev['slot'], dev['function'], dev['id']['vendor'], dev['id']['device']) ==
                   (0xa, 0, 0x8086, 0x24cd)
                   for r in dev['regions'] if r['bar'] == 0 and r['type'] == 'memory')
        base = bar['address']
        if base <= 0:
            raise ValueError('EHCI BAR 0 is unassigned')
        # EHCI 1.0 sections 2.2.1, 2.3 and 2.3.9: CAPLENGTH gives the
        # operational base, PORTSC starts at offset 44h, four bytes per port.
        cap = q.hmp(self.qmp, 'xp /1bx 0x%x' % base, timeout=5).strip()
        m = re.fullmatch(r'(?:0x)?[0-9a-fA-F]+:\s*0x([0-9a-fA-F]{2})', cap)
        if m is None or not 0x0c <= int(m[1], 16) < 0xff:
            raise ValueError('invalid CAPLENGTH at 0x%x: %s' % (base, cap))
        offset = int(m[1], 16) + 0x44 + 4 * (3 - 1)
        if offset + 4 > bar['size']:
            raise ValueError('port 3 lies outside EHCI BAR 0 (CAPLENGTH: %s)' % cap)
        address = base + offset
        raw = q.hmp(self.qmp, 'xp /1wx 0x%x' % address, timeout=5).strip()
        if not re.fullmatch(r'(?:0x)?[0-9a-fA-F]+:\s*0x[0-9a-fA-F]{8}', raw) or raw.lower().endswith('0xffffffff'):
            raise ValueError('invalid PORTSC at 0x%x: %s' % (address, raw))
        return 'BAR 0 at 0x%x, CAPLENGTH %s, PORTSC %s' % (base, cap, raw)

    def ehci_args(self, args):
        if not self.ehci_mode():
            return args
        # Replace the parent's xHCI, including the setup start, so its
        # wizard and the installer see the same PCI devices at every start.
        for i in range(len(args) - 2, -1, -1):
            if args[i] == '-device' and args[i + 1].startswith('qemu-xhci,'):
                del args[i:i + 2]
        return args + topology(self.a.ehci_alone)

    def plug(self, what):
        if not self.ehci_mode():
            return super().plug(what)
        if what not in ('kbd', 'mouse', 'stick') or what in self.plugged:
            return
        if self.a.ehci_alone and what != 'stick':
            self.note('no companion for ' + what)
            return
        nine = self.a.guest in ('98se', 'me')
        did = ('e0' if nine else 'r') + what
        node = 'e0stk' if nine else 'rstk'
        args = dict(driver={'kbd': 'usb-kbd', 'mouse': 'usb-mouse', 'stick': 'usb-storage'}[what],
                    id=did, bus='xh.0', port={'kbd': '1', 'mouse': '2', 'stick': '3'}[what])
        if what == 'stick':
            q.qmp(self.qmp, 'blockdev-add', {'node-name': node, 'driver': 'qcow2',
                  'file': {'driver': 'file', 'filename': self.stick}}, allow_error=True)
            args.update(drive=node, removable=True, serial='RDCUEHCISTICK')
        else:
            # HID is high speed by default; usb_version=1 forces handoff.
            args['usb_version'] = 1
            if what == 'kbd':
                args['display'] = 'e0vga' if nine else 'rvga'
        reply = q.qmp(self.qmp, 'device_add', args)
        self.plugged.add(what)
        time.sleep(2)
        self.note('EHCI plug %s: %s; %s' % (what, reply, q.hmp(self.qmp, 'info usb')))
