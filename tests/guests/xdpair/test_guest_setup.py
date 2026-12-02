"""Host-only checks of the XP provisioning script and its COM1 protocol."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from unittest.mock import Mock, patch

import near_leg as near


class GuestSetupTest(unittest.TestCase):
    def test_medium_uses_current_guest_scripts_and_flat_package(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            package = folder / 'package'
            package.mkdir()
            for name in near.PACKAGE_FILES:
                (package / name).write_text(name)
            (package / 'XDLEG.CMD').write_text('old copy')
            (package / 'RDCUDEV.EXE').write_bytes(b'SetupDefaultQueueCallbackA\0')
            tool = folder / 'fresh.exe'
            tool.write_bytes(b'SetupDefaultQueueCallbackW\0')
            near.stage_medium(package, folder, tool)
            medium = folder / 'medium'
            self.assertEqual({p.name for p in medium.iterdir()},
                             set(near.PACKAGE_FILES + near.GUEST_SCRIPTS + ('RDCUDEV.EXE',)))
            self.assertTrue(all(p.is_file() for p in medium.iterdir()))
            for name in ('rdcunet.inf', 'rdcunet.sys', 'rdcunet6.sys'):
                self.assertEqual((medium / name).read_bytes(), (package / name).read_bytes())
            self.assertEqual((medium / 'RDCUDEV.EXE').read_bytes(), tool.read_bytes())
            for name in near.GUEST_SCRIPTS:
                self.assertEqual((medium / name).read_bytes(), Path(__file__).with_name(name).read_bytes())

    def test_medium_rejects_ansi_only_guest_tool(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            tool = folder / 'RDCUDEV.EXE'
            tool.write_bytes(b'SetupDefaultQueueCallbackA\0')
            with self.assertRaisesRegex(ValueError, 'wide queue callbacks required'):
                near.stage_medium(folder, folder, tool)
            self.assertFalse((folder / 'medium').exists())

    def test_guest_script_and_markers(self):
        text = Path(__file__).with_name('XDLEG.CMD').read_bytes()
        self.assertNotIn(b'\n', text.replace(b'\r\n', b''))
        script = text.decode('ascii').split('\r\n')
        commands = (
            '>COM1 echo XD setup begin',
            r'copy /y "%MEDIUM%XDLEG.CMD" C:\XDLEG.CMD',
            r'copy /y "%MEDIUM%RDCUDEV.EXE" C:\RDCUDEV.EXE',
            r'call :install nhi havedisk rdcucm.inf "PCI\VEN_8086&DEV_15BF"',
            r'if errorlevel 1 call :install nhi update rdcucm.inf "PCI\VEN_8086&DEV_15BF"',
            r'call :install ports update rdcucmf.inf "PCI\VEN_8086&DEV_15C0"',
            r'    call :install miniport havedisk rdcunet.inf "RDCUCM\TBNET"',
            '    if not errorlevel 1 goto miniport_ready',
            ':miniport_ready',
            '    for /f "delims=" %%N in (\'cscript //nologo "%MEDIUM%XDNET.VBS" name\')',
            '    if defined ADAPTER goto address',
            ':address',
            'netsh interface ip set address name="%ADAPTER%" source=static addr=10.99.0.2 mask=255.255.255.0 gateway=none',
            'cscript //nologo "%MEDIUM%XDNET.VBS" verify',
            '>COM1 echo XD setup address 10.99.0.2/24',
            'netsh firewall set icmpsetting type=8 mode=ENABLE interface="%ADAPTER%"',
            '>COM1 echo XD setup icmp 0',
            '>COM1 echo XD setup 0',
        )
        positions = [next(i for i, line in enumerate(script) if line.startswith(command))
                     for command in commands]
        self.assertEqual(positions, sorted(positions))
        failed = 'if not "%RC%"=="0" goto setup_failed'
        for command in ('netsh interface ip', 'cscript //nologo "%MEDIUM%XDNET.VBS" verify',
                        'netsh firewall set icmpsetting'):
            start = next(i for i, line in enumerate(script) if line.startswith(command))
            self.assertEqual(script[start + 3], failed)
        self.assertEqual(script[script.index(':setup_failed') + 1:][:3],
                         ['>COM1 echo XD setup failed %STEP%', '>COM1 echo XD setup 1', 'exit /b 1'])

    @unittest.skipUnless(shutil.which('cmd'), 'Windows CMD required')
    def test_nhi_restart_stops_setup_and_only_failure_falls_back(self):
        script = Path(__file__).with_name('XDLEG.CMD').read_text(encoding='ascii')
        nhi = script[script.index('set "STEP=nhi"'):script.index('set "STEP=ports"')]
        install = script[script.index(':install\n'):]
        # Substitute just the guest tool invocation and redirect COM1 to stdout.
        install = '\n'.join(
            'call :device_tool %2' if line.startswith(r'C:\RDCUDEV.EXE') else line
            for line in install.splitlines() if not line.startswith('type "%OUT%"')
        ).replace('>COM1 ', '')
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'nhi.cmd'
            path.write_text(
                '@echo off\nset "HAVE=%1"\nset "UPDATE=%2"\n' + nhi +
                'exit /b 0\n:setup_failed\nexit /b 1\n' + install +
                '\n:device_tool\nif "%1"=="havedisk" exit /b %HAVE%\nexit /b %UPDATE%\n',
                encoding='ascii', newline='\r\n')
            for have, update, status, ran_update in (
                    (0, 0, 0, False), (1, 0, 0, True), (3, 0, 1, False),
                    (1, 3, 1, True), (1, 1, 1, True)):
                with self.subTest(have=have, update=update):
                    result = subprocess.run(
                        ['cmd', '/d', '/c', r'.\nhi.cmd', str(have), str(update)], cwd=tmp,
                        capture_output=True, text=True, timeout=10)
                    self.assertEqual(result.returncode, status, result.stdout + result.stderr)
                    markers = [f'XD setup nhi havedisk {have}']
                    if ran_update:
                        markers.append(f'XD setup nhi update {update}')
                    self.assertEqual(result.stdout.splitlines(), markers)

    @unittest.skipUnless(shutil.which('cscript'), 'Windows Script Host required')
    def test_adapter_and_static_settings_with_fake_registry(self):
        script = Path(__file__).with_name('XDNET.VBS').read_text(encoding='ascii')
        functions = script[script.index('Function IsThunderboltId'):]
        fixture = r'''
Class FakeRegistry
    Public dhcp, ip, mask, missing
    Function RegRead(name)
        If name = missing Then Err.Raise 2
        Select Case name
            Case "EnableDHCP": RegRead = dhcp
            Case "IPAddress": RegRead = ip
            Case "SubnetMask": RegRead = mask
        End Select
    End Function
End Class

Dim registry
Set registry = New FakeRegistry
WScript.Echo IsThunderboltId(Null)
WScript.Echo IsThunderboltId("PCI\Other")
WScript.Echo IsThunderboltId("rdcucm\tbnet\1")
registry.dhcp = CLng(0)
registry.ip = Array("10.99.0.2")
registry.mask = Array("255.255.255.0")
WScript.Echo HasStaticAddress(registry, "")
registry.missing = "EnableDHCP"
WScript.Echo HasStaticAddress(registry, "")
registry.missing = "IPAddress"
WScript.Echo HasStaticAddress(registry, "")
registry.missing = "SubnetMask"
WScript.Echo HasStaticAddress(registry, "")
registry.missing = ""
registry.dhcp = CLng(1)
registry.ip = "10.99.0.2"
WScript.Echo HasStaticAddress(registry, "")
registry.dhcp = CLng(0)
WScript.Echo HasStaticAddress(registry, "")
registry.ip = Array()
WScript.Echo HasStaticAddress(registry, "")
registry.ip = Array("10.99.0.2")
registry.mask = Array("255.0.0.0")
WScript.Echo HasStaticAddress(registry, "")
'''
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'test.vbs'
            path.write_text('Option Explicit\n' + fixture + functions,
                            encoding='ascii', newline='\r\n')
            result = subprocess.run(['cscript', '//nologo', str(path)],
                                    capture_output=True, text=True, timeout=10)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertEqual(result.stdout.splitlines(),
                         ['0', '0', '-1', '-1'] + ['0'] * 7)

    def test_provision_types_setup_and_uses_guest_status(self):
        for failed in (False, True):
            with (self.subTest(failed=failed), tempfile.TemporaryDirectory() as tmp,
                  patch.object(near.screens, 'Watcher') as watcher,
                  patch.object(near.time, 'monotonic') as monotonic,
                  patch.object(near.time, 'sleep') as sleep):
                folder = Path(tmp)
                serial = folder / 'near-serial.log'
                xp = Mock()
                xp.poll.return_value = None
                watcher.return_value.look.return_value = False
                serial.write_text('XD setup begin\nXD setup 0\n', encoding='ascii')
                monotonic.return_value = 0
                sleep.side_effect = lambda seconds: setattr(
                    monotonic, 'return_value', monotonic.return_value + seconds)
                sent_at = []

                def reply(*args):
                    sent_at.append(monotonic.return_value)
                    if len(sent_at) == 1:
                        return
                    result = 'XD setup failed address\nXD setup 1\n' if failed else 'XD setup 0\n'
                    with serial.open('a', encoding='ascii') as stream:
                        stream.write('XD setup begin\n' + result)

                with patch.object(near, 'run_guest', side_effect=reply) as send:
                    if failed:
                        with self.assertRaisesRegex(RuntimeError, 'failed at address'):
                            near.provision(xp, 47393, folder, 'dvorak', boot_wait=0)
                    else:
                        near.provision(xp, 47393, folder, 'dvorak', boot_wait=0)
                self.assertEqual(sent_at, [0, 20])
                self.assertEqual(send.call_args.args[:2], (47393, 'dvorak'))
                self.assertIn(r'call %d:\XDLEG.CMD setup', send.call_args.args[2])


if __name__ == '__main__':
    unittest.main()
