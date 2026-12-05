"""Windows 8.1 x64 kept-child reading: one run per leg (README.md).

The connection manager rdcucm.sys, the qemu flavour of the build under test and
test-signed, installed from a package folder on a q35 guest that has usb4-emu's
Alpine Ridge host (NHI) and its switch ports, then a Thunderbolt NVMe enclosure
plugged and pulled over QMP several times in one boot. The driver's own log
(debug console, port 0xE9) is read for what the kept child does on NT 6.3: the
child made, the destruction queued or inline, the work item run, the child
destroyed once, and with --verify under Driver Verifier (the standard flags and
the low resources simulations) the allocation-failure path. kept_eval.py judges.

  python run_cmkept.py --package <folder> --tool <folder> --base <win81 x64 base>
         --qemu <qemu-system-x86_64.exe> --bios <pc-bios> --nvme-base <fat nvme qcow2>
         --work <new folder> --port <first of 12 free ports> [--cycles 6] [--verify]

--package holds amd64\\ (rdcucm.sys, rdcucm.inf, rdcucm.cat, rdcucmf.inf and
rdcucmf.cat as the signed package lays them out) and rdcutest.cer; --tool
holds amd64\\RDCUDEV.EXE. The base image is only read: the guest runs on an
overlay. Exit 0 PASS, 2 FAIL or INCOMPLETE, 1 the run did not end, 3 an input
was wrong. Python 3, standard library only. Every run is an emulator reading
and is recorded as one.
"""
import argparse
import json
import os
import shutil
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
GUESTS = os.path.normpath(os.path.join(HERE, '..'))
for sub in ('', 'rdcu-nt', 'cmkept'):
    sys.path.insert(0, os.path.normpath(os.path.join(GUESTS, sub)))
import qemuguest as q          # noqa: E402
import run_rdcu                # noqa: E402
import kept_eval               # noqa: E402

GUEST = os.path.join(HERE, 'guest')
ENCLOSURE = 'usb4-device,id=enc0,bus=u4.0,port=1,serial=USB4EMU01,dialect=tb3,drive=nvme0'
PLUG_WAIT = 60        # seconds the guest is given to enumerate the enclosure and make its children
PULL_WAIT = 40        # seconds after the removal completed
REMOVE_WAIT = 120     # seconds the guest may take to finish a surprise removal the host asked for
ROUND = 3             # seconds one guest snapshot round takes at least (measured: about 3.5 s)


def sha256(path):
    return q.sha256_file(path)


def devices():
    """The Alpine Ridge host and its switch (the captured topology the cmrig
    legs use: -Usb4 tb3ar of the q35 launcher): a gated tunnel port, the
    switch with the NHI on its downstream port 0, the tunnel downstream port
    the enclosure sits behind, and the Thunderbolt xHCI on port 2. The
    enclosure is added after the desktop (ENCLOSURE)."""
    out = []
    for dev in ('usb4-tunnel-port,id=tbrp,bus=pcie.0,addr=0x8.0,chassis=1,slot=1,usb4-dvsec=off',
                'usb4-tb3-usp,id=tbusp,bus=tbrp',
                'usb4-tb3-dsp,id=tbd0,bus=tbusp,addr=0.0,chassis=2,slot=0',
                'usb4-tb3-tunnel-dsp,id=tp0,bus=tbusp,addr=1.0,chassis=3,slot=1',
                'usb4-tb3-dsp,id=tbd2,bus=tbusp,addr=2.0,chassis=4,slot=2',
                'usb4-host,id=u4,bus=tbd0,addr=0.0,tunnel-port=tp0,profile=tb3-alpine-ridge,xhci=tbxhci',
                'usb4-tb3-xhci,id=tbxhci,bus=tbd2,addr=0.0'):
        out += ['-device', dev]
    return out


class Reading(run_rdcu.Reading):
    max_boots = 4

    def __init__(self, a):
        super().__init__(a)
        self.cycles = []
        self.host_events = []
        self.scenario = None
        self.scenario_error = None
        self.cycle_tag = None
        self.lock = threading.Lock()

    # ------------------------------------------------------------ the machine

    def qemu_args(self, tag):
        args = super().qemu_args(tag)
        args += ['-L', self.a.bios, '-global', 'ICH9-LPC.acpi-pci-hotplug-with-bridge-support=off']
        args += devices()
        args += ['-drive', 'if=none,id=nvme0,format=qcow2,file=' + os.path.join(self.dir, 'nvme.qcow2')]
        return args

    def start(self, tag):
        # The same machine at every start (run_rdcu gives the start after
        # phase 2 a qemu-xhci with no SuperSpeed ports otherwise).
        self.usb3 = True
        return super().start(tag)

    def hnote(self, text):
        self.note('host: ' + text)
        with self.lock:
            self.host_events.append({'t': round(time.time() - self.t0, 1), 'event': text})

    # ------------------------------------------------------------ the medium

    def prepare(self):
        super().prepare()
        m = self.medium
        shutil.copy(os.path.join(GUEST, 'KLEG.CMD'), os.path.join(m, 'RLEG.CMD'))
        total = self.a.cycles * (PLUG_WAIT + PULL_WAIT + 30) + 120
        rounds = -(-total // ROUND) + 60
        with open(os.path.join(m, 'SNAPS.TXT'), 'w') as f:
            f.write('%d\n' % rounds)
        if self.a.force_queued:
            with open(os.path.join(m, 'FORCEQ.TXT'), 'w') as f:
                f.write('1\n')
        if self.a.fail_alloc:
            with open(os.path.join(m, 'FAILALLOC.TXT'), 'w') as f:
                f.write('%d\n' % self.a.fail_alloc)
        if self.a.verify:
            with open(os.path.join(m, 'VERIFY.TXT'), 'w') as f:
                f.write('x\n')
            if self.a.fault_wait:
                with open(os.path.join(m, 'FAULTWAIT.TXT'), 'w') as f:
                    f.write('%d\n' % self.a.fault_wait)
        nvme = os.path.join(self.dir, 'nvme.qcow2')
        q.new_overlay(self.qimg, self.a.nvme_base, q.image_format(self.qimg, self.a.nvme_base), nvme)
        self.note('nvme overlay %s over %s' % (nvme, self.a.nvme_base))

    # ------------------------------------------------------------ the cycles

    def debug_path(self):
        return os.path.join(self.dir, 'debugcon-%s.log' % (self.cycle_tag or self.boots[-1]))

    def ring_size(self):
        try:
            return os.path.getsize(self.debug_path())
        except OSError:
            return 0

    def alive(self):
        try:
            q.qmp(self.qmp, 'query-status')
            return True
        except Exception:
            return False

    def wait_removed(self, seconds):
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            ret = q.qmp(self.qmp, 'qom-list', {'path': '/machine/peripheral/enc0'}, allow_error=True)
            if isinstance(ret, dict) and 'error' in ret:
                return True
            time.sleep(2)
        return False

    def run_cycles(self):
        """After the guest says R WANT cycles: the enclosure plugged and pulled
        --cycles times, 60 s after each plug and 40 s after each removal."""
        try:
            for n in range(1, self.a.cycles + 1):
                c = {'n': n, 'plug': False, 'pull': False, 'removed': False, 'ring_start': self.ring_size()}
                self.cycles.append(c)
                said = q.hmp(self.qmp, 'device_add ' + ENCLOSURE).strip()
                if said:
                    raise RuntimeError('device_add said: ' + said)
                c['plug'] = True
                self.hnote('cycle %d: enclosure plugged' % n)
                time.sleep(PLUG_WAIT)
                c['ring_plugged'] = self.ring_size()
                if not self.alive():
                    raise RuntimeError('the guest is gone after the plug of cycle %d' % n)
                q.qmp(self.qmp, 'device_del', {'id': 'enc0'}, allow_error=True)
                c['pull'] = True
                self.hnote('cycle %d: enclosure pulled (device_del)' % n)
                c['removed'] = self.wait_removed(REMOVE_WAIT)
                self.hnote('cycle %d: removal %s' % (n, 'completed' if c['removed'] else 'did not complete'))
                if not c['removed']:
                    raise RuntimeError('the removal of cycle %d did not complete in %d s' % (n, REMOVE_WAIT))
                time.sleep(PULL_WAIT)
                c['ring_end'] = self.ring_size()
                if not self.alive():
                    raise RuntimeError('the guest is gone after the removal of cycle %d' % n)
            self.hnote('cycles done')
        except Exception as e:      # noqa: BLE001 - recorded, judged by the cycle rows
            self.scenario_error = repr(e)
            self.hnote('cycle scenario stopped: %r' % e)

    def on_line(self, line, w):
        if line == 'R WANT cycles':
            self.note('guest: ' + line)
            if self.scenario is None:
                self.cycle_tag = self.boots[-1]
                self.scenario = threading.Thread(target=self.run_cycles, daemon=True)
                self.scenario.start()
            return
        super().on_line(line, w)

    # ------------------------------------------------------------ the record

    def finish(self):
        if self.scenario is not None:
            self.scenario.join(timeout=60 if self.ended() else 1)
        logs = self.logs()
        d = os.path.join(self.dir, 'logs')
        os.makedirs(d, exist_ok=True)
        for k, v in logs.items():
            with open(os.path.join(d, k.replace('#', '_') + '.txt'), 'w', encoding='latin-1') as f:
                f.write(v)
        lines = self.all_lines()
        ring = ''
        if self.cycle_tag:
            try:
                with open(self.debug_path(), 'rb') as f:
                    ring = f.read().decode('latin-1')
            except OSError:
                pass
        ended = any(l.startswith('R END') and not l.startswith('R END already') for l in lines)
        started = self.scenario is not None
        host = {'cycles': self.cycles, 'want_cycles': self.a.cycles, 'scenario_error': self.scenario_error,
                'ended': ended, 'bugcheck': False, 'unfinished': bool(started and not ended),
                'scenario_alive': bool(self.scenario is not None and self.scenario.is_alive()),
                'image_sha': self.pkg_hashes.get('rdcucm.sys'),
                'force_queued': self.a.force_queued, 'fail_alloc': self.a.fail_alloc}
        cs = kept_eval.checks(ring, lines, logs, host, self.a.verify)
        v, bad = kept_eval.verdict(cs)
        for c in cs:
            self.note('check %-20s %s %s' % (c[0], {True: 'PASS', False: 'FAIL', None: 'NOT READ'}[c[1]], c[2]))
        self.note('verdict %s%s' % (v, (': ' + ', '.join(bad)) if bad else ''))
        rec = {
            'schema': 'cmkept-1', 'guest': 'Windows 8.1 x64', 'base': os.path.basename(self.a.base),
            'base_sha256': self.base_sha, 'package_files': self.pkg_hashes, 'qemu': q.qemu_version(self.qemu),
            'qemu_sha256': sha256(self.qemu), 'boots': self.boots, 'boot_to_poller_s': self.boot_times,
            'seconds': round(time.time() - self.t0), 'cycle_tag': self.cycle_tag, 'verify': self.a.verify, 'force_queued': self.a.force_queued,
            'fail_alloc': self.a.fail_alloc, 'cycles': self.cycles,
            'want_cycles': self.a.cycles, 'host_events': self.host_events, 'scenario_error': self.scenario_error,
            'checks': cs, 'verdict': v, 'lines': lines, 'logs': sorted(logs), 'qemu_args': self.qemu_args('<tag>'),
        }
        with open(os.path.join(self.dir, 'result.json'), 'w') as f:
            json.dump(rec, f, indent=1)
        self.verdict = v
        self.note('record written: %s' % os.path.join(self.dir, 'result.json'))


def parse(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--base', required=True, help='the installed Windows 8.1 x64 image, only read')
    ap.add_argument('--qemu', required=True)
    ap.add_argument('--bios', required=True)
    ap.add_argument('--package', required=True, help='amd64\\ and rdcutest.cer: the signed qemu-flavour connection manager')
    ap.add_argument('--tool', required=True, help='a folder holding amd64\\RDCUDEV.EXE')
    ap.add_argument('--nvme-base', required=True, help="the enclosure's NVMe disk image, only read")
    ap.add_argument('--work', required=True)
    ap.add_argument('--name', default='cmkept81')
    ap.add_argument('--port', type=int, required=True, choices=range(1024, 65500), metavar='PORT',
                    help='first of 12 free ports (1024 to 65499): QMP, and VNC on the next')
    ap.add_argument('--cycles', type=int, default=6, help='plug and pull cycles in the one boot')
    ap.add_argument('--verify', action='store_true',
                    help='Driver Verifier on rdcucm.sys: the standard flags and the low resources simulations')
    ap.add_argument('--force-queued', action='store_true',
                    help='the qemu flavour\'s RdcUsbCmQemuForceQueuedRelease: every last release takes the work item route')
    ap.add_argument('--fail-alloc', type=int, default=0, choices=range(0, 1001), metavar='N',
                    help='the qemu flavour\'s RdcUsbCmQemuFailWorkItemAlloc: the first N kept children are refused')
    ap.add_argument('--fault-wait', type=int, default=0,
                    help='seconds the guest waits after its start before the cycles begin (verifier faults start late)')
    ap.add_argument('--dry-run', action='store_true', help='print the QEMU argument list of a start, start nothing')
    a = ap.parse_args(argv)
    a.guest = '8164'
    a.elevate = None
    a.uninstall = 'remove'
    for name in ('xhci_id', 'xhci_props', 'renesas', 'tree', 'inf_value', 'qemu_arg', 'device', 'route_action',
                 'expect_delivery'):
        setattr(a, name, None)
    for name in ('usb3_hub', 'xhci_root', 'piix_ide', 'unsigned_package'):
        setattr(a, name, False)
    return a


def main(argv=None):
    a = parse(argv)
    for path in (a.qemu, a.base, a.nvme_base, os.path.join(a.tool, 'amd64', 'RDCUDEV.EXE'),
                 os.path.join(a.package, 'rdcutest.cer')) + tuple(
            os.path.join(a.package, 'amd64', f) for f in ('rdcucm.sys', 'rdcucm.inf', 'rdcucm.cat', 'rdcucmf.inf', 'rdcucmf.cat')):
        if not os.path.isfile(path):
            print('NOT READ (RIG) - missing input: ' + path)
            return 3
    if not os.path.isdir(a.bios):
        print('NOT READ (RIG) - missing pc-bios folder: ' + a.bios)
        return 3
    os.environ.setdefault('RDCU_QEMU_ACCEL', 'whpx')
    os.makedirs(a.work, exist_ok=True)
    r = Reading(a)
    if a.dry_run:
        r.disk = '<disk>'
        r.medium = '<medium>'
        print(' '.join(r.qemu_args('<tag>')))
        return 0
    r.base_sha = sha256(a.base)
    r.verdict = None
    r.prepare()
    ok = False
    try:
        r.setup_boot()
        ok = r.leg()
    except Exception as e:      # noqa: BLE001 - a rig failure is recorded, not hidden
        r.note('stopped: %r' % (e,))
    finally:
        r.finish()
    r.note('reading %s' % ('ended (END seen)' if ok else 'did not reach its end'))
    if not ok:
        return 1
    return 0 if r.verdict == 'PASS' else 2


if __name__ == '__main__':
    sys.exit(main())
