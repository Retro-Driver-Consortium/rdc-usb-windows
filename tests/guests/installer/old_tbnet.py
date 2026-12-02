"""Older-system E1 attempts (record 0032 section 11.3, task 19.1).

NT uses the existing HOSTCTL harness. First edition uses its own setup
engine after manual staging, bypassing the release installer's refusal.
No peer, traffic, or successful driver start is inferred from staging.
--stage-only writes media and command lines without a guest or overlay.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent / 'winwdm-usbd'), str(HERE.parent)]
import run_wwusbd as W

USB4 = [
    'usb4-tunnel-port,id=tbrp,bus=pcie.0,addr=0x8.0,chassis=1,slot=1,usb4-dvsec=off',
    'usb4-tb3-usp,id=tbusp,bus=tbrp',
    'usb4-tb3-dsp,id=tbd0,bus=tbusp,addr=0.0,chassis=2,slot=0',
    'usb4-tb3-tunnel-dsp,id=tp0,bus=tbusp,addr=1.0,chassis=3,slot=1',
    'usb4-tb3-dsp,id=tbd2,bus=tbusp,addr=2.0,chassis=4,slot=2',
    'usb4-host,id=u4,bus=tbd0,addr=0.0,tunnel-port=tp0,profile=tb3-alpine-ridge,xhci=tbxhci',
    'usb4-tb3-xhci,id=tbxhci,bus=tbd2,addr=0.0']
NT_FILES = ['WDMHOST.SYS', 'HOSTCTL.EXE', 'WKNDIS.SYS', 'WKNDIS3.SYS',
            'WKNDIS31.SYS', 'OEMSETUP.INF', 'rdcucmw.inf', 'rdcucm.sys',
            'rdcunet.inf', 'rdcunet.sys']


def write(path, text):
    Path(path).write_bytes(text.replace('\r\n', '\n').replace('\n', '\r\n').encode('ascii'))


def nt_media(a):
    stage = Path(a.run) / 'media'
    stage.mkdir(parents=True, exist_ok=False)
    for name in NT_FILES:
        shutil.copyfile(Path(a.pkg) / name, stage / name.upper())
    # HOSTCTL imports Cm.Values into each NHI's driver key before host start.
    # Enable the child only in this run's media; keep the package unchanged.
    cm_inf = stage / 'RDCUCMW.INF'
    cm_text = cm_inf.read_text(encoding='ascii')
    net_off = 'HKR,,RdcUsbCmNet,0x00010003,0'
    if cm_text.splitlines().count(net_off) != 1:
        raise RuntimeError('expected one Cm.Values network default in rdcucmw.inf')
    write(cm_inf, cm_text.replace(net_off, 'HKR,,RdcUsbCmNet,0x00010003,1'))
    lines = ['@echo off',
             'copy a:\\WKNDIS.SYS %SystemRoot%\\system32\\drivers\\WKNDIS.SYS > a:\\COPY.TXT',
             'md %SystemRoot%\\WINWDM', 'md %SystemRoot%\\WINWDM\\NDIS']
    for n in ('WKNDIS3.SYS', 'WKNDIS31.SYS', 'OEMSETUP.INF'):
        lines.append('copy a:\\%s %%SystemRoot%%\\WINWDM\\NDIS\\%s >> a:\\COPY.TXT' % (n, n))
    # NT 3.1-3.51 cmd has no errorlevel variable; test the exit status.
    for name, inf in [('rdcucm', 'rdcucmw'), ('rdcunet', 'rdcunet')]:
        lines += ['a:\\hostctl install %s a:\\%s.sys /inf a:\\%s.inf > a:\\%s.TXT' %
                  (name, name, inf, 'CMINST' if name == 'rdcucm' else 'NETINST'),
                  'if errorlevel 1 echo 1 > a:\\%s.TXT' % ('CMRC' if name == 'rdcucm' else 'NETRC'),
                  'if not errorlevel 1 echo 0 > a:\\%s.TXT' % ('CMRC' if name == 'rdcucm' else 'NETRC')]
    lines += ['type a:\\NETINST.TXT > a:\\IDS.TXT',
              'dir %SystemRoot%\\system32\\drivers\\rdcu*.sys > a:\\FILES.TXT',
              'a:\\hostctl start > a:\\START.TXT',
              'if errorlevel 1 echo 1 > a:\\STARTRC.TXT',
              'if not errorlevel 1 echo 0 > a:\\STARTRC.TXT',
              'a:\\hostctl hold NUL 30 > nul',
              'a:\\hostctl tree > a:\\TREE.TXT', 'a:\\hostctl log > a:\\LOG.TXT',
              'echo DONE > a:\\DONE.TXT']
    write(stage / 'RUN.CMD', '\n'.join(lines) + '\n')
    fl = str(Path(a.run) / 'floppy.img')
    W.floppy.make(fl, [str(x) for x in stage.iterdir()], label='TBNETE1')
    return fl


def nt_qemu_args(a, fl):
    disk = str(Path(a.run) / 'disk.qcow2')
    # USB4 needs MSI-X, so retain the local APIC, including on NT 3.51.
    # The msi rig also runs its installed NT 3.51 base on pentium.
    cpu = 'pentium3' if a.system == 'nt40' else 'pentium'
    # nt35b was installed on pc with IDE 0 (nt35b/textsetup.log).
    # Preserve its PIIX IDE PCI location and remove the competing AHCI.
    machine = 'q35,sata=off' if a.system == 'nt35' else 'q35'
    slot = '0x1.1' if a.system == 'nt35' else '0x1e'
    args = ['-machine', machine, '-accel', 'tcg', '-cpu', cpu, '-m', '256',
            '-display', 'none', '-vga', 'std', '-nic', 'none', '-L', a.firmware,
            '-rtc', 'base=localtime', '-action', 'reboot=shutdown', '-no-shutdown',
            '-serial', 'file:' + str(Path(a.run) / 'com1.log'),
            '-debugcon', 'file:' + str(Path(a.run) / 'debugcon.log'),
            '-global', 'isa-debugcon.iobase=0xe9',
            '-drive', 'if=none,id=hd0,format=qcow2,file=' + disk,
            '-device', 'piix3-ide,id=pide,bus=pcie.0,addr=' + slot,
            '-device', 'ide-hd,drive=hd0,bus=pide.0,unit=0,bootindex=0',
            '-drive', 'if=floppy,index=0,format=raw,file=' + fl, '-boot', 'strict=on']
    if a.system == 'nt351':
        args += ['-icount', 'shift=auto,sleep=on']
    for d in USB4:
        args += ['-device', d]
    return args


class NtE1(W.NtRun):
    def go(self):
        a = self.a
        fl = nt_media(a)
        disk = str(Path(a.run) / 'disk.qcow2')
        W.overlay(a.qemu_img, a.base, disk)
        args = nt_qemu_args(a, fl)
        self.g = W.Guest(a.qemu, args, self.run, a.port, 'nt')
        try:
            return self.steps()
        finally:
            self.g.quit()
            self.collect(fl)


def nt_checks(a):
    def read(n):
        p = Path(a.run) / 'floppy' / n
        return p.read_text(errors='replace') if p.exists() else ''
    checks = []
    for stem, service in [('CM', 'rdcucm'), ('NET', 'rdcunet')]:
        text = read(stem + 'INST.TXT')
        checks += [(stem + '-install-exit', read(stem + 'RC.TXT').strip() == '0'),
                   (stem + '-registered', 'installed ' + service + ':' in text.lower()),
                   (stem + '-inf-imported', bool(re.search(r'INF settings: [1-9]\d* value\(s\) for [1-9]', text))),
                   (stem + '-file', service + '.sys' in read('FILES.TXT').lower())]
    checks.append(('network-id', 'RDCUCM\\TBNET' in read('IDS.TXT').upper()))
    checks.append(('network-pdo', 'RDCUCM\\TBNET' in read('TREE.TXT').upper()))
    checks.append(('ndis-host-runs', bool(re.search(r'host: rdcunet DriverEntry -> 0(?:\s|$)', read('LOG.TXT'), re.I))))
    return checks


FE_BAT = r'''@echo off
set XC=%1
if exist C:\E0\TB1.ON goto second
echo E0 PHASE 1 manual-stage>COM1
if not exist C:\WINDOWS\SYSTEM32\DRIVERS\NUL md C:\WINDOWS\SYSTEM32\DRIVERS
copy %XC%:\PKG\rdcucm.sys C:\WINDOWS\SYSTEM32\DRIVERS\rdcucm.sys
copy %XC%:\PKG\rdcunet.sys C:\WINDOWS\SYSTEM\rdcunet.sys
copy %XC%:\PKG\rdcucm.inf C:\WINDOWS\INF\rdcucm.inf
copy %XC%:\PKG\rdcunet.inf C:\WINDOWS\INF\rdcunet.inf
regedit /s %XC%:\NETON.REG
echo x>C:\E0\TB1.ON
goto off
:second
echo E0 PHASE 2 manual-binding>COM1
%XC%:\E0CM.EXE rescan
call %XC%:\E0NAP.BAT xxxxxxxxxxxx
%XC%:\E0CM.EXE tree>C:\E0\TREE.TXT
call %XC%:\E0SEND.BAT tree C:\E0\TREE.TXT
start /w regedit /e C:\E0\NET.REG HKEY_LOCAL_MACHINE\System\CurrentControlSet\Services\Class\Net
call %XC%:\E0SEND.BAT net C:\E0\NET.REG
if exist C:\WINDOWS\SYSTEM\rdcunet.sys echo E0 CHECK net-file PASS>COM1
echo E0 END manual-e1>COM1
:off
echo E0 POWEROFF>COM1
rundll32.exe shell32.dll,SHExitWindowsEx 5
'''


def fe_medium(a, dest):
    from run_e0 import HELPER_SHA256

    guest = HERE.parent / 'guest'
    helper = guest / 'E0HELP.EXE'
    if not helper.is_file():
        helper = Path(a.e0cm).with_name(helper.name)
    data = helper.read_bytes()
    digest = hashlib.sha256(data).hexdigest()
    if digest != HELPER_SHA256:
        raise ValueError(f'{helper} SHA-256 {digest}, expected {HELPER_SHA256}')

    dest.mkdir(parents=True, exist_ok=False)
    for name in ('E0SETUP.BAT', 'E0SETUP.REG'):
        shutil.copyfile(guest / 'rig2' / name, dest / name)
    for name in ('E0NAP.BAT', 'E0SEND.BAT'):
        shutil.copyfile(guest / name, dest / name)
    (dest / helper.name).write_bytes(data)
    shutil.copyfile(a.e0cm, dest / 'E0CM.EXE')
    shutil.copytree(a.pkg, dest / 'PKG')
    write(dest / 'E0LEG.BAT', FE_BAT)
    write(dest / 'NETON.REG', 'REGEDIT4\n\n[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\RdcUsb]\n"RdcUsbCmNet"=dword:00000001\n')

    return digest


def fe_run(a):
    sys.path.insert(0, str(HERE.parent / 'matrix'))
    import run_matrix as M
    E, q = M.run_e0, M.q
    E.PROFILES['98fe'] = dict(E.PROFILES['98se'], name='Windows 98 first edition',
                             hw=['-machine', 'q35', '-cpu', 'pentium', '-m', '128', '-icount', 'shift=1'])
    class FeE1(M.Matrix):
        def prepare(self):
            if Path(self.dir).exists():
                raise RuntimeError('run folder exists')
            Path(self.shots).mkdir(parents=True)
            self.qimg = a.qemu_img
            self.disk = str(Path(self.dir) / 'disk.qcow2')
            if not a.stage_only:
                q.new_overlay(a.qemu_img, a.base, q.image_format(a.qemu_img, a.base), self.disk)
            self.medium = str(Path(self.dir) / 'medium')
            self.e0help_sha256 = fe_medium(a, Path(self.medium))
        def qemu_args(self, tag):
            args = E.Reading.qemu_args(self, tag)
            i = args.index('qemu-xhci,id=xh,p2=4,p3=0')
            del args[i-1:i+1]
            # QEMU creates devices in order: pide must exist before its disks.
            i = args.index('ide-hd,drive=hd0,bus=ide.0,unit=0') - 1
            args[i:i] = ['-device', 'piix3-ide,id=pide,bus=pcie.0,addr=0x1e']
            args += ['-L', a.firmware]
            args = [v.replace('bus=ide.0', 'bus=pide.0') for v in args]
            # First detection must follow staging; a failed hardware wizard
            # can otherwise leave the NHI unconfigured across restarts.
            if tag != 'setup' and self.phase_seen(1):
                for d in USB4:
                    args += ['-device', d]
            return args
        def install_seen(self):
            return self.phase_seen(1)
        def start(self, tag):
            return E.Reading.start(self, tag)
        def copy_dirs_9x(self):
            return [r'D:\PKG', r'C:\WINDOWS\INF', r'C:\WINDOWS\SYSTEM', r'C:\WIN98', r'C:\WINDOWS\OPTIONS\CABS']
    a.guest, a.work, a.package = '98fe', a.run, a.pkg
    a.layout, a.cdrom, a.uac1 = 'qwerty', None, None
    a.legs, a.legs_only, a.flavour = None, False, 'qemu'
    r = FeE1(a)
    try:
        r.prepare()
        if a.stage_only:
            commands = [('setup', r.qemu_args('setup'))]
            # Construct the cold start after manual staging, without a guest.
            r.phase_seen = lambda phase: phase == 1
            commands.append(('after-staging', r.qemu_args('reading')))
            write_commands(a, commands)
            return [], Path(r.dir), r.e0help_sha256
        r.setup_boot()
        ended = E.Reading.leg(r)
        logs = r.logs()
        sys.path.insert(0, str(HERE.parent / 'winwdm-usbd'))
        import oldinf
        keys = {k: {n.lower(): v for n, v in values.items()}
                for k, values in oldinf.parse_regfile(logs.get('net', '')).items()}
        bound = any(v.get('infpath', ('', ''))[1].lower().endswith('rdcunet.inf') and
                    v.get('infsection', ('', ''))[1].lower() == 'net.dev' for v in keys.values())
        tree = logs.get('tree', '').lower()
        checks = [('ended', ended), ('net-file', any('E0 CHECK net-file PASS' in x for x in r.all_lines())),
                  ('setup-net-binding', bound),
                  ('network-pdo', 'rdcucm\\tbnet' in tree)]
    except Exception as e:
        if a.stage_only:
            raise
        checks = [('reading-ended', False)]
        write(Path(r.dir) / 'error.txt', str(e) + '\n')
    return checks, Path(r.dir), getattr(r, 'e0help_sha256', None)


def write_commands(a, commands):
    text = ''.join('%s %s: %s\n' % (a.system, tag, subprocess.list2cmdline([a.qemu] + args))
                   for tag, args in commands)
    write(Path(a.run) / 'cmdlines.txt', text)
    print(text, end='')


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--system', choices=['nt31', 'nt35', 'nt351', 'nt40', '98fe'], required=True)
    for k in ('pkg', 'run', 'base', 'qemu', 'qemu-img', 'firmware'):
        ap.add_argument('--' + k, required=True)
    ap.add_argument('--port', type=int, required=True)
    ap.add_argument('--timeout', type=int, default=600)
    ap.add_argument('--e0cm')
    ap.add_argument('--stage-only', action='store_true')
    a = ap.parse_args()
    run = Path(a.run)
    if run.exists():
        ap.error('run folder exists')
    result = {}
    if a.system == '98fe':
        if not a.e0cm:
            ap.error('--e0cm required for 98fe')
        if a.stage_only:
            fe_run(a)
            return 0
        checks, run, digest = fe_run(a)
        if digest is not None:
            result['e0help_sha256'] = digest
        rc = 0 if all(v for _, v in checks) else 1
    else:
        run.mkdir(parents=True)
        if a.stage_only:
            fl = nt_media(a)
            args = nt_qemu_args(a, fl) + ['-qmp', 'tcp:127.0.0.1:%d,server=on,wait=off' % a.port]
            write_commands(a, [('nt', args)])
            return 0
        try:
            rc = NtE1(a).go()
        except Exception as e:
            write(run / 'error.txt', str(e) + '\n')
            rc = 2
        checks = nt_checks(a)
        if rc == 0 and not all(v for _, v in checks):
            rc = 1
    result.update(system=a.system, reading='E1 emulator attempt', checks=checks, exit=rc,
                  scope='INF acceptance and staging; no peer or traffic reading')
    write(run / 'result.json', json.dumps(result, indent=2) + '\n')
    return rc


if __name__ == '__main__':
    sys.exit(main())
