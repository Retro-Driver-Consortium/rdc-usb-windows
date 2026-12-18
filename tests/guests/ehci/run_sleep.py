"""Read XP S3 with a BOT stick behind the selected rdcuehci controller."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import sys
import wave

import run_ehci

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'power'))
import run_power as power
from run_power import run_matrix as matrix

q = run_ehci.q
GUEST = Path(run_ehci.GUEST)
# QEMU hw/usb/hcd-uhci.c (PIIX3) and hw/usb/hcd-ohci-pci.c.
CONTROLLERS = {
    'uhci': ('8086', '7020', 'piix3-usb-uhci'),
    'ohci': ('106B', '003F', 'pci-ohci'),
}
FILES = {'BEFORE.BIN': 'RAND.BIN', 'AFTER.BIN': 'TESTDATA.BIN'}


def test_inf(source, controller):
    vendor, device, _ = CONTROLLERS[controller]
    root = root_hub_id(controller)
    header = '[EhciModels.NTx86.5.1]\r\n'
    if source.count(header) != 1:
        raise ValueError('expected one XP x86 models section in rdcuehci.inf')
    model = '%%EhciDesc%%=Ehci.Dev,PCI\\VEN_%s&DEV_%s\r\n' % (vendor, device)
    # The shipped-INF check intentionally allows only PCI\CC_0C0320.
    hub = '%%RootHubDesc%%=RootHub.Dev,%s\r\n' % root
    inf = source.replace(header, header + model + hub)
    if controller == 'ohci':
        # QEMU's OHCI can stop on a long OUT chain (design record 0246).
        setting = 'HKR,,RdcUsbOhciOutPackets,0x00010003,'
        default = setting + '0\r\n'
        if inf.count(default) != 1:
            raise ValueError('expected one default RdcUsbOhciOutPackets entry')
        inf = inf.replace(default, setting + '32\r\n')
    return inf


def root_hub_id(controller):
    return r'USB\RDCU%s_ROOT_HUB' % controller.upper()


def healthy(text, service):
    nodes = run_ehci.E.parse_show(text)
    return (len(nodes) == 1 and nodes[0].get('problem') == 0
            and nodes[0].get('started', False)
            and nodes[0]['fields'].get('service', '').lower() == service)


def driver_reading(text, vendor, device):
    starts = [start for start in run_ehci.E.started(text)
              if start[3:5] == (vendor.lower(), device.lower())]
    line = any('%02x:%02x.%u: interrupt live' % start[:3] in text for start in starts)
    _, s3, transition = text.rpartition('power: S3 ')
    failed = re.search(
        r'controller (?:stopped as|stopped for the sleep|at .* reported failed)|'
        r'resume: the (?:start answered|release answered)|power: no D0 request', transition)
    failed = failed or 'the core declared the controller failed' in text
    restarted = re.search(r'resume: .* started again,', transition)
    reading = 'S3 request missing in E9'
    if s3:
        reading = 'failed' if failed else 'restarted' if restarted else 'no restart logged'
    return {
        'interrupt-line': line,
        'core-suspend': "the core's suspend answered 0" in transition,
        'core-resume': ('resume: the core answered 0' in transition or bool(restarted))
        and 'power: D0 completed' in transition,
        'no-failure-stop': bool(s3) and not failed,
    }, reading


def audio_samples(path):
    # QEMU can leave both lengths zero even when its WAV backend wrote PCM.
    # Accept the raw samples only with the exact header the fixture requests.
    placeholder = struct.pack('<4sI4s4sIHHIIHH4sI', b'RIFF', 0, b'WAVE', b'fmt ', 16,
                              1, 2, 48000, 192000, 4, 16, b'data', 0)
    try:
        with Path(path).open('rb') as capture:
            if capture.read(len(placeholder)) == placeholder:
                size = capture.seek(0, os.SEEK_END) - len(placeholder)
                if size % 4:
                    return False
                capture.seek(len(placeholder))
                return any(any(chunk) for chunk in iter(lambda: capture.read(65536), b''))
            capture.seek(0)
            with wave.open(capture, 'rb') as stream:
                return any(any(chunk) for chunk in iter(lambda: stream.readframes(16384), b''))
    except (OSError, EOFError, wave.Error):
        return False


class Sleep(power.Power):
    def __init__(self, args):
        super().__init__(args)
        self.p = dict(self.p, letters=('E', 'D'))

    def prepare(self):
        source = Path(run_ehci.family(self.a.source))
        vendor, device, _ = CONTROLLERS[self.a.controller]
        root = root_hub_id(self.a.controller)
        inf = test_inf((source / 'rdcuehci.inf').read_bytes().decode('ascii'), self.a.controller)
        package = Path(self.a.package)
        package.mkdir(parents=True, exist_ok=False)
        (package / 'rdcuehci.inf').write_bytes(inf.encode('ascii'))
        shutil.copyfile(source / 'rdcuehci.sys', package / 'rdcuehci.sys')
        super().prepare()
        medium = Path(self.medium)
        shutil.copyfile(GUEST / 'SLLEG.CMD', medium / 'E0LEG.CMD')
        (medium / 'CTL.ID').write_bytes(('PCI\\VEN_%s&DEV_%s\r\n' % (vendor, device)).encode('ascii'))
        (medium / 'HUB.ID').write_bytes((root + '\r\n').encode('ascii'))
        if self.a.audio:
            shutil.copyfile(self.a.audio, medium / 'PLAYUSB.EXE')
        self.wake_log = ''
        self.sleep_boot = None

    def prepare_install(self, medium):
        shutil.copyfile(run_ehci.rdcudev(self.a.rdcudev), Path(medium) / 'RDCUDEV.EXE')

    def cold_devices(self, tag):
        return ()

    def qemu_args(self, tag):
        args = matrix.Matrix.qemu_args(self, tag)
        i = args.index('qemu-xhci,id=xh,p2=4,p3=0')
        args[i] = CONTROLLERS[self.a.controller][2] + ',id=slhc'
        if tag != 'setup':
            args += ['-drive', 'if=none,id=slstick,format=qcow2,file=' + self.stick,
                     '-device', 'usb-storage,bus=slhc.0,port=1,drive=slstick,removable=on,'
                                'serial=SLSTICK0001']
        if self.a.audio and tag not in ('setup', 'b1'):
            args[args.index('-audiodev') + 1] = (
                'wav,id=e0snd,path=%s,out.frequency=48000,out.channels=2,out.format=s16'
                % (Path(self.dir) / ('audio-%s.wav' % tag)))
            args += ['-device', 'usb-audio,bus=slhc.0,port=2,audiodev=e0snd']
        return args

    def on_line(self, line, watcher):
        if line == 'E0 WANT wake s3':
            self.sleep_boot = self.boots[-1]
        if line == 'E0 NOTE s3-complete':
            self.wake_log = power.read_text(Path(self.dir) / ('debugcon-%s.log' % self.boots[-1]))
        super().on_line(line, watcher)

    def finish(self):
        lines = self.all_lines()
        exits = power.exits_of(lines)
        guest = power.checks_of(lines)
        logs = self.logs()
        s3 = self.power.get('s3', {})
        vendor, device, _ = CONTROLLERS[self.a.controller]
        checks, resume = driver_reading(self.wake_log, vendor, device)
        checks.update({
            'qxl-install': exits.get('xp-qxl') in ('0', '3'),
            'controller-install': exits.get('install-havedisk') in ('0', '3'),
            's3': s3.get('status') == 'suspended' and s3.get('status_after') == 'running'
            and exits.get('suspend-s3') == '0',
            'end': self.ended(),
        })
        if self.a.controller == 'ohci':
            checks['ohci-out-budget'] = 'OUT transfers in parts of at most 32 packets' in self.wake_log
        for stage in ('before', 'after'):
            checks['controller-' + stage] = healthy(logs.get('controller-' + stage), 'rdcuehci')
            checks['stick-' + stage] = healthy(logs.get('stick-' + stage), 'usbstor')
            checks['service-' + stage] = 'state 4' in logs.get('service-' + stage, '')
        for key in ('write-before', 'read-before', 'read-after', 'write-after'):
            checks[key] = guest.get(key, ('',))[0] == 'PASS'
        readback = {}
        for name, expected in FILES.items():
            try:
                data = q.fat_read_file(self.qimg, self.stick, name, self.dir, strict=True)
                readback[name] = hashlib.sha256(data).hexdigest() if data is not None else None
            except Exception as error:
                self.note('stick read-back %s: %s' % (name, error))
                readback[name] = None
            checks['image-' + name] = (readback[name]
                                      == q.sha256_file(Path(self.medium) / 'E0DATA' / expected))
        audio = 'omitted'
        if self.a.audio:
            capture = Path(self.dir) / ('audio-%s.wav' % self.sleep_boot)
            samples = audio_samples(capture)
            audio = 'played and closed' if exits.get('audio') == '0' and samples else (
                'unconfirmed (guest exit %s, nonzero WAV samples %s)'
                % (exits.get('audio', 'missing'), samples))
        result = dict(controller=self.a.controller, checks=checks, power=self.power, lines=lines,
                      logs=logs, resume=resume, audio=audio, stick_sha256=readback, package=self.pkg)
        (Path(self.dir) / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
        for name, passed in checks.items():
            self.note('%s %s' % ('PASS' if passed else 'FAIL', name))
        self.note('resume: %s; audio: %s' % (resume, audio))
        return 0 if all(checks.values()) else 1

    def leg(self):
        # One Have Disk start, then the standby start.
        self.max_boots = 2
        return power.run_e0.Reading.leg(self, self.make_watcher)


def selftest():
    for controller, (vendor, device, _) in CONTROLLERS.items():
        setting = 'HKR,,RdcUsbOhciOutPackets,0x00010003,'
        text = ('[EhciModels]\r\n[EhciModels.NTx86.5.1]\r\n[EhciModels.NTx86.6.0]\r\n'
                '[Ehci.Settings.AddReg]\r\n' + setting + '0\r\n')
        root = root_hub_id(controller)
        inf = test_inf(text, controller)
        assert (setting + ('32' if controller == 'ohci' else '0') + '\r\n') in inf
        assert 'PCI\\VEN_%s&DEV_%s\r\n' % (vendor, device) in inf
        assert 'RootHub.Dev,%s\r\n[EhciModels.NTx86.6.0]' % root in inf
    text = ('00:01.2 (8086:7020): started, 2 ports\n00:01.2: interrupt live\n'
            'power: S3 at IRQL 0, held D0: action 2\n'
            "power: D3: the core's suspend answered 0\n"
            'resume: the core answered 0\npower: D0 completed at IRQL 0\n')
    checks, resume = driver_reading(text, '8086', '7020')
    assert all(checks.values()) and resume == 'no restart logged'
    assert not driver_reading(text, '106B', '003F')[0]['interrupt-line']
    assert not driver_reading(text + 'controller stopped as gone', '8086', '7020')[0]['no-failure-stop']
    restarted = text.replace('the core answered 0', '00:01.2 started again, 2 ports')
    assert driver_reading(restarted, '8086', '7020')[1] == 'restarted'
    print('PASS XP model placement, interrupt identity, and driver power evidence')
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--selftest', action='store_true')
    parser.add_argument('--controller', choices=CONTROLLERS)
    for name in ('base', 'source', 'package', 'work', 'qemu', 'e0cm', 'e0help',
                 'psleep', 'xp-qxl', 'rdcudev'):
        parser.add_argument('--' + name)
    parser.add_argument('--port', type=int)
    parser.add_argument('--sleep', type=int, default=30)
    parser.add_argument('--audio', help='built PLAYUSB.EXE for optional pre-S3 USB playback')
    parser.set_defaults(guest='xp', standby='fallback', vga=None, layout=None, cdrom=None,
                        uas=None, keepbot=None, ss=None, flavour='release', legs=None,
                        legs_only=False)
    a = parser.parse_args()
    if a.selftest:
        return selftest()
    for name in ('controller', 'base', 'source', 'package', 'work', 'qemu', 'e0cm', 'e0help',
                 'psleep', 'xp_qxl', 'rdcudev', 'port'):
        if getattr(a, name) is None:
            parser.error('--%s is required' % name.replace('_', '-'))
    if a.sleep < 0:
        parser.error('--sleep must be nonnegative')
    rig = Sleep(a)
    rig.prepare()
    try:
        rig.setup_boot()
        rig.leg()
    except Exception as error:
        rig.note('stopped: %s' % error)
    return rig.finish()


if __name__ == '__main__':
    sys.exit(main())
