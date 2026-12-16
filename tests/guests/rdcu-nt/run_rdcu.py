"""One rdcuxhci reading on one guest: the driver package installed from its
INF on an overlay of an installed Windows (2000 to 10), on QEMU's
qemu-xhci, and read: the install, the controller, root hub and service
after a cold start, a USB keyboard, mouse and tablet, a stick at
SuperSpeed and at High Speed, a restart, and the uninstall. See README.md.

  python run_rdcu.py --guest <profile> --base <image> --package <folder>
                     --tool <folder> --work <folder> [--qemu <exe>] [--port N]

--package is the folder make-package.ps1 made (x86\\, amd64\\, rdcutest.cer);
--tool the folder build-rdcudev.cmd built (x86\\RDCUDEV.EXE,
amd64\\RDCUDEV.EXE). The base image is only ever read: the guest runs on a
qcow2 overlay made in <work>/<name>. Everything the reading gives is
written there: the serial log and the port 0xE9 log of each start,
screens, the stick image and its read-back, result.json.
"""

import argparse
import faulthandler
import hashlib
import json
import os
import random
import re
import shutil
import subprocess
import sys
import threading
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(1, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import qemuguest as q          # noqa: E402
import screens                 # noqa: E402
from rigcore import sfr, tree_report        # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
GUEST_DIR = os.path.join(HERE, 'guest')

I440 = ['-machine', 'pc']
Q35 = ['-machine', 'q35']
NT6_CPU = ['-cpu', 'qemu64', '-smp', '2', '-accel', 'tcg,thread=multi']
NT62_CPU = ['-cpu', 'qemu64,+3dnowprefetch', '-smp', '2', '-accel', 'tcg,thread=multi']

# The guest settings each base was installed and kept under: for 2000 to
# 7 those of tests/guests/run_e0.py's PROFILES (xHCI98's i440FX launchers),
# for 8.1 and 10 those of xHCI98's q35 bases (their README.txt): q35, the
# system disk on the ICH9 AHCI controller's port 0, qemu-xhci behind a PCIe
# root port at 00:1c.0 as those bases were made with.
PROFILES = {
    '2000': dict(name='Windows 2000', arch='x86', layout='dvorak', watch='xp', board='i440',
                 hw=I440[:1] + ['pc,acpi=off', '-cpu', 'pentium3,-apic', '-m', '512', '-rtc', 'base=localtime'],
                 vga='cirrus-vga', host_poweroff=True),
    'xp': dict(name='Windows XP', arch='x86', layout='dvorak', watch='xp', board='i440', signing_ignore=True,
               hw=I440 + ['-cpu', 'pentium3', '-smp', '2', '-accel', 'tcg,thread=multi', '-m', '1024',
                          '-rtc', 'base=localtime'], vga='VGA'),
    'vista': dict(name='Windows Vista', arch='x86', layout='dvorak', watch='nt6', board='i440', elevate='start-alt-c',
                  hw=I440 + NT6_CPU + ['-m', '2048', '-rtc', 'base=localtime'], vga='VGA'),
    'vista64': dict(name='Windows Vista x64', arch='amd64', layout='dvorak', watch='nt6', board='i440',
                    elevate='start-alt-c', hw=I440 + NT6_CPU + ['-m', '2048', '-rtc', 'base=localtime'], vga='VGA'),
    '7': dict(name='Windows 7', arch='x86', layout='dvorak', watch='nt6', board='i440', elevate='start-alt-y',
              hw=I440 + NT6_CPU + ['-m', '2048', '-rtc', 'base=localtime'], vga='VGA'),
    '764': dict(name='Windows 7 x64', arch='amd64', layout='dvorak', watch='nt6', board='i440', elevate='start-alt-y',
                hw=I440 + NT6_CPU + ['-m', '2048', '-rtc', 'base=localtime'], vga='VGA'),
    '81': dict(name='Windows 8.1', arch='x86', layout='qwerty', watch='nt6', board='q35', elevate='winx',
               hw=Q35 + NT62_CPU + ['-m', '2048', '-rtc', 'base=localtime'], vga='VGA'),
    '8164': dict(name='Windows 8.1 x64', arch='amd64', layout='qwerty', watch='nt6', board='q35', elevate='winx',
                 hw=Q35 + NT62_CPU + ['-m', '4096', '-rtc', 'base=localtime'], vga='VGA'),
    '10': dict(name='Windows 10', arch='x86', layout='qwerty', watch='nt6', board='q35', elevate='runbox',
               hw=Q35 + NT62_CPU + ['-m', '2048', '-rtc', 'base=localtime'], vga='VGA'),
    '1064': dict(name='Windows 10 x64', arch='amd64', layout='qwerty', watch='nt6', board='q35', elevate='runbox',
                 hw=Q35 + NT62_CPU + ['-m', '4096', '-rtc', 'base=localtime'], vga='VGA'),
}
PORTS = dict((k, 48800 + 3 * i) for i, k in enumerate(sorted(PROFILES)))

# Three more 64-bit systems of parity, added after the ten above, each on a
# port after theirs, so that the ports of those ten are as they were. XP x64
# as xHCI98 ran its XP x64 image and as tests/guests/installer/inst_run.py
# runs it: i440FX, qemu64, 2048 MB; NT 5.2 follows XP's way through
# RSETUP.CMD and RLEG.CMD (their "ver" test takes " 5."). Windows 8 x64 as
# xHCI98's q35 base of Windows 8 Pro x64 was made (its README.txt): the
# settings of its 8.1 x64 base.
PROFILES['xp64'] = dict(name='Windows XP x64', arch='amd64', layout='dvorak', watch='xp', board='i440',
                        signing_ignore=True,
                        hw=I440 + ['-cpu', 'qemu64', '-smp', '2', '-accel', 'tcg,thread=multi', '-m', '2048',
                                   '-rtc', 'base=localtime'], vga='VGA')
PROFILES['864'] = dict(name='Windows 8 x64', arch='amd64', layout='qwerty', watch='nt6', board='q35', elevate='winx',
                       hw=Q35 + NT62_CPU + ['-m', '4096', '-rtc', 'base=localtime'], vga='VGA')
# Server 2003 x64, NT 5.2 as XP x64, on a base installed from its CD on the
# i440FX machine with an IDE disk, the US keyboard and autologon, as XP x64
# runs otherwise.
PROFILES['2003x64'] = dict(name='Windows Server 2003 x64', arch='amd64', layout='qwerty', watch='xp', board='i440',
                           signing_ignore=True,
                           hw=I440 + ['-cpu', 'qemu64', '-smp', '2', '-accel', 'tcg,thread=multi', '-m', '2048',
                                      '-rtc', 'base=localtime'], vga='VGA')
PORTS['xp64'] = 48800 + 3 * 10
PORTS['864'] = 48800 + 3 * 11
PORTS['2003x64'] = 48800 + 3 * 12
# Windows 8 x86, as xHCI98's q35 base of Windows 8 Pro x86 was made (its
# README.txt): the settings of its 8.1 x86 base.
# Windows 8 starts at the Start screen, which covers the desktop and with it
# the "can't verify the publisher" box the unsigned x86 install raises (read:
# the install waited unseen for two hours); desktop_first sends Win+D when
# the guest says R WANT quiet, so that the box is on the screen to answer.
PROFILES['8'] = dict(name='Windows 8', arch='x86', layout='qwerty', watch='nt6', board='q35', elevate='winx',
                     desktop_first=True, hw=Q35 + NT62_CPU + ['-m', '2048', '-rtc', 'base=localtime'], vga='VGA')
PORTS['8'] = 48800 + 3 * 13

# The root ports: ports 1 to 4 of the USB bus each pair a USB 2.0 and a USB
# 3 port of qemu-xhci (p2=4,p3=4); a device takes the fastest it can, so
# the stick, which QEMU offers at 5 Gbit/s, comes up at SuperSpeed. For
# the High-Speed stick the host starts that boot with p3=0.
DEVICES = {
    'kbd': dict(driver='usb-kbd', id='rkbd', port='1'),
    'mouse': dict(driver='usb-mouse', id='rmouse', port='2'),
    'tablet': dict(driver='usb-tablet', id='rtab', port='3'),
    'stick': dict(driver='usb-storage', id='rstick', port='4'),
    # --ehci-control: a keyboard on a second, standalone EHCI (Windows' own driver)
    'kbd2': dict(driver='usb-kbd', id='rkbd2', port='1', bus='ehc0.0'),
}

# --flap-read: a full-speed mouse on root port 2 that is deleted and added
# again every FLAP_STEP seconds, a connect about every 0.3 s, as the device
# of issue 0050's report did (design record 0225). The USB device is unplugged
# at once by device_del, so nothing is read back between the steps.
FLAP = dict(driver='usb-mouse', id='rflap', port='2')
FLAP_STEP = 0.15


class Flapper(threading.Thread):
    def __init__(self, qmp, note):
        super().__init__()
        self.daemon = True
        self.qmp = qmp
        self.note = note
        self.done = threading.Event()
        self.events = []
        self.error = None

    def run(self):
        # The first step adds the device (an odd number of events is present).
        args = {'driver': FLAP['driver'], 'id': FLAP['id'], 'bus': 'xh.0', 'port': FLAP['port']}
        try:
            while not self.done.is_set():
                op = 'device_del' if len(self.events) % 2 else 'device_add'
                q.qmp(self.qmp, op, args if op == 'device_add' else {'id': FLAP['id']}, timeout=10)
                self.events.append([time.monotonic(), op])
                self.done.wait(FLAP_STEP)
        except Exception as e:     # a guest that ended closes QMP
            self.error = str(e)
        if len(self.events) % 2 == 1:
            # End with the device gone, so the port is empty for the replug.
            try:
                q.qmp(self.qmp, 'device_del', {'id': FLAP['id']}, timeout=10)
            except Exception:
                pass

    def stop(self):
        self.done.set()
        self.join()

# --usb3-hub: a model of a USB 3 hub, both halves on connector 4, in a
# QEMU build that has it (usb-hub3, usb-hub container-id, qemu-xhci
# x-split-ports and x-route-check; not stock QEMU). With x-split-ports
# each connector has a USB port of its own per half: USB ports 1 to 4 are
# the SuperSpeed halves, 5 to 8 the USB 2.0 halves. The hub's SuperSpeed
# half is on port 4 and its USB 2.0 half (a High-Speed hub with a TT) on
# port 8, one container ID for both. The stick is behind the SuperSpeed
# half (4.1); in the start after phase 2's restart it is behind the USB 2.0
# half (8.2), at High Speed. The keyboard and mouse are on root ports 5
# and 6 (USB 2.0 halves), the tablet behind the USB 2.0 half (8.1).
HUB_CONTAINER_ID = '3c6a2f10-9d4e-4b8a-a1f5-5b2d7e9c0a11'
HUB_DEVICES = [
    'usb-hub3,id=rh3,bus=xh.0,port=4,container-id=' + HUB_CONTAINER_ID,
    'usb-hub,id=rh2,bus=xh.0,port=8,tt=single,container-id=' + HUB_CONTAINER_ID,
]
HUB_PORTS = {'kbd': '5', 'mouse': '6', 'tablet': '8.1', 'stick': '4.1'}
HUB_PORT_STICK_HS = '8.2'


# The interrupt mode a start connected, from the driver's log on port 0xE9
# (the qemu flavour; RdcUsbLogDebugView 1 sends the notes there as
# "name=XXXXXXXX"): intr.delivery is rdc-usb-core's XHCI_POLL_DELIVERY_*
# (xhci_poll.h), msg4.status msi4nt's MSGIRQ_STATUS_* (msi4nt.h).
DELIVERY = {'none': 0, 'line': 1, 'poll': 2, 'msi': 3, 'msix': 4, 'message': 5}
INTR_NOTES = ('intr.mode.read', 'intr.mode', 'intr.delivery', 'intr.reason', 'msg4.status', 'msg4.mode',
              'msg4.refused', 'msg4.init', 'log.debugview')


def set_inf_values(data, values):
    """An INF's bytes with each NAME of values (NAME -> decimal string) set:
    every "HKR,,NAME,<flags>,<value>" line rewritten as a plain REG_DWORD
    (0x00010001, so that a value already in the driver key is written over)
    with the new value; line ends kept. A name with no such line is an
    error, so that a leg never runs with a setting it did not get."""
    import re as _re
    out = data
    for name, value in values.items():
        pat = _re.compile(rb'(?im)^(HKR,,' + _re.escape(name.encode()) + rb',)0x000100\d\d,[^\r\n]*')
        out, n = pat.subn(lambda m: m.group(1) + b'0x00010001,' + value.encode(), out)
        if n < 1:
            raise SystemExit('the INF has no HKR,,%s line to set (--inf-value)' % name)
    return out


def interrupt_notes(text):
    """The interrupt notes of one start's port 0xE9 log, each name's values
    in order (a start may connect more than once)."""
    import re as _re
    got = {}
    for m in _re.finditer(r'(?m)\b(' + '|'.join(_re.escape(n) for n in INTR_NOTES) + r')=([0-9A-Fa-f]{8})\b', text):
        got.setdefault(m.group(1), []).append(int(m.group(2), 16))
    return got


def interrupt_verdict(per_boot, expect):
    """expect: a DELIVERY name, or 'refused' (mode 4 refused: delivery 0 and
    a msg4 status other than 0 or an intr.reason with no message
    delivery). Judged on every start after the install that logged an
    intr.delivery; returns (PASS|FAIL, why)."""
    seen = [(t, n) for t, n in per_boot if n.get('intr.delivery')]
    if not seen:
        return 'FAIL', 'no start logged intr.delivery (RdcUsbLogDebugView 1 and the qemu flavour are needed)'
    bad = []
    for t, n in seen:
        d = n['intr.delivery'][-1]
        if expect == 'refused':
            ok = d not in (DELIVERY['msi'], DELIVERY['msix'], DELIVERY['message'])
        else:
            ok = d == DELIVERY[expect]
        if not ok:
            bad.append('%s delivery %d' % (t, d))
    why = '; '.join('%s: %s' % (t, ' '.join('%s=%s' % (k, ','.join('%X' % x for x in v)) for k, v in sorted(n.items())))
                    for t, n in seen)
    return ('FAIL' if bad else 'PASS'), (('wanted %s, ' % expect) + ('; '.join(bad) + ' | ' if bad else '') + why)


def renesas_model(mode, switch, device):
    identity = 'PCI\\VEN_1912&DEV_%04X' % device
    props = '%s=0x%04x' % (switch, device) if mode == 'norom' else (
        '%s=0,x-pci-vendor-id=0x1912,x-pci-device-id=0x%04x' % (switch, device))
    return identity, props


RENESAS_NOTE = re.compile(r'\bstart\.renesas\.nofirmware=([0-9a-fA-F]{8})\b')


def renesas_verdict(mode, identity, ctrl, hub, rings, lines):
    """Require the requested devnode and the post-install cold boot."""
    def states(prefix, text):
        return [(bool(int(status, 16) & 8), int(problem))   # DN_STARTED
                for status, problem in re.findall(
                    r'(?im)^device ' + re.escape(prefix) + r'(?:[&\\][^\r\n]*)?\r?\n'
                    r'[ \t]+status = ([0-9a-f]{8}), problem = (\d+)', text)]

    nodes = states(identity, ctrl)
    if len(nodes) != 1 or lines[-2:] != ['R END renesas', 'R POWEROFF']:
        return 'FAIL', 'missing unique controller or completed cold-boot probe'
    status, problem = nodes[0]
    required = ('b2',) if mode == 'norom' else ('b1', 'b2')
    if any(not rings.get(tag, '').strip() for tag in required):
        return 'FAIL', 'missing driver ring capture for ' + ', '.join(required)
    notes = {tag: RENESAS_NOTE.findall(ring) for tag, ring in rings.items()}
    packed_id = (int(identity[-4:], 16) << 16) | 0x1912
    hub_started = (True, 0) in states(r'USB\RDCUXHCI_ROOT_HUB', hub)
    if mode == 'norom':
        ok = (not status and problem == 10 and {int(n, 16) for n in notes['b2']} == {packed_id}
              and not hub_started)
    else:
        ok = status and problem == 0 and not any(notes.values()) and hub_started
    return ('PASS' if ok else 'FAIL',
            'DN_STARTED=%s problem=%s nofirmware=%s root hub started=%s' %
            (status, problem, notes, hub_started))


class Reading(object):
    def __init__(self, a):
        self.a = a
        self.p = dict(PROFILES[a.guest])
        if a.elevate:
            self.p['elevate'] = a.elevate
        self.layout = self.p['layout']
        self.dir = os.path.join(os.path.abspath(a.work), a.name or a.guest)
        self.shots = os.path.join(self.dir, 'screens')
        self.qmp = a.port or PORTS[a.guest]
        self.vnc = self.qmp + 1 - 5900
        self.qemu = a.qemu
        self.qimg = os.path.join(os.path.dirname(a.qemu), 'qemu-img.exe')
        if not os.path.exists(self.qimg):
            self.qimg = 'qemu-img'
        self.boots = []
        self.tokens = {}
        self.mouse = {}
        self.plugged = set()
        self.quiet_done = False
        self.usb3 = True
        self.hub = bool(getattr(a, 'usb3_hub', False))
        self.boot_times = {}
        self.t0 = time.time()

    def note(self, text):
        line = '%7.0f s  %s' % (time.time() - self.t0, text)
        print('[%s] %s' % (self.a.name or self.a.guest, line), flush=True)
        with open(os.path.join(self.dir, 'host.log'), 'a') as f:
            f.write(line + '\n')

    # ------------------------------------------------------------ set-up

    def prepare(self):
        if os.path.exists(self.dir):
            raise SystemExit('%s exists already: a reading starts from a new folder' % self.dir)
        os.makedirs(self.shots)
        fmt = q.image_format(self.qimg, self.a.base)
        self.disk = os.path.join(self.dir, 'disk.qcow2')
        q.new_overlay(self.qimg, self.a.base, fmt, self.disk)
        self.note('overlay %s over %s (%s)' % (self.disk, self.a.base, fmt))
        m = os.path.join(self.dir, 'medium')
        os.makedirs(os.path.join(m, 'RDATA'))
        os.makedirs(os.path.join(m, 'PKG'))
        for f in os.listdir(GUEST_DIR):
            if f.upper().endswith(('.CMD', '.VBS', '.REG')):
                shutil.copy(os.path.join(GUEST_DIR, f), m)
        arch = self.p['arch']
        shutil.copy(os.path.join(self.a.tool, arch, 'RDCUDEV.EXE'), os.path.join(m, 'RDCUDEV.EXE'))
        # Every file of the architecture's package: the x86 one also holds
        # the helper rdcuhlpr.sys, which the 32-bit INF names.
        pkg_files = sorted(os.listdir(os.path.join(self.a.package, arch)))
        for f in pkg_files:
            shutil.copy(os.path.join(self.a.package, arch, f), os.path.join(m, 'PKG', f))
        cert = 'rdcutest.cer'
        if not getattr(self.a, 'unsigned_package', False):
            shutil.copy(os.path.join(self.a.package, cert), os.path.join(m, 'PKG', cert))
            pkg_files.append(cert)
        if getattr(self.a, 'tree', None):
            # The USB Tree, whose /report RLEG.CMD sends as report-boot in phase 2 (the driver log's notes).
            shutil.copy(self.a.tree, os.path.join(m, 'RTREE.EXE'))
        if getattr(self.a, 'inf_value', None):
            vals = dict(v.split('=', 1) for v in self.a.inf_value)
            inf = os.path.join(m, 'PKG', 'rdcuxhci.inf')
            with open(inf, 'rb') as f:
                data = f.read()
            with open(inf, 'wb') as f:
                f.write(set_inf_values(data, vals))
            self.note('INF values set on the medium (its catalog no longer covers it): %s' % vals)
        # How phase 3 uninstalls (RLEG.CMD): remove, or restore Windows'
        # own usbxhci.inf (8.1 and 10).
        with open(os.path.join(m, 'UNIMODE.TXT'), 'w') as f:
            f.write(self.a.uninstall + chr(10))
        # The controller's hardware id, where a QEMU model gives it another
        # identity than qemu-xhci's own (RLEG.CMD reads it).
        if getattr(self.a, 'xhci_id', None):
            with open(os.path.join(m, 'XHCID.TXT'), 'w') as f:
                f.write(self.a.xhci_id + chr(10))
        if getattr(self.a, 'renesas', None):
            with open(os.path.join(m, 'RENESAS.TXT'), 'w') as f:
                f.write(self.a.renesas + '\n')
        route_action = getattr(self.a, 'route_action', None)
        if route_action:
            with open(os.path.join(m, 'ROUTE.TXT'), 'w') as f:
                f.write(route_action + '\n')
        if getattr(self.a, 'flap_read', False):
            with open(os.path.join(m, 'FLAP.TXT'), 'w') as f:
                f.write('flap' + chr(10))
        if getattr(self.a, 'fail_start', False):
            # Design record 0261: RLEG.CMD arms RFAIL.REG after the install
            # and reads the start-failure record at the next start.
            with open(os.path.join(m, 'FAILSTART.TXT'), 'w') as f:
                f.write('failstart' + chr(10))
        if getattr(self.a, 'disable_read', False):
            with open(os.path.join(m, 'DISABLE.TXT'), 'w') as f:
                f.write('disable' + chr(10))
            if getattr(self.a, 'ehci_control', False):
                with open(os.path.join(m, 'EHCICTL.TXT'), 'w') as f:
                    f.write('ehci' + chr(10))
        rnd = random.Random()
        with open(os.path.join(m, 'RDATA', 'RAND.BIN'), 'wb') as f:
            f.write(bytes(rnd.getrandbits(8) for _ in range(1 << 20)))
        src = os.path.join(self.dir, 'stick-src')
        os.makedirs(src)
        with open(os.path.join(src, 'TESTDATA.BIN'), 'wb') as f:
            f.write(bytes(rnd.getrandbits(8) for _ in range(1 << 20)))
        shutil.copy(os.path.join(src, 'TESTDATA.BIN'), os.path.join(m, 'RDATA'))
        self.medium = m
        self.stick = os.path.join(self.dir, 'stick.qcow2')
        q.make_fat_image(self.qimg, src, self.stick)
        pk = {}
        for f in pkg_files:
            pk[f] = q.sha256_file(os.path.join(m, 'PKG', f))
        self.pkg_hashes = pk
        self.note('medium %s (%s package, %s); stick %s' % (m, arch, pk, self.stick))

    def qemu_args(self, tag):
        a = list(self.p['hw'])
        a += ['-name', 'rdcu-' + (self.a.name or self.a.guest), '-nic', 'none',
              '-vga', 'none', '-device', '%s,id=rvga,addr=0x2' % self.p['vga'],
              '-display', 'none', '-vnc', '127.0.0.1:%d' % self.vnc,
              '-qmp', 'tcp:127.0.0.1:%d,server=on,wait=off' % self.qmp,
              '-monitor', 'none', '-parallel', 'none',
              '-serial', 'file:' + os.path.join(self.dir, 'serial-%s.log' % tag),
              '-chardev', 'file,id=dbg,path=' + os.path.join(self.dir, 'debugcon-%s.log' % tag),
              '-device', 'isa-debugcon,iobase=0xe9,chardev=dbg',
              '-action', 'reboot=shutdown',
              '-drive', 'if=none,id=hd0,format=qcow2,file=' + self.disk,
              '-drive', 'if=none,id=md0,format=raw,snapshot=on,file=fat:16:' + self.medium]
        xhci = 'qemu-xhci,id=xh,p2=4,p3=%d' % (4 if self.usb3 else 0)
        if self.hub:
            # both halves of the hub stay; the stick moves to the USB 2.0 half
            xhci = 'qemu-xhci,id=xh,p2=4,p3=4,x-split-ports=on,x-route-check=on'
        if getattr(self.a, 'xhci_props', None):
            xhci += ',' + self.a.xhci_props
        if getattr(self.a, 'renesas', None) and tag != 'setup':
            a += ['-chardev', 'file,id=ring,path=' + os.path.join(self.dir, 'ring-%s.log' % tag),
                  '-device', 'isa-debugcon,iobase=0xea,chardev=ring']
        # A model's own arguments come before the controller, so that a
        # property of the controller can name a device they create.
        a += list(getattr(self.a, 'qemu_arg', None) or [])
        if self.p['board'] == 'q35' and getattr(self.a, 'piix_ide', False):
            a += ['-device', 'piix3-ide,id=pide,addr=0x1e.0',
                  '-device', 'ide-hd,drive=hd0,bus=pide.0,unit=0,bootindex=0',
                  '-device', 'ide-hd,drive=md0,bus=pide.0,unit=1']
        elif self.p['board'] == 'q35':
            a += ['-device', 'ide-hd,drive=hd0,bus=ide.0,bootindex=0',
                  '-device', 'ide-hd,drive=md0,bus=ide.1']
        if self.p['board'] == 'q35':
            if getattr(self.a, 'xhci_root', False):
                a += ['-device', xhci + ',bus=pcie.0,addr=0x14.0']
            else:
                a += ['-device', 'pcie-root-port,id=rpx,bus=pcie.0,addr=0x1c.0,chassis=20,slot=20',
                      '-device', xhci + ',bus=rpx']
        else:
            a += ['-device', 'ide-hd,drive=hd0,bus=ide.0,unit=0',
                  '-device', 'ide-hd,drive=md0,bus=ide.0,unit=1',
                  '-device', xhci, '-boot', 'order=c']
        if self.hub:
            for d in HUB_DEVICES:
                a += ['-device', d]
            a += ['-trace', 'usb_hub3_*', '-trace', 'usb_xhci_route*',
                  '-D', os.path.join(self.dir, 'trace-%s.log' % tag)]
        for d in getattr(self.a, 'device', None) or []:
            a += ['-device', d]
        return a

    # ------------------------------------------------------------ boots

    def start(self, tag):
        for port in (self.qmp, self.vnc + 5900):
            if not q.port_free(port):
                raise RuntimeError('port %d is in use' % port)
        self.plugged = set()
        p = q.start_qemu(self.qemu, self.qemu_args(tag), self.dir, tag, self.qmp,
                          guest=self.a.guest)
        if self.hub:
            self.note('boot %s started, pid %d, qemu-xhci p3=4 x-split-ports, USB 3 hub on connector 4, '
                      'stick behind its %s half' % (tag, p.pid, 'SuperSpeed' if self.usb3 else 'USB 2.0'))
        else:
            self.note('boot %s started, pid %d, qemu-xhci p3=%d' % (tag, p.pid, 4 if self.usb3 else 0))
        with open(os.path.join(self.dir, 'pids.txt'), 'a') as f:
            f.write('%d\n' % p.pid)
        self.boots.append(tag)
        return p

    def shot(self, name):
        return q.shot(self.qmp, os.path.join(self.shots, name + '.png'), os.path.join(self.dir, 'g.ppm'))

    def boot_menu(self):
        """Vista and 7: Windows Boot Manager's menu, or its Advanced Boot
        Options, which xHCI98's 64-bit images open at every start (their
        test-signing preparation used F8). Read by the grey title band on
        a black screen and the grey bar of the highlighted first entry: a
        bar that reaches the right half is the Boot Manager's single
        system, taken with Enter; a short one Advanced Boot Options, walked
        to its last entry. Returns True when keys were sent."""
        try:
            s = q.grab(self.qmp, os.path.join(self.dir, 'g.ppm'))
        except Exception:
            return False
        if s.w != 1024 or s.h != 768:
            return False

        def grey(c):
            return 170 <= c[0] <= 210 and abs(c[0] - c[2]) < 8 and abs(c[0] - c[1]) < 8
        if not (grey(s.px(312, 25)) and max(s.px(8, 384)) < 16):
            return False
        def bar(scr):
            for y in range(150, scr.h - 120, 2):
                if sum(1 for x in range(40, 180, 2) if grey(scr.px(x, y))) >= 60:
                    return y
            return -1
        y0 = bar(s)
        if not 150 <= y0 <= 200:
            return False
        self.shot('bootmenu-%d' % len(self.boots))
        if grey(s.px(600, y0)):
            q.send_chord(self.qmp, 'ret')
            self.note('boot menu on the screen: Enter (screen bootmenu-%d)' % len(self.boots))
            time.sleep(5)
            return True

        # Advanced Boot Options: Down until the highlight stops moving or
        # wraps to the top (then Up once), which is the last entry, "Start
        # Windows Normally"; then Enter.
        y0 = bar(s)
        downs = 0
        for _ in range(16):
            q.send_chord(self.qmp, 'down')
            time.sleep(0.8)
            y = bar(q.grab(self.qmp, os.path.join(self.dir, 'g.ppm')))
            downs += 1
            if y < y0:
                q.send_chord(self.qmp, 'up')
                time.sleep(0.8)
                break
            if y == y0:
                break
            y0 = y
        self.shot('bootmenu-%d-chosen' % len(self.boots))
        q.send_chord(self.qmp, 'ret')
        self.note('Advanced Boot Options on the screen: Down %d times to the last entry, Enter '
                  '(screens bootmenu-%d)' % (downs, len(self.boots)))
        time.sleep(5)
        return True

    def wait_desktop(self, proc, minimum, maximum):
        t = time.time()
        while time.time() - t < minimum:
            if proc.poll() is not None:
                return False
            time.sleep(3)
            if self.p['board'] == 'i440' and self.p['watch'] == 'nt6':
                self.boot_menu()
        while time.time() - t < maximum:
            if proc.poll() is not None:
                return False
            if self.p['board'] == 'i440' and self.p['watch'] == 'nt6' and self.boot_menu():
                continue
            if q.settled(self.qmp, os.path.join(self.dir, 'g.ppm'), 8):
                return True
        return True

    def run_box(self, text):
        self.run_box_keys(text, 'ret')

    def run_box_keys(self, text, chord):
        q.send_chord(self.qmp, 'esc')
        time.sleep(2)
        q.send_chord(self.qmp, 'meta_l-r', self.layout)
        time.sleep(5)
        q.send_text(self.qmp, text, self.layout)
        time.sleep(1)
        q.send_chord(self.qmp, chord, self.layout)

    def elevated(self, text):
        """The command typed elevated: on Vista and 7 into the Start menu's
        search, Ctrl+Shift+Enter and the consent answered (as run_e0.py);
        on 8.1 into the administrator's command prompt of Win+X, A; on 10
        through PowerShell's Start-Process -Verb RunAs typed into Run."""
        how = self.p['elevate']
        q.send_chord(self.qmp, 'esc')
        time.sleep(2)
        if how.startswith('start-'):
            q.send_chord(self.qmp, 'meta_l')
            time.sleep(5)
            q.send_text(self.qmp, text, self.layout)
            time.sleep(3)
            q.send_chord(self.qmp, 'ctrl-shift-ret')
            time.sleep(12)
            self.shot('setup-consent')
            q.send_chord(self.qmp, how.split('-', 1)[1], self.layout)
            return
        if how == 'winx':
            q.send_chord(self.qmp, 'meta_l-x', self.layout)
            time.sleep(5)
            q.send_chord(self.qmp, 'a', self.layout)
        elif how == 'runbox':
            # Run's own elevation: the line typed into Run as cmd /c and
            # taken with Ctrl+Shift+Enter. Under TCG the consent comes 20 s
            # to a minute or more after it, so it is answered every 15 s
            # until the set-up speaks on COM1 (Alt+Y does nothing where no
            # consent is open); answered once at 12 s, as tried before, it
            # was missed. Keys sent while the shell is still starting are
            # lost (the Run box then holds only its last entry), so Run is
            # opened after a further wait, its field cleared, and the whole
            # attempt made again, up to three times.
            serial = os.path.join(self.dir, 'serial-setup.log')
            for attempt in range(3):
                time.sleep(60 if attempt == 0 else 10)
                q.send_chord(self.qmp, 'esc')
                time.sleep(2)
                q.send_chord(self.qmp, 'meta_l-r', self.layout)
                time.sleep(15)
                q.send_chord(self.qmp, 'ctrl-a', self.layout)
                time.sleep(1)
                q.send_chord(self.qmp, 'delete', self.layout)
                time.sleep(1)
                q.send_text(self.qmp, 'cmd /c ' + text, self.layout)
                time.sleep(2)
                self.shot('setup-run-%d' % attempt)
                q.send_chord(self.qmp, 'ctrl-shift-ret', self.layout)
                t = time.time()
                i = 0
                while time.time() - t < 150:
                    time.sleep(15)
                    if any(l.startswith('R SETUP') for l in q.serial_lines(serial, 'R ')):
                        self.note('setup: Run with Ctrl+Shift+Enter, attempt %d; consent answered %d times; '
                                  'the set-up spoke after %d s' % (attempt + 1, i, time.time() - t))
                        return
                    self.shot('setup-consent-%d-%d' % (attempt, i))
                    q.send_chord(self.qmp, 'alt-y', self.layout)
                    i += 1
                self.note('setup: Run with Ctrl+Shift+Enter, attempt %d: no set-up line in 150 s' % (attempt + 1))
            return
        elif how == 'vbs':
            # The shell's own "runas" verb, asked by RELEV.VBS under
            # wscript (which starts in seconds where PowerShell takes
            # minutes under TCG); the consent answered as below.
            drive, arg = text.split(':', 1)[0], text.split()[-1]
            self.run_box('wscript %s:\\RELEV.VBS %s:\\RSETUP.CMD %s' % (drive, drive, arg))
            time.sleep(20)
            for i in range(4):
                self.shot('setup-consent-%d' % i)
                q.send_chord(self.qmp, 'alt-y', self.layout)
                time.sleep(20)
            return
        else:
            # 10: PowerShell's Start-Process -Verb RunAs typed into Run, the
            # consent answered; the script runs in a window of its own.
            drive, arg = text.split(':', 1)[0], text.split()[-1]
            self.run_box('powershell -c start-process %s:\\RSETUP.CMD -argumentlist %s -verb runas' % (drive, arg))
            # PowerShell takes a minute or more to start under TCG: the
            # consent is answered at 45 s and again every 25 s, four times
            # (Alt+Y does nothing where no consent is open).
            time.sleep(45)
            for i in range(4):
                self.shot('setup-consent-%d' % i)
                q.send_chord(self.qmp, 'alt-y', self.layout)
                time.sleep(25)
            return
        time.sleep(12)
        self.shot('setup-consent')
        q.send_chord(self.qmp, 'alt-y', self.layout)
        time.sleep(12)
        self.shot('setup-cmd')
        q.send_text(self.qmp, text, self.layout)
        time.sleep(1)
        q.send_chord(self.qmp, 'ret')

    def wait_off(self, proc, seconds=600):
        """Waits for the guest to switch off. 2000 under the Standard PC HAL
        stops at "It is now safe to turn off your computer": ended once its
        screen and disk are still (as run_e0.py)."""
        t = time.time()
        last = None
        quiet = 0
        while time.time() - t < seconds:
            if proc.poll() is not None:
                return True
            time.sleep(5)
            if self.p.get('host_poweroff') and time.time() - t > 45:
                try:
                    w = [d['stats']['wr_operations'] for d in q.qmp(self.qmp, 'query-blockstats')
                         if d.get('device') == 'hd0' or d.get('qdev', '').endswith('hd0')][0]
                except Exception:
                    w = None
                if w is not None and w == last and q.settled(self.qmp, os.path.join(self.dir, 'g.ppm'), 5):
                    quiet += 1
                else:
                    quiet = 0
                last = w
                if quiet >= 4:
                    self.shot('poweroff-%d' % len(self.boots))
                    q.stop_qemu(proc, self.qmp)
                    self.note('guest still after its shut down: QEMU ended by the host')
                    return True
        return proc.poll() is not None

    def signing_ignore(self):
        """XP: the unsigned-driver policy set to Ignore through System
        Properties, Hardware, Driver Signing (run_e0.py's signing_ignore,
        after xHCI98's xp-signing-ignore step)."""
        q.send_chord(self.qmp, 'meta_l-r', self.layout)
        time.sleep(5)
        q.send_text(self.qmp, 'sysdm.cpl', self.layout)
        time.sleep(1)
        q.send_chord(self.qmp, 'ret')
        time.sleep(15)
        q.send_chord(self.qmp, 'ctrl-tab')
        time.sleep(2)
        q.send_chord(self.qmp, 'ctrl-tab')
        time.sleep(3)
        self.shot('setup-sig-1')
        q.send_chord(self.qmp, 'alt-s', self.layout)
        time.sleep(6)
        q.send_chord(self.qmp, 'alt-i', self.layout)
        time.sleep(2)
        self.shot('setup-sig-2')
        q.send_chord(self.qmp, 'ret')
        time.sleep(3)
        q.send_chord(self.qmp, 'ret')
        time.sleep(3)
        self.shot('setup-sig-3')
        self.note('setup: driver signing set to Ignore through System Properties (screens setup-sig-1 to 3)')

    def setup_boot(self):
        proc = self.start('setup')
        serial = os.path.join(self.dir, 'serial-setup.log')
        try:
            self.wait_desktop(proc, 120 if self.p['watch'] == 'xp' else 240, 1200)
            w = screens.Watcher(self.qmp, self.layout, 'xp', self.shots, self.note)
            w.prefix = 'setup-'
            if self.p['watch'] == 'xp':
                self.note('setup: ' + w.cancel_fnh())
            self.shot('setup-desktop')
            ok = False
            for letter in ('D', 'E', 'F'):
                cmd = '%s:\\RSETUP.CMD %s' % (letter, letter)
                if self.p.get('signing_ignore') and self.p.get('host_poweroff'):
                    cmd += ' ignore'
                if self.p.get('elevate'):
                    self.elevated(cmd)
                else:
                    self.run_box(cmd)
                t = time.time()
                while time.time() - t < 120:
                    if any(l.startswith('R SETUP') for l in q.serial_lines(serial, 'R ')):
                        break
                    time.sleep(3)
                if any(l.startswith('R SETUP OK') for l in q.serial_lines(serial, 'R ')):
                    ok = True
                    break
                self.shot('setup-try-%s' % letter)
                if self.p.get('elevate') == 'winx':
                    q.send_text(self.qmp, 'exit', self.layout)
                    q.send_chord(self.qmp, 'ret')
                    time.sleep(3)
            self.shot('setup-done')
            if not ok:
                raise RuntimeError('RSETUP did not say OK on COM1')
            self.note('setup: poller set up')
            if self.p.get('signing_ignore') and not self.p.get('host_poweroff'):
                self.signing_ignore()
            if self.p.get('host_poweroff'):
                pass    # RSETUP.CMD switches 2000 off itself
            else:
                self.run_box('shutdown -s -f -t 0')
            if not self.wait_off(proc):
                raise RuntimeError('the guest did not switch off after the set-up')
            self.note('setup: switched off')
        finally:
            q.stop_qemu(proc, self.qmp)

    # ------------------------------------------------------------ devices

    def plug(self, what):
        if what in self.plugged or what not in DEVICES:
            return
        d = DEVICES[what]
        args = {'driver': d['driver'], 'id': d['id'], 'bus': d.get('bus', 'xh.0'), 'port': d['port']}
        if self.hub and 'bus' not in d:
            args['port'] = HUB_PORTS[what]
            if what == 'stick' and not self.usb3:
                args['port'] = HUB_PORT_STICK_HS
        if what == 'kbd':
            args['display'] = 'rvga'
        if what == 'stick':
            q.qmp(self.qmp, 'blockdev-add', {'node-name': 'rstk', 'driver': 'qcow2',
                                             'file': {'driver': 'file', 'filename': self.stick}},
                  allow_error=True)
            args.update({'drive': 'rstk', 'removable': True, 'serial': 'RDCUSTICK001'})
        r = q.qmp(self.qmp, 'device_add', args, allow_error=True)
        self.plugged.add(what)
        time.sleep(2)
        self.note('plugged %s (%s): %s' % (what, r, q.hmp(self.qmp, 'info usb').strip().replace('\r\n', ' / ')))

    def unplug(self, what):
        d = DEVICES[what]
        q.qmp(self.qmp, 'device_del', {'id': d['id']}, allow_error=True)
        t = time.time()
        while time.time() - t < 30 and d['id'] in q.hmp(self.qmp, 'info usb'):
            time.sleep(1)
        self.plugged.discard(what)
        self.note('unplugged %s: %s' % (what, q.hmp(self.qmp, 'info usb').strip().replace('\r\n', ' / ')))

    def type_kbd(self, check, letter):
        """A line typed into Start, Run through the USB keyboard alone (it
        is bound to the display; send-key reaches only the PS/2 keyboard),
        as run_e0.py types it."""
        token = 'K%06d' % random.randrange(10 ** 6)
        self.tokens[check] = token
        time.sleep(5)
        self.shot('%s-0' % check)
        for attempt in (1, 2):
            q.console_chord(self.qmp, 'rvga', 'esc', self.layout)
            time.sleep(2)
            q.console_chord(self.qmp, 'rvga', 'meta_l-r', self.layout)
            time.sleep(6)
            self.shot('%s-run-%d' % (check, attempt))
            q.console_text(self.qmp, 'rvga', '%s:\\RKBD.CMD %s' % (letter, token), self.layout)
            time.sleep(1)
            self.shot('%s-typed-%d' % (check, attempt))
            q.console_chord(self.qmp, 'rvga', 'ret', self.layout)
            t = time.time()
            while time.time() - t < 60:
                if any(l == 'R KBD ' + token for l in q.serial_lines(self.serial, 'R ')):
                    self.note('%s: token %s typed with the USB keyboard arrived (try %d)' % (check, token, attempt))
                    return
                time.sleep(3)
        self.note('%s: token %s not seen on COM1 after two tries' % (check, token))

    def move(self, check, absolute):
        """The USB mouse (relative motion) or tablet (absolute positions)
        moved with input-send-event; QEMU's list of mice says which device
        is active; the screen read before and after."""
        mice = q.hmp(self.qmp, 'info mice').strip()
        a = self.shot('%s-a' % check)
        if absolute:
            for x, y in ((6000, 6000), (12000, 9000), (20000, 14000), (26000, 20000)):
                q.qmp(self.qmp, 'input-send-event', {'events': [
                    {'type': 'abs', 'data': {'axis': 'x', 'value': x}},
                    {'type': 'abs', 'data': {'axis': 'y', 'value': y}}]})
                time.sleep(0.5)
        else:
            sign = -1 if len(self.mouse) % 2 else 1
            for _ in range(10):
                q.qmp(self.qmp, 'input-send-event', {'events': [
                    {'type': 'rel', 'data': {'axis': 'x', 'value': 15 * sign}},
                    {'type': 'rel', 'data': {'axis': 'y', 'value': 10 * sign}}]})
                time.sleep(0.15)
        time.sleep(2)
        b = self.shot('%s-b' % check)
        n, box = (q.screen_diff(a, b) if a and b else (-1, None))
        self.mouse[check] = {'info_mice': mice, 'pixels_changed': n, 'box': box}
        self.note('%s: info mice [%s]; screen changed in %s pixels, box %s' % (
            check, mice.replace('\r\n', ' / '), n, box))

    # ------------------------------------------------------------ the leg

    def before_poller(self, w, tag, elapsed):
        self.note('before the poller: ' + w.cancel_fnh(2))

    def boot_watcher(self, tag):
        w = screens.Watcher(self.qmp, self.layout, self.p['watch'], self.shots, self.note)
        w.prefix = tag + '-'
        return w

    def stop_after_boot(self):
        return False

    def leg(self):
        mode = self.p['watch']
        for k in range(1, getattr(self, 'max_boots', 6) + 1):
            tag = 'b%d' % k
            self.renesas_off = False
            self.serial = os.path.join(self.dir, 'serial-%s.log' % tag)
            # The start after phase 2's restart has no USB 3 ports, so the
            # stick comes up at High Speed.
            self.usb3 = not self.phase_seen(2)
            proc = self.start(tag)
            t_start = time.time()
            w = self.boot_watcher(tag)
            seen = 0
            booted = False
            t = time.time()
            last_look = 0
            ended_by = 'qemu exit'
            final = None
            try:
                while proc.poll() is None:
                    lines = q.serial_lines(self.serial, 'R ')
                    for l in lines[seen:]:
                        if l.startswith('R BOOT') and not booted:
                            booted = True
                            self.boot_times[tag] = round(time.time() - t_start)
                        self.on_line(l, w)
                    seen = len(lines)
                    # A guest that has asked to stop can close QMP at any time.
                    if any(l.startswith('R POWEROFF') for l in lines):
                        t_off = time.time()
                        self.wait_off(proc)
                        self.note('%s: off %d s after POWEROFF' % (tag, time.time() - t_off))
                        ended_by = 'poweroff'
                        break
                    if any(l.startswith('R RESTART') for l in lines):
                        t_off = time.time()
                        ok = self.wait_off(proc)
                        self.note('%s: QEMU ended %d s after RESTART (reboot=shutdown): %s' % (
                            tag, time.time() - t_off, ok))
                        ended_by = 'restart'
                        break
                    nt6_i440 = self.p['board'] == 'i440' and self.p['watch'] == 'nt6'
                    if not booted and nt6_i440 and time.time() - last_look > 8:
                        self.boot_menu()
                    if time.time() - last_look > 8:
                        if mode == 'xp' and not booted and time.time() - t > 90:
                            self.before_poller(w, tag, time.time() - t)
                        else:
                            w.fnh = self.quiet_done or self.install_seen()
                            w.look()
                        last_look = time.time()
                    if not booted and time.time() - t > 1800:
                        self.shot('%s-noboot' % tag)
                        self.note('%s: no BOOT line in 1800 s' % tag)
                        ended_by = 'no boot'
                        break
                    if time.time() - t > 3 * 3600:
                        self.note('%s: 3 h deadline' % tag)
                        ended_by = 'deadline'
                        break
                    if getattr(self.a, 'renesas', None) and time.time() - t > 900:
                        self.note('%s: Renesas probe deadline' % tag)
                        ended_by = 'deadline'
                        break
                    time.sleep(2)
            except (ConnectionError, q.QmpError) as e:
                # The poller can finish while a dialog is being answered.
                # Let the process exit before reading its final COM1 lines.
                try:
                    rc = proc.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    raise e from None
                if rc != 0:
                    self.note('%s: QEMU exited with code %s during a QMP operation' % (tag, rc))
                    raise
                final = q.serial_lines(self.serial, 'R ')
                if not any(l in ('R POWEROFF', 'R RESTART') or l.startswith('R END') for l in final):
                    raise
                self.note('%s: QMP operation ended as QEMU exited: %s' % (tag, e))
            finally:
                # A host cleanup can exit QEMU with code 0 too.
                guest_exit = proc.poll()
                if guest_exit is None:
                    self.shot('%s-end' % tag)
                q.stop_qemu(proc, self.qmp)
            if ended_by == 'qemu exit':
                if final is None:
                    final = q.serial_lines(self.serial, 'R ')
                tail = final[seen:]
                for line in tail:
                    self.note('guest: ' + line)
                if 'R POWEROFF' in final:
                    ended_by = 'poweroff'
                elif 'R RESTART' in tail:
                    ended_by = 'restart'
            self.renesas_off = ended_by == 'poweroff' and guest_exit == 0
            self.note('boot %s ended (%s, exit %s)' % (tag, ended_by, proc.returncode))
            if self.ended() or self.stop_after_boot() or ended_by in ('no boot', 'deadline'):
                return self.ended()
        return False

    def on_line(self, l, w):
        self.note('guest: ' + l)
        parts = l.split()
        if l == 'R WANT route-action':
            trace = os.path.join(self.dir, 'qemu-%s.err' % self.boots[-1])
            self.route_mark = (self.boots[-1], os.path.getsize(trace))
        elif l == 'R WANT route-end':
            trace = os.path.join(self.dir, 'qemu-%s.err' % self.boots[-1])
            self.route_end = os.path.getsize(trace)
        elif l.startswith('R WANT quiet'):
            if self.p['watch'] == 'xp':
                self.note('quiet: ' + w.cancel_fnh())
            if self.p.get('desktop_first'):
                q.send_chord(self.qmp, 'meta_l-d', self.layout)
                self.note('quiet: Win+D, the desktop over the Start screen')
            self.quiet_done = True
        elif l == 'R WANT flapstart':
            self.flapper = Flapper(self.qmp, self.note)
            self.flapper.start()
            self.note('flap: started (one transition every %.2f s)' % FLAP_STEP)
        elif l == 'R WANT flapstop':
            f = getattr(self, 'flapper', None)
            if f:
                f.stop()
                self.note('flap: stopped after %d transitions%s' % (
                    len(f.events), (', error: ' + f.error) if f.error else ''))
                self.flap_error = f.error
                self.flapper = None
        elif l.startswith('R WANT plug '):
            self.plug(parts[3])
        elif l.startswith('R WANT unplug '):
            self.unplug(parts[3])
        elif l.startswith('R WANT type '):
            self.type_kbd(parts[3], parts[4] if len(parts) > 4 else 'D')
        elif l.startswith('R WANT move '):
            self.move(parts[3], False)
        elif l.startswith('R WANT tmove '):
            self.move(parts[3], True)

    def all_lines(self):
        out = []
        for tag in self.boots:
            out += q.serial_lines(os.path.join(self.dir, 'serial-%s.log' % tag), 'R ')
        return out

    def phase_seen(self, n):
        return any(l.startswith('R PHASE %d' % n) for l in self.all_lines())

    def ended(self):
        return any(l.startswith('R END') for l in self.all_lines())

    def install_seen(self):
        return any(l.startswith('R EXIT install') for l in self.all_lines())

    # ------------------------------------------------------------ record

    def logs(self, tags=None):
        out = {}
        for tag in self.boots if tags is None else tags:
            try:
                with open(os.path.join(self.dir, 'serial-%s.log' % tag), 'rb') as f:
                    text = f.read().decode('latin-1')
            except OSError:
                continue
            cur = None
            buf = []
            for raw in text.split('\n'):
                line = raw.rstrip('\r')
                if line.startswith('R LOG-BEGIN '):
                    cur = line.split(' ', 2)[2].strip()
                    buf = []
                elif line.startswith('R LOG-END ') and cur:
                    name = cur
                    i = 2
                    while name in out:
                        name = '%s#%d' % (cur, i)
                        i += 1
                    out[name] = '\n'.join(buf)
                    cur = None
                elif cur is not None:
                    buf.append(line.replace('\x00', ''))
        return out

    def finish(self):
        logs = self.logs()
        d = os.path.join(self.dir, 'logs')
        os.makedirs(d, exist_ok=True)
        for k, v in logs.items():
            with open(os.path.join(d, k.replace('#', '_') + '.txt'), 'w', encoding='latin-1') as f:
                f.write(v)
        want = q.sha256_file(os.path.join(self.medium, 'RDATA', 'RAND.BIN'))
        back = {}
        for n in ('RAND1.BIN', 'RAND2.BIN'):
            try:
                b = q.fat_read_file(self.qimg, self.stick, n, self.dir)
            except Exception as e:
                b = None
                self.note('stick read-back of %s failed: %s' % (n, e))
            back[n] = None if b is None else hashlib.sha256(b).hexdigest()
        dbg = {}
        intr = []
        for tag in self.boots:
            p = os.path.join(self.dir, 'debugcon-%s.log' % tag)
            try:
                with open(p, 'rb') as f:
                    text = f.read().decode('latin-1')
            except OSError:
                continue
            lines = [l for l in text.splitlines() if l.strip()]
            notes = interrupt_notes(text)
            if notes:
                intr.append((tag, notes))
            dbg[tag] = {'lines': len(lines),
                        'rdcuxhci_lines': sum(1 for l in lines if 'rdcuxhci' in l),
                        'error_like': [l for l in lines if any(w in l.lower() for w in
                                       ('error', 'fail', 'timeout', 'timed out', 'refus', 'stall'))][:60]}
        rec = {
            'guest': self.a.guest, 'name': self.a.name or self.a.guest, 'system': self.p['name'],
            'base': self.a.base, 'qemu': q.qemu_version(self.qemu), 'package': os.path.abspath(self.a.package),
            'package_files': self.pkg_hashes, 'boots': self.boots, 'boot_to_poller_s': self.boot_times,
            'seconds': round(time.time() - self.t0), 'lines': self.all_lines(),
            'kbd_tokens': self.tokens, 'mouse': self.mouse,
            'rand_sha256': want, 'stick_readback_sha256': back, 'debugcon': dbg,
            'qemu_args': self.qemu_args('<tag>'),
            'uninstall_mode': self.a.uninstall, 'snap_diff': snap_diff(logs),
            'inf_values': getattr(self.a, 'inf_value', None) or [], 'interrupt': intr,
        }
        rep = logs.get('report-boot')
        if rep:
            notes = interrupt_notes(tree_report.xhci_log_text(rep))
            if notes:
                intr.append(('report-boot', notes))
        rec['interrupt'] = intr
        if getattr(self.a, 'renesas', None):
            rings = {}
            for tag in ('b1', 'b2'):
                path = os.path.join(self.dir, 'ring-%s.log' % tag)
                try:
                    with open(path, 'rb') as f:
                        rings[tag] = f.read().decode('latin-1')
                except FileNotFoundError:
                    pass
            cold = self.logs(('b2',))
            lines = q.serial_lines(os.path.join(self.dir, 'serial-b2.log'), 'R ')
            rec['renesas_check'] = renesas_verdict(
                self.a.renesas, self.a.xhci_id, cold.get('ctrl-boot', ''),
                cold.get('roothub-boot', ''), rings, lines)
            rec['renesas_notes'] = {tag: [line for line in ring.splitlines() if RENESAS_NOTE.search(line)]
                                    for tag, ring in rings.items()}
            if not getattr(self, 'renesas_off', False):
                rec['renesas_check'] = ('FAIL', 'cold-boot probe did not switch off cleanly')
            self.note('HOST CHECK Renesas %s %s' % rec['renesas_check'])
        expect = getattr(self.a, 'expect_delivery', None)
        if expect:
            after = [(t, n) for t, n in intr if t != 'setup']
            rec['interrupt_check'] = interrupt_verdict(after, expect)
            self.note('HOST CHECK intr-delivery %s %s' % rec['interrupt_check'])
        with open(os.path.join(self.dir, 'result.json'), 'w') as f:
            json.dump(rec, f, indent=1)
        self.note('record written: %s' % os.path.join(self.dir, 'result.json'))


SNAPS = ('uninstalled', 'afterrestart', 'cleaned', 'final')


def snap_diff(logs):
    """Each later snapshot of the system (RDCUDEV snap, and pnputil -e on
    Vista and later) against the one taken before the install: the lines
    that are new and the lines that went, by section. A service's line
    holds its state of the registry, so a changed value shows as one line
    gone and one new."""
    def lines(name):
        return set(l.strip() for l in logs.get(name, '').splitlines() if l.strip())
    out = {}
    for kind in ('snap', 'pnputil'):
        before = lines('%s-before' % kind)
        if not before:
            continue
        for s in SNAPS:
            now = lines('%s-%s' % (kind, s))
            if not now:
                continue
            out['%s-%s' % (kind, s)] = {'new': sorted(now - before), 'gone': sorted(before - now)}
    return out


def route_state(data):
    """Last observed XUSB2PR bit and connector owner in a model trace."""
    writes = re.findall(rb'usb_xhci_psw XUSB2PR=0x([0-9a-f]+)', data)
    owners = re.findall(rb'usb_ehci_mux port 0 -> (partner|ehci)', data)
    return (int(writes[-1], 16) & 1 if writes else None,
            owners[-1] if owners else None)


REPORT_END = 'End of the report.'
LOG_POINTER = 'The driver log is in the USB host controllers part above.'


def report_parts(text):
    """Read the head, controllers and tree around the ordered section headings."""
    m = re.match(r"(?ms)\A(.*?)^USB host controllers \(\d+\)\r?\n(.*?)"
                 r"^Setup's log\r?\n.*?^The device tree\r?\n(.*)", text)
    return m.groups() if m else ('', '', '')


def complete_report(text):
    return text.rstrip('\r\n').splitlines()[-1:] == [REPORT_END]


def report_title(head):
    return re.match(r'^RDC USB Tree [^\r\n]+ - report\r?\n', head) is not None


def failed_report_missing(text):
    head, controllers, tree = report_parts(text)
    missing = [w for part, words in (
        (controllers, ('Problem code:  10', 'Resources:', 'Start failure: another step of the start failed.',
                       'RdcUsbQemuStartFailLate', 'rdcuxhci driver log',
                       'The log cannot be read while the controller is not started')),
        (tree, ('(rdcuxhci)  not started (Code 10)', 'Driver log (rdcuxhci)', LOG_POINTER)),
    ) for w in words if w not in part]
    if not report_title(head):
        missing.append('report head or ordered section headings')
    if 'Made by: /report' not in head.splitlines():
        missing.append('Made by: /report')
    if not complete_report(text):
        missing.append(REPORT_END)
    return missing


def check_fail_start(r, tree):
    """Design record 0261: the record in the controller's driver key read
    whole from rdcudev's dump, field by field, the failed one and then the
    cleared one; with the Tree, both reports made, the first listing the
    controller as not started with the record, the second listing it
    running. The failures, as host check lines."""
    logs = r.logs()
    lines = r.all_lines()
    ver = sfr.repo_version(os.path.join(HERE, '..', '..', '..'))
    out = []
    bad = sfr.check_failed_test(sfr.parse(sfr.from_rdcudev(logs.get('ctrl-failstart', ''))), ver)
    if bad:
        out.append('HOST CHECK failstart record: %s' % '; '.join(bad))
    bad = sfr.check_cleared(sfr.parse(sfr.from_rdcudev(logs.get('ctrl-failstart-cleared', ''))), ver)
    if bad:
        out.append('HOST CHECK failstart cleared record: %s' % '; '.join(bad))
    if tree:
        for tag in ('report-failstart', 'collect-failstart'):
            miss = failed_report_missing(logs.get(tag, ''))
            if miss:
                out.append('HOST CHECK %s: %s' % (tag, '; '.join(miss)))
        for tag in ('report-failstart', 'report-failstart-cleared', 'collect-failstart'):
            if 'R EXIT %s 0' % tag not in lines:
                out.append('HOST CHECK %s: the Tree did not end 0' % tag)
        rep = logs.get('report-failstart-cleared', '')
        head, controllers, device_tree = report_parts(rep)
        if (not report_title(head) or 'Made by: /report' not in head.splitlines() or not complete_report(rep) or
                'rdcuxhci driver log' not in controllers or '(rdcuxhci)  not started' in device_tree or
                any(w not in device_tree for w in ('Driver log (rdcuxhci)', LOG_POINTER, 'Root hub'))):
            out.append('HOST CHECK report-failstart-cleared: missing complete report of the running controller')
        for name in ('failstart-login-nofile', 'failstart-cleared-nofile', 'failstart-collect-refused'):
            if 'R CHECK %s PASS' % name not in lines or 'R CHECK %s FAIL' % name in lines:
                out.append('HOST CHECK %s not passed' % name)
        exits = [line for line in lines if line.startswith('R EXIT collect-refused ')]
        if (len(exits) != 1 or not re.fullmatch(r'R EXIT collect-refused -?[1-9][0-9]*', exits[0]) or
                'Unknown switch' not in logs.get('collect-refused', '')):
            out.append('HOST CHECK failstart-collect-refused: expected Unknown switch and a nonzero exit')
    return out


def check_route_action(r, action):
    """Only use the trace for the action's boot and the bracket it marked."""
    mark = getattr(r, 'route_mark', None)
    serial = r.all_lines()
    logs = r.logs()
    before = logs.get('ctrl-boot', '')
    after = logs.get('ctrl-route-after', '')
    rc = any(line in ('R EXIT route-%s 0' % action, 'R EXIT route-%s 3' % action)
             for line in serial)
    result = {'marker': mark, 'checks': {}}
    checks = result['checks']
    checks['marked'] = mark is not None and 'R END route-' + action in serial
    if not checks['marked']:
        return result
    tag, offset = mark
    with open(os.path.join(r.dir, 'qemu-%s.err' % tag), 'rb') as trace:
        pre = trace.read(offset)
        end = getattr(r, 'route_end', None)
        if action in ('disable', 'remove') and (end is None or end < offset):
            checks['closed-bracket'] = False
            return result
        post = trace.read() if end is None else trace.read(end - offset)
    if action == 'failed-start':
        got_partner = re.search(rb'usb_ehci_mux port 0 -> partner', pre)
        checks['after-route-switch'] = bool(got_partner and any(
            int(value, 16) & 1 for value in re.findall(
                rb'usb_xhci_psw XUSB2PR=0x([0-9a-f]+)', pre)))
        checks['restored-by-failed-start'] = bool(got_partner and
            route_state(pre[got_partner.end():]) == (0, b'ehci'))
        checks['start-failed'] = ('R EXIT route-armed 0' in serial and
            bool(re.search(r'^\s*service\s*=\s*rdcuxhci\s*$', before, re.I | re.M)) and
            bool(re.search(r'\bproblem\s*=?\s*10\b', before, re.I)))
        return result
    checks['routed-at-marker'] = route_state(pre) == (1, b'partner')
    checks['restored-in-bracket'] = route_state(post) == (0, b'ehci')
    checks['started-before'] = (bool(re.search(r'^\s*service\s*=\s*rdcuxhci\s*$', before, re.I | re.M))
                                and bool(re.search(r'\bproblem\s*=?\s*0\s+\(started\)', before, re.I)))
    if action == 'disable':
        checks['disabled'] = rc and bool(re.search(r'\bproblem\s*=?\s*22\b', after, re.I))
    elif action == 'remove':
        checks['removed'] = rc and 'no present device starts with ' in after
    else:
        checks['shutdown'] = 'R POWEROFF' in serial and r.renesas_off
    return result


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--guest', required=True, choices=sorted(PROFILES))
    ap.add_argument('--base', required=True, help='the installed system image, only read')
    ap.add_argument('--package', required=True, help="make-package.ps1's output folder")
    ap.add_argument('--tool', required=True, help="build-rdcudev.cmd's output folder")
    ap.add_argument('--work', required=True, help='the working folder; <work>/<name> must not exist')
    ap.add_argument('--name', help='the reading folder name (default: the profile)')
    ap.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    ap.add_argument('--port', type=int, help='QMP port (VNC on the next one)')
    ap.add_argument('--setup-only', action='store_true',
                    help='the set-up start alone, for a control read by again_rdcu.py with nothing installed')
    ap.add_argument('--uninstall', choices=['remove', 'restore'], default='remove',
                    help="phase 3's uninstall: the device removed (default), or Windows' own usbxhci.inf "
                         "put back on the controller first (8.1 and 10)")
    ap.add_argument('--elevate', choices=['start-alt-c', 'start-alt-y', 'winx', 'runas', 'vbs', 'runbox'],
                    help="the set-up start's way to an elevated prompt, in place of the profile's")
    ap.add_argument('--usb3-hub', action='store_true',
                    help='the devices behind a model of a USB 3 hub (a QEMU build with usb-hub3 and '
                         'qemu-xhci x-split-ports; see HUB_DEVICES)')
    ap.add_argument('--device', action='append',
                    help="one more QEMU -device at every start, as a second device on the controller's "
                         "interrupt line (repeatable)")
    ap.add_argument('--xhci-props',
                    help="properties added to the controller's -device, as a QEMU model's own "
                         "(x-legsup=bios, x-pci-device-id=0x9cb1, msi=off)")
    ap.add_argument('--xhci-id',
                    help='the controller hardware id the guest scripts install on and read, where '
                         '--xhci-props gives it another identity (as PCI\\VEN_8086&DEV_9CB1)')
    ap.add_argument('--xhci-root', action='store_true',
                    help='q35 boards: the controller at 00:14.0 on the root bus, not behind a root port')
    ap.add_argument('--piix-ide', action='store_true',
                    help='q35 profiles: the disk and the medium on a piix3-ide at 00:1e.0, for a base '
                         'installed on the i440FX machine with an IDE disk')
    ap.add_argument('--inf-value', action='append', metavar='NAME=VALUE',
                    help="a driver-key value set in the medium's rdcuxhci.inf (repeatable), e.g. "
                         "RdcUsbInterruptMode=4; the catalog no longer covers the INF")
    ap.add_argument('--tree', metavar='RDCUTR32.EXE',
                    help="the USB Tree put on the medium; phase 2 sends its /report as report-boot; "
                         "--expect-delivery reads its controllers part beside port 0xE9")
    ap.add_argument('--expect-delivery', choices=sorted(DELIVERY) + ['refused'],
                    help="the interrupt delivery every start after the install must log on port 0xE9 "
                         "(intr.delivery); needs the qemu flavour and RdcUsbLogDebugView=1")
    ap.add_argument('--qemu-arg', action='append',
                    help='one QEMU argument added before the controller at every start (repeatable): '
                         'a -global or -device of a model, which the controller may name')
    ap.add_argument('--renesas', choices=('norom', 'ready'),
                    help='XP cold-boot start check using a ROM-less model or a ready controller with the same PCI ID')
    ap.add_argument('--renesas-switch', default='x-renesas-cnr',
                    help='name of the model property that selects the ROM-less PCI device ID')
    ap.add_argument('--renesas-device', choices=('0014', '0015'), default='0014')
    ap.add_argument('--route-action', choices=('disable', 'remove', 'shutdown', 'failed-start'),
                    help='read the Intel fixture around one controller lifecycle action')
    ap.add_argument('--unsigned-package', dest='unsigned_package', action='store_true',
                    help='a package with no catalog or certificate (XP, whose set-up start sets unsigned drivers '
                         'to be installed): <package>\\x86 holds the build\'s rdcuxhci.inf, rdcuxhci.sys and '
                         'rdcuhlpr.sys as out\\wdm\\x86\\<flavour> gives them')
    ap.add_argument('--fail-start', action='store_true',
                    help="the test build's late start fault (RFAIL.REG) armed after the install: the controller "
                         "at Code 10, its RdcUsbStartFailure record and, with --tree, the Tree's report; then "
                         "the fault off, the controller disabled and enabled, and the record cleared "
                         "(RLEG.CMD, :failstart; design record 0261). Needs the qemu flavour's package")
    ap.add_argument('--disable-read', action='store_true',
                    help="phase 2 reads the controller's and root hub's Device Manager status with nothing, "
                         "a stick and a keyboard attached, and does Disable then Enable (RLEG.CMD, :dis)")
    ap.add_argument('--ehci-control', action='store_true',
                    help="with --disable-read: Windows' own EHCI (usb-ehci id ehc0, pass it with --device) gets a keyboard "
                         'too and its status and Disable are read, the control for the xHCI reading')
    ap.add_argument('--flap-read', action='store_true',
                    help="phase 2 runs a full-speed mouse that reconnects every 0.3 s and reads the tree, the "
                         "Tree's report and the driver's log through it, then a normal replug (RLEG.CMD, :flap)")
    a = ap.parse_args()
    if a.unsigned_package and a.guest != 'xp':
        ap.error('--unsigned-package is for the XP guest, whose set-up start sets the signing policy to Ignore')
    if a.fail_start and (a.route_action or a.disable_read or a.flap_read or a.renesas or a.setup_only):
        ap.error('--fail-start stands alone: no --route-action, --disable-read, --flap-read, --renesas '
                 'or --setup-only')
    if a.route_action:
        if a.usb3_hub:
            ap.error('--route-action cannot be combined with --usb3-hub (it redirects the route trace)')
        if a.setup_only or a.renesas or not a.xhci_id:
            ap.error('--route-action requires a modeled controller hardware ID and a normal boot')
        a.qemu_arg = (a.qemu_arg or []) + ['-trace', 'usb_xhci_psw', '-trace', 'usb_ehci_mux']
    if a.renesas:
        if a.guest != 'xp' or a.setup_only or a.xhci_id or a.usb3_hub or a.expect_delivery:
            ap.error('--renesas requires XP and supplies its own hardware ID and start expectation')
        if not re.fullmatch(r'[a-zA-Z][a-zA-Z0-9_-]*', a.renesas_switch):
            ap.error('--renesas-switch must be a QEMU property name')
        identity, props = renesas_model(a.renesas, a.renesas_switch, int(a.renesas_device, 16))
        reserved = {a.renesas_switch, 'x-pci-vendor-id', 'x-pci-device-id'}
        if any(p.partition('=')[0] in reserved for p in (a.xhci_props or '').split(',')):
            ap.error('--renesas supplies the model switch and PCI identity properties')
        a.xhci_id = identity
        a.xhci_props = ','.join(filter(None, (a.xhci_props, props)))
        a.inf_value = (a.inf_value or []) + ['RdcUsbLogDebugView=1']
        a.unsigned_package = True   # the XP setup selects Ignore for this test INF
    r = Reading(a)
    r.prepare()
    stacks = open(os.path.join(r.dir, 'stacks.txt'), 'w')
    faulthandler.dump_traceback_later(900, repeat=True, file=stacks)
    ok = False
    try:
        r.setup_boot()
        if a.setup_only:
            r.note('set-up start only (--setup-only): no phase run')
        else:
            if a.renesas:
                r.max_boots = 2
            ok = r.leg()
    except Exception as e:
        r.note('stopped: %s' % e)
    finally:
        r.finish()
    r.note('reading %s' % ('ended (END seen)' if ok else 'did not reach its end'))
    if not ok:
        return 1
    # A reading that ends is not a pass: any R CHECK ... FAIL from the guest,
    # or the host's interrupt check, makes it exit 2.
    fails = [l for l in r.all_lines() if l.startswith('R CHECK ') and len(l.split()) > 3 and l.split()[3] == 'FAIL']
    try:
        with open(os.path.join(r.dir, 'result.json')) as f:
            record = json.load(f)
    except Exception:
        record = {}
    ic = record.get('interrupt_check')
    if ic and ic[0] != 'PASS':
        fails.append('HOST CHECK intr-delivery FAIL')
    if getattr(r, 'flap_error', None):
        fails.append('HOST CHECK flap QMP error: %s' % r.flap_error)
    if a.route_action:
        route = check_route_action(r, a.route_action)
        record['route_action'] = route
        with open(os.path.join(r.dir, 'result.json'), 'w') as f:
            json.dump(record, f, indent=1)
        r.note('route %s: %s' % (a.route_action, route))
        if not all(route['checks'].values()):
            fails.append('HOST CHECK Intel route action FAIL')
    if a.fail_start:
        # Design record 0261: the leg's own end and every check it makes, so
        # no other phase's end passes it.
        lines = r.all_lines()
        want = ['failstart-code10', 'failstart-record', 'failstart-record-head', 'failstart-record-step',
                'failstart-record-text', 'failstart-restarted', 'failstart-record-cleared']
        if a.tree:
            want += ['failstart-tree-listed', 'failstart-tree-record', 'failstart-tree-detail',
                     'failstart-tree-cleared-report', 'failstart-tree-running',
                     'failstart-collect-made',
                     'failstart-collect-code', 'failstart-collect-record', 'failstart-collect-setup',
                     'failstart-collect-report', 'failstart-collect-pointer', 'failstart-collect-end']
        if 'R END failstart' not in lines:
            fails.append('HOST CHECK failstart end not seen')
        for name in want:
            if 'R CHECK %s PASS' % name not in lines:
                fails.append('HOST CHECK %s not passed' % name)
        fails += check_fail_start(r, bool(a.tree))
    if a.renesas and record.get('renesas_check', ['FAIL'])[0] != 'PASS':
        fails.append('HOST CHECK Renesas FAIL')
    if fails:
        r.note('%d check(s) FAIL, exit 2: %s' % (len(fails), ' / '.join(fails[:10])))
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main())
