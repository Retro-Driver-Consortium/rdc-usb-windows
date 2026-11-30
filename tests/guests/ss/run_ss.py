"""The SuperSpeed and UAS reading (README.md): the driver package installed
from its INF on an overlay of an installed Windows (2000 to 10), on QEMU's
qemu-xhci with SuperSpeed ports: a stick at SuperSpeed and, after a restart
with no SuperSpeed ports, at High Speed on the same connector, and a
mouse (a USB 2.0 device) on that connector's USB 2.0 half, their locations and
speeds compared; then, where Windows has its own UAS driver, a usb-uas
drive from power-on, its disk written and compared and the stream IDs of
its transfers taken from QEMU's own trace.

  python run_ss.py one --guest <profile> --base <image> --package <folder>
                       --tool <folder> --work <folder> [--port N] [--qemu <exe>]
  python run_ss.py summary --work <folder>

--package and --tool are tests/guests/rdcu-nt's (make-package.ps1's folder
and build-rdcudev.cmd's), --guest one of rdcu-nt/run_rdcu.py's profiles.

The boots, the poller, the dialogs, the install and the record are
tests/guests/rdcu-nt/run_rdcu.py's, imported, not copied; the guest's
phases are this folder's guest\\SLEG.CMD, put on the medium as RLEG.CMD,
with rdcu-nt's RLEG.CMD beside it as RLEG0.CMD for the install.
"""

import argparse
import hashlib
import json
import os
import random
import re
import shutil
import socket
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'rdcu-nt'))
import qemuguest as q      # noqa: E402
import run_rdcu            # noqa: E402
import ss_cases as cases   # noqa: E402

S_GUEST = os.path.join(HERE, 'guest')

# The mouse on bus port 4, the stick's port: QEMU puts a device that cannot
# run at SuperSpeed on the USB 2.0 half of that connector (qemu-xhci with
# p3=4: hw/usb/hcd-xhci.c numbers the USB 3 ports 1 to 4 and the USB 2.0
# ports 5 to 8, one of each per bus port).
run_rdcu.DEVICES['mouse4'] = dict(driver='usb-mouse', id='rmouse4', port='4')

CASE_GUESTS = {'2000', 'xp', 'vista', '7'}
RECOVERY_DISK = 'ruscdisk'
RECOVERY_BREAK = 'rigread'
RECOVERY_SUSPENDED = "blkdebug: Suspended request '%s'" % RECOVERY_BREAK
RECOVERY_RESUMED = "blkdebug: Resuming request '%s'" % RECOVERY_BREAK

# --real: a real device passed by QEMU's usb-host in place of the stick, by
# its vendor and product ids only (nothing else on the host is attached), on
# bus port 4, the stick's (README.md, "A real device"). Its guest side is
# guest\NLEG.CMD. Design record 0017 (rdc-usb-class-drivers), section 5.1:
# one plug at a time, no loops, and the host's libusb lines decide: only the
# exact IGNORED_LIBUSB line is counted apart, any other ends the reading.
REAL_DEVICES = {'rtl8157': (0x0BDA, 0x8157, 'Realtek RTL8157')}
REAL_ID = 'rrtl'
REAL_PORT = '4'
IGNORED_LIBUSB = 'libusb_kernel_driver_active: -12 [NOT_SUPPORTED]'

# QEMU's log trace backend lines (hw/usb/trace-events): the link state set
# on a port, and each transfer the controller starts with its stream ID.
LINK_RE = re.compile(r'usb_xhci_port_link\s+port (\d+), pls (\d+)')
XFER_RE = re.compile(r'usb_xhci_xfer_start\s+\S+: slotid (\d+), epid (\d+), streamid (\d+)')
USB_RE = re.compile(r'Device (\d+)\.(\d+), Port (\S+), Speed (\S+) Mb/s, Product (.*?)(?:, ID: (\S+))?\s*$')

DEBUG_PATTERNS = [
    ('speed-super', r'port speed decoded - superspeed'),
    ('speed-high', r'port speed decoded - high speed'),
    ('speed-full', r'port speed decoded - full speed'),
    ('port-reset', r'hcd: port reset, location/ok/speed'),
    ('streams-asked', r'hcd: streams asked'),
    ('streams-open', r'hcd: streams open, endpoint'),
    ('streams-refused', r'hcd: streams refused'),
]


# ---------------------------------------------------------------- parsers

def parse_usbinfo(text):
    """QEMU's "info usb": [{'bus', 'addr', 'port', 'mbps', 'product', 'id'}]."""
    out = []
    for line in text.splitlines():
        m = USB_RE.search(line.strip())
        if m:
            out.append({'bus': int(m.group(1)), 'addr': int(m.group(2)), 'port': m.group(3),
                        'mbps': m.group(4), 'product': m.group(5).strip(), 'id': m.group(6)})
    return out


def usb_of(text, did):
    return next((d for d in parse_usbinfo(text) if d['id'] == did), None)


def locations(show):
    """The "location = ..." values of an RDCUDEV show, in order."""
    out = []
    for line in show.splitlines():
        m = re.match(r'\s*location = (.*)$', line)
        if m:
            out.append(m.group(1).strip())
    return out


def stream_counts(text):
    """Transfers started per stream ID in a trace: {'xfers', 'stream_xfers',
    'streams', 'endpoints'}, endpoints the (slot, epid) that used a stream
    ID above 0."""
    n = s = 0
    ids = set()
    eps = set()
    for line in text.splitlines():
        m = XFER_RE.search(line)
        if not m:
            continue
        n += 1
        sid = int(m.group(3))
        if sid > 0:
            s += 1
            ids.add(sid)
            eps.add((int(m.group(1)), int(m.group(2))))
    return {'xfers': n, 'stream_xfers': s, 'streams': sorted(ids), 'endpoints': sorted(eps)}


def link_ports(text):
    """The QEMU ports a link state was set on, in order of first sight, with
    the states seen: [(port, [pls, ...])]."""
    seen = {}
    order = []
    for line in text.splitlines():
        m = LINK_RE.search(line)
        if m:
            p, v = int(m.group(1)), int(m.group(2))
            if p not in seen:
                seen[p] = []
                order.append(p)
            if v not in seen[p]:
                seen[p].append(v)
    return [(p, seen[p]) for p in order]


def debug_counts(text):
    return dict((k, len(re.findall(p, text))) for k, p in DEBUG_PATTERNS)


def libusb_lines(texts):
    """(ignored count, [other libusb lines]) over QEMU error output texts."""
    ignored, other = 0, []
    for text in texts:
        for line in text.splitlines():
            if 'libusb' not in line:
                continue
            if IGNORED_LIBUSB in line:
                ignored += 1
            else:
                other.append(line.strip())
    return ignored, other


def checks_of(lines):
    out = {}
    for l in lines:
        m = re.match(r'R CHECK (\S+) (PASS|FAIL)(.*)', l)
        if m:
            out[m.group(1)] = (m.group(2), m.group(3).strip())
    return out


# --xhci-props of a model build that name a USB3 port (tests/guests/ss/README.md)
USB3_PORT_PROPS = ('x-port-speed=', 'x-port-lanes=', 'x-link-fail=')


def boot_plan(lines):
    """The next start's controller, from the COM1 lines of the starts
    before it: (SuperSpeed ports, UAS drive). The start after phase 2's
    restart alone has no SuperSpeed ports (run_rdcu.py's leg takes every
    start after phase 2 without them); the drive is there from power-on
    once the guest asked for it."""
    def seen(p):
        return any(l.startswith(p) for l in lines)
    usb3 = not (seen('R PHASE 2') and not seen('R PHASE 3'))
    return usb3, seen('R WANT uasboot')


def pairing(loc_ss, loc_fs, loc_hs):
    """The connector reading: the location strings of the SuperSpeed stick,
    the mouse (USB 2.0) on the same bus port in the same start, and the
    High-Speed stick in the start with no SuperSpeed ports. Each a list
    (RDCUDEV shows every present device of the prefix)."""
    a = loc_ss[0] if loc_ss else None
    b = loc_fs[-1] if loc_fs else None
    c = loc_hs[0] if loc_hs else None
    if a == b == c == '':
        return 'reported empty for all three'
    if not (a and b and c):
        return 'not read (location ss %r, usb2 %r, hs %r)' % (a, b, c)
    if a == b == c:
        return 'one location for all three: %s' % a
    return 'locations differ: ss %s, usb2 %s, hs %s' % (a, b, c)


# ---------------------------------------------------------------- the run

class SsReading(run_rdcu.Reading):
    def __init__(self, a):
        super().__init__(a)
        self.uas = False
        self.usbinfo = {}
        self.real = getattr(a, 'real', None)
        self.libusb_stopped = False
        self.libusb_first = None
        self.case = getattr(a, 'case', None)
        if self.case:
            a.unsigned_package = True
        self.fault = {}
        self.case_usbinfo = {}
        self.probe_sha256 = None
        if self.case == 'td-size':
            self.max_boots = 3
        elif self.case:
            self.max_boots = 2
        if self.case and self.case != 'td-size':
            a.inf_value = ['RdcUsbXhciStreamsOff=' + ('0' if self.case == 'recover' else '2'),
                           'RdcUsbLogDebugView=1']

    def prepare(self):
        super().prepare()
        m = self.medium
        shutil.move(os.path.join(m, 'RLEG.CMD'), os.path.join(m, 'RLEG0.CMD'))
        shutil.copy(os.path.join(S_GUEST, 'NLEG.CMD' if self.real else 'SLEG.CMD'), os.path.join(m, 'RLEG.CMD'))
        if self.case:
            with open(os.path.join(m, 'SSCASE.TXT'), 'w') as f:
                f.write(self.case + '\n')
            if self.case in ('recover', 'td-size'):
                exe = os.path.join(self.a.tool, self.p['arch'], 'RDCUIO.EXE')
                self.probe_sha256 = q.sha256_file(exe)
                shutil.copy(exe, m)
            if self.case in ('paired', 'recover'):
                inf = os.path.join(self.a.uas_package, 'RDCUAS.INF')
                with open(inf, 'rb') as f:
                    if b'@DRIVERVER_DATE@' in f.read():
                        raise RuntimeError('use a packaged RDCUAS.INF with DriverVer stamped')
                for name in ('RDCUAS.INF', 'RDCUAS.SYS'):
                    src = os.path.join(self.a.uas_package, name)
                    self.pkg_hashes[name] = q.sha256_file(src)
                    shutil.copy(src, m)
            if self.case == 'td-size':
                with open(os.path.join(m, 'TDREG.ON'), 'w'):
                    pass
                return
        # The UAS drive's disk: a FAT16 image holding UASDATA.BIN, which the
        # medium also holds for the guest's comparison.
        src = os.path.join(self.dir, 'uas-src')
        os.makedirs(src)
        rnd = random.Random()
        data = bytes(rnd.getrandbits(8) for _ in range(1 << 20))
        for p in (os.path.join(src, 'UASDATA.BIN'), os.path.join(m, 'RDATA', 'UASDATA.BIN')):
            with open(p, 'wb') as f:
                f.write(data)
        self.uasimg = os.path.join(self.dir, 'uas.qcow2')
        q.make_fat_image(self.qimg, src, self.uasimg)
        self.note('medium: SuperSpeed leg as RLEG.CMD, the rdcuxhci leg as RLEG0.CMD; UAS disk %s' % self.uasimg)

    def trace_path(self, tag):
        return os.path.join(self.dir, 'trace-%s.log' % tag)

    def qemu_args(self, tag):
        a = super().qemu_args(tag)
        if self.case:
            return self.case_args(a, tag)
        if not self.usb3:
            # a model build's options that name a USB3 port, left out of a
            # start with no USB3 ports (p3=0), which QEMU would refuse
            for i, x in enumerate(a):
                if x.startswith('qemu-xhci,'):
                    a[i] = ','.join(o for o in x.split(',') if not o.startswith(USB3_PORT_PROPS))
        a[a.index('-name') + 1] = 'ss-' + (self.a.name or self.a.guest)
        a += ['-trace', 'usb_xhci_port_link']
        if self.uas:
            a += ['-blockdev', 'node-name=ruasd,driver=qcow2,file.driver=file,file.filename=' + self.uasimg,
                  '-device', 'usb-uas,id=ruas,bus=xh.0,port=' + cases.UAS_PORT,
                  '-device', 'scsi-hd,bus=ruas.0,scsi-id=0,lun=0,drive=ruasd,serial=' + cases.UAS_SERIAL,
                  '-trace', 'usb_xhci_xfer_start', '-trace', 'usb_uas_command']
        a += ['-D', self.trace_path(tag)]
        return a

    def case_args(self, a, tag):
        root_fault = 'x-link-fail=%s:0:ok' % cases.UAS_PORT
        props = {
            'paired': ['x-split-ports=off', root_fault],
            'timeout': ['x-split-ports=off', root_fault, self.a.timeout_switch + '=on'],
            'unpaired': ['x-split-ports=off', 'p2=%d' % (int(cases.UAS_PORT) - 1)],
            'hub': ['x-split-ports=on', 'x-route-check=on', 'x-link-fail=%s:0:ok' % cases.HUB_PORT],
            'recover': ['x-split-ports=on', 'x-route-check=on'],
            'td-size': ['p3=0', 'x-hciversion=' + cases.TD_VERSIONS.get(tag, '0x0100')],
        }[self.case]
        i = next(i for i, x in enumerate(a) if x.startswith('qemu-xhci,'))
        if self.case != 'td-size':
            props += ['p3=%d' % cases.SS_PORTS]
            if self.case != 'unpaired':
                props += ['p2=%d' % cases.SS_PORTS]
        keys = {prop.split('=')[0] for prop in props}
        if self.case == 'unpaired':
            # The model only accepts x-link-fail on paired port numbers.
            keys.add('x-link-fail')
        if self.case in ('paired', 'unpaired', 'hub', 'timeout'):
            props += ['streams=off']
            keys.add('streams')
        a[i] = ','.join([p for p in a[i].split(',') if p.split('=')[0] not in keys] + props)
        events = ['usb_xhci_slot_*', 'usb_xhci_xfer_start', 'usb_xhci_xfer_success']
        if self.case == 'td-size':
            events += ['usb_xhci_fetch_trb', 'usb_xhci_cap_read']
        else:
            events += ['usb_xhci_link_*', 'usb_uas_command']
        if self.case in ('hub', 'recover'):
            a += ['-device', 'usb-hub3,id=rh3,bus=xh.0,port=' + cases.HUB_PORT
                  + ',container-id=' + run_rdcu.HUB_CONTAINER_ID,
                  '-device', 'usb-hub,id=rh2,bus=xh.0,port=%d,tt=single,container-id=%s'
                  % (int(cases.HUB_PORT) + cases.SS_PORTS, run_rdcu.HUB_CONTAINER_ID)]
            events += ['usb_hub3_*']
        if self.case == 'timeout':
            events += ['usb_xhci_sendback_hold']
        if self.case == 'recover':
            a += ['-serial', 'tcp:127.0.0.1:%d,server=on,wait=off,nodelay=on' % (self.qmp + 2)]
        for event in events:
            a += ['-trace', event]
        return a + ['-D', self.trace_path(tag)]

    def plug_case_uas(self):
        if 'uas' in self.plugged:
            return
        port = cases.HUB_PATH if self.case in ('hub', 'recover') else cases.UAS_PORT
        backing = {'driver': 'file', 'filename': self.uasimg}
        if self.case == 'recover':
            backing = {'driver': 'blkdebug', 'image': backing}
        q.qmp(self.qmp, 'blockdev-add', {'node-name': 'ruasd', 'driver': 'qcow2', 'file': backing})
        q.qmp(self.qmp, 'device_add', {'driver': 'usb-uas', 'id': 'ruas',
                                      'bus': 'xh.0', 'port': port, 'serial': cases.UAS_SERIAL})
        q.qmp(self.qmp, 'device_add', {'driver': 'scsi-hd', 'id': RECOVERY_DISK, 'bus': 'ruas.0',
                                      'scsi-id': 0, 'lun': 0, 'drive': 'ruasd', 'serial': cases.UAS_SERIAL})
        self.plugged.add('uas')

    def wait_recovery_idle(self):
        deadline = time.monotonic() + 15
        while time.monotonic() < deadline:
            stats = q.qmp(self.qmp, 'query-blockstats', timeout=2)
            disk = next((entry for entry in stats if entry.get('qdev') == RECOVERY_DISK), None)
            if disk is None:
                raise RuntimeError('UAS disk missing from block statistics')
            if disk['stats'].get('idle_time_ns', 0) >= 2_000_000_000:
                return
            time.sleep(0.1)
        raise RuntimeError('UAS disk did not become idle')

    def recover_link(self):
        if self.fault:
            return
        self.fault = {'command': self.a.recover_command, 'sent': False}
        breakpoint = False

        def monitor(command, timeout=10):
            reply = q.hmp(self.qmp, command, timeout=timeout)
            if reply.strip():
                raise RuntimeError(reply.strip())

        def block_io(command):
            monitor('qemu-io -d %s "%s %s"' % (RECOVERY_DISK, command, RECOVERY_BREAK))

        try:
            before = self.usbinfo.get('uas-before', '')
            u, hub = usb_of(before, 'ruas'), usb_of(before, 'rh3')
            if not hub or not u or (u['port'], u['mbps']) != (cases.HUB_PATH, '5000'):
                raise RuntimeError('SuperSpeed UAS child missing before link drop')
            tag = self.boots[-1]
            path = self.trace_path(tag)
            out = os.path.join(self.dir, 'qemu-%s.out' % tag)
            with socket.create_connection(('127.0.0.1', self.qmp + 2), timeout=5) as serial:
                self.wait_recovery_idle()
                block_start = os.path.getsize(out)
                block_io('break read_aio')
                breakpoint = True
                if RECOVERY_SUSPENDED in read_text(out)[block_start:]:
                    raise RuntimeError('UAS read suspended before the probe was signaled')
                serial.sendall(b'G')
                # Poll stdout so the monitor stays free to service guest MMIO.
                end = time.monotonic() + 10
                while time.monotonic() < end:
                    if RECOVERY_SUSPENDED in read_text(out)[block_start:]:
                        break
                    time.sleep(0.05)
                else:
                    raise RuntimeError('UAS read did not reach the backing-disk breakpoint')
                serial.sendall(b'C')
                if serial.recv(1) != b'P':
                    raise RuntimeError('guest probe read is not pending at the breakpoint')
                self.fault['block_start'] = block_start
                self.fault['trace_start'] = os.path.getsize(path)
                monitor(self.a.recover_command)
                self.fault['sent'] = True
                serial.sendall(b'D')
                end = time.monotonic() + 30
                while time.monotonic() < end:
                    trace = read_text(path)
                    if cases.recovery_window(trace, hub['addr'], self.fault['trace_start']):
                        break
                    time.sleep(0.05)
                else:
                    raise RuntimeError('link did not return to U0')
                block_io('resume')
                breakpoint = False
                self.fault['read_held'] = True
        except (OSError, q.QmpError, RuntimeError) as e:
            self.fault['error'] = str(e)
        finally:
            if breakpoint:
                try:
                    block_io('remove_break')
                except (OSError, q.QmpError, RuntimeError) as e:
                    self.fault['breakpoint_cleanup_error'] = str(e)
        self.note('recovery monitor result: %s' % self.fault)

    # ------------------------------------------------ a real device (--real)

    def libusb_count(self):
        texts = []
        for tag in self.boots:
            texts.append(read_text(os.path.join(self.dir, 'qemu-%s.err' % tag)))
        return libusb_lines(texts)

    def libusb_watch(self, tag):
        """While the boot that plugged the real device runs: a libusb line
        other than the ignored one takes the device away and ends QEMU,
        and no further start is made."""
        while self.boots and self.boots[-1] == tag and not self.libusb_stopped:
            ignored, other = self.libusb_count()
            if other:
                self.libusb_stopped = True
                self.libusb_first = other[0]
                self.note('STOP: a libusb line other than the ignored one: %s' % other[0])
                try:
                    q.qmp(self.qmp, 'device_del', {'id': REAL_ID}, allow_error=True)
                    time.sleep(3)
                    q.qmp(self.qmp, 'quit', allow_error=True)
                except Exception:
                    pass
                return
            time.sleep(2)

    def plug(self, what):
        if what != 'rtl' or not self.real:
            return super().plug(what)
        if what in self.plugged:
            return
        vid, pid, name = REAL_DEVICES[self.real]
        ignored, other = self.libusb_count()
        self.note('before the plug of %s: libusb ignored %d, other %d' % (name, ignored, len(other)))
        tag = self.boots[-1]
        r = q.qmp(self.qmp, 'device_add', {'driver': 'usb-host', 'id': REAL_ID, 'bus': 'xh.0', 'port': REAL_PORT,
                                           'vendorid': vid, 'productid': pid,
                                           'pcap': os.path.join(self.dir, 'usbhost-%s.pcap' % tag)},
                  allow_error=True)
        self.plugged.add(what)
        threading.Thread(target=self.libusb_watch, args=(tag,), daemon=True).start()
        time.sleep(3)
        self.note('plugged %s %04x:%04x by usb-host (%s): %s' % (
            name, vid, pid, r, q.hmp(self.qmp, 'info usb').strip().replace('\r\n', ' / ')))

    def unplug(self, what):
        if what != 'rtl' or not self.real:
            return super().unplug(what)
        q.qmp(self.qmp, 'device_del', {'id': REAL_ID}, allow_error=True)
        t = time.time()
        while time.time() - t < 30 and REAL_ID in q.hmp(self.qmp, 'info usb'):
            time.sleep(1)
        self.plugged.discard(what)
        ignored, other = self.libusb_count()
        self.note('unplugged the real device: %s; libusb ignored %d, other %d' % (
            q.hmp(self.qmp, 'info usb').strip().replace('\r\n', ' / '), ignored, len(other)))

    def start(self, tag):
        if self.libusb_stopped:
            raise RuntimeError('stopped by the libusb rule (%s); no further start' % self.libusb_first)
        if self.case:
            self.usb3 = self.case != 'td-size'
            if self.case == 'recover' and not q.port_free(self.qmp + 2):
                raise RuntimeError('COM2 TCP port %d is in use' % (self.qmp + 2))
        else:
            self.usb3, self.uas = boot_plan(self.all_lines())
        p = super().start(tag)
        if self.uas:
            self.note('this start has the usb-uas drive on root port %s from power-on' % cases.UAS_PORT)
        return p

    def on_line(self, l, w):
        if self.case and l == 'R WANT plug uas':
            self.note('guest: ' + l)
            self.plug_case_uas()
            return
        if self.case == 'recover' and l.startswith('R WANT recover '):
            self.note('guest: ' + l)
            self.recover_link()
            return
        if l.startswith('R WANT usbinfo '):
            self.note('guest: ' + l)
            name = l.split()[3]
            text = q.hmp(self.qmp, 'info usb')
            self.usbinfo[name] = text
            if self.case:
                self.case_usbinfo.setdefault(self.boots[-1], {})[name] = text
            if self.case == 'recover' and name == 'uas-after' and self.fault:
                self.fault['trace_end'] = os.path.getsize(self.trace_path(self.boots[-1]))
            self.note('info usb for %s: %s' % (name, text.strip().replace('\r\n', ' / ')))
            return
        if l.startswith('R WANT uasboot'):
            self.note('guest: ' + l)
            return
        super().on_line(l, w)

    def finish(self):
        super().finish()
        p = os.path.join(self.dir, 'result.json')
        with open(p) as f:
            rec = json.load(f)
        if self.case:
            rec.update(case=self.case, fault=self.fault, usbinfo=self.usbinfo,
                       probe_sha256=self.probe_sha256, case_usbinfo=self.case_usbinfo,
                       test_qemu_args={tag: self.qemu_args(tag) for tag in self.boots})
            if self.case in ('paired', 'recover'):
                name = 'UASR.BIN' if self.case == 'paired' else 'UASDATA.BIN'
                try:
                    b = q.fat_read_file(self.qimg, self.uasimg, name, self.dir)
                except Exception as e:
                    b = None
                    self.note('UAS read-back failed: %s' % e)
                rec['uas_readback_sha256'] = hashlib.sha256(b).hexdigest() if b is not None else None
                if self.case == 'recover':
                    with open(os.path.join(self.medium, 'RDATA', 'UASDATA.BIN'), 'rb') as f:
                        rec['recover_sha256'] = hashlib.sha256(f.read() + b'\xa5' * 512).hexdigest()
            with open(p, 'w') as f:
                json.dump(rec, f, indent=1)
            return
        if self.real:
            ignored, other = self.libusb_count()
            rec['real'] = self.real
            rec['libusb'] = {'ignored': ignored, 'other': other, 'stopped': self.libusb_stopped}
            rec['usbinfo'] = self.usbinfo
            with open(p, 'w') as f:
                json.dump(rec, f, indent=1)
            self.note('record: real device %s; libusb ignored %d, other %d%s' % (
                self.real, ignored, len(other), ' (STOPPED)' if self.libusb_stopped else ''))
            return
        want = q.sha256_file(os.path.join(self.medium, 'RDATA', 'RAND.BIN'))
        try:
            b = q.fat_read_file(self.qimg, self.uasimg, 'UASR.BIN', self.dir)
        except Exception as e:
            b = None
            self.note('UAS read-back failed: %s' % e)
        rec['uas_readback_sha256'] = None if b is None else hashlib.sha256(b).hexdigest()
        rec['usbinfo'] = self.usbinfo
        with open(p, 'w') as f:
            json.dump(rec, f, indent=1)
        self.note('record: UAS read-back %s' % ('-' if b is None else ('equal' if rec['uas_readback_sha256'] == want
                                                                       else 'DIFFERS')))


# ---------------------------------------------------------------- summary

def read_text(path):
    try:
        with open(path, 'rb') as f:
            return f.read().decode('latin-1')
    except OSError:
        return ''


def evaluate_case(d, rec, logs):
    case = rec['case']
    ended = 'R END' in rec['lines']
    result = {'case': case, 'end': 'END seen' if ended else 'did not reach END'}

    def controller_started(name):
        return any(dev.get('service', '').lower() == 'rdcuxhci'
                   and dev.get('status', '').endswith('(started)')
                   for dev in cases.devices(logs.get(name, '')))

    if case == 'td-size':
        result['boots'] = {}
        for index, (tag, version) in enumerate(cases.TD_VERSIONS.items()):
            trace = read_text(os.path.join(d, 'trace-%s.log' % tag))
            verdict = cases.td_verdict(cases.td_sizes(trace), version)
            info = rec.get('case_usbinfo', {}).get(tag, {})
            usb = usb_of(info.get('td-stick', ''), 'rstick')
            lines = q.serial_lines(os.path.join(d, 'serial-%s.log' % tag), 'R ')
            ctrl = 'loc-test-controller' if index == 0 else 'loc-test-controller_2'
            verdict.update(version=version, observed_versions=cases.hci_versions(trace),
                           stick=usb, io='R CHECK td-io PASS' in lines,
                           controller_started=controller_started(ctrl))
            verdict['pass'] &= ('R CHECK td-version-source PASS' in rec['lines']
                                and verdict['io'] and verdict['controller_started']
                                and verdict['observed_versions'] == [version]
                                and bool(usb) and (usb['port'], usb['mbps']) == ('4', '480'))
            result['boots'][tag] = verdict
        ok = all(v['pass'] for v in result['boots'].values())
    else:
        trace = read_text(os.path.join(d, 'trace-b2.log'))
        debug = read_text(os.path.join(d, 'debugcon-b2.log'))
        before = rec['usbinfo'].get('uas-before', '')
        after = rec['usbinfo'].get('uas-after', '')
        usb = usb_of(before, 'ruas') or {}
        regular_log = logs.get('loc-test-uas', '')
        refusal_log = logs.get('loc-test-refused', '')
        working = cases.uas_devices(regular_log)
        refusals = cases.uas_devices(refusal_log, refused=True)
        guest = working[0] if len(working) == 1 else {}
        refused = refusals[0] if len(refusals) == 1 else {}
        uasp = guest.get('service', '').lower() == 'rdcuas' and guest.get('status', '').endswith('(started)')
        readback = rec.get('uas_readback_sha256')
        result.update(controller_started=controller_started('loc-test-controller'),
                      usb=usb, guest=guest, refused_device=refused,
                      duplicate_devnodes=len(working) > 1 or len(refusals) > 1)
        if case == 'recover':
            hub = usb_of(before, 'rh3')
            fault = rec['fault']
            evidence = {'pass': False, 'reset': False}
            start, end = fault.get('trace_start', -1), fault.get('trace_end', -1)
            block_log = read_text(os.path.join(d, 'qemu-b2.out'))
            block_start = fault.get('block_start', -1)
            held = (fault.get('read_held') and not fault.get('error') and block_start >= 0
                    and block_start <= block_log.find(RECOVERY_SUSPENDED, block_start)
                    < block_log.find(RECOVERY_RESUMED, block_start))
            if hub and fault.get('sent') and held and 0 <= start < end <= len(trace):
                evidence = cases.recovery_trace(trace[:end], hub['addr'], start)
            after_nodes = cases.uas_devices(logs.get('loc-test-uas-after', ''))
            guest_after = after_nodes[0] if len(after_nodes) == 1 else {}
            result['duplicate_devnodes'] |= len(after_nodes) > 1
            result.update(fault=evidence, read_held=bool(held), same_volume=cases.handle_identity(rec['lines']),
                          same_device=(usb == usb_of(after, 'ruas') and bool(guest)
                                       and guest.get('id') == guest_after.get('id')
                                       and guest.get('location') == guest_after.get('location')
                                       and guest_after.get('service', '').lower() == 'rdcuas'
                                       and guest_after.get('status', '').endswith('(started)')),
                          io=all(line in rec['lines'] for line in
                                 ('R NOTE read pending at drop', 'R CHECK handle PASS')),
                          readback=bool(readback) and readback == rec.get('recover_sha256'))
            ok = (uasp and evidence['pass'] and result['same_volume'] and result['same_device']
                  and result['io'] and result['readback'] and usb.get('port') == cases.HUB_PATH
                  and usb.get('mbps') == '5000')
        else:
            result.update(cases.topology_trace(trace, debug, case))
            port = cases.HUB_PATH if case == 'hub' else cases.UAS_PORT
            speed = '480' if case == 'paired' else '5000'
            if case == 'paired':
                checks = checks_of(rec['lines'])
                io = all(checks.get(k, (None,))[0] == 'PASS' for k in ('uas-write', 'uas-read'))
                streams = stream_counts(trace)
                result.update(io=io, readback=bool(readback) and readback == rec['rand_sha256'],
                              streams=streams)
                device_ok = (uasp and not refused and cases.no_uas_devices(refusal_log, refused=True)
                             and io and result['readback']
                             and 'usb_uas_command ' in trace and streams['stream_xfers'] == 0)
            else:
                device_ok = bool(refused and refused.get('status', '').endswith('(not started)')
                                 and 'service' in refused and not refused['service']
                                 and 'driver' in refused and not refused['driver'] and not working
                                 and cases.no_uas_devices(regular_log))
            ok = (device_ok and (usb.get('port'), usb.get('mbps')) == (port, speed)
                  and result['refusal_reason'] and result['route'])
        ok = ok and result['controller_started'] and not result['duplicate_devnodes']
    result['verdict'] = 'PASS' if ok and ended else 'FAIL'
    return result


def evaluate(d):
    with open(os.path.join(d, 'result.json')) as f:
        rec = json.load(f)
    logs = {}
    ld = os.path.join(d, 'logs')
    if os.path.isdir(ld):
        for f in os.listdir(ld):
            logs[f[:-4]] = read_text(os.path.join(ld, f))
    lines = rec.get('lines', [])
    checks = checks_of(lines)
    back = rec.get('stick_readback_sha256', {})
    want = rec.get('rand_sha256')
    info = rec.get('usbinfo', {})

    def c(k):
        return checks.get(k, ('-', ''))[0]

    def host(v):
        return '-' if v is None else ('equal' if v == want else 'DIFFERS')

    def speed(name, did):
        u = usb_of(info.get(name, ''), did)
        return '%s Mb/s on bus port %s' % (u['mbps'], u['port']) if u else '-'

    res = {}
    if rec.get('case'):
        return rec, evaluate_case(d, rec, logs)
    if rec.get('real'):
        return rec, evaluate_real(rec, lines, logs, info, speed)
    res['install'] = ', '.join('%s %s' % (l.split()[2], l.split()[3]) for l in lines
                               if l.startswith('R EXIT install')) or '-'
    res['ss'] = 'write %s, read %s, host %s; QEMU %s' % (
        c('stick-ss-write'), c('stick-ss-read'), host(back.get('RAND1.BIN')), speed('stick-ss', 'rstick'))
    res['fs'] = 'QEMU %s' % speed('mouse4', 'rmouse4')
    res['hs'] = 'write %s, read %s, host %s; QEMU %s' % (
        c('stick-hs-write'), c('stick-hs-read'), host(back.get('RAND2.BIN')), speed('stick-hs', 'rstick'))
    res['pair'] = pairing(locations(logs.get('loc-stick-ss', '')), locations(logs.get('loc-mouse4', '')),
                          locations(logs.get('loc-stick-hs', '')))
    boots = rec.get('boots', [])
    res['links'] = dict((t, link_ports(read_text(os.path.join(d, 'trace-%s.log' % t)))) for t in boots)
    served = next((l for l in lines if l.startswith('R NOTE uas ')), None)
    res['uas_served'] = served[len('R NOTE '):] if served else '-'
    if any(l.startswith('R PHASE 4') for l in lines):
        uas_boot = None
        for t in boots:
            if any(l.startswith('R PHASE 4') for l in q.serial_lines(os.path.join(d, 'serial-%s.log' % t), 'R ')):
                uas_boot = t
        sc = stream_counts(read_text(os.path.join(d, 'trace-%s.log' % uas_boot))) if uas_boot else {}
        dev = logs.get('uas-device', '')
        svc = re.search(r'service = (\S+)', dev)
        res['uas'] = 'device service %s; write %s, read %s, host %s; QEMU %s' % (
            svc.group(1) if svc else '-', c('uas-write'), c('uas-read'), host(rec.get('uas_readback_sha256')),
            speed('uas', 'ruas'))
        res['streams'] = ('%d of %d transfers with a stream ID, IDs %s, endpoints %s' % (
            sc['stream_xfers'], sc['xfers'], sc['streams'][:16], sc['endpoints'])) if sc else '-'
    else:
        res['uas'] = 'not read'
        res['streams'] = '-'
    res['debug'] = dict((t, debug_counts(read_text(os.path.join(d, 'debugcon-%s.log' % t)))) for t in boots)
    res['end'] = 'END seen' if any(l.startswith('R END') for l in lines) else 'did not reach END'
    return rec, res


def evaluate_real(rec, lines, logs, info, speed):
    """--real: the device's speed on the SuperSpeed port and on the USB 2.0
    port (QEMU's info usb), its entry as Windows lists it (RDCUDEV show:
    status, problem, location), the mouse on the same bus port, the
    location strings, and the host's libusb lines; 'verdict' PASS when the
    device came up at 5000 Mb/s, the guest listed it, END was seen and no
    libusb line other than the ignored one came."""
    res = {}
    res['install'] = ', '.join('%s %s' % (l.split()[2], l.split()[3]) for l in lines
                               if l.startswith('R EXIT install')) or '-'

    def entry(name):
        t = logs.get('loc-' + name, '')
        keep = [x.strip() for x in t.splitlines()
                if re.match(r'\s*(status|problem|service|location|name|description)\b', x, re.I)]
        return '; '.join(keep[:6]) or '-'
    res['real_ss'] = 'QEMU %s; %s' % (speed('rtl-ss', REAL_ID), entry('rtl-ss'))
    res['fs'] = 'QEMU %s' % speed('mouse4', 'rmouse4')
    res['real_hs'] = 'QEMU %s; %s' % (speed('rtl-hs', REAL_ID), entry('rtl-hs'))
    res['pair'] = pairing(locations(logs.get('loc-rtl-ss', '')), locations(logs.get('loc-mouse4', '')),
                          locations(logs.get('loc-rtl-hs', '')))
    lu = rec.get('libusb', {})
    res['libusb'] = '%d of the ignored line, %d other%s%s' % (
        lu.get('ignored', 0), len(lu.get('other', [])), (': ' + lu['other'][0]) if lu.get('other') else '',
        ' (reading stopped)' if lu.get('stopped') else '')
    ended = any(l.startswith('R END') for l in lines)
    res['end'] = 'END seen' if ended else 'did not reach END'
    u = usb_of(info.get('rtl-ss', ''), REAL_ID)
    listed = 'location' in logs.get('loc-rtl-ss', '').lower() or 'status' in logs.get('loc-rtl-ss', '').lower()
    ok = (ended and u is not None and u['mbps'] == '5000' and listed
          and not lu.get('other') and not lu.get('stopped'))
    res['verdict'] = 'PASS' if ok else 'FAIL'
    return res


ITEMS_REAL = [
    ('install', 'Install'),
    ('real_ss', 'Real device on the SuperSpeed port, bus port 4'),
    ('fs', 'Mouse on the same bus port (USB 2.0 half)'),
    ('real_hs', 'Real device, bus port 4, no USB 3 ports'),
    ('pair', 'Connector: location strings'),
    ('libusb', 'Host: libusb lines in QEMU error output'),
    ('verdict', 'Verdict'),
]


ITEMS = [
    ('install', 'Install'),
    ('ss', 'Stick at SuperSpeed, bus port 4'),
    ('fs', 'Mouse on the same bus port (USB 2.0 half)'),
    ('hs', 'Stick at High Speed, bus port 4, no USB 3 ports'),
    ('pair', 'Connector: location strings'),
    ('uas_served', 'UAS leg'),
    ('uas', 'UAS drive (Windows own driver)'),
    ('streams', 'UAS: stream IDs in QEMU trace'),
]


def summary(work):
    out = {}
    text = []
    for name in sorted(os.listdir(work)):
        d = os.path.join(work, name)
        if not os.path.exists(os.path.join(d, 'result.json')):
            continue
        try:
            rec, res = evaluate(d)
        except Exception as e:
            rec, res = {}, {'error': str(e)}
        out[name] = res
        text.append('== %s (%s, %s s): %s' % (name, rec.get('system'), rec.get('seconds'), res.get('end')))
        if rec.get('case'):
            text.append('  %s: %s' % (rec['case'], res.get('verdict', '-')))
        else:
            for k, title in (ITEMS_REAL if rec.get('real') else ITEMS):
                text.append('  %-50s %s' % (title, res.get(k, '-')))
    with open(os.path.join(work, 'ss.json'), 'w') as f:
        json.dump(out, f, indent=1)
    with open(os.path.join(work, 'ss.txt'), 'w') as f:
        f.write('\n'.join(text) + '\n')
    print('\n'.join(text))


def one(a):
    r = SsReading(a)
    ok = False
    try:
        r.prepare()
    except Exception as e:
        if not r.case:
            raise
        print('prepare failed: %s' % e, file=sys.stderr)
        return 1
    try:
        r.setup_boot()
        ok = r.leg()
    except Exception as e:
        r.note('stopped: %s' % e)
    try:
        r.finish()
    except Exception as e:
        if not r.case:
            raise
        r.note('finish failed: %s' % e)
        return 1
    r.note('reading %s' % ('ended (END seen)' if ok else 'did not reach its end'))
    if r.case:
        try:
            rec, res = evaluate(r.dir)
            p = os.path.join(r.dir, 'result.json')
            rec['case_result'] = res
            with open(p, 'w') as f:
                json.dump(rec, f, indent=1)
        except Exception as e:
            r.note('evaluate failed: %s' % e)
            return 1
        r.note('HOST CHECK %s %s' % (r.case, res))
        return 0 if ok and res['verdict'] == 'PASS' else (2 if ok else 1)
    if r.real:
        # A real device's reading is judged here: 0 PASS, 2 ended with a
        # row failed (or stopped by the libusb rule), 1 did not end.
        try:
            rec, res = evaluate(r.dir)
        except Exception as e:
            r.note('evaluate failed: %s' % e)
            return 1
        for k, title in ITEMS_REAL:
            r.note('%-50s %s' % (title, res.get(k, '-')))
        if res.get('verdict') == 'PASS':
            return 0
        return 2 if ok or r.libusb_stopped else 1
    return 0 if ok else 1


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    o = sub.add_parser('one')
    o.add_argument('--guest', required=True, choices=sorted(run_rdcu.PROFILES))
    o.add_argument('--base', required=True)
    o.add_argument('--package', required=True)
    o.add_argument('--tool', required=True)
    o.add_argument('--work', required=True)
    o.add_argument('--name')
    o.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    o.add_argument('--port', type=int)
    o.add_argument('--elevate', choices=['start-alt-c', 'start-alt-y', 'winx', 'runas', 'vbs', 'runbox'])
    o.add_argument('--xhci-props', help="run_rdcu.py's: k=v,... appended to qemu-xhci's -device")
    o.add_argument('--qemu-arg', action='append', default=[], help="run_rdcu.py's: one more QEMU argument")
    device = o.add_mutually_exclusive_group()
    device.add_argument('--real', choices=sorted(REAL_DEVICES),
                        help='a real device by usb-host in place of the stick (guest\\NLEG.CMD)')
    device.add_argument('--case', choices=['paired', 'unpaired', 'hub', 'timeout', 'recover', 'td-size'],
                        help='run a dedicated UAS or TD Size leg')
    o.add_argument('--uas-package', help='folder with RDCUAS.INF and RDCUAS.SYS')
    o.add_argument('--timeout-switch', default='x-sendback-timeout',
                   help='boolean model property that holds send-back until the driver re-arms SuperSpeed')
    o.add_argument('--recover-command',
                   help='HMP command that drops and restores the link under hub rh3, downstream port 1')
    s = sub.add_parser('summary')
    s.add_argument('--work', required=True)
    a = ap.parse_args()
    if a.cmd == 'summary':
        summary(a.work)
        return 0
    if a.case == 'td-size' and a.guest != 'xp':
        o.error('--case td-size requires the xp guest profile')
    if a.case and a.guest not in CASE_GUESTS:
        o.error('--case requires an x86 2000, xp, vista or 7 guest profile')
    if a.case in ('paired', 'recover') and not a.uas_package:
        o.error('--case %s requires --uas-package' % a.case)
    if a.case == 'recover' and not a.recover_command:
        o.error('--case recover requires --recover-command')
    if a.case == 'timeout' and not re.fullmatch(r'[\w-]+', a.timeout_switch, flags=re.ASCII):
        o.error('--timeout-switch must be a QEMU property name')
    # run_rdcu.Reading reads these; this reading has no uninstall and no
    # extra devices.
    a.uninstall = 'remove'
    a.device = None
    return one(a)


if __name__ == '__main__':
    sys.exit(main())
