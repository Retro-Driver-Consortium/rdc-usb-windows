"""Task 25.4: unchanged test image on rdc-winwdm, using fresh overlays only.

See README.md for inputs, steps and the limits of the reading. No compiler is run.
"""
import argparse
import json
import os
from pathlib import Path
import shutil
import sys
import time

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / 'winwdm-usbd'))
import run_wwusbd as W
import run_oldinf as O
import ntvm
import checkold

HWID = r'PCI\VEN_1B36&DEV_0005'
INSTANCE = HWID + r'\BUS_00&DEV_07&FUNC_00'
SYSTEMS = ('nt31', 'nt35', 'nt351', 'nt40', 'w95rtm', 'w95osr2', 'w95supp')


def write(path, text):
    Path(path).write_bytes(text.replace('\r\n', '\n').replace('\n', '\r\n').encode('ascii'))


def registry():
    # Same host registration and PCI devnode layout as run_wwusbd, with
    # the test INF's class and wording. Never select the system's NTKERN.
    return ('REGEDIT4\n\n'
            '[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\VxD\\WDMKIT]\n'
            '"StaticVxD"="C:\\\\WINDOWS\\\\WINWDM\\\\WINWDM.386"\n\n'
            '[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\RdcuTest]\n'
            '@="RDC test devices"\n"Icon"="-5"\n\n'
            '[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\RdcuTest\\0000]\n'
            '"DevLoader"="*WDMKIT"\n"NTMPDriver"="rdcuwtst.sys"\n'
            '"DriverDesc"="RDC WDM shim test device (RDC)"\n\n'
            '[HKEY_LOCAL_MACHINE\\Enum\\' + INSTANCE + ']\n'
            '"Class"="RdcuTest"\n"Driver"="RdcuTest\\\\0000"\n'
            '"DeviceDesc"="RDC WDM shim test device (RDC)"\n'
            '"HardwareID"="' + HWID.replace('\\', '\\\\') + '"\n'
            '"ConfigFlags"=hex:00,00,00,00\n')


class Reading(W.NtRun):
    def __init__(self, a):
        self.a, self.run = a, str(Path(a.run).resolve())
        self.nt = a.system.startswith('nt')
        self.scale = W.NT_SCALE[a.system] if self.nt else 3
        self.shell = W.NT_SHELL[a.system] if self.nt else 'explorer'
        self.n, self.steps_saved = 0, []
        self.disk = str(Path(self.run) / 'disk.qcow2')
        self.fl = str(Path(self.run) / 'floppy.img')
        self.debug = None
        self.gateway = not self.nt and (Path(a.pkg) / 'GATETEST.EXE').is_file()

    def save(self, name, kind, debug='', output='', completed=True, **extra):
        s = dict(name=name, kind=kind, debug=debug, output=output, completed=completed, **extra)
        self.steps_saved.append(s)
        write(Path(self.run) / 'steps.json', json.dumps(self.steps_saved, indent=2) + '\n')
        return s

    def text(self):
        return self.debug.read_bytes().decode('ascii', 'replace') if self.debug.exists() else ''

    def media(self):
        stage = Path(self.run) / 'medium'
        stage.mkdir()
        names = ['RDCUWTST.SYS', 'RDCUWCTL.EXE']
        names += ['WDMHOST.SYS', 'HOSTCTL.EXE'] if self.nt else ['WINWDM.386']
        if self.gateway:
            names.append('GATETEST.EXE')
        hashes = {}
        for name in names:
            src = Path(self.a.pkg) / name
            shutil.copyfile(src, stage / name)
            hashes[name] = W.sha256(str(src))
        imports = W.pe_imports(str(stage / 'RDCUWTST.SYS'))
        allowed = set()
        for line in (HERE.parents[2] / 'scripts/imports/rdcuwtst.sys-x86.allow').read_text().splitlines():
            if line and not line.startswith('#'):
                allowed.add(line.split()[0].lower())
        actual = {('%s!%s' % (m, n)).lower() for m, ns in imports.items() for n in ns}
        if not actual or not actual <= allowed or set(imports) - {'NTOSKRNL.EXE', 'HAL.DLL'}:
            raise ValueError('test image imports outside WDM 1.0 allow file')
        write(Path(self.run) / 'inputs.json', json.dumps(dict(
            system=self.a.system, base_sha256=W.sha256(self.a.base), package=hashes,
            imports=imports), indent=2) + '\n')
        # All command batches exist before QEMU opens the floppy.
        commands = {
            'INSTALL': r'A:\HOSTCTL install rdcuwtst A:\RDCUWTST.SYS "' + HWID + '"',
            'BOOT': r'A:\HOSTCTL boot', 'START': r'A:\HOSTCTL start',
            'LOG': r'A:\RDCUWCTL log', 'REFUSE': r'A:\RDCUWCTL refuse 1',
            'CLEAR': r'A:\RDCUWCTL refuse 0', 'EJECT': r'A:\HOSTCTL eject 0',
            'AGAIN': r'A:\HOSTCTL restart 0',
            'CMQ': r'A:\RDCUWCTL cmq "' + INSTANCE + '"',
            'CMR': r'A:\RDCUWCTL cmr "' + INSTANCE + '"',
            'ENUM': r'A:\RDCUWCTL cmenum', 'TREE': r'A:\HOSTCTL tree'}
        if not self.nt:
            # Record 0029 of rdc-winwdm: the gateway is part of WINWDM.386,
            # not a redirector for CreateFile on the driver's own link.
            commands = {}
            if self.gateway:
                commands = {
                    'LOG': r'A:\GATETEST control RdcuWtst0 00222400 - 16384',
                    'REFUSE': r'A:\GATETEST control RdcuWtst0 00222404 01000000 0',
                    'CLEAR': r'A:\GATETEST control RdcuWtst0 00222404 00000000 0',
                    'CMQ': r'A:\GATETEST remove "' + INSTANCE + '"'}
        # Unique marker/output per invocation prevents an old DONE from
        # satisfying a later step; command exit saved before the echo.
        self.calls = {}
        for i, (key, cmd) in enumerate(commands.items()):
            self.calls[key] = i
            body = '@echo off\n' + cmd + ' > A:\\O%d.TXT\n' % i
            if self.nt:
                # NT 3.1 to 3.51's cmd has no %errorlevel% variable; the
                # IF ERRORLEVEL form works on every NT (0, or 1 for any
                # nonzero exit).
                body += 'if errorlevel 1 echo 1 > A:\\E%d.TXT\n' % i
                body += 'if not errorlevel 1 echo 0 > A:\\E%d.TXT\n' % i
            body += 'echo DONE > A:\\D%d.TXT\n' % i
            write(stage / (key + '.BAT'), body)
        W.floppy.make(self.fl, [str(p) for p in stage.iterdir()], label='RDCUWTST')

    def start(self, tag):
        self.debug = Path(self.run) / ('debugcon-' + tag + '.log')
        if self.nt:
            args = ntvm.qemu_command(self.a.system, self.disk, 0, floppy=self.fl,
                extra=['-device', 'pci-testdev,addr=0x7'],
                log=str(Path(self.run) / ('serial-' + tag + '.log')))[1:]
            i = args.index('-qmp')
            del args[i:i + 2]
        else:
            args = W.W95_ARGS + ['-action', 'reboot=shutdown', '-device', 'pci-testdev,addr=0x7',
                '-drive', 'file=%s,format=qcow2,if=ide,index=0' % self.disk,
                '-drive', 'file=%s,format=raw,if=floppy,index=0' % self.fl,
                '-boot', 'c', '-serial', 'file:' + str(Path(self.run) / ('serial-' + tag + '.log'))]
        args += ['-debugcon', 'file:' + str(self.debug), '-global', 'isa-debugcon.iobase=0xe9']
        self.g = W.Guest(self.a.qemu, args, self.run, self.a.port, tag)
        self.settle(tag + '-boot', 60, 420)
        if self.dead(tag + '-boot'):
            raise RuntimeError('guest stopped at boot')
        if self.nt:
            self.g.q.key('ctrl-alt-delete', 3)
            self.g.q.key('alt-u', 1)
            self.g.q.type('Administrator')
            self.g.q.key('ret')
            self.settle(tag + '-logon', 30, 300)
        if self.shell == 'explorer':
            if self.nt:
                self.g.q.key('ret', 3)
            self.g.q.key('ctrl-esc', 2)
            self.g.q.key('r', 3)
        else:
            self.g.q.key('alt-f', 1)
            self.g.q.key('r', 3)
        self.g.q.type('cmd\n' if self.nt else 'command.com\n')
        self.settle(tag + '-prompt', 10, 60)

    def command(self, key, name, kind=None):
        i = self.calls[key]
        # Keep marker names unique even when the same command is repeated.
        # The image is only changed while QEMU is closed (at each boot).
        before = len(self.text())
        self.g.q.type('a:\\%s.bat\n' % key)
        end = time.monotonic() + self.a.timeout * self.scale
        done, output, rc = False, '', None
        while time.monotonic() < end:
            try:
                W.floppy.get(self.fl, 'D%d.TXT' % i)
                done = True
                break
            except (KeyError, OSError, ValueError):
                if self.dead(name):
                    break
                time.sleep(3)
        time.sleep(5)
        try:
            output = W.floppy.get(self.fl, 'O%d.TXT' % i).decode('ascii', 'replace')
            if self.nt:
                rc = int(W.floppy.get(self.fl, 'E%d.TXT' % i).strip())
        except (KeyError, OSError, ValueError):
            pass
        self.shot(name)
        delta = self.text()[before:]
        if kind:
            self.save(name, kind, delta, output, done, command_exit=rc,
                      transport='gateway' if self.gateway else 'direct')
        write(Path(self.run) / (name + '.txt'), output)
        if not done:
            raise RuntimeError('no command end: ' + name)
        return delta

    def poweroff(self, tag, restart=False):
        before = len(self.text())
        if self.nt:
            self.g.q.key('ctrl-alt-delete', 3)
            self.g.q.key('alt-s', 3)
            if restart:
                self.g.q.key('alt-r', 2)
            self.g.q.key('ret', 2)
        else:
            self.g.q.type('exit\n')
            time.sleep(5)
            self.g.q.key('ctrl-esc', 2)
            self.g.q.key('r', 3)
            self.g.q.type('rundll32.exe shell32.dll,SHExitWindowsEx %d\n' % (2 if restart else 1))
        end = time.monotonic() + 300 * self.scale
        while time.monotonic() < end:
            if self.g.status() == 'shutdown':
                break
            if not restart and 'system S5' in self.text()[before:]:
                time.sleep(30)
                break
            time.sleep(3)
        self.shot(tag + '-power-end')
        self.save(tag + ('-restart' if restart else '-shutdown'),
                  'restart' if restart else 'shutdown', self.text()[before:],
                  guest_shutdown=self.g.status() == 'shutdown')

    def clear_markers(self):
        fs = W.Fat12(Path(self.fl).read_bytes())
        for name in list(fs.names()):
            if name.startswith(('D', 'O', 'E')) and name.endswith('.TXT'):
                fs.delete(name)
        Path(self.fl).write_bytes(fs.img)

    def prepare95(self):
        stage = Path(self.run) / 'setup'
        stage.mkdir()
        for n in ('WINWDM.386', 'RDCUWTST.SYS', 'RDCUWCTL.EXE'):
            shutil.copyfile(Path(self.a.pkg) / n, stage / n)
        write(stage / 'SETUP.REG', registry())
        write(stage / 'CAUTO.BAT', O.w95_disk_autoexec())
        data = str(Path(self.run) / 'setup-data.img')
        W.floppy.make(data, [str(p) for p in stage.iterdir()])
        fs = W.Fat12(Path(self.a.boot).read_bytes())
        for n in W.BOOT_DROP:
            fs.delete(n)
        setup = O.w95_setup_autoexec().replace('ECHO ##DONE## > COM1',
            'COPY B:\\RDCUWTST.SYS C:\\WINDOWS\\SYSTEM32\\DRIVERS\\RDCUWTST.SYS\n'
            'ECHO ##DONE## > COM1')
        fs.add('AUTOEXEC.BAT', W.crlf(setup))
        fs.add('CONFIG.SYS', W.crlf('FILES=30\n'))
        boot = str(Path(self.run) / 'setup-boot.img')
        Path(boot).write_bytes(fs.img)
        ok = W.w95_boot(self.a, self.run, 'setup', [
            '-drive', 'file=%s,format=qcow2,if=ide,index=0' % self.disk,
            '-drive', 'file=%s,format=raw,if=floppy,index=0' % boot,
            '-drive', 'file=%s,format=raw,if=floppy,index=1' % data,
            '-boot', 'a'], 600, lambda s, d: b'##DONE##' in s)
        self.save('install', 'install', completed=ok, command_exit=0 if ok else 1)
        if not ok:
            raise RuntimeError('95 setup did not finish')

    def go(self):
        Path(self.run).mkdir()
        self.media()
        W.overlay(W.qemu_img_for(self.a.qemu), self.a.base, self.disk)
        if not self.nt:
            self.prepare95()
        try:
            for boot in range(1, 5):
                tag = 'b%d' % boot
                self.clear_markers()
                try:
                    self.start(tag)
                    if boot == 1 and self.nt:
                        self.command('INSTALL', 'install', 'install')
                        self.command('BOOT', 'system-start-setting', 'install')
                        self.command('START', 'first-start', 'start')
                    else:
                        self.save(tag + '-system-start', 'start', self.text())
                    if self.nt or self.gateway:
                        self.command('LOG', tag + '-log', 'log')
                    else:
                        self.save(tag + '-log', 'unsupported', reason=
                            'no staged GATETEST.EXE gateway client; Windows 95 '
                            'does not route the driver link; user-mode log NOT READ')
                        self.save(tag + '-debug-log', 'debuglog', self.text())
                    if boot == 2 and (self.nt or self.gateway):
                        if self.nt:
                            self.command('TREE', 'tree')
                        self.command('REFUSE', 'set-refusal', 'control')
                        self.command('EJECT' if self.nt else 'CMQ', 'refused-removal', 'refused')
                        self.command('CLEAR', 'clear-refusal', 'control')
                        if self.nt:
                            self.save('no-query-removal', 'unsupported', reason=
                                'WDMHOST has no no-query command for a PCI root')
                        else:
                            self.save('no-query-removal', 'unsupported', reason=
                                'Windows 95 has no CFGMGR32; GATETEST offers safe '
                                'removal only; RDCUDI remove uses SETUPX DIF_REMOVE '
                                'and has no no-query control')
                    if not self.nt and not self.gateway:
                        if boot == 1:
                            for name in ('orderly-removal', 'last-device-unload'):
                                self.save(name, 'unsupported', reason=
                                    'no staged gateway client; Windows 95 has no '
                                    'CFGMGR32; no removal attempted')
                        if boot == 2:
                            for name in ('refused-removal', 'no-query-removal'):
                                self.save(name, 'unsupported', reason=
                                    'no staged gateway client; Windows 95 has no '
                                    'CFGMGR32; RDCUDI has no refusal or no-query control')
                    if boot == 1 and (self.nt or self.gateway):
                        delta = self.command('EJECT' if self.nt else 'CMQ', 'orderly-removal', 'orderly')
                        self.save('last-device-unload', 'unload', delta)
                        if self.nt:
                            self.command('AGAIN', 'start-after-removal', 'readd')
                        else:
                            self.save('start-after-removal', 'unsupported', reason=
                                'GATETEST has no reenumeration command; next system '
                                'start is read separately')
                    self.poweroff(tag, restart=boot == 3)
                except Exception as e:
                    # A timed-out desktop/command invalidates this boot, not
                    # the independent starts still owed on the same overlay.
                    self.save(tag + '-harness', 'harness', completed=False, output=str(e))
                    print(tag + ': ' + str(e), flush=True)
                finally:
                    if hasattr(self, 'g'):
                        try:
                            self.g.quit()
                        except Exception as e:
                            self.save(tag + '-cleanup', 'harness', completed=False, output=str(e))
                        del self.g
                    try:
                        self.collect(self.fl)
                    except Exception as e:
                        self.save(tag + '-collect', 'harness', completed=False, output=str(e))
        except Exception as e:
            self.save('harness', 'harness', completed=False, output=str(e))
            print(str(e), flush=True)
        rc = checkold.evaluate(self.run)
        write(Path(self.run) / 'result.json', json.dumps({'exit': rc, 'system': self.a.system}) + '\n')
        return rc


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--system', choices=SYSTEMS, required=True)
    for n in ('base', 'pkg', 'run', 'qemu'):
        p.add_argument('--' + n, required=True)
    p.add_argument('--boot', help='95 only: existing DOS boot floppy')
    p.add_argument('--port', type=int, default=int(os.environ.get('GUESTQ_PORTBASE', '46100')))
    p.add_argument('--timeout', type=int, default=180)
    a = p.parse_args()
    if not a.system.startswith('nt') and not a.boot:
        p.error('--boot is required on Windows 95')
    return Reading(a).go()


if __name__ == '__main__':
    raise SystemExit(main())
