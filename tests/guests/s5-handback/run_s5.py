"""Run the task 18.6-R Windows 95, 98 SE and ME shutdown fixture."""

import argparse
import json
import os
from pathlib import Path
import re
import shutil
import socket
import sys
import time
from types import SimpleNamespace

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / 'rig98'))
import run_rig98 as rig98
import s5_eval as ev

q, V = rig98.q, rig98.V
S5 = 'rundll32.exe shell32.dll,SHExitWindowsEx 1'
START95 = tuple(re.compile(re.escape(device) + r'[^:\r\n]*: START_DEVICE 00000000')
                for device in (r'PCI\VEN_1B36&DEV_000D', r'USB\RDCUXHCI_ROOT_HUB'))
KEYS95 = ','.join('%d:type:a:\\,%d:ret' % (t, t + 2) for t in range(200, 561, 40))
WAIT = 180
STORAGE98 = ('RDCUMSC.INF', 'RDCUMSIO.INF', 'RDCUMSC.SYS', 'RDCUMSIO.PDR')

# Standalone EHCI: the driver's S5 hand-back declines an EHCI with companions.
rig98.ev.CONTROLLERS['ehci'] = dict(rig98.ev.CONTROLLERS['ich9'], ids=('8086', '24CD'), companions=())


def read(path):
    return path.read_bytes().decode('latin-1').replace('\x00', '') if path.exists() else ''


def fixture_missing(args):
    if args.scenario == 'dos' and args.guest == 'me' and not args.dos_command:
        return 'native DOS exit fixture missing'
    if args.scenario in ('busy', 'stuck') and not (args.fault_command or args.fault_build):
        return 'fault fixture missing'
    return None


def pci_config(port, bdf):
    """Read PCI configuration while the guest is stopped. Restore CF8."""
    bus, slot, fn = (int(x, 16) for x in re.split(r'[:.]', bdf))
    selector = 0x80000000 | bus << 16 | slot << 11 | fn << 8
    with socket.create_connection(('127.0.0.1', port), 5) as sock, sock.makefile('rwb') as io:
        def request(cmd):
            io.write((cmd + '\n').encode('ascii'))
            io.flush()
            line = io.readline().decode('ascii').split()
            while line and line[0] == 'IRQ':
                line = io.readline().decode('ascii').split()
            if not line or line[0] != 'OK':
                raise RuntimeError('qtest %s: %s' % (cmd, line))
            return int(line[1], 16) if len(line) > 1 else None

        saved = request('inl 0xcf8')
        try:
            data = bytearray()
            for at in range(0, 256, 4):
                request('outl 0xcf8 %#x' % (selector | at))
                data.extend(request('inl 0xcfc').to_bytes(4, 'little'))
            return bytes(data)
        finally:
            request('outl 0xcf8 %#x' % saved)


class Rig(rig98.Rig):
    def __init__(self, args):
        super().__init__(args)
        self.path = Path(self.dir)
        self.proc = None
        self.bdf = '00:05.0' if args.controller == 'xhci' else '00:07.0'

    def stop_vm(self):
        if self.proc is not None:
            q.stop_qemu(self.proc, self.a.port)
            self.proc = None

    def debug_path(self):
        return self.path / ('debugcon-%s.log' % self.tag)

    def trace_path(self):
        return self.path / ('trace-%s.log' % self.tag)

    def start_options(self, ns):
        ns.attached = True
        ns.controller_props = 'addr=0x5' if self.a.controller == 'xhci' else None
        if self.a.model:
            ns.controller_props = ','.join(filter(None, (ns.controller_props, 'x-legsup=bios')))
        if self.a.guest == '95osr2':
            ns.machine = ['-machine', 'pc,usb=off', '-cpu', 'pentium', '-m', '64']
            ns.qemu_arg += ['-icount', 'shift=2', '-rtc', 'base=localtime']
            ns.qemu_arg += ['-drive', 'file=%s,format=raw,if=floppy,index=0' % self.floppy[2]]
            if ns.tag == 'install':
                ns.reboot = 'reset'
        if self.a.bios:
            ns.qemu_arg += ['-L', self.a.bios]
        if ns.tag == 'use':
            ns.qemu_arg += ['-no-shutdown', '-qtest',
                            'tcp:127.0.0.1:%d,server=on,wait=off' % (ns.port + 2),
                            '-qtest-log', str(self.path / 'qtest.log'),
                            '-trace', 'pci_cfg_write', '-D', str(self.path / 'trace-use.log')]
            if self.a.model:
                ns.qemu_arg += ['-trace', 'usb_legsup']
        return ns

    def prepare(self):
        a = self.a
        if a.guest == '95osr2':
            # Use the same DOS floppy and StaticVxD setup as the 95 INF rig.
            sys.path.insert(0, str(HERE.parent / 'winwdm-usbd'))
            import run_oldinf as old
            V.new(SimpleNamespace(dir=self.dir, base=a.base, driver=a.package, qemu=a.qemu))
            pkg = self.path / 'host-package'
            pkg.mkdir()
            sources = [Path(p) for p in old.w95_inf_files(a.package, 'RDCUXHCW.INF')]
            winwdm = next((p for p in Path(a.package).iterdir() if p.name.upper() == 'WINWDM.386'), None)
            if winwdm is None:
                raise RuntimeError('Windows 95 package lacks WINWDM.386')
            for source in sources + [winwdm]:
                shutil.copyfile(source, pkg / source.name.upper())
            inf = pkg / 'RDCUXHCW.INF'
            keys = [b'RdcUsbLogDebugView']
            if a.fault_build:
                keys.append(b'RdcUsbSelectiveSuspend')
            data = inf.read_bytes()
            for key in keys:
                data, count = re.subn(rb'(?im)^(HKR,,' + key + rb',)3,00,00,00,00(\r?)$',
                                     rb'\g<1>1,01,00,00,00\2', data)
                if count != 1:
                    raise RuntimeError('Windows 95 xHCI INF needs one ' + key.decode('ascii'))
            inf.write_bytes(data)
            self.floppy = old.w95_media(str(pkg), a.boot, 'RDCUXHCW.INF', 'RDCUXHCI.SYS', self.dir)
            self.storage95(old)
            drive = ['-drive', 'file=%s,format=qcow2,if=ide,index=0' % (self.path / 'disk.qcow2')]
            for i, img in enumerate(self.floppy[:2]):
                drive += ['-drive', 'file=%s,format=raw,if=floppy,index=%d' % (img, i)]
            if a.bios:
                drive += ['-L', a.bios]
            if not old.W.w95_boot(a, self.dir, 'setup', drive + ['-boot', 'a'], 600,
                                  lambda serial, debug: b'##DONE##' in serial):
                raise RuntimeError('Windows 95 WINWDM setup did not finish')
            self.old95 = old
        else:
            super().prepare()

        for script in (HERE / 'guest').glob('*.BAT'):
            shutil.copyfile(script, self.path / 'medium' / script.name)
        inf = self.path / 'medium' / 'RDCU' / 'RDCUXHCI.INF'
        if a.controller == 'xhci' and a.guest != '95osr2':
            keys = [b'RdcUsbLogDebugView']
            if a.fault_build:
                keys.append(b'RdcUsbSelectiveSuspend')
            data = inf.read_bytes()
            for key in keys:
                data, count = re.subn(rb'(?im)^(HKR,,' + key + rb',)0x00010003,0(\r?)$',
                                     rb'\g<1>0x00010001,1\2', data)
                if count == 0:
                    raise RuntimeError('xHCI INF does not have ' + key.decode('ascii'))
            inf.write_bytes(data)

    def storage95(self, old):
        """Stage the class and IOS drivers with the host's DOS setup."""
        a, b, _ = self.floppy
        boot = old.W.Fat12(Path(a).read_bytes())
        stage = self.path / 'floppy-files'
        serial = 'RDSTICK0001'  # vm9x.plug's scratch disk instance
        reg = stage / 'SETUP.REG'
        reg.write_bytes(reg.read_bytes() + old.W.crlf(
            r'''
[HKEY_LOCAL_MACHINE\System\CurrentControlSet\Services\Class\USB\9900]
"DriverDesc"="RDC USB storage test fixture"
"DevLoader"="*WDMKIT"
"NTMPDriver"="rdcumsc.sys"

[HKEY_LOCAL_MACHINE\Enum\USB\VID_46F4&PID_0001\%s]
"Class"="USB"
"Driver"="USB\\9900"
"HardwareID"="USB\\VID_46F4&PID_0001"
"CompatibleIDs"="USB\\Class_08&SubClass_06&Prot_50,USB\\Class_08"
"ConfigFlags"=hex:00,00,00,00
''' % serial))
        extra = []
        for name, folder in (('RDCUMSC.SYS', r'SYSTEM32\DRIVERS'),
                             ('RDCUMSIO.PDR', r'SYSTEM\IOSUBSYS'),
                             ('RDCUMSPC.INF', 'INF')):
            source = next((p for p in Path(self.a.storage95).iterdir() if p.name.upper() == name), None)
            if source is None:
                raise RuntimeError('Windows 95 storage fixture lacks ' + name)
            shutil.copyfile(source, stage / name)
            extra.append(r'COPY B:\%s C:\WINDOWS\%s\%s' % (name, folder, name))
        original = old.w95_setup_autoexec()
        boot.delete('AUTOEXEC.BAT')
        boot.add('AUTOEXEC.BAT', old.W.crlf(original.replace('ECHO ##DONE##', '\n'.join(extra) + '\nECHO ##DONE##')))
        Path(a).write_bytes(boot.img)
        old.floppy.make(b, [str(p) for p in sorted(stage.iterdir())], label='S5FIX')

    def wait_until(self, condition, limit, look=False):
        end = time.monotonic() + limit
        while time.monotonic() < end and self.proc.poll() is None:
            if condition():
                return True
            if look:
                self.look()
            time.sleep(2)
        return False

    def look(self):
        if self.a.guest == '95osr2':
            return
        super().look()

    def install(self):
        if self.a.guest == '95osr2':
            self.start('install', devices=False)
            t = time.monotonic()
            steps = iter(self.a.wizard_keys)
            step = next(steps, None)
            ready_since = None

            # Keep the wizard boot running across its restart. The root
            # hub can start before its dialog closes, so send every step
            # and allow the wizard to finish before asking for shutdown.
            def installed():
                nonlocal step, ready_since
                elapsed = time.monotonic() - t
                if step and elapsed >= step[0]:
                    key = step[1]
                    self.shot('wizard')
                    if key.startswith('type:'):
                        q.send_text(self.a.port, key[5:], self.a.layout)
                    else:
                        q.send_chord(self.a.port, key, self.a.layout)
                    step = next(steps, None)
                if step:
                    return False
                debug = read(self.debug_path())
                if not (all(p.search(debug) for p in START95)
                        and self.old95.O.import_evidence(self.serial_text('install'))[0]):
                    return False
                if ready_since is None:
                    ready_since = elapsed
                return elapsed - ready_since >= 20

            if not self.wait_until(installed, max(700, self.a.wizard_keys[-1][0] + 120)):
                raise RuntimeError('Windows 95 host, controller and root hub start were not observed')
            # Start the reading on a fresh Windows boot after installation.
            self.shutdown()
            self.stop_vm()
            self.old95.w95_recollect(self.floppy[2])
            return

        for n in range(1, self.a.max_installs + 1):
            status = self.install_start(n)
            good = status == 'snapped' and self.installed(n)
            self.shutdown()
            self.stop_vm()
            if good:
                return
        raise RuntimeError('controller installation was not confirmed')

    def snapshot_pci(self):
        paused = q.qmp(self.a.port, 'query-status')['status'] == 'running'
        if paused:
            q.qmp(self.a.port, 'stop')
        try:
            config = pci_config(self.a.port + 2, self.bdf)
            self.pci_samples.append(config.hex())
            return ev.pmcsr(config)
        finally:
            if paused:
                q.qmp(self.a.port, 'cont')

    def mount(self):
        self.start('use', devices=False)
        if self.a.guest == '95osr2':
            old = self.old95
            inf_disk = self.floppy[2]

            def started():
                debug = read(self.debug_path())
                return all(p.search(debug) for p in START95) and old.w95_done(inf_disk)

            if not self.wait_until(started, 450):
                raise RuntimeError('Windows 95 controller, root hub and fresh registry exports were not observed')
            usb_class, enum_usb = (old.O.parse_regfile(old.floppy.get(inf_disk, name).decode('latin-1'))
                                   for name in ('CLS.REG', 'ENUMUSB.REG'))
            hub = old.O.CTL['xhci']['hub']
            hub_keys = [old.O.class_subkey(usb_class, vals) for _, vals in old.O.instances(enum_usb, hub)]
            if not any(old.O.reg_value(key, 'DevLoader') == ('sz', '*WDMKIT')
                       and old.O.reg_value(key, 'NTMPDriver') == ('sz', 'rdcuxhci.sys') for key in hub_keys):
                raise RuntimeError('Windows 95 root hub wizard left no installed driver binding')
        elif not self.wait_until(lambda: self.desk_since is not None
                                 and time.monotonic() - self.desk_since >= 70, 450, look=True):
            raise RuntimeError('Windows desktop did not settle')
        if self.a.guest == '98se':
            folder = self.path / 'medium' / 'RDCU'
            present = [f for f in STORAGE98 if (folder / f).exists()]
            if present and tuple(present) != STORAGE98:
                raise RuntimeError('the Windows 98 storage fixture files are incomplete')
            if present and self.run_and_wait(r'D:\RDS98.BAT', 'RD STORAGE98 staged', 90,
                                             tries=1) != 'cond':
                raise RuntimeError('the Windows 98 storage fixture was not staged')
        V.plug(SimpleNamespace(what='stick', port=self.a.port, dir=self.dir, at='3', props=None))
        if self.a.guest == '95osr2':
            time.sleep(15)
        else:
            self.desk_since = None
            if not self.wait_until(lambda: self.desk_since is not None
                                   and time.monotonic() - self.desk_since >= 45, 450, look=True):
                raise RuntimeError('the storage device installation did not settle')
        command = r'command.com /f /c D:\RDS5.BAT'
        if self.run_and_wait(command, 'RD CHECK s5-read PASS', 180, tries=2) != 'cond':
            raise RuntimeError('no mounted scratch stick with matching Windows read-back')

    def enter_dos(self):
        if self.a.dos_command:
            self.run_line(self.a.dos_command)
        else:
            for key in ('meta_l', 'u', 'end', 'ret'):
                q.send_chord(self.a.port, key, self.a.layout)
                time.sleep(2.0)

    def transition(self):
        a = self.a
        if a.fault_command:
            if self.run_and_wait(a.fault_command, 'S5FIX %s armed' % a.scenario, 90, tries=1) != 'cond':
                return 'fixture did not arm', 0
        if a.fault_build:
            arm = 'S5LIVE s5.fixture.armed=0000000' + ('1' if a.scenario == 'busy' else '2')
            if not self.wait_until(lambda: arm in read(self.debug_path()), 30):
                return 'fixture workers did not arm', 0

        if a.scenario == 'dos':
            q.qmp(a.port, 'trace-event-set-state', {'name': 'memory_region_ops_write', 'enable': True})
        t = time.monotonic()
        if a.scenario == 'dos':
            self.enter_dos()
        else:
            self.run_line(S5)
        last_probe = t - 8
        while self.proc.poll() is None and time.monotonic() - t < a.wait:
            status = q.qmp(a.port, 'query-status')['status']
            if status == 'shutdown':
                # Exclude a reboot intercepted by -action reboot=shutdown.
                reason = self.shutdown_event.reason()
                return ('guest shutdown' if reason == 'guest-shutdown' else reason), time.monotonic() - t
            if a.scenario == 'dos':
                if self.say('S5FIX native DOS'):
                    return 'dos', time.monotonic() - t
                regs = q.hmp(a.port, 'info registers')
                cr0 = re.search(r'\bCR0=([a-fA-F0-9]+)', regs)
                if time.monotonic() - last_probe >= 8 and cr0 and not int(cr0[1], 16) & 1:
                    # A real-mode marker typed through PS/2 distinguishes
                    # a working native DOS prompt from a shutdown hang.
                    q.send_text(a.port, 'echo S5FIX native DOS>COM1', a.layout)
                    q.send_chord(a.port, 'ret', a.layout)
                    last_probe = time.monotonic()
            time.sleep(1)
        status = q.qmp(a.port, 'query-status')['status'] if self.proc.poll() is None else 'QEMU exited'
        return status, time.monotonic() - t

    def reading(self):
        a = self.a
        before = after = None
        ended, elapsed = 'not reached', 0
        rows = []
        self.pci_samples = []
        try:
            missing = fixture_missing(a)
            if missing:
                self.path.mkdir(parents=True)
                rows.append(dict(check='fixture', status=ev.NOT_READ, detail=missing))
            else:
                self.prepare()
                self.install()
                self.mount()
                if a.scenario == 'dos':
                    before = self.snapshot_pci()
                with ShutdownEvent(a.port) as events:
                    self.shutdown_event = events
                    ended, elapsed = self.transition()
                if ended == 'dos':
                    after = self.snapshot_pci()
                self.shot('after-transition')
                self.stop_vm()
                # Read the final file contents after the chardev closes.
                serial = self.serial_text('use')
                debug = read(self.debug_path())
                with self.trace_path().open(encoding='latin-1') as log:
                    trace = ev.trace_events(log, self.bdf, before[0] if before else None)
                rows = ev.evaluate(a.guest, a.controller, a.scenario, a.model, serial, debug,
                                   ended, before, after, trace, elapsed, a.wait, a.fault_build)
                if ended in ('guest shutdown', 'dos'):
                    verdict, detail = self.readback()
                    rows.append(dict(check='scratch stick persistence', status=verdict.upper(), detail=detail))
        except (Exception, SystemExit) as error:
            if not self.path.is_dir():
                raise
            rows.append(dict(check='rig', status=ev.NOT_READ, detail=str(error)))
            self.note('rig stopped: %s' % error)
        finally:
            self.stop_vm()
        code = ev.exit_code(rows)
        (self.path / 'result.json').write_text(json.dumps(dict(guest=a.guest, controller=a.controller,
            scenario=a.scenario, modeled=a.model, fault_build=a.fault_build, ended=ended, seconds=elapsed, before=before,
            after=after, pci_config=self.pci_samples, checks=rows, exit=code), indent=2) + '\n', encoding='ascii')
        for row in rows:
            self.note('%s %s: %s' % (row['status'], row['check'], row['detail']))
        return code


class ShutdownEvent:
    """One QMP connection open from before the transition to its end."""

    def __init__(self, port):
        self.port = port

    def __enter__(self):
        self.socket = socket.create_connection(('127.0.0.1', self.port), 5)
        self.stream = self.socket.makefile('rwb')
        self.stream.readline()
        self.stream.write(b'{"execute":"qmp_capabilities"}\n')
        self.stream.flush()
        q._answer(self.stream, 'qmp_capabilities', False)
        return self

    def reason(self):
        while True:
            line = self.stream.readline()
            if not line:
                raise RuntimeError('QMP ended before the shutdown event')
            msg = json.loads(line)
            if msg.get('event') == 'SHUTDOWN':
                return msg['data']['reason']

    def __exit__(self, *exc):
        self.stream.close()
        self.socket.close()


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--guest', choices=('95osr2', '98se', 'me'), required=True)
    ap.add_argument('--controller', choices=('xhci', 'ehci'), default='xhci')
    ap.add_argument('--scenario', choices=('s5', 'dos', 'busy', 'stuck'), required=True)
    for name in ('base', 'package', 'work'):
        ap.add_argument('--' + name, required=True)
    ap.add_argument('--port', required=True, type=int)
    ap.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    ap.add_argument('--bios', help='QEMU firmware directory, if outside its normal search path')
    ap.add_argument('--cdrom')
    ap.add_argument('--boot', help='MS-DOS 7.1 setup floppy for Windows 95')
    ap.add_argument('--storage95', help='folder with Windows 95 test storage and IOS driver files')
    ap.add_argument('--wizard-keys', default=KEYS95, help='OSR2 wizard steps as SECONDS:KEY,...')
    ap.add_argument('--model', action='store_true', help='use x-legsup=bios on the controller')
    ap.add_argument('--dos-command', help='guest Run command that exits to native DOS')
    fault = ap.add_mutually_exclusive_group()
    fault.add_argument('--fault-command', help='guest Run command to arm an external completion fixture')
    fault.add_argument('--fault-build', action='store_true', help='the selected package is a make_fixture.py build')
    ap.add_argument('--wait', type=int, default=WAIT)
    ap.add_argument('--layout', choices=('qwerty', 'dvorak'), default='qwerty')
    ap.add_argument('--max-installs', type=int, default=3)
    a = ap.parse_args()
    if a.guest == '95osr2' and (not a.boot or not a.storage95 or a.controller != 'xhci'):
        ap.error('Windows 95 requires --boot, --storage95 and the xHCI controller')
    if a.guest == '95osr2':
        try:
            a.wizard_keys = [(int(t), key) for t, key in
                             (step.split(':', 1) for step in a.wizard_keys.split(','))]
            times = [t for t, _ in a.wizard_keys]
            if times[0] < 0 or times != sorted(times) or any(not key for _, key in a.wizard_keys):
                raise ValueError
        except ValueError:
            ap.error('--wizard-keys requires ordered, nonnegative SECONDS:KEY steps')
    if a.guest == '98se' and not a.cdrom:
        ap.error('Windows 98 SE requires --cdrom and a storage-capable image or package')
    if a.controller == 'ehci' and a.scenario not in ('dos', 's5'):
        ap.error('EHCI is a normal-shutdown comparison')
    if (a.fault_build or a.fault_command) and a.scenario not in ('busy', 'stuck'):
        ap.error('a fault stimulus requires the busy or stuck scenario')
    if a.wait < (120 if a.scenario == 'stuck' else 30):
        ap.error('--wait is shorter than the observation window')
    if not fixture_missing(a):
        for port in (a.port, a.port + 1, a.port + 2):
            if not q.port_free(port):
                ap.error('port %d is in use' % port)
    if (Path(a.work) / a.guest).exists():
        ap.error('the reading requires a new work folder')
    return Rig(a).reading()


if __name__ == '__main__':
    sys.exit(main())
