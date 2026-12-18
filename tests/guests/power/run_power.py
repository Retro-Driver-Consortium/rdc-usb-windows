"""The power reading (README.md): this project's package installed by its
own installer on an overlay of an installed Windows (2000 to 7), and read on
QEMU's qemu-xhci: a HID keyboard, a HID mouse and a Bulk-Only stick on root
ports, read before and after a standby (S3, the machine woken over QMP) and
after a hibernation (S4, QEMU started again on the same disk), then with
selective suspend turned on, idle, with an empty hub on a root port, the
root ports' link states taken from QEMU's own trace.

  python run_power.py one --guest <profile> --base <image> --package <folder>
                          --e0cm <exe> --e0help <exe> --psleep <exe> --work <folder> --port N
                          [--cdrom iso] [--sleep s]
  python run_power.py summary --work <folder>

--package is tests/guests/installer/make_pkg.py's folder, --e0cm E0CM.EXE
(tests/guests/build-e0cm.cmd), --psleep PSLEEP.EXE (build-psleep.cmd).
The profiles are run_e0.py's (read when
this runs, so a profile added there is taken), Windows 2000 to 7 and any
NT-family profile added there; 98 SE and ME are not served by this leg.

The boots, the poller, the dialogs, the install and the record are
tests/guests/matrix/run_matrix.py's and tests/guests/run_e0.py's, imported,
not copied; the guest's phases are this folder's guest\\PLEG.CMD, put on
the medium as E0LEG.CMD, with the exit matrix's MLEG.CMD beside it as
E0MLEG.CMD for the install.
"""

import argparse
import json
import os
import re
import shutil
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..'))
sys.path.insert(0, os.path.join(HERE, '..', 'matrix'))
import qemuguest as q      # noqa: E402
import run_e0              # noqa: E402
import run_matrix          # noqa: E402
from rigcore import tree_report  # noqa: E402

P_GUEST = os.path.join(HERE, 'guest')
QXL_FILES = ('qxl.inf', 'qxl.cat', 'qxl.sys', 'qxldd.dll')


def win7_qxl_files(a):
    if a.guest != '7' or not a.standby or a.vga:
        raise SystemExit('--win7-qxl requires --guest 7 --standby and the default install VGA')
    return qxl_package_files(a.win7_qxl)


def xp_qxl_files(a):
    if a.guest != 'xp' or not a.standby or a.vga or getattr(a, 'win7_qxl', None):
        raise SystemExit('--xp-qxl requires --guest xp --standby and no other display override')
    if not a.rdcudev or not os.path.isfile(os.path.join(a.rdcudev, 'x86', 'RDCUDEV.EXE')):
        raise SystemExit('--xp-qxl requires a built x86 RDCUDEV.EXE in --rdcudev')
    return qxl_package_files(a.xp_qxl)


def qxl_package_files(directory):
    files = [os.path.join(directory, name) for name in QXL_FILES]
    for path in files:
        if not os.path.isfile(path):
            raise SystemExit('missing QXL package file: ' + path)
    return files

# On QEMU's command line from the first start after the set-up on, so that
# they are there again when QEMU is started after a hibernation: root
# ports 1 to 3 of qemu-xhci (p2=4,p3=0, as run_e0.py gives it: USB 2.0
# ports only; QEMU numbers a controller's USB 2.0 ports after its USB 3
# ones, hw/usb/hcd-xhci.c, so with p3=0 its trace names them 1 to 4).
COLD = [('usb-kbd', 'e0kbd', '1'), ('usb-mouse', 'e0mouse', '2'), ('usb-storage', 'e0stick', '3')]
PORT_NAMES = {1: 'kbd', 2: 'mouse', 3: 'stick', 4: 'hub'}
HUB_PORT = 4

# The trace events read: the link state the driver writes to a root port
# (PLS 3 is U3, the suspended state of a USB 2.0 port as of a USB 3 one;
# xHCI 1.2, section 5.4.8, PORTSC PLS) and the changes the controller
# reports on a port.
TRACE_EVENTS = ['usb_xhci_port_link', 'usb_xhci_port_notify']

# The test build's (flavour qemu) own lines about suspend; the release
# build writes none.
DEBUG_PATTERNS = [
    ('suspend-sequence', r'hcd: suspend sequence'),
    ('idle-held', r'hcd: idle notification held'),
    ('idle-rundown', r'hcd: idle rundown'),
    ('resume-keep', r'hcd: resume keep'),
    ('power-minor', r'hcd: power minor'),
    ('hub-port-resumed', r'hcd: hub port resume'),
]


def nt_profiles():
    return sorted(k for k, v in run_e0.PROFILES.items() if v.get('family') == 'nt')


# ---------------------------------------------------------------- parsers
# Pure functions of text, so that selftest.py can feed them known input.

# QEMU's log trace backend writes "usb_xhci_port_link port %d, pls %d"
# (hw/usb/trace-events), one line per event, each flushed as it is written
# (util/log.c, qemu_log_unlock), so the number of lines in the file when
# the host marks a moment places the mark.
LINK_RE = re.compile(r'usb_xhci_port_link\s+port (\d+), pls (\d+)')


def parse_links(text):
    """The link states QEMU set on its root ports, in order: [(index,
    port, pls)], index the line's number in the trace."""
    out = []
    for i, line in enumerate(text.splitlines()):
        m = LINK_RE.search(line)
        if m:
            out.append((i, int(m.group(1)), int(m.group(2))))
    return out


def link_reading(links, start=None, end=None):
    """Between two line numbers of a trace (None: from its start or to its
    end): the ports in U3 (PLS 3) at some time in it, a port already in U3
    at its start included (its last state before the start), and of those
    the ones then brought back to U0 (PLS 0)."""
    state = {}
    for i, port, pls in links:
        if start is not None and i < start:
            state[port] = pls
    u3 = [p for p, v in state.items() if v == 3]
    back = []
    for i, port, pls in links:
        if (start is not None and i < start) or (end is not None and i >= end):
            continue
        if pls == 3 and port not in u3:
            u3.append(port)
        elif pls == 0 and port in u3 and port not in back:
            back.append(port)
    return {'u3': sorted(u3), 'back': sorted(back)}


def ss_reading(links, marks, hub_plugged, usb3_ports=0):
    """The selective suspend start: links the parsed trace of the start
    that marked idle-start, marks the host's marks ({'name', 'boot',
    'trace_line'}), hub_plugged whether QEMU took the hub and listed it.
    The ports in U3 during the idle time (a port already in U3 at its start
    included), the ones brought back to U0 from there to ss-done, and
    whether the hub's port was in U3 at any time of that start before
    ss-done (the shut down after it may suspend every port). Missing
    evidence (a mark, the trace, the hub, a link state on the hub's port)
    is said, never read as "never"."""
    def mark(n):
        return next((m['trace_line'] for m in marks if m['name'] == n), None)
    m0, m1, m2 = mark('idle-start'), mark('idle-end'), mark('ss-done')
    out = {'idle_u3': None, 'back_after': None, 'hub_port_u3': None, 'links': len(links)}
    missing = [n for n, v in (('idle-start', m0), ('idle-end', m1), ('ss-done', m2)) if v is None]
    if missing or not links:
        why = ('no mark %s' % ', '.join(missing)) if missing else 'no link state in the trace'
        out.update({'text': 'not read (%s)' % why, 'hub_text': 'not read (%s)' % why})
        return out
    idle = link_reading(links, m0, m1)
    # Brought back after the idle time: a U0 from idle-end to ss-done on a
    # port that was in U3 during the idle time.
    back = sorted(set(port for i, port, pls in links if m1 <= i < m2 and pls == 0 and port in idle['u3']))
    whole = link_reading(links, None, m2)
    out.update({'idle_u3': idle['u3'], 'back_after': back,
                'text': 'idle: ports in U3 %s (%s); brought back to U0 after it %s' % (
                    idle['u3'] or 'none', ', '.join(PORT_NAMES.get(x - usb3_ports, '?') for x in idle['u3']) or '-',
                    back or 'none')})
    hub_port = HUB_PORT + usb3_ports
    seen = any(port == hub_port for i, port, pls in links if i < m2)
    if not hub_plugged:
        out['hub_text'] = 'not read (the hub was not plugged)'
    elif not seen:
        out['hub_text'] = 'not read (no link state on port %d in the trace)' % hub_port
    else:
        out['hub_port_u3'] = hub_port in whole['u3']
        out['hub_text'] = 'hub port %d %s in U3 in that start' % (
            hub_port, 'WAS' if out['hub_port_u3'] else 'never')
    return out


def debug_counts(text):
    return dict((k, len(re.findall(p, text))) for k, p in DEBUG_PATTERNS)


def boot_kinds(serials):
    """serials: [(tag, [COM1 lines])] in start order. For each start: how
    it began, 'cold' (the bootstrap's BOOT line), 'resumed' (the leg's
    BOOT RESUMED line first) or 'none'."""
    out = {}
    for tag, lines in serials:
        kind = 'none'
        for l in lines:
            if l.startswith('E0 BOOT RESUMED'):
                kind = 'resumed'
                break
            if l.startswith('E0 BOOT'):
                kind = 'cold'
                break
        out[tag] = kind
    return out


def s4_reading(serials):
    """Where the hibernation went: the start that said it was going to
    hibernate, the start its return was seen in, and how that start
    began."""
    kinds = boot_kinds(serials)
    went = back = None
    for tag, lines in serials:
        for l in lines:
            if l.startswith('E0 NOTE s4 hibernating') and went is None:
                went = tag
            if l.startswith('E0 NOTE s4 returned') and back is None:
                back = tag
    if went is None:
        return {'outcome': 'not read', 'went': None, 'back': None}
    if back is None:
        return {'outcome': 'no return seen', 'went': went, 'back': None}
    if back == went:
        return {'outcome': 'returned without a restart (no hibernation)', 'went': went, 'back': back}
    if kinds.get(back) == 'resumed':
        return {'outcome': 'resumed from hibernation', 'went': went, 'back': back}
    return {'outcome': 'returned in a start that began %s' % kinds.get(back), 'went': went, 'back': back}


def ss_value_exits(lines):
    """Every selective suspend value's write, in order, as "<step> <exit>
    [<device>]": each HID device has its own line, none hides another."""
    out = []
    for l in lines:
        m = re.match(r'E0 EXIT (ss-\S+) (\S+)(?: "(.*)")?\s*$', l)
        if m:
            out.append(' '.join(x for x in (m.group(1), m.group(2), m.group(3)) if x))
    return out


def s3_text(s3, suspend_exit):
    """The standby's line in the summary, from the host's record of it
    (Power.wake_s3) and the guest's exit code of its sleep call."""
    if s3.get('suspended_after_s') is None:
        if s3.get('returned_after_s') is not None:
            return 'not suspended; sleep-call return detected %s s after the host handled the standby-request marker; no wake sent; suspend exit %s' % (
                s3['returned_after_s'], suspend_exit)
        return 'not suspended within 300 s; no wake sent; suspend exit %s' % suspend_exit
    return 'suspended after %s s; woken: status %s; suspend exit %s' % (
        s3['suspended_after_s'], s3.get('status_after', '-'), suspend_exit)


def sleep_skipped(lines):
    """The sleeps the leg left out, with why: {'s3': 'powercfg exit 1'}."""
    out = {}
    for l in lines:
        m = re.match(r'E0 NOTE (s3|s4) not tried: (.*)$', l)
        if m:
            out[m.group(1)] = m.group(2).strip()
    return out


def checks_of(lines):
    out = {}
    for l in lines:
        m = re.match(r'E0 CHECK (\S+) (PASS|FAIL)(.*)', l)
        if m:
            out[m.group(1)] = (m.group(2), m.group(3).strip())
    return out


def exits_of(lines):
    out = {}
    for l in lines:
        m = re.match(r'E0 EXIT (\S+) (\S+)', l)
        if m:
            out[m.group(1)] = m.group(2)
    return out


# ---------------------------------------------------------------- the run

# The active "Optional update delivery is not working" caption on the
# Windows 7 SP1 x86 base. Dark text rows start 12 pixels right of the icon.
WGA_CAPTION = (
    '.........#.##..###..#...###...#.##....##...#.....#...#..#.##....',
    '..###....#.##....#..#...###...#...#...#.#..#......##.#..#.##....',
)


def win7_wga_foreground(screen):
    if screen is None or screen.w < 640 or screen.h < 480:
        return False
    # The popup is near the centre; allow for the owner's window position.
    for y in range(screen.h // 2 - 199, screen.h // 2 - 118):
        for x in range(screen.w // 2 - 196, screen.w // 2 - 147):
            r, g, b = screen.px(x, y)
            if r < 235 or g < 215 or b > 110:
                continue
            # An inactive caption has a grey Close box. Alt+F4 needs focus.
            r, g, b = screen.px(x + 322, y - 4)
            if r < 200 or r - g < 45 or r - b < 55:
                continue
            if all(''.join('#' if max(screen.px(x + 12 + col, y + row)) < 120 else '.'
                           for col in range(len(pattern))) == pattern
                   for row, pattern in zip((0, 5), WGA_CAPTION)):
                return True
    return False


class Win7StandbyWatch(run_matrix.Watch):
    def looknt6(self, screen):
        if self.prefix == 'b1-' and win7_wga_foreground(screen):
            name = self.keep(screen, 'optional-update')
            q.send_chord(self.port, 'alt-f4')
            self.log('Windows 7 optional update delivery notification: Close (%s)' % name)
            return
        super().looknt6(screen)


class Power(run_matrix.Matrix):
    answer_restart_2000 = True

    def __init__(self, a):
        super().__init__(a)
        # --vga: another display device than the profile's, on a copy of
        # the profile (run_e0.PROFILES is shared).
        if getattr(a, 'vga', None):
            self.p = dict(self.p, vga=a.vga)
        if getattr(a, 'acpi_2000', False):
            hw = list(self.p['hw'])
            hw[hw.index('-machine') + 1] = 'pc,acpi=on'
            hw[hw.index('-cpu') + 1] = 'pentium3'
            self.p = dict(self.p, name='Windows 2000 SP4 ACPI', hw=hw, host_poweroff=False)
        if a.guest == '7' and getattr(a, 'standby', None):
            self.p = dict(self.p, hw=self.p['hw'] + ['-global', 'PIIX4_PM.disable_s3=0'])
            self.watch_class = Win7StandbyWatch
            if getattr(a, 'win7_qxl', None):
                # A two-vCPU WHPX guest bugchecked in the HAL on S3 wake.
                hw = self.p['hw']
                hw[hw.index('-smp') + 1] = '1'
        if getattr(a, 'xp_qxl', None):
            hw = self.p['hw'] + ['-global', 'PIIX4_PM.disable_s3=0']
            # The two-processor WHPX guest stalled at the desktop after S3.
            hw[hw.index('-smp') + 1] = '1'
            self.p = dict(self.p, vga='qxl-vga', hw=hw)
        if a.guest == 'xp' and getattr(a, 'standby', None) and not getattr(a, 'xp_qxl', None):
            self.p = dict(self.p, hw=self.p['hw'] + ['-global', 'PIIX4_PM.disable_s3=0'])
        self.marks = []
        self.power = {}
        self.hub = None

    require_helper = True

    def prepare(self):
        xp_qxl = getattr(self.a, 'xp_qxl', None)
        qxl_files = ()
        if xp_qxl:
            qxl_files = xp_qxl_files(self.a)
        elif getattr(self.a, 'win7_qxl', None):
            qxl_files = win7_qxl_files(self.a)
        super().prepare()
        m = self.medium
        if qxl_files:
            os.mkdir(os.path.join(m, 'QXL'))
            for path in qxl_files:
                name = os.path.basename(path)
                staged = os.path.join(m, 'QXL', name)
                shutil.copyfile(path, staged)
                self.pkg['QXL/' + name] = q.sha256_file(staged)
        if xp_qxl:
            self.pkg['RDCUDEV.EXE'] = q.sha256_file(os.path.join(m, 'RDCUDEV.EXE'))
            with open(os.path.join(m, 'XPQXL.ON'), 'w'):
                pass
        # The matrix's leg stays for its install, under another name; this
        # folder's leg takes the name E0HELP looks for.
        shutil.move(os.path.join(m, 'E0LEG.CMD'), os.path.join(m, 'E0MLEG.CMD'))
        os.remove(os.path.join(m, 'E0LEG.BAT'))
        for f in os.listdir(P_GUEST):
            if f.upper().endswith(('.CMD', '.REG', '.VBS')):
                shutil.copy(os.path.join(P_GUEST, f), m)
        shutil.move(os.path.join(m, 'PLEG.CMD'), os.path.join(m, 'E0LEG.CMD'))
        shutil.copy(self.a.psleep, os.path.join(m, 'PSLEEP.EXE'))
        self.pkg['PSLEEP.EXE'] = q.sha256_file(os.path.join(m, 'PSLEEP.EXE'))
        standby = getattr(self.a, 'standby', None)
        if standby:
            with open(os.path.join(m, 'STANDBY.REG'), 'wb') as f:
                f.write(standby_reg(standby, self.a.keepbot, self.a.ss))
            if self.a.keepbot == 'absent':
                with open(os.path.join(m, 'KEEPBOT.ABS'), 'w'):
                    pass
            if self.a.ss is not None:
                with open(os.path.join(m, 'SS-%s.ON' % self.a.ss), 'w'):
                    pass
        if self.a.uas:
            src = os.path.join(self.dir, 'uas-src')
            os.mkdir(src)
            if self.a.prun:
                shutil.copy(self.a.prun, os.path.join(src, 'PRUN.EXE'))
                self.pkg['UAS/PRUN.EXE'] = q.sha256_file(self.a.prun)
            hold = bytes(i ^ 0xa5 for i in range(256)) * 16
            with open(os.path.join(src, 'UASHOLD.BIN'), 'wb') as f:
                f.write(hold)
            shutil.copy(os.path.join(src, 'UASHOLD.BIN'), os.path.join(m, 'E0DATA'))
            with open(os.path.join(src, 'PRUNDATA.BIN'), 'wb') as f:
                for page in range(8192):
                    f.write(bytes([(0x5a ^ page ^ (page >> 8)) & 0xff]) * 4096)
            self.uas_disk = os.path.join(self.dir, 'uas.qcow2')
            # The IDE setup disk and BOT stick use the default vvfat
            # signature. Windows can take a fixed disk with that ID offline.
            signature = 0x31534155 if self.a.uas == 'off' else None  # UAS1
            q.make_fat_image(self.qimg, src, self.uas_disk, disk_signature=signature)
            with open(os.path.join(m, 'UAS.ON'), 'w'):
                pass
        if getattr(self.a, 'acpi_2000', False):
            with open(os.path.join(m, 'ACPI2000.ON'), 'w'):
                pass
        self.note('medium: power leg as E0LEG.CMD, the matrix leg as E0MLEG.CMD')

    def trace_path(self, tag):
        return os.path.join(self.dir, 'trace-%s.log' % tag)

    def cold_devices(self, tag):
        # Use PS/2 for the unsigned-driver click while Windows is binding
        # xHCI. The USB test mouse is present from the next cold boot.
        return [device for device in COLD
                if not (device[1] == 'e0mouse' and tag == 'b1' and self.watch_class is Win7StandbyWatch)]

    def qemu_args(self, tag):
        self.cold_hub = False
        a = super().qemu_args(tag)
        a[a.index('-name') + 1] = 'pw-' + self.a.guest
        uas_port = '4'
        if getattr(self.a, 'uas', None) and self.a.guest in ('xp', '2000'):
            index = a.index('qemu-xhci,id=xh,p2=4,p3=0')
            a[index] = 'qemu-xhci,id=xh,p2=5,p3=5'
            uas_port = '5'
        if getattr(self.a, 'win7_qxl', None) and tag not in ('setup', 'b1'):
            a[a.index('VGA,id=e0vga,addr=0x2')] = 'qxl-vga,id=e0vga,addr=0x2'
        if tag != 'setup':
            a += ['-blockdev', 'node-name=e0stk,driver=qcow2,file.driver=file,file.filename=' + self.stick]
            for drv, did, port in self.cold_devices(tag):
                d = ['%s' % drv, 'id=' + did, 'bus=xh.0', 'port=' + port]
                if drv == 'usb-kbd':
                    d.append('display=e0vga')
                elif drv == 'usb-storage':
                    d += ['drive=e0stk', 'removable=on', 'serial=E0STICK0001']
                a += ['-device', ','.join(d)]
            if getattr(self.a, 'uas', None):
                a += ['-blockdev', 'node-name=e0uas,driver=qcow2,file.driver=file,file.filename=' + self.uas_disk,
                      '-device', 'usb-uas,id=uas0,bus=xh.0,port=' + uas_port + ',serial=UAS0001',
                      '-device', 'scsi-hd,bus=uas0.0,drive=e0uas,serial=UAS0001,removable=' + self.a.uas]
        for e in TRACE_EVENTS:
            a += ['-trace', e]
        if getattr(self.a, 'standby', None):
            a += ['-trace', 'usb_xhci_reset']
        a += ['-D', self.trace_path(tag)]
        return a

    def start(self, tag):
        p = super().start(tag)
        if tag != 'setup':
            self.plugged = {PORT_NAMES[int(port)] for _, _, port in self.cold_devices(tag)}
        return p

    def plug(self, what):
        if what != 'hub':
            return super().plug(what)
        if what in self.plugged:
            return
        r = q.qmp(self.qmp, 'device_add', {'driver': 'usb-hub', 'id': 'phub', 'bus': 'xh.0',
                                           'port': str(HUB_PORT)}, allow_error=True)
        time.sleep(2)
        info = q.hmp(self.qmp, 'info usb')
        # device_add answers {} when it takes the device, an error object
        # when it refuses it.
        ok = r == {} and 'ID: phub' in info
        if ok:
            self.plugged.add(what)
        self.hub = {'device_add': r, 'listed': 'ID: phub' in info, 'plugged': ok}
        self.note('hub on root port %d: device_add %s, %s: %s' % (
            HUB_PORT, r, 'plugged' if ok else 'NOT plugged', info.strip().replace('\r\n', ' / ')))

    def trace_lines(self, tag):
        try:
            with open(self.trace_path(tag), 'rb') as f:
                return len(f.read().splitlines())
        except OSError:
            return 0

    def wake_s3(self):
        """Waits for QEMU's status "suspended", leaves the machine asleep
        for --sleep seconds and wakes it with system_wakeup."""
        rec = {'asked': round(time.time() - self.t0)}
        t = time.time()
        st = None
        returned = False
        while time.time() - t < 300:
            try:
                st = (q.qmp(self.qmp, 'query-status') or {}).get('status')
            except Exception as e:
                st = 'error: %s' % e
            if st == 'suspended':
                break
            # The sleep call came back without the machine going to sleep.
            if any(l.startswith('E0 EXIT suspend-s3') for l in q.serial_lines(self.serial)):
                returned = True
                break
            time.sleep(2)
        rec['status'] = st
        if st != 'suspended':
            rec['suspended_after_s'] = None
            rec['returned_after_s'] = round(time.time() - t) if returned else None
            self.shot('s3-not-suspended')
            self.note('s3: status %s, not suspended (%s); no wake sent; screen s3-not-suspended' % (
                st, 'sleep-call return detected %d s after the host handled the standby-request marker' % rec['returned_after_s'] if returned else 'in 300 s'))
            self.power['s3'] = rec
            return
        rec['suspended_after_s'] = round(time.time() - t)
        self.note('s3: suspended %d s after the guest asked; asleep for %d s' % (rec['suspended_after_s'],
                                                                              self.a.sleep))
        time.sleep(self.a.sleep)
        if getattr(self.a, 'standby', None):
            rec['wake_boot'] = self.boots[-1]
            rec['wake_trace_line'] = self.trace_lines(rec['wake_boot'])
        r = q.qmp(self.qmp, 'system_wakeup', allow_error=True)
        t = time.time()
        st = None
        while time.time() - t < 60:
            st = (q.qmp(self.qmp, 'query-status') or {}).get('status')
            if st == 'running':
                break
            time.sleep(1)
        rec['wakeup'] = r
        rec['status_after'] = st
        rec['running_after_s'] = round(time.time() - t) if st == 'running' else None
        self.note('s3: system_wakeup (%s); status %s' % (r, st))
        self.power['s3'] = rec

    def on_line(self, l, w):
        if l.startswith('E0 WANT wake s3'):
            self.note('guest: ' + l)
            self.wake_s3()
            return
        if l.startswith('E0 WANT mark '):
            self.note('guest: ' + l)
            name = l.split()[3]
            tag = self.boots[-1]
            n = self.trace_lines(tag)
            self.marks.append({'name': name, 'boot': tag, 'trace_line': n})
            self.note('mark %s: boot %s, trace line %d' % (name, tag, n))
            return
        if l.startswith('E0 NOTE s4 hibernating'):
            self.note('guest: ' + l)
            self.power['s4'] = {'asked': round(time.time() - self.t0), 'boot': self.boots[-1]}
            return
        super().on_line(l, w)

    def finish(self):
        super().finish()
        p = os.path.join(self.dir, 'result.json')
        with open(p) as f:
            rec = json.load(f)
        rec['power'] = self.power
        rec['marks'] = self.marks
        rec['hub'] = self.hub
        rec['sleep_s'] = self.a.sleep
        rec['uas'] = getattr(self.a, 'uas', None)
        standby = getattr(self.a, 'standby', None)
        rec['standby'] = standby
        if standby:
            s3 = self.power.get('s3', {})
            wake_trace = []
            if 'wake_boot' in s3:
                boot = s3['wake_boot']
                end = next((m['trace_line'] for m in self.marks
                            if m['boot'] == boot and m['name'] == 's3-done'), None)
                wake_trace = read_text(self.trace_path(boot)).splitlines()[s3['wake_trace_line']:end]
            logs = self.logs()
            if self.a.guest == '7' or any((self.a.uas, self.a.keepbot, self.a.ss,
                                          self.a.expect_uas, self.a.expect_bot)):
                result, grid = standby_grid(self.a, rec, logs, s3, wake_trace)
                rec['standby_grid'] = grid
                for reason in grid['incomplete']:
                    self.note('standby %s incomplete: %s' % (standby, reason))
            else:
                result = standby_checks(standby, rec, logs, s3, wake_trace)
            if getattr(self.a, 'xp_qxl', None):
                result['qxl-install'] = exits_of(rec['lines']).get('xp-qxl') in ('0', '3')
            self.standby_pass = all(result.values())
            rec['standby_checks'] = result
            for name, passed in result.items():
                self.note('standby %s %s: %s' % (standby, name, 'PASS' if passed else 'FAIL'))
        with open(p, 'w') as f:
            json.dump(rec, f, indent=1)


# ---------------------------------------------------------------- summary

def standby_values(standby, keepbot=None, ss=None):
    keep = standby == 'keep'
    bot = 2 if keep else 0
    if keepbot is not None:
        bot = None if keepbot == 'absent' else int(keepbot)
    values = {'RdcUsbXhciResumeReinit': 2, 'RdcUsbResumeKeep': int(keep), 'RdcUsbResumeKeepBot': bot}
    if ss is not None:
        values['RdcUsbSelectiveSuspend'] = int(ss)
    return values


def standby_reg(standby, keepbot=None, ss=None):
    lines = ['REGEDIT4', '', r'[HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Services\RdcUsb]']
    for name, value in standby_values(standby, keepbot, ss).items():
        lines.append('"%s"=%s' % (name, '-' if value is None else 'dword:%08x' % value))
    return ('\r\n'.join(lines) + '\r\n').encode('ascii')


def retained_read(log, *labels):
    reads = [re.search(r'^PSLEEP: ' + re.escape(label) +
                       r' (PASS|LOST|returned different data)\b', log, re.M)
             for label in labels]
    states = [match[1] if match else 'not read' for match in reads]
    if 'returned different data' in states:
        return 'CHANGED'
    if 'LOST' in states:
        return 'LOST'
    return 'kept' if all(state == 'PASS' for state in states) else 'not read'


# Exit codes from guest/prun.c.
PRUN_DROP_CODES = (12, 13, 14)  # HOLD_READ_FAILED, HOLD_DATA_FAILED, PAGE_DATA_FAILED
PRUN_RIG_FAILURES = {
    10: 'OPEN_FAILED',
    11: 'MAP_FAILED',
    15: 'TRIM_FAILED',
    16: 'LOG_FAILED',
    17: 'NO_WAKE_PASS',
}


def prun_reading(lines, psleep):
    match = re.search(r'^PSLEEP: PRUN at wake (alive|gone|unknown)\b', psleep, re.M)
    wake = match[1] if match else 'not read'
    code = exits_of(lines).get('prun')
    if code is None:
        return wake, 'not read'
    if code in ('died', 'timeout'):
        return wake, code
    try:
        return wake, int(code, 10) & 0xffffffff
    except ValueError:
        return wake, 'unrecognized exit %s' % code


def standby_grid(a, rec, logs, s3, wake_trace):
    result = standby_checks(a.standby, rec, logs, s3, wake_trace, a.keepbot, a.ss)
    del result['old-handle']
    checks = checks_of(rec['lines'])
    exits = exits_of(rec['lines'])
    log = logs.get('psleep-s3', '')
    result['install'] = exits.get('install') in ('0', '3')
    if a.keepbot == 'absent':
        result['keepbot-default'] = exits.get('keepbot-delete') == '0'
    bot_labels = ('retained read', 'settled retained read') if a.uas else ('retained read',)
    bot = retained_read(log, *bot_labels)
    uas = retained_read(log, 'UAS retained read', 'UAS settled retained read')
    wake, code = prun_reading(rec['lines'], log)
    prun = code
    dropped = code == 'died'
    if isinstance(code, int):
        prun = 'exit 0' if code == 0 else 'exit 0x%08X' % code
        dropped = code in PRUN_DROP_CODES or code >= 0x80000000
    incomplete = []
    if a.uas:
        marker = re.search(r'^PSLEEP: wake marker (PASS|FAIL)[ \t\r]*$', log, re.M)
        if marker is None:
            incomplete.append('PSLEEP wake marker missing')
        elif marker[1] == 'FAIL':
            incomplete.append('PSLEEP wake marker failed')
        if code != 0 and not dropped:
            failure = PRUN_RIG_FAILURES.get(code)
            incomplete.append('PRUN %s (%s)' % (failure, prun) if failure else 'PRUN ' + prun)
        result['uas-evidence'] = not incomplete
        for key in ('uas-binding', 'prun-ready'):
            result[key] = checks.get(key, ('',))[0] == 'PASS'
        result['fresh-io'] = result['fresh-io'] and checks.get('uas-s3-read', ('',))[0] == 'PASS'
    if a.expect_uas == 'kept':
        result['expect-uas'] = not incomplete and uas == 'kept' and wake == 'alive' and code == 0
    elif a.expect_uas == 'dropped':
        result['expect-uas'] = not incomplete and dropped
    if a.expect_bot:
        result['expect-bot'] = {'kept': 'kept', 'dropped': 'LOST'}[a.expect_bot] == bot
    ring = logs.get('wake-ring')
    if ring is not None:
        ring = tree_report.xhci_log_text(ring)
        ring = re.findall(r'(?im)^[ \t]*(?:\|[ \t]*)?((?:resume\.keep|pnp\.pdo)[^\r\n]*)', ring)
    return result, {
        'guest': a.guest, 'uas_removable': a.uas, 'keepbot': a.keepbot or (2 if a.standby == 'keep' else 0),
        'ss': a.ss, 'uas_old_handle': uas, 'bot_old_handle': bot,
        'prun': prun, 'prun_at_wake': wake, 'fresh_io': result['fresh-io'] and result['host-readback'],
        'reinitialized': result['reinitialized'], 'incomplete': incomplete,
        'driver_log': [line.strip() for line in ring] if ring is not None else None,
    }


def standby_checks(standby, rec, logs, s3, wake_trace, keepbot=None, ss=None):
    lines = rec['lines']
    checks = checks_of(lines)
    exits = exits_of(lines)
    old = 'PASS' if standby == 'keep' else 'LOST'
    settings = logs.get('standby-settings', '')
    expected = standby_values(standby, keepbot, ss)
    return {
        'settings': bool(settings) and all(
            not re.search(r'^\s*%s\s' % name, settings, re.M | re.I) if value is None
            else re.search(r'^\s*%s\s+REG_DWORD\s+0x%x\s*$' % (name, value), settings, re.M | re.I)
            for name, value in expected.items()),
        'sleep-and-wake': (s3.get('suspended_after_s') is not None and
                           s3.get('status_after') == 'running' and exits.get('suspend-s3') == '0'),
        'reinitialized': any('usb_xhci_reset' in line for line in wake_trace),
        'old-handle': ('PSLEEP: retained read ' + old in logs.get('psleep-s3', '')),
        'host-readback': (bool(rec['rand_sha256']) and
                          rec['stick_readback_sha256'].get('RAND2.BIN') == rec['rand_sha256']),
        'fresh-io': all(checks.get(k, ('',))[0] == 'PASS' for k in
                        ('stick-s3-write', 'stick-s3-read', 'kbd-s3')),
    }


def read_text(path):
    try:
        with open(path, 'rb') as f:
            return f.read().decode('latin-1')
    except OSError:
        return ''


def evaluate(d):
    with open(os.path.join(d, 'result.json')) as f:
        rec = json.load(f)
    boots = rec.get('boots', [])
    serials = [(t, q.serial_lines(os.path.join(d, 'serial-%s.log' % t))) for t in boots]
    lines = rec.get('lines', [])
    checks = checks_of(lines)
    exits = exits_of(lines)
    back = rec.get('stick_readback_sha256', {})
    want = rec.get('rand_sha256')
    mouse = rec.get('mouse', {})

    def c(k):
        return checks.get(k, ('-', ''))[0]

    def devs(name, rand):
        v = back.get(rand)
        host = '-' if v is None else ('equal' if v == want else 'DIFFERS')
        m = mouse.get('mouse-' + name)
        return 'kbd %s; mouse %s; stick %s/%s host=%s' % (
            c('kbd-' + name), ('%s px' % m.get('pixels_changed')) if m else '-',
            c('stick-%s-write' % name), c('stick-%s-read' % name), host)

    res = {}
    res['install'] = 'exit %s' % exits.get('install', '-')
    res['base'] = devs('base', 'RAND1.BIN')
    s3 = rec.get('power', {}).get('s3')
    skipped = sleep_skipped(lines)
    if 's3' in skipped:
        res['s3'] = 'not tried (%s)' % skipped['s3']
    elif s3 is None:
        res['s3'] = 'not asked'
    else:
        res['s3'] = s3_text(s3, exits.get('suspend-s3', '-'))
    slept = s3 is not None and s3.get('suspended_after_s') is not None
    res['s3dev'] = ('' if slept else '(no standby before it) ') + devs('s3', 'RAND2.BIN')
    if 's4' in skipped:
        res['s4'] = 'not tried (%s)' % skipped['s4']
    else:
        s4 = s4_reading(serials)
        res['s4'] = '%s (went in %s, back in %s); suspend exit %s' % (
            s4['outcome'], s4['went'], s4['back'], exits.get('suspend-s4', '-'))
    res['s4dev'] = ('(no hibernation before it) ' if 's4' in skipped else '') + devs('s4', 'RAND3.BIN')
    # Selective suspend: the start that marked its idle time.
    marks = rec.get('marks', [])
    m0 = next((m for m in marks if m['name'] == 'idle-start'), None)
    links = parse_links(read_text(os.path.join(d, 'trace-%s.log' % m0['boot']))) if m0 else []
    usb3_ports = 0
    for arg in rec.get('qemu_args', []):
        match = re.match(r'qemu-xhci,id=xh,.*\bp3=(\d+)(?:,|$)', arg)
        if match:
            usb3_ports = int(match[1])
            break
    ss = ss_reading(links, marks, bool((rec.get('hub') or {}).get('plugged')), usb3_ports)
    res['ss'] = ss['text']
    res['hub'] = ss['hub_text']
    res['ssdev'] = devs('ss', 'RAND4.BIN')
    res['ssvalues'] = '; '.join(ss_value_exits(lines)) or '-'
    dbg = {}
    for t in boots:
        dbg[t] = debug_counts(read_text(os.path.join(d, 'debugcon-%s.log' % t)))
    res['debug'] = dbg
    res['boot_kinds'] = boot_kinds(serials)
    res['end'] = 'END seen' if any(l.startswith('E0 END') for l in lines) else 'did not reach END'
    res['selective'] = ss
    if rec.get('guest') == '2000' and not rec.get('standby', 'standby_checks' in rec):
        for key in ('s3', 's3dev', 's4', 's4dev'):
            del res[key]
        if rec.get('uas') or 'uas-read' in checks:
            res['uas-binding'] = c('uas-binding')
            res['uas-read'] = c('uas-read')
    if 'standby_grid' in rec:
        res['standby_grid'] = rec['standby_grid']
        res['standby_checks'] = rec['standby_checks']
    return rec, res


ITEMS = [
    ('install', 'Install (RDCUINST /yes)'),
    ('base', 'Initial keyboard, mouse, stick'),
    ('s3', 'Standby (S3), woken over QMP'),
    ('s3dev', 'After the standby: keyboard, mouse, stick'),
    ('s4', 'Hibernation (S4), QEMU started again'),
    ('s4dev', 'After the hibernation: keyboard, mouse, stick'),
    ('ssvalues', 'Selective suspend values written (exit codes)'),
    ('ss', 'Selective suspend: link states while idle'),
    ('hub', 'Selective suspend: the hub never suspended'),
    ('ssdev', 'After the idle time: keyboard, mouse, stick'),
    ('boot_kinds', 'How each start began'),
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
        if 'standby_grid' in res:
            row = res['standby_grid']
            text.append('  {guest} | uas removable {uas_removable} | keepbot {keepbot} | ss {ss} | '
                        'UAS {uas_old_handle} | BOT {bot_old_handle} | PRUN {prun_at_wake} {prun} | '
                        'fresh I/O {fresh_io} | wake reset {reinitialized}'.format(**row))
            for reason in row.get('incomplete', ()):
                text.append('  INCOMPLETE ' + reason)
            for k, passed in res['standby_checks'].items():
                if not passed:
                    text.append('  FAIL ' + k)
            if row['driver_log']:
                text.extend('  ' + line for line in row['driver_log'])
            else:
                text.append('  Driver log: ' + ('no matching lines' if row['driver_log'] == []
                                                 else 'not read'))
            continue
        for k, title in ITEMS:
            if k in ('s3', 's3dev', 's4', 's4dev') and k not in res:
                continue
            text.append('  %-50s %s' % (title, res.get(k, '-')))
        for k in ('uas-binding', 'uas-read'):
            if k in res:
                text.append('  %-50s %s' % (k, res[k]))
    with open(os.path.join(work, 'power.json'), 'w') as f:
        json.dump(out, f, indent=1)
    with open(os.path.join(work, 'power.txt'), 'w') as f:
        f.write('\n'.join(text) + '\n')
    print('\n'.join(text))


def one(a):
    if run_e0.PROFILES[a.guest].get('family') != 'nt':
        raise SystemExit('%s: not served (the power leg is written for Windows 2000 and later)' % a.guest)
    if a.acpi_2000 and (a.guest != '2000' or not a.standby):
        raise SystemExit('--acpi-2000 requires --guest 2000 and --standby')
    if a.standby and a.guest not in ('xp', '7', '10') and not a.acpi_2000:
        raise SystemExit('--standby requires an ACPI profile')
    if any((a.keepbot, a.ss, a.expect_uas, a.expect_bot)) and not a.standby:
        raise SystemExit('UAS and standby policy or expectations require --standby')
    if a.uas:
        if a.guest == '2000' and not a.standby:
            pass
        elif (a.guest not in ('xp', '7') or a.standby != 'keep'
              or not a.prun or not os.path.isfile(a.prun)):
            raise SystemExit('--uas requires Windows 2000 without standby, or XP/7 --standby keep with --prun')
        for name in ('rdcuas.inf', 'rdcuas.sys'):
            if not os.path.isfile(os.path.join(a.package, 'nt-x86', name)):
                raise SystemExit('missing nt-x86/' + name + ' in --package')
    elif a.expect_uas:
        raise SystemExit('--expect-uas requires --uas')
    r = Power(a)
    r.prepare()
    ok = False
    try:
        r.setup_boot()
        ok = r.leg()
    except Exception as e:
        r.note('stopped: %s' % e)
    finally:
        r.finish()
    r.note('reading %s' % ('ended (E0 END seen)' if ok else 'did not reach its end'))
    if a.guest == '2000' and a.uas:
        checks = checks_of(r.all_lines())
        ok = ok and all(checks.get(key, ('',))[0] == 'PASS' for key in ('uas-read', 'uas-binding'))
    return 0 if ok and getattr(r, 'standby_pass', True) else 1


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    o = sub.add_parser('one')
    o.add_argument('--guest', required=True, choices=nt_profiles())
    o.add_argument('--base', required=True)
    o.add_argument('--package', required=True)
    o.add_argument('--e0cm', required=True)
    o.add_argument('--e0help', required=True, help='pinned E0HELP.EXE for the Win32 logon helper')
    o.add_argument('--psleep', required=True, help='PSLEEP.EXE, built by build-psleep.cmd')
    o.add_argument('--work', required=True)
    o.add_argument('--port', type=int, required=True)
    o.add_argument('--standby', choices=('keep', 'fallback'),
                   help='S3 with xHCI reinitialization and a BOT file held open')
    o.add_argument('--uas', choices=('on', 'off'), help='add the UAS disk with this SCSI removable bit')
    o.add_argument('--prun', help='PRUN.EXE, built by build-prun.cmd (required with --uas)')
    o.add_argument('--keepbot', choices=('0', '2', 'absent'), help='override the standby BOT policy')
    o.add_argument('--ss', choices=('0', '1'), help='set the selective suspend policy for standby')
    o.add_argument('--expect-uas', choices=('kept', 'dropped'))
    o.add_argument('--expect-bot', choices=('kept', 'dropped'))
    o.add_argument('--acpi-2000', action='store_true',
                   help='use the 2000 SP4 ACPI HAL image for standby')
    o.add_argument('--cdrom')
    o.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    o.add_argument('--layout', choices=('qwerty', 'dvorak'))
    o.add_argument('--sleep', type=int, default=30, help='seconds the machine is left in standby (default 30)')
    o.add_argument('--vga', help="the display device in place of the profile's (as cirrus-vga)")
    o.add_argument('--win7-qxl', metavar='DIR', help='stage the Windows 7 x86 QXL package for standby boots')
    o.add_argument('--xp-qxl', metavar='DIR', help='use the Windows XP x86 QXL package for standby')
    run_matrix.add_leg_args(o)
    s = sub.add_parser('summary')
    s.add_argument('--work', required=True)
    a = ap.parse_args()
    if a.cmd == 'one':
        return one(a)
    summary(a.work)
    return 0


if __name__ == '__main__':
    sys.exit(main())
