"""One detection reading on one Windows 2000 to 7 guest (README.md): the
probe RDDET.EXE run at each of four cold starts on an overlay of an
installed image, with the set of USB host controllers below, in the states
guest/DLEG.CMD makes (the system's own drivers; one controller disabled;
the OHCI driver's service disabled; three controllers taken away).

  python detect_nt.py --guest <profile> --base <image> --bin <folder>
                      --work <folder> [--name N] [--port N] [--qemu exe]

--bin is the folder build-rddet.cmd and tests/guests/rdcu-nt's
build-rdcudev.cmd built into (x86\\ and amd64\\ RDDET.EXE and RDCUDEV.EXE).
The base image is only read. The boots, the poller and the host's answers
to the dialogs are tests/guests/rdcu-nt/run_rdcu.py's, imported, not
copied: its Reading is used with the medium, the leg and the machine's
controllers replaced.
"""

import argparse
import json
import os
import shutil
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'rdcu-nt'))
import qemuguest as q     # noqa: E402
import run_rdcu           # noqa: E402

GUEST = os.path.join(HERE, 'guest')
RDCU_GUEST = os.path.join(HERE, '..', 'rdcu-nt', 'guest')

# XP x64, as xHCI98 ran its XP x64 images: i440FX, qemu64, 2048 MB.
run_rdcu.PROFILES['xp64'] = dict(
    name='Windows XP x64', arch='amd64', layout='dvorak', watch='xp', board='i440', signing_ignore=True,
    hw=run_rdcu.I440 + ['-cpu', 'qemu64', '-smp', '2', '-accel', 'tcg,thread=multi', '-m', '2048',
                        '-rtc', 'base=localtime'], vga='VGA')

# The controllers, each at a fixed PCI address so that its instance id is
# the same at every start: QEMU's UHCI of the PIIX3, two of its OHCI, its
# standalone EHCI, an ICH9 EHCI with its three UHCI companions, qemu-xhci
# and the NEC xHCI.
ALL = [
    ('uhci', 'piix3-usb-uhci,id=uhci,addr=0x5'),
    ('ohci1', 'pci-ohci,id=ohci1,addr=0x6'),
    ('ohci2', 'pci-ohci,id=ohci2,addr=0x7'),
    ('ehci', 'usb-ehci,id=ehci,addr=0x8'),
    ('ich-ehci', 'ich9-usb-ehci1,id=ich,addr=0x9.7,multifunction=on'),
    ('ich-uhci1', 'ich9-usb-uhci1,masterbus=ich.0,firstport=0,addr=0x9.0,multifunction=on'),
    ('ich-uhci2', 'ich9-usb-uhci2,masterbus=ich.0,firstport=2,addr=0x9.1'),
    ('ich-uhci3', 'ich9-usb-uhci3,masterbus=ich.0,firstport=4,addr=0x9.2'),
    ('qemu-xhci', 'qemu-xhci,id=xh,p2=4,p3=4,addr=0xa'),
    ('nec-xhci', 'nec-usb-xhci,id=nec,addr=0xb'),
]
# Phase 4: the standalone EHCI, the second OHCI and the NEC xHCI taken away.
GONE = ('ehci', 'ohci2', 'nec-xhci')


class Detect(run_rdcu.Reading):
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
        for f in ('RSETUP.CMD', 'RPOLL.CMD', 'RRUN.VBS', 'RSETNT.REG', 'RELEV.VBS'):
            shutil.copy(os.path.join(RDCU_GUEST, f), m)
        shutil.copy(os.path.join(GUEST, 'DLEG.CMD'), os.path.join(m, 'RLEG.CMD'))
        for f in ('OHCIOFF.REG', 'OHCION.REG', 'OPENHCIOFF.REG', 'OPENHCION.REG'):
            shutil.copy(os.path.join(GUEST, f), m)
        arch = self.p['arch']
        for f in ('RDDET.EXE', 'RDCUDEV.EXE'):
            shutil.copy(os.path.join(self.a.bin, arch, f), os.path.join(m, f))
        # RSETUP.CMD adds PKG\rdcutest.cer to the certificate stores; there
        # is no package here, so certutil reports the file missing.
        self.medium = m
        self.pkg_hashes = dict((f, q.sha256_file(os.path.join(m, f))) for f in ('RDDET.EXE', 'RDCUDEV.EXE'))
        self.note('medium %s (%s tools %s)' % (m, arch, self.pkg_hashes))

    def qemu_args(self, tag):
        a = list(self.p['hw'])
        a += ['-name', 'rddet-' + (self.a.name or self.a.guest), '-nic', 'none',
              '-vga', 'none', '-device', '%s,id=rvga,addr=0x2' % self.p['vga'],
              '-display', 'none', '-vnc', '127.0.0.1:%d' % self.vnc,
              '-qmp', 'tcp:127.0.0.1:%d,server=on,wait=off' % self.qmp,
              '-monitor', 'none', '-parallel', 'none',
              '-serial', 'file:' + os.path.join(self.dir, 'serial-%s.log' % tag),
              '-action', 'reboot=shutdown',
              '-drive', 'if=none,id=hd0,format=qcow2,file=' + self.disk,
              '-drive', 'if=none,id=md0,format=raw,snapshot=on,file=fat:16:' + self.medium,
              '-device', 'ide-hd,drive=hd0,bus=ide.0,unit=0',
              '-device', 'ide-hd,drive=md0,bus=ide.0,unit=1', '-boot', 'order=c']
        for _, d in self.set_now:
            a += ['-device', d]
        return a

    def start(self, tag):
        # Phase 4's start is the one after phase 3 was seen. With --bare-setup
        # the set-up start has no USB controller, so that no Found New
        # Hardware wizard takes the focus from the Run box.
        self.set_now = [(n, d) for n, d in ALL if not (self.phase_seen(3) and n in GONE)]
        if tag == 'setup' and self.a.bare_setup:
            self.set_now = []
        self.note('boot %s controllers: %s' % (tag, ' '.join(n for n, _ in self.set_now)))
        return run_rdcu.Reading.start(self, tag)

    def finish(self):
        logs = self.logs()
        d = os.path.join(self.dir, 'logs')
        os.makedirs(d, exist_ok=True)
        for k, v in logs.items():
            with open(os.path.join(d, k.replace('#', '_') + '.txt'), 'w', encoding='latin-1') as f:
                f.write(v)
        rec = {
            'guest': self.a.guest, 'name': self.a.name or self.a.guest, 'system': self.p['name'],
            'base': os.path.basename(self.a.base), 'qemu': q.qemu_version(self.qemu),
            'tools': self.pkg_hashes, 'boots': self.boots, 'boot_to_poller_s': self.boot_times,
            'seconds': round(time.time() - self.t0), 'lines': self.all_lines(),
            'controllers': ALL, 'gone_in_phase4': GONE, 'logs': sorted(logs),
            'qemu_args_first': self.qemu_args('<tag>'),
        }
        with open(os.path.join(self.dir, 'result.json'), 'w') as f:
            json.dump(rec, f, indent=1)
        self.note('record written: %s' % os.path.join(self.dir, 'result.json'))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--guest', required=True, choices=sorted(run_rdcu.PROFILES))
    ap.add_argument('--base', required=True, help='the installed system image, only read')
    ap.add_argument('--bin', required=True, help='x86\\ and amd64\\ RDDET.EXE and RDCUDEV.EXE')
    ap.add_argument('--work', required=True, help='the working folder; <work>/<name> must not exist')
    ap.add_argument('--name')
    ap.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    ap.add_argument('--port', type=int, required=True, help='QMP port (VNC on the next one)')
    ap.add_argument('--elevate', choices=['start-alt-c', 'start-alt-y', 'winx', 'runas', 'vbs'])
    ap.add_argument('--bare-setup', action='store_true', help='no USB controller at the set-up start')
    a = ap.parse_args()
    a.package = a.tool = None
    r = Detect(a)
    r.set_now = list(ALL)
    r.prepare()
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
