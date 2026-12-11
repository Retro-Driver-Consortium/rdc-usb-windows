"""One row dispatcher. Stage-only never constructs a Guest or launches QEMU."""
import argparse
import json
from pathlib import Path
import shutil
import sys

GUESTS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(GUESTS / 'winwdm-usbd'))
import run_msi as H


def family_settings(s):
    text = ('REGEDIT4\n\n[HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\RdcUsb]\n'
            '"RdcUsbInterruptMode"=dword:00000004\n'
            '"RdcUsbMsiStrategy"=dword:00000001\n'
            '"RdcUsbLogDebugView"=dword:00000001\n')
    if 'optin' in s:
        text += ('\n[HKEY_LOCAL_MACHINE\\Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\WdmKit]\n'
                 '"WdmApproximate"=dword:%08x\n' % s['optin'])
    return text


def family_stage(a, s):
    root = Path(a.run)
    root.mkdir(parents=True, exist_ok=False)
    medium = root / 'settings-files'
    medium.mkdir()
    H.write(medium / 'MSI.REG', family_settings(s))
    H.write(medium / 'README.TXT', 'Supplemental settings media only. The family rig creates installer media before a reading.\n')
    H.R.floppy.make(str(root / 'settings.img'), [str(p) for p in medium.iterdir()], label='MSISET')
    H.write(root / 'stage.json', json.dumps(dict(s, base=a.base, qemu=a.qemu,
        package=str(Path(a.pkg) / 'family'), settings_file='settings-files/MSI.REG'), indent=2) + '\n')


def stage_family_supplement(medium, supplement):
    files = {p.name.upper() for p in supplement.iterdir() if p.is_file()}
    core = {'WKW120.VXD', 'WKW120.SYS', 'WKW1209.SYS'}
    if not core <= files or not any(n.startswith('WKD') and n.endswith('.SYS') for n in files):
        raise ValueError('missing WDM supplement or detector images')
    shutil.copytree(supplement, medium / 'WDM120')
    H.write(medium / 'MSI120.REG',
        'REGEDIT4\n\n[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\VxD\\WKW120]\n'
        '"StaticVxD"="C:\\\\WINDOWS\\\\SYSTEM\\\\WKW120\\\\WKW120.VXD"\n')
    # COMMAND.COM's wildcard copy can return without placing any files.
    # Verify every file before applying either registry file.
    H.write(medium / 'MSI120.VBS', r"""Option Explicit
Dim fso, dest, files, item, target, wanted, marker
Set fso = CreateObject("Scripting.FileSystemObject")
dest = "C:\WINDOWS\SYSTEM\WKW120"
If Not fso.FolderExists(dest) Then fso.CreateFolder dest
Set files = fso.GetFolder(WScript.Arguments(0)).Files
If files.Count <> CInt(WScript.Arguments(1)) Then WScript.Quit 1
For Each item In files
    target = fso.BuildPath(dest, item.Name)
    wanted = item.Size
    If fso.FileExists(target) Then
        If fso.GetFile(target).Size <> wanted Then item.Copy target, True
    Else
        item.Copy target, True
    End If
    If fso.GetFile(target).Size <> wanted Then WScript.Quit 1
Next
Set marker = fso.CreateTextFile("C:\E0\MSIVFY.OK", True)
marker.Close
""")
    H.write(medium / 'MSI120.BAT',
        '@echo off\nif not exist C:\\E0\\NUL md C:\\E0\n'
        'if exist C:\\E0\\MSIVFY.OK del C:\\E0\\MSIVFY.OK\n'
        'if exist C:\\E0\\MSIVFY.OK goto failed\n'
        f'start /w cscript //nologo %XC%:\\MSI120.VBS %XC%:\\WDM120 {len(files)}\n'
        'if not exist C:\\E0\\MSIVFY.OK goto failed\n'
        'start /w regedit /s %XC%:\\MSI120.REG\n'
        'start /w regedit /s %XC%:\\MSI.REG\n'
        'echo E0 CHECK msi120-staged PASS>COM1\ngoto done\n'
        ':failed\necho E0 CHECK msi120-staged FAIL>COM1\n:done\n')


def family_run(a, s):
    sys.path.insert(0, str(GUESTS / 'matrix'))
    sys.path.insert(0, str(GUESTS / 'matrix9x'))
    import run_matrix as M
    nine = s['system'] in ('98se', 'me')
    if nine:
        import run_matrix9x as N
        M.L.select = N.select9
        baseclass = N.Matrix9
    else:
        baseclass = M.Matrix
    # Apply the requested mode before the install's first controller start.
    # The ordinary im4 leg applies it again on its measured restart.
    class Reading(baseclass):
        def prepare(self):
            super().prepare()
            medium = Path(self.medium)
            H.write(medium / 'MSI.REG', family_settings(s))
            for name in ('E0LEG.BAT', 'E0LEG.CMD'):
                p = medium / name
                text = p.read_text(encoding='ascii')
                anchor = 'set XC=%1' if name.endswith('.BAT') else 'set "XC=%~1"'
                if anchor not in text:
                    raise ValueError('family script lacks drive anchor: ' + name)
                stage = 'call %XC%:\\MSI120.BAT' if nine else 'regedit /s %XC%:\\MSI.REG'
                H.write(p, text.replace(anchor, anchor + '\n' + stage, 1))
            if nine:
                stage_family_supplement(medium, Path(a.pkg) / 'wdm120')
            # Every start uses this row's processor count; a prepared HAL
            # base is selected by the wrapper rather than silently swapping it.
            self.p = dict(self.p, hw=list(self.p['hw']))
            hw = self.p['hw']
            if s['system'] in ('2000', 'xp'):
                hw[hw.index('-cpu') + 1] = 'pentium3'
                hw[hw.index('-machine') + 1] = s.get('machine', 'pc')
            if '-smp' in hw:
                hw[hw.index('-smp') + 1] = '%d,sockets=%d,cores=1,threads=1' % (s['cpus'], s['cpus'])
            else:
                hw += ['-smp', str(s['cpus'])]
        def qemu_args(self, tag):
            args = super().qemu_args(tag)
            if s.get('machine', '').startswith('q35'):
                args += ['-device', 'piix3-ide,id=pide,bus=pcie.0,addr=0x1e',
                         '-global', 'ICH9-LPC.acpi-pci-hotplug-with-bridge-support=off',
                         '-global', 'q35-pcihost.pci-hole64-size=0']
                for i, value in enumerate(args[:-1]):
                    if value == '-device' and args[i + 1].startswith(('ide-hd,', 'ide-cd,')):
                        args[i + 1] = args[i + 1].replace('bus=ide.', 'bus=pide.')
                        if 'drive=hd0,' in args[i + 1]:
                            args[i + 1] += ',bootindex=0,lcyls=1024,lheads=255,lsecs=63'
            return args
    pkg = Path(a.pkg) / 'family'
    M.check_package(str(pkg))
    common = Path(a.pkg) / 'common' / 'rdcuxhci.sys'
    for flavor in ('nt-x86', '98-me'):
        if H.W.sha256(str(pkg / flavor / 'rdcuxhci.sys')) != H.W.sha256(str(common)):
            raise ValueError('family package does not contain the single common image')
    M.L.LEGS['im4']['values'].update(RdcUsbInterruptMode=4, RdcUsbMsiStrategy=1, RdcUsbLogDebugView=1)
    from types import SimpleNamespace
    arg = SimpleNamespace(guest=s['system'], base=a.base, package=str(pkg),
        e0cm=str(Path(a.pkg) / 'common' / 'E0CM.EXE'), work=str(Path(a.run) / 'family'),
        port=a.port, qemu=a.qemu, layout=None, cdrom=None, xhci98=None,
        legs='im4', legs_only=False, flavour='qemu', rdcudev=None,
        ftdi=None, dbgview=None, ctllen=None)
    M.Matrix = Reading
    code = M.one(arg)
    # The family parser establishes device service and lifecycle, but cannot
    # establish interval counts or the missing resolver/registry observations.
    H.write(Path(a.run) / 'result.json', json.dumps(dict(exit=code or 2,
        family_exit=code, verdict='FAIL' if code else 'NOT READ',
        missing=s.get('unobservable', []), required=s['required_checks']), indent=2) + '\n')
    return code or 2


def sample_run(a, s):
    import configparser
    import subprocess
    # This is the upstream rig, preserved as an exact e7c28c5b scratch copy.
    upstream = Path(a.matrix).parent / 'msi4nt' / 'test' / 'qemu'
    pkg = Path(a.pkg) / 'msi4nt-out'
    run = Path(a.run)
    run.mkdir(parents=True, exist_ok=False)
    cfg = configparser.ConfigParser(interpolation=None)
    cfg['local'] = dict(qemu=a.qemu, images=str(Path(a.base).parent),
                        work=str(run / 'work'), out=str(pkg), port=str(a.port))
    cfg['bases'] = {s['system']: a.base}
    with (run / 'local.ini').open('w') as f:
        cfg.write(f)
    if s['samplekind'] == 'nt4':
        script = 'm4nprobe.py'
        command = ['run', s['variant'], s['cell']]
        sub = 'nt4'
    elif s['samplekind'] == 'nt3':
        script = 'm4nnt3.py'
        command = ['run', s['system'], s['cell']]
        sub = 'nt31' if s['system'] == 'nt31' else 'nt35'
    else:
        script = 'm4nqemu.py'
        command = ['run', s['variant'], str(s['cpus'])]
        sub = 'amd64' if s['system'] == 'xp64' else 'x86'
    src = pkg / 'samples' / sub
    files = run / 'sample-files'
    files.mkdir()
    sample = s.get('cell', 'msgsmpl') + '.sys'
    shutil.copyfile(src / sample, files / sample)
    ping = pkg / 'samples' / ('nt31' if s['system'] == 'nt31' else sub if sub in ('x86', 'amd64') else 'x86') / 'msgping.exe'
    shutil.copyfile(ping, files / 'MSGPING.EXE')
    H.R.floppy.make(str(run / 'sample.img'), [str(p) for p in files.iterdir()], label='MSISAMP')
    H.write(run / 'stage.json', json.dumps(dict(s, base=a.base,
        command=[sys.executable, str(upstream / script)] + command,
        package={p.name: H.W.sha256(str(p)) for p in files.iterdir()}), indent=2) + '\n')
    if a.stage_only:
        print('STAGED sample package ' + a.leg)
        return 0
    # NT4/NT5 prepared images are read-only; the upstream harness makes an
    # overlay. NT3 uses the ordinary installed raw base from cfg[bases].
    if s['samplekind'] != 'nt3' and Path(a.base).name != s['variant'] + '.qcow2':
        raise ValueError('upstream prepared-image basename must be ' + s['variant'] + '.qcow2')
    import os
    env = dict(os.environ, M4N_LOCAL=str(run / 'local.ini'))
    code = subprocess.call([sys.executable, '-u', str(upstream / script)] + command + ['--port', str(a.port)], env=env)
    missing = s.get('unobservable', [])
    H.write(run / 'result.json', json.dumps(dict(sample_exit=code,
        exit=code or (2 if missing else 0), missing=missing), indent=2) + '\n')
    return code or (2 if missing else 0)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('leg', 'matrix', 'pkg', 'base', 'system', 'run', 'qemu'):
        p.add_argument('--' + name, required=True)
    p.add_argument('--port', type=int, default=46100)
    p.add_argument('--timeout', type=int, default=600)
    p.add_argument('--stage-only', action='store_true')
    a = p.parse_args()
    s = json.loads(Path(a.matrix).read_text())[a.leg]
    if s.get('blocked'):
        print('BLOCKED: ' + s['blocked'])
        return 4
    if s['engine'] == 'hosted':
        # The shared implementation also evaluates logs, so use its CLI.
        sys.argv = [str(GUESTS / 'winwdm-usbd' / 'run_msi.py')] + sys.argv[1:]
        return H.main()
    if s['engine'] == 'sample':
        return sample_run(a, s)
    if s['engine'] == 'family':
        family_stage(a, s)
        if a.stage_only:
            print('STAGED supplemental family settings ' + a.leg)
            return 0
        return family_run(a, s)
    raise ValueError('no executable engine for ' + a.leg)


if __name__ == '__main__':
    sys.exit(main())
