"""One urb32 reading on one guest (README.md): URB_FUNCTION_CONTROL_TRANSFER_EX
(0x32) put on a device stack by the test-only function driver urb32t.sys
on QEMU's usb-storage device, with Windows' own EHCI stack serving the
controller (--hc ehci), Windows' own xHCI stack on qemu-xhci (--hc
msxhci: Windows 8 and later), or this project's rdcuxhci.sys on qemu-xhci
(--hc xhci, --package the rdcu-nt package to install). With --hc msxhci the
guest first sets the test-only filter urb32f.sys below every USB and HID
device and asks for the keyboard, mouse and stick to be plugged, so that
the 0x32 requests Windows' own drivers send are written to port 0xE9.
Test scaffolding.

  python run_urb32.py --guest <profile> --base <image> --hc ehci|msxhci|xhci
                      --u32 <make-urb32.ps1 output> --tool <build-rdcudev output>
                      --work <folder> [--package <make-package.ps1 output>]
                      [--watch] [--cases c01,c02,...] [--name N] [--port N]

The guest is driven by tests/guests/rdcu-nt's run_rdcu.py and its guest
files, imported and copied as they are: its set-up start (RSETUP.CMD: the
poller, test-signing on 64-bit Windows) and its boot loop; the phase file
the poller runs is this folder's guest/U32LEG.CMD. The base image is only
read: the guest runs on a qcow2 overlay in <work>/<name>.
"""

import argparse
import faulthandler
import json
import os
import shutil
import struct
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
RDCU = os.path.join(os.path.dirname(HERE), 'rdcu-nt')
sys.path.insert(0, RDCU)
# No __pycache__ written beside rdcu-nt's files.
sys.dont_write_bytecode = True
import qemuguest as q          # noqa: E402
import run_rdcu                # noqa: E402

RDCU_GUEST = ('RSETUP.CMD', 'RPOLL.CMD', 'RRUN.VBS', 'RSETNT.REG', 'RINFO.VBS', 'RELEV.VBS')

# Windows 10 22H2 images installed on an i440FX machine with an IDE disk
# and the standard VGA, US keyboard (their README.txt gives the line);
# the set-up start's elevated prompt through RELEV.VBS. Booting to the
# desktop takes about 7 minutes under TCG on a loaded host.
W10_HW = ['-machine', 'pc', '-accel', 'tcg,thread=multi', '-cpu', 'qemu64', '-smp', '2',
          '-rtc', 'base=localtime']
EXTRA_PROFILES = {
    'w10i': dict(name='Windows 10 (i440FX image)', arch='x86', layout='qwerty', watch='nt6', board='i440',
                 elevate='vbs', hw=W10_HW + ['-m', '3072'], vga='VGA', min_boot=600),
    'w10i64': dict(name='Windows 10 x64 (i440FX image)', arch='amd64', layout='qwerty', watch='nt6',
                   board='i440', elevate='vbs', hw=W10_HW + ['-m', '4096'], vga='VGA', min_boot=600),
}
run_rdcu.PROFILES.update(EXTRA_PROFILES)

def kbd_reports(path):
    """The HID SET_REPORT(Output) requests a QEMU usb pcap file holds (the
    Linux usbmon format QEMU writes, 64-byte headers): for each submission,
    its time, its data byte (the LED bits: 1 Num Lock, 2 Caps Lock, 4 Scroll
    Lock) and the status of its completion."""
    try:
        with open(path, 'rb') as f:
            d = f.read()
    except OSError:
        return None
    if len(d) < 24:
        return []
    out = []
    pend = {}
    o = 24
    while o + 16 <= len(d):
        ts, tu, incl, _ = struct.unpack_from('<IIII', d, o)
        rec = d[o + 16:o + 16 + incl]
        o += 16 + incl
        if len(rec) < 64:
            continue
        uid = rec[0:8]
        kind = chr(rec[8])
        xtype = rec[9]
        status = struct.unpack_from('<i', rec, 28)[0]
        setup = rec[40:48]
        data = rec[64:]
        if xtype != 2:
            continue
        if kind == 'S' and setup[0] == 0x21 and setup[1] == 0x09 and setup[3] == 0x02:
            pend[uid] = len(out)
            out.append({'t': ts + tu / 1e6, 'setup': setup.hex(), 'data': data.hex(), 'status': None})
        elif kind == 'C' and uid in pend:
            out[pend.pop(uid)]['status'] = status
    return out


# The devices plugged on request with --hc msxhci, each on its own root port.
PLUG = {'kbd': ('usb-kbd', 'u32kbd', '1'), 'mouse': ('usb-mouse', 'u32mouse', '2'),
        'stick': ('usb-storage', 'u32stick', '4')}


class U32Reading(run_rdcu.Reading):

    def prepare(self):
        if os.path.exists(self.dir):
            raise SystemExit('%s exists already: a reading starts from a new folder' % self.dir)
        os.makedirs(self.shots)
        fmt = q.image_format(self.qimg, self.a.base)
        self.disk = os.path.join(self.dir, 'disk.qcow2')
        q.new_overlay(self.qimg, self.a.base, fmt, self.disk)
        self.note('overlay %s over %s (%s)' % (self.disk, self.a.base, fmt))
        m = os.path.join(self.dir, 'medium')
        os.makedirs(os.path.join(m, 'PKG'))
        os.makedirs(os.path.join(m, 'U32'))
        for f in RDCU_GUEST:
            shutil.copy(os.path.join(RDCU, 'guest', f), m)
        shutil.copy(os.path.join(HERE, 'guest', 'U32LEG.CMD'), os.path.join(m, 'RLEG.CMD'))
        arch = self.p['arch']
        shutil.copy(os.path.join(self.a.tool, arch, 'RDCUDEV.EXE'), os.path.join(m, 'RDCUDEV.EXE'))
        for f in os.listdir(os.path.join(self.a.u32, arch)):
            shutil.copy(os.path.join(self.a.u32, arch, f), os.path.join(m, 'U32', f))
        shutil.copy(os.path.join(self.a.u32, 'urb32t.cer'), os.path.join(m, 'U32', 'urb32t.cer'))
        if self.watching():
            with open(os.path.join(m, 'U32', 'WATCH.ON'), 'w') as f:
                f.write('x\n')
        if self.a.cases:
            with open(os.path.join(m, 'U32', 'CASES.TXT'), 'w') as f:
                f.write(' '.join(self.a.cases.split(',')) + '\n')
        if self.a.hc == 'xhci':
            for f in os.listdir(os.path.join(self.a.package, arch)):
                shutil.copy(os.path.join(self.a.package, arch, f), os.path.join(m, 'PKG', f))
            shutil.copy(os.path.join(self.a.package, 'rdcutest.cer'), os.path.join(m, 'PKG', 'rdcutest.cer'))
        else:
            # RSETUP.CMD adds PKG\rdcutest.cer; with no rdcuxhci package the
            # test's own certificate stands in.
            shutil.copy(os.path.join(self.a.u32, 'urb32t.cer'), os.path.join(m, 'PKG', 'rdcutest.cer'))
        self.medium = m
        src = os.path.join(self.dir, 'stick-src')
        os.makedirs(src)
        with open(os.path.join(src, 'URB32.TXT'), 'w') as f:
            f.write('urb32 test stick\n')
        self.stick = os.path.join(self.dir, 'stick.qcow2')
        q.make_fat_image(self.qimg, src, self.stick)
        self.pkg_hashes = dict((os.path.join(r, f)[len(m) + 1:], q.sha256_file(os.path.join(r, f)))
                               for r, _, fs in os.walk(m) for f in fs if r != m or f.endswith('.EXE'))
        self.note('medium %s (%s), controller %s' % (m, arch, self.a.hc))

    def qemu_args(self, tag):
        a = list(self.p['hw'])
        a += ['-name', 'urb32-' + (self.a.name or self.a.guest), '-nic', 'none',
              '-vga', 'none', '-device', '%s,id=rvga,addr=0x2' % self.p['vga'],
              '-display', 'none', '-vnc', '127.0.0.1:%d' % self.vnc,
              '-qmp', 'tcp:127.0.0.1:%d,server=on,wait=off' % self.qmp,
              '-monitor', 'none', '-parallel', 'none',
              '-serial', 'file:' + os.path.join(self.dir, 'serial-%s.log' % tag),
              '-chardev', 'file,id=dbg,path=' + os.path.join(self.dir, 'debugcon-%s.log' % tag),
              '-device', 'isa-debugcon,iobase=0xe9,chardev=dbg',
              '-action', 'reboot=shutdown',
              '-drive', 'if=none,id=hd0,format=qcow2,file=' + self.disk,
              '-drive', 'if=none,id=md0,format=raw,snapshot=on,file=fat:16:' + self.medium,
              '-drive', 'if=none,id=st0,format=qcow2,file=' + self.stick]
        if self.p['board'] == 'q35':
            a += ['-device', 'ide-hd,drive=hd0,bus=ide.0,bootindex=0',
                  '-device', 'ide-hd,drive=md0,bus=ide.1',
                  '-device', 'pcie-root-port,id=rpx,bus=pcie.0,addr=0x1c.0,chassis=20,slot=20']
            bus = ',bus=rpx'
        else:
            a += ['-device', 'ide-hd,drive=hd0,bus=ide.0,unit=0',
                  '-device', 'ide-hd,drive=md0,bus=ide.0,unit=1', '-boot', 'order=c']
            bus = ''
        if self.a.hc == 'ehci':
            a += ['-device', 'usb-ehci,id=hc' + bus,
                  '-device', 'usb-storage,bus=hc.0,port=1,drive=st0,removable=on,serial=URB32STICK01']
        elif self.watching():
            # Nothing plugged at the start: the guest asks for each device.
            a += ['-device', 'qemu-xhci,id=hc,p2=4,p3=4' + bus]
        else:
            a += ['-device', 'qemu-xhci,id=hc,p2=4,p3=4' + bus,
                  '-device', 'usb-storage,bus=hc.0,port=4,drive=st0,removable=on,serial=URB32STICK01']
        return a

    def wait_desktop(self, proc, minimum, maximum):
        return run_rdcu.Reading.wait_desktop(self, proc, max(minimum, self.p.get('min_boot', 0)),
                                             max(maximum, 2 * self.p.get('min_boot', 0)))

    def watching(self):
        return self.a.hc == 'msxhci' or (self.a.hc == 'xhci' and self.a.watch)

    def plug(self, what):
        if not self.watching():
            return run_rdcu.Reading.plug(self, what)
        if what in self.plugged or what not in PLUG:
            return
        drv, ident, port = PLUG[what]
        args = {'driver': drv, 'id': ident, 'bus': 'hc.0', 'port': port}
        if what == 'kbd':
            # Every packet of the keyboard, for its LED reports.
            args['pcap'] = os.path.join(self.dir, 'kbd-%d.pcap' % len(self.boots))
        if what == 'stick':
            args.update({'drive': 'st0', 'removable': True, 'serial': 'URB32STICK01'})
        r = q.qmp(self.qmp, 'device_add', args, allow_error=True)
        self.plugged.add(what)
        time.sleep(2)
        self.note('plugged %s (%s): %s' % (what, r, q.hmp(self.qmp, 'info usb').strip().replace('\r\n', ' / ')))

    def on_line(self, l, w):
        run_rdcu.Reading.on_line(self, l, w)
        if l.startswith('R WANT leds'):
            # Each lock key twice, on and off again, through QEMU's keyboard
            # input; Windows sets every keyboard's LEDs from it.
            for key in ('caps_lock', 'num_lock', 'scroll_lock'):
                for _ in range(2):
                    q.qmp(self.qmp, 'send-key', {'keys': [{'type': 'qcode', 'data': key}],
                                                 'hold-time': 100})
                    time.sleep(4)
                    self.note('pressed %s' % key)

    def finish(self):
        logs = self.logs()
        d = os.path.join(self.dir, 'logs')
        os.makedirs(d, exist_ok=True)
        for k, v in logs.items():
            with open(os.path.join(d, k.replace('#', '_') + '.txt'), 'w', encoding='latin-1') as f:
                f.write(v)
        dbg = {}
        for tag in self.boots:
            try:
                with open(os.path.join(self.dir, 'debugcon-%s.log' % tag), 'rb') as f:
                    lines = [l for l in f.read().decode('latin-1').splitlines() if l.strip()]
            except OSError:
                continue
            dbg[tag] = {'lines': len(lines),
                        'function_32': [l for l in lines if '00000032' in l or '=32' in l],
                        'urb32f': [l for l in lines if l.startswith('urb32f:')]}
        rec = {
            'guest': self.a.guest, 'name': self.a.name or self.a.guest, 'system': self.p['name'],
            'hc': self.a.hc, 'base': self.a.base, 'qemu': q.qemu_version(self.qemu),
            'medium_files': self.pkg_hashes, 'boots': self.boots,
            'seconds': round(time.time() - self.t0), 'lines': self.all_lines(),
            'u32': [l for l in self.all_lines() if l.startswith('R U32')],
            'debugcon': dbg, 'qemu_args': self.qemu_args('<tag>'),
            'kbd_led_reports': dict((f, kbd_reports(os.path.join(self.dir, f)))
                                    for f in sorted(os.listdir(self.dir)) if f.endswith('.pcap')),
        }
        with open(os.path.join(self.dir, 'result.json'), 'w') as f:
            json.dump(rec, f, indent=1)
        self.note('record written: %s' % os.path.join(self.dir, 'result.json'))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--guest', required=True, choices=sorted(run_rdcu.PROFILES))
    ap.add_argument('--base', required=True, help='the installed system image, only read')
    ap.add_argument('--hc', required=True, choices=['ehci', 'msxhci', 'xhci'])
    ap.add_argument('--u32', required=True, help="make-urb32.ps1's output folder")
    ap.add_argument('--tool', required=True, help="rdcu-nt build-rdcudev.cmd's output folder")
    ap.add_argument('--package', help="rdcu-nt make-package.ps1's output folder (--hc xhci)")
    ap.add_argument('--work', required=True, help='the working folder; <work>/<name> must not exist')
    ap.add_argument('--name', help='the reading folder name (default: the profile)')
    ap.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    ap.add_argument('--port', type=int, help='QMP port (VNC on the next one)')
    ap.add_argument('--watch', action='store_true',
                    help='with --hc xhci: the filter set and the devices plugged on request, as with msxhci')
    ap.add_argument('--cases', help='the cases to run, comma-separated, in that order (default: all)')
    ap.add_argument('--elevate', choices=['start-alt-c', 'start-alt-y', 'winx', 'runas', 'vbs'])
    a = ap.parse_args()
    if a.hc == 'xhci' and not a.package:
        ap.error('--hc xhci needs --package')
    r = U32Reading(a)
    r.prepare()
    stacks = open(os.path.join(r.dir, 'stacks.txt'), 'w')
    faulthandler.dump_traceback_later(900, repeat=True, file=stacks)
    ok = False
    try:
        r.setup_boot()
        ok = r.leg()
    except Exception as e:
        r.note('stopped: %s' % e)
    finally:
        r.finish()
    r.note('reading %s' % ('ended (END seen)' if ok else 'did not reach its end'))
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
