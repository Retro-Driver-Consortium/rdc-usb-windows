"""Run bounded OS/USB-stack issue legs, or judge a saved emulator reading."""
# Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.

import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys
import time
import wave

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..', 'matrix'))
import run_matrix as rm
import plan as p
import scripts
import judge
import models
import uasp
sys.path.insert(0, os.path.join(HERE, '..', 'rig98'))
import rig98_plan

q = rm.q
INSTALL_RESTART_WAIT = 420


class OsLegs(rm.Matrix):
    def __init__(self, a):
        super().__init__(a)
        self.names = p.plan(a.guest, a.controller)
        self.current = None
        self.idle = None
        self.idle_seconds = None
        self.audio_segments = {}
        self.host_errors = []
        self.model = {}
        if a.controller in p.MODELS:
            self.model = dict(controller=models.controller(a.controller), extra=models.extra(a.controller))

    def nine_xhci(self):
        return self.a.guest in ('98se', 'me') and p.controllers(self.a.controller) == ('xhci',)

    def copy_dirs(self):
        dirs = super().copy_dirs()
        return [r'D:\PKG\98-ME'] + dirs if self.nine_xhci() else dirs

    def setup_dialog(self, watcher, kind, screen):
        if not self.nine_xhci():
            return super().setup_dialog(watcher, kind, screen)
        # The initial controller wizard precedes RDCUINST and its staged
        # folder. Use the established rig98 walk against the run medium.
        watcher.question_key = 'alt-n'
        if kind != 'wizard' or getattr(self, 'setup_walked', False):
            return super().setup_dialog(watcher, kind, screen)
        self.setup_walked = True
        self.shot('setup-xhci-before')
        for n, (action, value, delay) in enumerate(rig98_plan.DRIVER_STEPS[self.a.guest]):
            if action == 't':
                q.send_text(self.qmp, r'D:\PKG\98-ME', self.layout)
            else:
                q.send_chord(self.qmp, value, self.layout)
            time.sleep(delay)
            self.shot('setup-xhci-step-%02d' % n)
        self.note('setup: xHCI driver wizard walked; binding still requires guest evidence')

    def setup_exit(self):
        # QEMU exits at the reset so the next phase begins with a cold start.
        return 'rundll32.exe shell32.dll,SHExitWindowsEx 2'

    def prepare_legs(self, medium):
        if self.a.controller == 'x50uasp':
            uasp.stage(self, medium)
        text, self.outputs = scripts.generate(self.a.guest, self.a.controller, rm.E0_GUEST)
        filename = 'E0LEG.BAT' if self.p['family'] == '9x' else 'E0LEG.CMD'
        with open(os.path.join(medium, filename), 'wb') as f:
            f.write(text.encode('ascii'))
        if self.a.tree:
            shutil.copy(self.a.tree, os.path.join(medium, 'RDCUTR32.EXE'))
        if self.a.controller in ('ehci', 'mixed') and self.a.guest in ('2000', 'xp'):
            tool = os.path.join(self.a.rdcudev, 'RDCUDEV.EXE')
            if not os.path.isfile(tool):
                tool = os.path.join(self.a.rdcudev, 'x86', 'RDCUDEV.EXE')
            shutil.copy(tool, os.path.join(medium, 'RDCUDEV.EXE'))
        if self.a.controller == 'x12pirqoff':
            family = 'nt-x64' if self.a.guest == '764' else 'nt-x86'
            target = os.path.join(medium, 'PKG', family, 'rdcuxhci.inf')
            with open(target, 'rb') as f:
                raw = f.read()
            import re
            raw, count = re.subn(rb'HKR,,RdcUsbIntelIrqRoute,0x[0-9A-Fa-f]+,1', rb'HKR,,RdcUsbIntelIrqRoute,0x00010001,0', raw)
            if count == 0:
                raise ValueError('package does not expose routing setting')
            with open(target, 'wb') as f:
                f.write(raw)
        rm.L.tone_wav(os.path.join(medium, 'E0DATA', 'TONE.WAV'),
                      seconds=60 if self.a.controller == 'x14uac' else 5)

    def audiodev(self, tag):
        return ('wav,id=e0snd,path=%s,out.frequency=48000,out.channels=2,out.format=s16'
                % os.path.join(self.dir, 'audio-%s.wav' % tag))

    def qemu_args(self, tag):
        args = super().qemu_args(tag)
        i = args.index('qemu-xhci,id=xh,p2=4,p3=0')
        del args[i - 1:i + 1]
        for ctrl in p.controller_args(self.a.controller, self.a.guest):
            args += ['-device', ctrl]
        if self.a.guest == '7':
            args[args.index('-smp') + 1] = '4'
        if self.a.controller in p.MODELS:
            args += models.extra(self.a.controller)
            args += ['-D', os.path.join(self.dir, 'model-%s.trace' % tag),
                     '-trace', 'usb_xhci_slot_speed', '-trace', 'usb_xhci_cap_read']
            args += ['-L', os.path.join(os.path.dirname(self.qemu), 'pc-bios')]
            if self.a.controller.startswith('x12pirq'):
                args[args.index('-machine') + 1] = 'q35'
                if self.a.guest == 'xp':
                    # This q35 base has pciide, no AHCI driver, and an
                    # NTFS boot sector expecting 255 heads. Its ACPI
                    # cannot consume the default QWord PCI memory range.
                    args += ['-global', 'q35-pcihost.pci-hole64-size=0',
                             '-global', 'ICH9-LPC.acpi-pci-hotplug-with-bridge-support=off']
                    at = args.index('-device')
                    args[at:at] = ['-device', 'piix3-ide,id=pide,bus=pcie.0,addr=0x1e']
                    replacements = {
                        'ide-hd,drive=hd0,bus=ide.0,unit=0':
                            'ide-hd,drive=hd0,bus=pide.0,unit=0,bootindex=0,lcyls=1024,lheads=255,lsecs=63',
                        'ide-hd,drive=md0,bus=ide.0,unit=1':
                            'ide-hd,drive=md0,bus=pide.1,unit=0',
                        'ide-cd,drive=cd0,bus=ide.1,unit=0':
                            'ide-cd,drive=cd0,bus=pide.0,unit=1'}
                    args = [replacements.get(v, v) for v in args]
                else:
                    # AHCI has one device per port.
                    args = [v.replace('ide-hd,drive=md0,bus=ide.0,unit=1',
                                      'ide-hd,drive=md0,bus=ide.1,unit=0').replace(
                                      'ide-cd,drive=cd0,bus=ide.1,unit=0',
                                      'ide-cd,drive=cd0,bus=ide.2,unit=0') for v in args]
        if self.a.controller == 'x50uasp':
            args += uasp.devices(os.path.join(self.dir, 'uas.raw'))
            args += ['-L', os.path.join(os.path.dirname(self.qemu), 'pc-bios')]
        return args

    def plug(self, name):
        if name in self.plugged:
            return
        if self.a.guest == '98se' and name == 'audio':
            raise ValueError('usb-audio forbidden on 98 SE')
        if name == 'stick':
            q.qmp(self.qmp, 'blockdev-add', {
                'node-name': 'e0stk', 'driver': 'qcow2',
                'file': {'driver': 'file', 'filename': self.stick}})
        q.qmp(self.qmp, 'device_add', p.device(name, self.a.controller, self.current, self.a.guest))
        self.plugged.add(name)
        self.note('QMP attached ' + name)

    def unplug(self, name):
        if name not in self.plugged:
            raise ValueError('unplug of absent device ' + name)
        q.qmp(self.qmp, 'device_del', {'id': 'e0' + name})
        until = time.monotonic() + 40
        while 'e0' + name in q.hmp(self.qmp, 'info usb'):
            if time.monotonic() >= until:
                raise RuntimeError('device_del did not finish: ' + name)
            time.sleep(1)
        if name == 'stick':
            # A replug must reopen the same disk, not silently ignore a
            # failed duplicate block-node creation.
            q.qmp(self.qmp, 'blockdev-del', {'node-name': 'e0stk'})
        self.plugged.remove(name)

    def move_mouse(self, check):
        mice = q.qmp(self.qmp, 'query-mice')
        hid = [m for m in mice if m['name'] == 'QEMU HID Mouse']
        if len(hid) != 1:
            raise RuntimeError('expected one USB mouse for %s, got %d' % (check, len(hid)))
        if not hid[0]['current']:
            q.hmp(self.qmp, 'mouse_set %d' % hid[0]['index'])
        super().move_mouse(check)

    def lpc_path(self):
        pending = ['/machine']
        while pending:
            path = pending.pop()
            for prop in q.qmp(self.qmp, 'qom-list', {'path': path}):
                typ = prop.get('type', '')
                child = path + '/' + prop['name']
                if typ == 'child<ICH9-LPC>':
                    return child
                if typ.startswith('child<') and child.count('/') < 8:
                    pending.append(child)
        raise RuntimeError('QOM ICH9-LPC object missing')

    def model_sample(self):
        got = dict(time=time.monotonic(), usb=q.hmp(self.qmp, 'info usb'))
        if self.a.controller.startswith('x12pirq'):
            got['d20ir_writes'] = q.qmp(self.qmp, 'qom-get', {
                'path': self.lpc_path(), 'property': 'x-d20ir-writes'})
        path = os.path.join(self.dir, 'qemu-%s.err' % self.boots[-1])
        with open(path, encoding='latin-1') as f:
            got['stderr'] = f.read()
        trace = os.path.join(self.dir, 'model-%s.trace' % self.boots[-1])
        with open(trace, encoding='latin-1') as f:
            got['trace'] = f.read()
        return got

    def on_line(self, line, watcher):
        if self.a.controller in p.MODELS:
            if line == 'E0 LEG %s begin' % self.a.controller:
                self.model['begin'] = self.model_sample()
            if line == 'E0 LEG %s end' % self.a.controller:
                self.model['end'] = self.model_sample()
            if line.startswith('E0 AUDIO x14uac-playing '):
                self.model['audio_' + line.split()[-1]] = self.model_sample()
        if line.startswith('E0 LEG ') and line.endswith(' begin'):
            self.current = line.split()[2]
        if line == 'E0 IDLE begin':
            self.idle = time.monotonic()
        if line == 'E0 IDLE end' and self.idle is not None:
            self.idle_seconds = time.monotonic() - self.idle
        if line.startswith('E0 AUDIO '):
            _, _, tag, action = line.split()
            path = os.path.join(self.dir, 'audio-%s.wav' % self.boots[-1])
            size = os.path.getsize(path) if os.path.exists(path) else 0
            segment = self.audio_segments.setdefault(tag, {'boot': self.boots[-1]})
            segment[action] = size
        return super().on_line(line, watcher)

    def leg(self):
        # Unlike run_e0's four-hour per-start limit, this includes setup
        # time in a single bounded budget and stops only our own QEMU.
        rm.Watch.dirs = self.copy_dirs() if self.p['family'] == '9x' else None
        rm.Watch.installed = self.install_seen()
        rm.Watch.menu = self.boot_menu if self.p.get('boot_menu') else None
        deadline = self.t0 + self.a.deadline
        xp_pirq = p.xp_pirq(self.a.guest, self.a.controller)
        retry = False
        for k in range(len(self.names) + 3):
            if time.time() >= deadline:
                if retry:
                    self.note('measurement boot blocked: run deadline reached before the install retry')
                return False
            tag = 'o%d' % k
            self.serial = os.path.join(self.dir, 'serial-%s.log' % tag)
            proc = self.start(tag)
            watcher = rm.Watch(self.qmp, self.layout,
                               '9x' if self.p['family'] == '9x' else self.p['watch'],
                               self.shots, self.note)
            self.watcher = watcher
            watcher.prefix = tag + '-'
            watcher.copy_dirs = self.copy_dirs()
            seen = 0
            last_look = 0
            boot_time = time.monotonic()
            restarting = False
            restart_blocked = False
            try:
                while proc.poll() is None and time.time() < deadline:
                    lines = q.serial_lines(self.serial)
                    for line in lines[seen:]:
                        self.on_line(line, watcher)
                    seen = len(lines)
                    if 'E0 POWEROFF' in lines:
                        restarting = xp_pirq and k == 0 and judge.pirq_install_restart(lines)
                        if not restarting:
                            # Host poweroff is safe only after the guest has
                            # finished its evidence, and is retained as such.
                            self.wait_off(proc, min(90, max(1, deadline - time.time())))
                        break
                    rm.Watch.installed = self.install_seen()
                    if time.monotonic() - last_look > 8:
                        booted = any(s.startswith('E0 BOOT') for s in lines)
                        if (self.p.get('watch') == 'xp' and not self.install_seen()
                                and not booted and time.monotonic() - boot_time > 90):
                            self.note('before poller: ' + watcher.cancel_fnh(2))
                        else:
                            watcher.fnh = self.quiet_done or self.install_seen()
                            watcher.look()
                        last_look = time.monotonic()
                    time.sleep(2)
            except (OSError, q.QmpError):
                lines = q.serial_lines(self.serial)
                restarting = (xp_pirq and k == 0 and 'E0 POWEROFF' in lines
                              and judge.pirq_install_restart(lines))
                if not restarting:
                    if not self.exited_after_poweroff(proc, deadline):
                        raise
                    self.note('%s: QMP closed during the requested power-off' % tag)
            finally:
                try:
                    if restarting:
                        seconds = min(INSTALL_RESTART_WAIT, deadline - time.time())
                        if seconds <= 0:
                            restart_blocked = True
                            self.note('measurement boot blocked: run deadline reached before waiting for the install restart')
                        else:
                            try:
                                proc.wait(timeout=seconds)
                            except subprocess.TimeoutExpired:
                                restart_blocked = True
                                self.note('measurement boot blocked: install restart not observed within %.1f s' % seconds)
                    clean_exit = proc.poll() == 0
                    # QMP may already be closed while the restart is blocked.
                    if not restart_blocked and proc.poll() is None:
                        self.shot(tag + '-end')
                finally:
                    q.stop_qemu(proc, self.qmp)
            if xp_pirq and (k == 0 or retry):
                lines = self.all_lines()
                if k == 0 and judge.pirq_install_exits(lines, 'install-retry'):
                    self.note('measurement boot blocked: retry exit reported on the first install boot')
                    return False
                if k == 0 and judge.pirq_install_restart(lines):
                    if restart_blocked:
                        return False
                    if clean_exit and 'E0 POWEROFF' in q.serial_lines(self.serial):
                        self.note('Windows restart requested after install exit 4; retrying once')
                        retry = True
                        continue
                    self.note('measurement boot blocked: install restart did not complete')
                    return False
                retry = False
                blocked = judge.pirq_install_block(lines)
                if blocked:
                    self.note('measurement boot blocked: ' + blocked[1])
                    return False
            if self.ended():
                return True
        return False

    def finish(self):
        rm.run_e0.Reading.finish(self)
        path = os.path.join(self.dir, 'result.json')
        with open(path) as f:
            rec = json.load(f)
        back = {}
        for tag, filename in self.outputs.items():
            try:
                raw = q.fat_read_file(self.qimg, self.stick, filename, self.dir)
                back[tag] = hashlib.sha256(raw).hexdigest() if raw is not None else None
            except Exception as exc:
                self.note('readback %s: %s' % (tag, exc))
                back[tag] = None
        audio = {}
        for tag, seg in self.audio_segments.items():
            try:
                source = os.path.join(self.dir, 'audio-%s.wav' % seg['boot'])
                with open(source, 'rb') as f:
                    raw = f.read()
                # Preserve the capture's format, taking only the bytes
                # between this guest procedure's own marker pair.
                channels, width, rate, _ = rm.L.read_wav(source)
                data = raw[max(44, seg['begin']):seg['end']]
                data = data[:len(data) // (channels * width) * channels * width]
                target = os.path.join(self.dir, 'tone-%s.wav' % tag)
                with wave.open(target, 'wb') as out:
                    out.setnchannels(channels)
                    out.setsampwidth(width)
                    out.setframerate(rate)
                    out.writeframes(data)
                audio[tag] = rm.L.analyse_wav(target)
            except (OSError, KeyError, ValueError, EOFError, wave.Error):
                audio[tag] = None
        rec.update(model=self.model, flavour=self.a.flavour, controller=self.a.controller, ehci_driver=self.a.ehci_driver,
                   issue_legs=list(self.names), package_files=self.pkg,
                   outputs=self.outputs, os_readback=back, os_audio=audio,
                   audio_segments=self.audio_segments, idle_seconds=self.idle_seconds,
                   host_errors=self.host_errors)
        with open(path, 'w') as f:
            json.dump(rec, f, indent=2)


def check(folder):
    with open(os.path.join(folder, 'result.json')) as f:
        rec = json.load(f)
    logs = {}
    logdir = os.path.join(folder, 'logs')
    if os.path.isdir(logdir):
        for filename in os.listdir(logdir):
            with open(os.path.join(logdir, filename), encoding='latin-1') as f:
                logs[filename[:-4]] = f.read()
    items = [judge.judge(name, rec, logs) for name in p.plan(rec['guest'], rec['controller'])]
    gaps = ([dict(name='x03comp', verdict='NOT READ', detail=[
        'stock usb-audio is forbidden on 98 SE; safe composite fixture unavailable'])]
        if rec['guest'] == '98se' else [])
    gaps += [dict(name=n, verdict='NOT READ', detail=[reason])
             for n, reason in p.skips(rec['guest'], rec['controller']).items()]
    result = dict(emulator=True, items=items, gaps=gaps)
    for filename, text in (
            ('check.json', json.dumps(result, indent=2)),
            ('check.txt', '\n'.join('%s %s: %s' % (v['verdict'], v['name'], '; '.join(v['detail'])) for v in items + gaps))):
        with open(os.path.join(folder, filename), 'wb') as f:
            f.write((text + '\n').replace('\n', '\r\n').encode('ascii', 'backslashreplace'))
    print(json.dumps(result, indent=2))
    return (0 if items and all(v['verdict'] == 'PASS' for v in items) else
            (4 if items and all(v['verdict'] == 'NOT READ' for v in items) else 1))


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    sub = ap.add_subparsers(dest='cmd', required=True)
    saved = sub.add_parser('check')
    saved.add_argument('--dir', required=True)
    one = sub.add_parser('one')
    one.add_argument('--guest', choices=p.SYSTEMS + ('764',), required=True)
    one.add_argument('--controller', choices=p.SETS + ('mixed',) + p.MODELS + p.UASP, required=True)
    for name in ('base', 'package', 'e0cm', 'work'):
        one.add_argument('--' + name, required=True)
    one.add_argument('--tree')
    one.add_argument('--uasp-pack', help='external x64 UASPStor folder; run medium only')
    one.add_argument('--ehci-driver', choices=('rdcuehci', 'usbehci'))
    one.add_argument('--cdrom')
    one.add_argument('--port', type=int, required=True)
    one.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    one.add_argument('--layout', choices=('qwerty', 'dvorak'))
    one.add_argument('--deadline', type=int, default=7200)
    rm.add_leg_args(one)
    a = ap.parse_args()
    if a.cmd == 'check':
        return check(a.dir)
    if not 600 <= a.deadline <= 7800:
        ap.error('use a deadline from 600 to 7800 seconds')
    if a.controller in p.MODELS and a.flavour != 'release':
        ap.error('controller-model legs require --flavour release')
    if a.controller in p.MODELS and (not os.path.isfile(a.qemu) or not os.path.isfile(a.base)):
        print('NOT READ: model binary or base missing')
        return 4
    if a.controller in p.MODELS and not a.tree:
        ap.error('controller-model legs require --tree')
    if a.controller in ('ehci', 'mixed') and a.guest in ('2000', 'xp') and not a.rdcudev:
        ap.error('RDC EHCI installation needs --rdcudev folder')
    p.plan(a.guest, a.controller)
    if a.controller == 'mixed' and (not a.tree or not os.path.isfile(a.tree)):
        ap.error('mixed reading needs --tree RDCUTR32.EXE')
    if a.controller == 'x50uasp':
        absent = uasp.missing(a)
        if absent:
            print('NOT READ: ' + '; '.join(absent))
            return 4
    if a.controller != 'x50uasp':
        rm.check_package(a.package)
    rig = OsLegs(a)
    rig.prepare()
    fault = None
    try:
        rig.setup_boot()
        rig.leg()
    except rm.run_e0.screens.GuestFault as exc:
        fault = exc
    except Exception as exc:
        rig.host_errors.append('%s: %s' % (rig.current or 'setup', exc))
        rig.note('stopped: ' + str(exc))
    finally:
        rig.finish()
    if fault is not None:
        rig.note(str(fault))
        return 1
    return check(rig.dir)


if __name__ == '__main__':
    sys.exit(main())
