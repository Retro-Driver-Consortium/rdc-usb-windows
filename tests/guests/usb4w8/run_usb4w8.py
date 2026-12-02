"""Windows 8.1 or 10 x64 Thunderbolt and USB4 reading: one run per system.

The release package (a test-signed zip, hash-pinned) is installed from the
medium with the Thunderbolt / USB4 box ticked and the xHCI box left unticked
on a q35 guest that has usb4-emu's Alpine Ridge host (NHI) with its Alpine
Linux far end on one XDomain cable. The run covers, in one start sequence
(guest/UWLEG.CMD): (a) the fresh install and the NHI bound to rdcucm.sys,
(b) the XDomain login, the network interface and a ping both ways, (c) the
far end unplugged and replugged twice, with Driver Verifier on the driver
when --verify is given, (d) the uninstall and what it leaves. uw_eval.py
judges the guest's COM1 text and the host's own steps; result.json holds
the rows, the hashes and the evidence paths.

  python run_usb4w8.py --guest 10 --base <win10-x64.qcow2> --qemu <exe> --bios <pc-bios>
         --package-zip <zip> --package-sha <sha256> --bin <folder with amd64\\RDCUDEV.EXE>
         --alpine-iso <iso> --alpine-kernel <vmlinuz-lts> --alpine-initrd <initramfs-lts>
         --work <folder> --port <first of 20 free ports> [--verify] [--dry-run]

Exit 0 PASS, 2 FAIL or NOT READ in a check, 1 the run did not end, 3 an
input was wrong. Python 3, standard library only; the reading is an
emulator reading and is recorded as one.
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import threading
import time
import zipfile
from pathlib import Path

HERE = os.path.dirname(os.path.abspath(__file__))
GUESTS = os.path.join(HERE, '..')
for sub in ('', 'installer', 'rdcu-nt', 'xdpair'):
    sys.path.insert(0, os.path.normpath(os.path.join(GUESTS, sub)))
import qemuguest as q          # noqa: E402
import inst_run                # noqa: E402
import run_rdcu                # noqa: E402
import far_linux as far        # noqa: E402
import near_leg as near        # noqa: E402
import xd_eval as xd           # noqa: E402
import uw_eval                 # noqa: E402

GUEST = os.path.join(HERE, 'guest')
PROFILE = {'81': '8164', '10': '1064'}
ROW_NAME = {'81': 'Windows 8.1 x64', '10': 'Windows 10 x64'}
PEER = '10.99.0.1'
FAR_IP = PEER + '/24'
TRACES = ('usb4_xd_*', 'usb4_ctl_*', 'usb4_host_data*', 'usb4_host_e2e',
          'usb4_hotplug*', 'usb4_icm_*', 'usb4_fault_*')
# Seconds the cable stays out. The far Alpine kernel runtime-suspends its NHI about 18 s after the
# XDomain goes and the model cannot wake it for the replug (far-dmesg-cycle1.log of the first runs:
# 'suspending switch', 'Refused to change power state from D0 to D3hot'), so the hold stays short, as
# tests/guests/xdpair's own 5 s.
UNPLUG_HOLD = 5
FAR_PING_WAIT = 150       # seconds the far end may take to ping after a replug
BASELINE_WAIT = 240


def sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for block in iter(lambda: f.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def package_hashes(package):
    """The package's images this reading compares with the guest's."""
    return {
        'rdcucm.sys': sha256(os.path.join(package, 'nt-x64', 'cm', 'rdcucm.sys')),
        'rdcunet6.sys': sha256(os.path.join(package, 'nt-x64', 'cm', 'tbnet', 'rdcunet6.sys')),
    }


def unpack_package(zip_path, want_sha, folder):
    """The zip checked against its pin, unpacked, the test certificate put at
    the package's top where RSETUP.CMD looks for it, PACKAGE.TXT written."""
    got = sha256(zip_path)
    if got.lower() != want_sha.lower():
        raise SystemExit('package zip %s is %s, not the pinned %s' % (zip_path, got, want_sha))
    with zipfile.ZipFile(zip_path) as z:
        z.extractall(folder)
    shutil.copyfile(os.path.join(folder, 'nt-x64', 'rdcutest.cer'), os.path.join(folder, 'rdcutest.cer'))
    lines = []
    for root, _, files in os.walk(folder):
        for f in sorted(files):
            p = os.path.join(root, f)
            lines.append('%s  %s\r\n' % (sha256(p), os.path.relpath(p, folder).replace(os.sep, '/')))
    with open(os.path.join(folder, 'PACKAGE.TXT'), 'w', encoding='ascii', newline='') as f:
        f.write(''.join(sorted(lines, key=lambda l: l.split('  ', 1)[1])))
    return got


def near_devices(a):
    """The Alpine Ridge host of tests/guests/xdpair/near_leg.py, port 1 on the cable."""
    host = ('usb4-host,id=u4,bus=tbd0,addr=0.0,tunnel-port=tp0,profile=tb3-alpine-ridge,'
            'xhci=tbxhci,uuid=%s,x-xd-fw-link=on,x-xd-fw-hold=off' % xd.NEAR_UUID)
    out = []
    for dev in ('usb4-tunnel-port,id=tbrp,bus=pcie.0,addr=0x8.0,chassis=1,slot=1,usb4-dvsec=off',
                'usb4-tb3-usp,id=tbusp,bus=tbrp',
                'usb4-tb3-dsp,id=tbd0,bus=tbusp,addr=0.0,chassis=2,slot=0',
                'usb4-tb3-tunnel-dsp,id=tp0,bus=tbusp,addr=1.0,chassis=3,slot=1',
                'usb4-tb3-dsp,id=tbd2,bus=tbusp,addr=2.0,chassis=4,slot=2',
                'usb4-tb3-xhci,id=tbxhci,bus=tbd2,addr=0.0', host):
        out += ['-device', dev]
    out += ['-chardev', 'socket,id=xdc,host=127.0.0.1,port=%d,reconnect-ms=1000' % a.cable_port,
            '-device', 'usb4-xdomain,id=xd0,host=u4,port=1,chardev=xdc,plugged=on']
    for event in TRACES:
        out += ['-trace', event]
    return out


def far_args(a):
    ns = argparse.Namespace(alpine_iso=a.alpine_iso, alpine_kernel=a.alpine_kernel,
                            alpine_initrd=a.alpine_initrd, port=a.far_base)
    args = [a.qemu, '-L', a.bios, '-accel', 'whpx', '-smp', '2', '-m', '1024', '-nic', 'none',
            '-monitor', 'none', '-qmp', 'tcp:127.0.0.1:%d,server=on,wait=off' % a.far_qmp]
    args += far.guest_args(ns)           # its serial is on far_base + 2
    args += ['-chardev', 'socket,id=xdc,host=127.0.0.1,port=%d,server=on,wait=off' % a.cable_port,
             '-device', 'usb4-xdomain,id=xd0,host=u4,port=1,chardev=xdc,plugged=on']
    for event in TRACES:
        args += ['-trace', event]
    return args


class Reading(inst_run.Install):
    max_boots = 5

    def __init__(self, a):
        super().__init__(a)
        self.far_proc = None
        self.shell = None
        self.host_events = []
        self.baseline = {}
        self.cycles = []
        self.far_info = {}
        self.scenario = None
        self.xd_tag = None
        self.scenario_error = None
        self.lock = threading.Lock()

    # ------------------------------------------------------------ the machine

    def qemu_args(self, tag):
        # run_rdcu's q35 machine (AHCI disk, the medium, a keyboard controller
        # behind a root port), not inst_run's i440FX layout, then the NHI.
        args = run_rdcu.Reading.qemu_args(self, tag)
        args += ['-L', self.a.bios, '-global', 'ICH9-LPC.acpi-pci-hotplug-with-bridge-support=off']
        args += near_devices(self.a)
        args += ['-D', os.path.join(self.dir, 'near-trace-%s.log' % tag)]
        return args

    def hnote(self, text):
        self.note('host: ' + text)
        with self.lock:
            self.host_events.append({'t': round(time.time() - self.t0, 1), 'event': text})

    # ------------------------------------------------------------ the far end

    def start_far(self):
        self.far_proc = subprocess.Popen(
            far_args(self.a) + ['-D', os.path.join(self.dir, 'far-trace.log')], stdout=open(os.path.join(self.dir, 'far-qemu.log'), 'wb'),
            stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL,
            env=dict(os.environ, PATH=os.path.dirname(self.a.qemu) + os.pathsep + os.environ.get('PATH', '')),
            creationflags=0x08000000 if os.name == 'nt' else 0)
        near.wait_ready(self.far_proc, lambda: q.qmp(self.a.far_qmp, 'query-status'), 60)
        conn = near.wait_ready(self.far_proc, lambda: far.connect(self.a.far_base + 2), 60)
        self.far_conn = conn
        self.shell = far.SerialShell(conn)
        self.shell.login(240)
        status, out = self.shell.run(['modprobe -v thunderbolt_net'], 30)
        self.save('far-modprobe.log', 'status %s\n%s' % (status, out))
        self.hnote('far end up, thunderbolt_net modprobe status %s' % status)

    def stop_far(self):
        if self.far_proc is not None and self.far_proc.poll() is None:
            try:
                q.stop_qemu(self.far_proc, self.a.far_qmp)
            except Exception:
                self.far_proc.kill()

    def trace_path(self):
        return os.path.join(self.dir, 'near-trace-%s.log' % (self.xd_tag or self.boots[-1]))

    def debug_path(self):
        return os.path.join(self.dir, 'debugcon-%s.log' % (self.xd_tag or self.boots[-1]))

    def save(self, name, text):
        with open(os.path.join(self.dir, name), 'w', encoding='utf-8') as f:
            f.write(text)

    def far_dmesg(self, name):
        """The far kernel's last lines (its thunderbolt drivers run with dyndbg on)."""
        status, out = self.shell.run(['dmesg | tail -n 400'], 30)
        self.save(name, 'status %s\n%s' % (status, out))

    def far_inventory(self, name):
        status, out = self.shell.run(far.INVENTORY, 15)
        self.save(name, 'status %s\n%s' % (status, out))
        return out

    def far_ping(self, seconds):
        """The far end brings its interface up with 10.99.0.1/24 and pings the
        guest until a reply comes or the time is out."""
        deadline = time.monotonic() + seconds
        attempt = 0
        while time.monotonic() < deadline:
            attempt += 1
            status, out = self.shell.run(['( ' + far.PING_PEER + ' )'], 15)
            with open(os.path.join(self.dir, 'far-ping.log'), 'a', encoding='utf-8') as f:
                f.write('t=%.0f attempt %d status %s\n%s\n' % (time.time() - self.t0, attempt, status, out.rstrip()))
            if status == 0:
                return True
            time.sleep(2)
        return False

    def cable(self, plugged):
        q.qmp(self.a.far_qmp, 'qom-set', {'path': near.CABLE, 'property': 'plugged', 'value': plugged})
        got = q.qmp(self.a.far_qmp, 'qom-get', {'path': near.CABLE, 'property': 'plugged'})
        if got is not plugged:
            raise RuntimeError('cable readback %r, wanted %r' % (got, plugged))

    def xdomain(self):
        """Run after the guest says xd-up: the baseline, then two cable cycles."""
        try:
            time.sleep(10)
            far_ok = self.far_ping(BASELINE_WAIT)
            self.baseline['far_ping'] = far_ok
            self.far_inventory('far-baseline.log')
            self.far_dmesg('far-dmesg-baseline.log')
            status, found = self.shell.run(['( ' + far.FIND_NETDEV + ' )'], 15)
            self.far_info['netdev'] = status == 0
            self.far_info['netdev_text'] = found.strip()
            text = near.read_text(Path(self.debug_path()))[0]
            records = list(near.debug_records(text)) if text else []
            trace = near.read_text(Path(self.trace_path()))[0]
            # The login is read from the model's own trace (the ICM's XDomain
            # connected event and the guest driver's USB4NET Login Request on
            # ring 0), which any build of the driver leaves; the driver's own
            # cm.net.up record is kept beside it where the build writes one.
            connected = xd.CONNECTED in trace
            # Command 0 is the Login Request; 2 is a Logout and does not count.
            login_req = any(m[1] == '00000000' for m in xd.NET_REQUEST.finditer(trace))
            self.baseline['login'] = connected and login_req
            self.baseline['trace_connected'] = connected
            self.baseline['trace_login_request'] = login_req
            self.baseline['cm_net_up_record'] = bool(xd.values(records, 'cm.net.up')) if records else None
            self.hnote('baseline: far ping %s, login %s (trace connected %s, login request %s), cm.net.up record %s' % (
                far_ok, self.baseline['login'], connected, login_req, self.baseline['cm_net_up_record']))
            for n in (1, 2):
                time.sleep(20)
                c = {'n': n, 'unplug': False, 'replug': False, 'far_ping': None}
                self.cycles.append(c)
                self.cable(False)
                c['unplug'] = True
                self.hnote('cable %d unplugged' % n)
                time.sleep(self.a.unplug_hold)
                self.cable(True)
                c['replug'] = True
                self.hnote('cable %d replugged' % n)
                c['far_ping'] = self.far_ping(FAR_PING_WAIT)
                self.hnote('cable %d: far ping after replug %s' % (n, c['far_ping']))
                self.far_dmesg('far-dmesg-cycle%d.log' % n)
            self.far_inventory('far-final.log')
            self.hnote('cable cycles done')
        except Exception as e:      # noqa: BLE001 - recorded, judged by the cycle rows
            self.scenario_error = repr(e)
            self.hnote('xdomain scenario stopped: %r' % e)

    def on_line(self, line, w):
        if line == 'R WANT xd-up' and self.scenario is not None:
            self.note('guest: ' + line + ' (repeated, ignored)')
            return
        if line == 'R WANT xd-up':
            self.note('guest: ' + line)
            self.xd_tag = self.boots[-1]
            self.scenario = threading.Thread(target=self.xdomain, daemon=True)
            self.scenario.start()
            return
        super().on_line(line, w)

    def start(self, tag):
        # run_rdcu gives the start after phase 2 a qemu-xhci with no SuperSpeed
        # ports, which Windows' own driver then refuses (problem 10): the
        # machine stays the same in every start of this reading.
        self.usb3 = True
        p = super().start(tag)
        return p

    def setup_boot(self):
        self.start_far()
        super().setup_boot()

    # ------------------------------------------------------------ the medium

    def prepare(self):
        self.a.tb, self.a.tbnet = 'install', True
        super().prepare()
        m = self.medium
        shutil.copy(os.path.join(GUEST, 'UWLEG.CMD'), os.path.join(m, 'RLEG.CMD'))
        shutil.copy(os.path.join(GUESTS, 'xdpair', 'XDNET.VBS'), m)
        for flag in ('TB.TXT', 'TBNET.TXT'):
            p = os.path.join(m, flag)
            if os.path.exists(p):
                os.remove(p)
        with open(os.path.join(m, 'SNAPS.TXT'), 'w') as f:
            f.write('%d\n' % self.a.snaps)
        if self.a.verify:
            with open(os.path.join(m, 'VERIFY.TXT'), 'w') as f:
                f.write('x\n')

    # ------------------------------------------------------------ the record

    def finish(self):
        # The scenario thread owns the far shell and the cable: let it end
        # (its waits are bounded) before the far end is stopped.
        if self.scenario is not None:
            self.scenario.join(timeout=600)
            if self.scenario.is_alive():
                self.scenario_error = (self.scenario_error or '') + ' scenario still running at the end'
        self.stop_far()
        logs = self.logs()
        d = os.path.join(self.dir, 'logs')
        os.makedirs(d, exist_ok=True)
        for k, v in logs.items():
            with open(os.path.join(d, k.replace('#', '_') + '.txt'), 'w', encoding='latin-1') as f:
                f.write(v)
        lines = self.all_lines()
        host = {'pkg': self.pkg_sha, 'cycles': self.cycles, 'baseline': self.baseline, 'far': self.far_info,
                'bugcheck_host': (('R RESTART' not in lines) and any(l.startswith('R PHASE 2') for l in lines)) or
                bool(self.scenario_error), 'guest': self.a.os}
        cs = uw_eval.checks(lines, logs, host, self.a.verify)
        v, bad = uw_eval.verdict(cs)
        for c in cs:
            self.note('check %-28s %s %s' % (c[0], {True: 'PASS', False: 'FAIL', None: 'NOT READ'}[c[1]], c[2]))
        self.note('verdict %s%s' % (v, (': ' + ', '.join(bad)) if bad else ''))
        rec = {
            'schema': 'usb4w8-1', 'os': ROW_NAME[self.a.os], 'guest': self.a.os, 'base': os.path.basename(self.a.base),
            'base_sha256': self.base_sha, 'package_zip_sha256': self.zip_sha, 'package_images': self.pkg_sha,
            'driver_shas': self.pkg_sha, 'qemu': q.qemu_version(self.qemu), 'qemu_sha256': sha256(self.qemu),
            'boots': self.boots, 'boot_to_poller_s': self.boot_times, 'seconds': round(time.time() - self.t0),
            'verify': self.a.verify, 'host_events': self.host_events, 'cycles': self.cycles,
            'baseline': self.baseline, 'far': self.far_info, 'scenario_error': self.scenario_error,
            'checks': cs, 'verdict': v, 'lines': lines, 'logs': sorted(logs),
            'package_files': self.pkg_hashes, 'qemu_args': self.qemu_args('<tag>'),
        }
        with open(os.path.join(self.dir, 'result.json'), 'w') as f:
            json.dump(rec, f, indent=1)
        self.verdict = v
        self.note('record written: %s' % os.path.join(self.dir, 'result.json'))


def parse(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--guest', dest='os', required=True, choices=sorted(PROFILE))
    ap.add_argument('--base', required=True, help='the installed system image, only read')
    ap.add_argument('--qemu', required=True)
    ap.add_argument('--bios', required=True)
    ap.add_argument('--package-zip', required=True)
    ap.add_argument('--package-sha', required=True)
    ap.add_argument('--bin', required=True, help='a folder holding amd64\\RDCUDEV.EXE')
    ap.add_argument('--alpine-iso', required=True)
    ap.add_argument('--alpine-kernel', required=True)
    ap.add_argument('--alpine-initrd', required=True)
    ap.add_argument('--work', required=True)
    ap.add_argument('--name')
    ap.add_argument('--port', type=int, required=True, choices=range(1024, 65500), metavar='PORT',
                    help='first of 20 free ports (1024 to 65499)')
    ap.add_argument('--snaps', type=int, default=64, help='guest snapshot rounds (about 12 s each)')
    ap.add_argument('--unplug-hold', type=int, default=UNPLUG_HOLD, help='seconds the far end stays unplugged')
    ap.add_argument('--verify', action='store_true', help='Driver Verifier on rdcucm.sys and rdcunet6.sys')
    ap.add_argument('--dry-run', action='store_true', help='print the two command lines, start nothing')
    a = ap.parse_args(argv)
    a.guest = PROFILE[a.os]
    a.name = a.name or ('usb4w8-' + a.os)
    # The ports: near QMP at port, its VNC at port + 1, the cable and the far end above.
    a.cable_port = a.port + 10
    a.far_qmp = a.port + 11
    a.far_base = a.port + 10         # far_linux puts the far serial on far_base + 2
    # Every attribute inst_run and run_rdcu read; none of the other readings applies.
    for name in ('bare_setup', 'control', 'ehci_alone', 'ehci_box', 'ehci_first_boot_only', 'ehci_refuse',
                 'installed_uninstall', 'manual_rollback', 'missing_restore_source', 'mixed', 'move',
                 'native_restore', 'other', 'short', 'take', 'two_runs', 'two_xhci', 'unattended',
                 'unsigned_package', 'usb3_hub', 'upgrade_tb', 'upgrade_mark'):
        setattr(a, name, False)
    for name in ('elevate', 'expect_delivery', 'inf_value', 'psw', 'qemu_arg', 'renesas', 'renesas_device',
                 'renesas_switch', 'route_action', 'seven_zip', 'tool', 'tree', 'uninstall', 'upgrade',
                 'xhci_id', 'xhci_props'):
        setattr(a, name, None)
    a.starts = 16
    a.upgrade_how, a.upgrade_expect = 'switch', '1132'
    a.tb, a.tbnet = 'install', True
    a.package = None
    return a


def main(argv=None):
    a = parse(argv)
    for path in (a.qemu, a.base, a.package_zip, a.alpine_iso, a.alpine_kernel, a.alpine_initrd,
                 os.path.join(a.bin, 'amd64', 'RDCUDEV.EXE')):
        if not os.path.isfile(path):
            print('NOT READ (RIG) - missing input: ' + path)
            return 3
    if not os.path.isdir(a.bios):
        print('NOT READ (RIG) - missing pc-bios folder: ' + a.bios)
        return 3
    os.environ.setdefault('RDCU_QEMU_ACCEL', 'whpx')
    if a.dry_run:
        print('far ' + subprocess.list2cmdline(far_args(a)))
        print('near devices ' + subprocess.list2cmdline(near_devices(a)))
        return 0
    os.makedirs(a.work, exist_ok=True)
    package = os.path.join(a.work, a.name + '-package')
    if os.path.exists(package):
        print('NOT READ (RIG) - %s exists already: a reading starts from a new folder' % package)
        return 3
    busy = [p for p in (a.cable_port, a.far_qmp, a.far_base + 2) if not q.port_free(p)]
    if busy:
        print('NOT READ (RIG) - ports in use: %r' % (busy,))
        return 3
    zip_sha = unpack_package(a.package_zip, a.package_sha, package)
    a.package = package
    r = Reading(a)
    r.zip_sha = zip_sha
    r.pkg_sha = package_hashes(package)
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
