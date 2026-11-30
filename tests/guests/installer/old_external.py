"""Record 0083: unchanged external images, fresh overlays, one system per job.

--pkg holds the host, controller, USBD, RDCUEXT and the audited vendor images.
Only the shared dispatcher invokes the guest mode. --stage-only and --selftest
never start a guest. Input hashes and each application's actual output are saved.
"""
import argparse
import json
from pathlib import Path
import shutil
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / 'winwdm-usbd'))
import run_wwusbd as W
import run_oldinf as O

ID = r'USB\VID_0403&PID_6001'


def write(path, text):
    Path(path).write_bytes(W.crlf(text))


def libinf():
    return ('[Version]\nSignature="$CHICAGO$"\nClass=LibUsbDevices\n'
            'ClassGUID={EB781AAF-9C70-4523-A5DF-642A87ECA567}\n'
            'Provider=%Provider%\n[ClassInstall]\nAddReg=Class.Reg\n'
            '[Class.Reg]\nHKR,,,,libusb-win32\nHKR,,Icon,,\"-20\"\n'
            '[Manufacturer]\n%Provider%=Devices\n[Devices]\n%DeviceDesc%=Device,' + ID + '\n'
            '[Device]\nAddReg=Driver\n[Driver]\nHKR,,DevLoader,,*WDMKIT\n'
            'HKR,,NTMPDriver,,libusb0.sys\n[Device.Services]\n'
            'AddService=libusb0,2,Service\n[Service]\nServiceType=1\n'
            'StartType=3\nErrorControl=1\nServiceBinary=%10%\\System32\\Drivers\\libusb0.sys\n'
            '[Strings]\nProvider=\"Retro Driver Consortium\"\n'
            'DeviceDesc=\"libusb-win32 (RDC)\"\n')


def ntcmd(driver, raw=False):
    app = 'ftdiraw' if driver == 'ftdi' and raw else driver
    name, inf = ('libusb0', 'rdculib') if driver == 'libusb' else ('ftdibus', 'ftdibus')
    return '\n'.join([
        '@echo off',
        'a:\\HOSTCTL install rdcuxhci a:\\rdcuxhci.sys /inf a:\\rdcuxhcw.inf > a:\\CTLINST.TXT',
        'a:\\HOSTCTL install ' + name + ' a:\\' + name + '.sys /inf a:\\' + inf + '.inf > a:\\EXTINST.TXT',
        'a:\\HOSTCTL start > a:\\START.TXT',
        'a:\\HOSTCTL hold NUL 20 > nul',
        'a:\\HOSTCTL tree > a:\\TREE.TXT',
        'a:\\HOSTCTL log > a:\\LOG.TXT',
        'a:\\RDCUEXT ' + app + ' > a:\\APP.TXT',
        'if errorlevel 1 echo 1 > a:\\APPRC.TXT',
        'if not errorlevel 1 echo 0 > a:\\APPRC.TXT',
        'echo DONE > a:\\DONE.TXT', ''])


def w95cmd(driver):
    mode = 'gateway' if driver == 'libusb' else 'ftdi95'
    return ('@echo off\n'
            'a:\\GATETEST nodes > a:\\TREE.TXT\n'
            'a:\\RDCUEXT ' + mode + ' > a:\\APP.TXT\n'
            'if errorlevel 1 echo 1 > a:\\APPRC.TXT\n'
            'if not errorlevel 1 echo 0 > a:\\APPRC.TXT\n'
            'echo DONE > a:\\DONE.TXT\n')


def media(a, driver, run):
    stage = run / 'media'
    stage.mkdir(parents=True)
    common = ['rdcuxhci.sys', 'rdcuxhcw.inf', 'RDCUEXT.EXE', 'GATETEST.EXE']
    common += ['WDMHOST.SYS', 'HOSTCTL.EXE'] if a.system == 'nt40' else ['WINWDM.386', 'rdcuusbd.sys']
    files = ['LIBUSB0.SYS'] if driver == 'libusb' else ['ftdibus.sys', 'ftdibus.inf', 'FTD2XX.DLL']
    if a.system != 'nt40' and driver == 'ftdi':
        files = ['ftserial.sys', 'ftsenum.sys']
    hashes = {}
    for n in common + files:
        src = Path(a.pkg) / n
        shutil.copyfile(src, stage / n.upper())
        hashes[n] = W.sha256(str(src))
    if a.system != 'nt40' and driver == 'ftdi':
        for src in (Path(a.pkg) / 'ft95').iterdir():
            if src.is_file() and src.suffix.lower() in ('.inf', '.sys', '.vxd', '.dll', '.cat'):
                target = stage / src.name.upper()
                shutil.copyfile(src, target)
                hashes['ft95/' + src.name] = W.sha256(str(src))
                if src.suffix.lower() == '.inf':
                    text = src.read_text(encoding='ascii').replace('*ntkern', '*WDMKIT')
                    text = '\n'.join(line for line in text.splitlines() if line.lower() not in ('ftdiunin.exe', 'ftdiunin.ini')) + '\n'
                    write(target, text)
    if driver == 'libusb':
        write(stage / 'RDCULIB.INF', libinf())
    write(stage / 'RUN.CMD', ntcmd(driver, getattr(a, 'raw_ftdi', False)))
    write(run / 'inputs.json', json.dumps(hashes, indent=2) + '\n')
    return stage


class Nt(W.NtRun):
    def go(self, stage):
        a = self.a
        fl = str(Path(self.run) / 'floppy.img')
        W.floppy.make(fl, [str(p) for p in stage.iterdir()])
        disk = str(Path(self.run) / 'disk.qcow2')
        W.overlay(W.qemu_img_for(a.qemu), a.base, disk)
        args = W.nt_qemu_args(a.system, disk, fl, self.run)
        args = [x.replace("qemu-xhci,addr=0x5", "qemu-xhci,id=xhci,addr=0x5") for x in args]
        args += devices(self.run)[2:]
        self.g = W.Guest(a.qemu, args, self.run, a.port, 'external')
        try:
            return self.steps()
        finally:
            self.g.quit()
            self.collect(fl)


def devices(run):
    return ['-device', 'qemu-xhci,id=xhci,addr=0x5',
            '-chardev', 'file,id=ftdi,path=' + str(Path(run) / 'ftdi-output.bin'),
            '-device', 'usb-serial,bus=xhci.0,port=1,chardev=ftdi',
            '-global', 'isa-debugcon.iobase=0xe9']


def setup_script(driver):
    return O.w95_setup_autoexec().replace('ECHO ##DONE## > COM1',
        'COPY B:\\RDCUXHCI.SYS C:\\WINDOWS\\SYSTEM32\\DRIVERS\\RDCUXHCI.SYS\n'
        'COPY B:\\RDCUUSBD.SYS C:\\WINDOWS\\SYSTEM32\\DRIVERS\\USBD.SYS\n'
        'MD C:\\WINDOWS\\INF\\OTHER\n'
        'COPY B:\\RDCUXHCW.INF C:\\WINDOWS\\INF\\OTHER\\RDCUXHCW.INF\n' +
        ('COPY B:\\LIBUSB0.SYS C:\\WINDOWS\\SYSTEM32\\DRIVERS\\LIBUSB0.SYS\n'
         'COPY B:\\RDCULIB.INF C:\\WINDOWS\\INF\\OTHER\\RDCULIB.INF\n' if driver == 'libusb' else
         'COPY B:\\FTSERIAL.SYS C:\\WINDOWS\\SYSTEM32\\DRIVERS\\FTSERIAL.SYS\n'
         'COPY B:\\FTSENUM.SYS C:\\WINDOWS\\SYSTEM32\\DRIVERS\\FTSENUM.SYS\n'
         'COPY B:\\*.INF C:\\WINDOWS\\INF\\OTHER\\\n'
         'COPY B:\\*.VXD C:\\WINDOWS\\SYSTEM\\\n'
         'COPY B:\\*.DLL C:\\WINDOWS\\SYSTEM\\\n') +
        'ECHO ##DONE## > COM1')


def seed95(reg):
    # The root and serial instance names were read from this model's first run.
    # The values are the hosted form of the original vendor INF's AddReg.
    return reg + (
        '[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\USB\\0002]\n'
        '"DevLoader"="*WDMKIT"\n"NTMPDriver"="rdcuxhci.sys"\n\n'
        '[HKEY_LOCAL_MACHINE\\Enum\\USB\\RDCUXHCI_ROOT_HUB\\BA93C6D8&0]\n'
        '"Class"="USB"\n"Driver"="USB\\\\0002"\n'
        '"HardwareID"="USB\\\\RDCUXHCI_ROOT_HUB"\n"ConfigFlags"=hex:00,00,00,00\n\n'
        '[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\USB\\0003]\n'
        '"DevLoader"="*WDMKIT"\n"NTMPDriver"="ftserial.sys"\n\n'
        '[HKEY_LOCAL_MACHINE\\Enum\\USB\\VID_0403&PID_6001\\1-0000:00:05.0-1]\n'
        '"Class"="USB"\n"Driver"="USB\\\\0003"\n'
        '"HardwareID"="USB\\\\VID_0403&PID_6001"\n'
        '"UpperFilters"=hex(7):66,74,73,65,6e,75,6d,2e,73,79,73,00,00\n'
        '"ConfigFlags"=hex:00,00,00,00\n')


def w95(a, driver, run, stage):
    disk = str(run / 'disk.qcow2')
    W.overlay(W.qemu_img_for(a.qemu), a.base, disk)
    reg = W.w95_setup_reg()
    reg = reg[:reg.index('[HKEY_LOCAL_MACHINE\\Enum\\' + W.TESTDEV)]
    if a.seed95 and driver == 'ftdi':
        reg = seed95(reg)
    write(stage / 'SETUP.REG', reg)
    write(stage / 'CAUTO.BAT', O.w95_disk_autoexec())
    setup = setup_script(driver)
    fl = str(run / 'data.img')
    W.floppy.make(fl, [str(p) for p in stage.iterdir()])
    fs = W.Fat12(Path(a.boot).read_bytes())
    for n in W.BOOT_DROP:
        fs.delete(n)
    fs.add('AUTOEXEC.BAT', W.crlf(setup))
    fs.add('CONFIG.SYS', W.crlf('FILES=30\n'))
    boot = run / 'boot.img'
    boot.write_bytes(fs.img)
    if not W.w95_boot(a, str(run), 'setup', [
        '-drive', 'file=' + disk + ',format=qcow2,if=ide,index=0',
        '-drive', 'file=' + str(boot) + ',format=raw,if=floppy,index=0',
        '-drive', 'file=' + fl + ',format=raw,if=floppy,index=1', '-boot', 'a'],
        180, lambda s, d: b'##DONE##' in s):
        return 2
    # Let the system's hardware wizard accept the preplaced INF, then attempt
    # the application from a command prompt. A missing APP.TXT is not a pass.
    write(stage / 'APP.BAT', w95cmd(driver))
    W.floppy.make(fl, [str(p) for p in stage.iterdir()])
    args = ['-drive', 'file=' + disk + ',format=qcow2,if=ide,index=0',
            '-drive', 'file=' + fl + ',format=raw,if=floppy,index=0', '-boot', 'c'] + devices(run)
    steps = [(90 + i * 15, 'ret') for i in range(8)]
    steps += [(240, 'ctrl-esc'), (245, 'r'), (250, 'type:command.com\n'),
              (260, 'type:a:\\app.bat\n')]
    O.w95_wizard_boot(a, str(run), 'run', args, 360, steps, lambda d: False)
    W.NtRun.collect(type('Collector', (), {'run': str(run)})(), fl)
    return 0 if (run / 'floppy' / 'APP.TXT').exists() else 2


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--system', choices=['nt40', 'w95osr2'], required=True)
    for n in ('pkg', 'run', 'base', 'qemu'):
        p.add_argument('--' + n, required=True)
    p.add_argument('--boot')
    p.add_argument('--port', type=int, default=46100)
    p.add_argument('--timeout', type=int, default=180)
    p.add_argument('--shot', type=int, default=30)
    p.add_argument('--stage-only', action='store_true')
    p.add_argument('--driver', choices=['both', 'libusb', 'ftdi'], default='both')
    p.add_argument('--seed95', action='store_true')
    p.add_argument('--raw-ftdi', action='store_true')
    a = p.parse_args()
    root = Path(a.run)
    root.mkdir(parents=True, exist_ok=False)
    results = {}
    for driver in (('libusb', 'ftdi') if a.driver == 'both' else (a.driver,)):
        run = root / driver
        run.mkdir()
        stage = media(a, driver, run)
        if a.stage_only:
            continue
        a.run = str(run)
        try:
            results[driver] = Nt(a).go(stage) if a.system == 'nt40' else w95(a, driver, run, stage)
        except Exception as e:
            results[driver] = str(e)
        write(root / 'result.json', json.dumps(results, indent=2) + '\n')
    return 0 if a.stage_only or all(v == 0 for v in results.values()) else 2


if __name__ == '__main__':
    raise SystemExit(main())
