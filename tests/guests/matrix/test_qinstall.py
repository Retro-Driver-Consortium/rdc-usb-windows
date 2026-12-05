"""QEMU install medium and guest dispatch checks; no guest is started."""

import argparse
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import run_matrix as M


class Install(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.pkg = self.root / 'pkg'
        self.bins = self.root / 'bin'
        for family in ('nt-x86', 'nt-x64'):
            (self.pkg / family).mkdir(parents=True)
            (self.pkg / family / 'rdcuxhci.inf').write_bytes(b'inf')
        for arch in ('x86', 'amd64'):
            (self.bins / arch).mkdir(parents=True)
            (self.bins / arch / 'RDCUDEV.EXE').write_bytes(arch.encode('ascii'))
        self.medium = self.root / 'medium'
        self.medium.mkdir()

    def rig(self, flavour='qemu', family='nt', arch='x86', cls=M.Matrix, guest='xp'):
        rig = object.__new__(cls)
        rig.a = argparse.Namespace(flavour=flavour, rdcudev=str(self.bins),
                                   package=str(self.pkg), xhci98=None, guest=guest)
        rig.p = dict(family=family, arch=arch)
        return rig

    def test_architecture_and_shared_command(self):
        for arch, folder in (('x86', 'nt-x86'), ('amd64', 'nt-x64')):
            with self.subTest(arch=arch):
                rig = self.rig(arch=arch)
                rig.prepare_install(str(self.medium))
                self.assertEqual((self.medium / 'RDCUDEV.EXE').read_bytes(), arch.encode('ascii'))
                self.assertEqual((self.medium / 'QEMU.TXT').read_bytes(), b'qemu\r\n')
                raw = (self.medium / 'QINSTALL.CMD').read_bytes()
                command = raw.decode('ascii')
                self.assertIn('update "%%~dp0PKG\\%s\\rdcuxhci.inf"' % folder, command)
                self.assertIn('"PCI\\VEN_1B36&DEV_000D"', command)
                self.assertIn('exit /b %ERRORLEVEL%\r\n', command)
                self.assertNotIn('RDCUINST', command)
                self.assertEqual(raw.count(b'\n'), raw.count(b'\r\n'))

    def test_windows_2000_uses_have_disk(self):
        self.rig(guest='2000').prepare_install(str(self.medium))
        command = (self.medium / 'QINSTALL.CMD').read_text(encoding='ascii')
        self.assertIn(r'havedisk "%~dp0PKG\nt-x86\rdcuxhci.inf"', command)

    def test_release_and_external_control(self):
        for flavour, control in (('release', None), ('qemu', 'control')):
            rig = self.rig(flavour=flavour, family='9x')
            rig.a.xhci98 = control
            rig.a.rdcudev = None
            rig.prepare_install(str(self.medium))
            self.assertEqual(list(self.medium.iterdir()), [])

    def test_missing_tool_and_inf(self):
        rig = self.rig()
        rig.a.rdcudev = None
        with self.assertRaisesRegex(ValueError, '--rdcudev'):
            rig.install_tool()
        rig.a.rdcudev = str(self.bins)
        (self.bins / 'x86' / 'RDCUDEV.EXE').unlink()
        with self.assertRaisesRegex(ValueError, 'tool not found'):
            rig.install_tool()
        rig = self.rig(arch='amd64')
        (self.pkg / 'nt-x64' / 'rdcuxhci.inf').unlink()
        with self.assertRaisesRegex(ValueError, 'INF not found'):
            rig.install_tool()

    def test_9x_gap_before_overlay(self):
        rig = self.rig(family='9x')
        rig.dir = str(self.root / 'reading')
        with patch.object(M.q, 'image_format') as image:
            with self.assertRaisesRegex(ValueError, 'Have Disk'):
                rig.prepare()
            image.assert_not_called()
        self.assertFalse(Path(rig.dir).exists())

    def test_prepare_calls_shared_route(self):
        rig = self.rig()
        rig.dir = str(self.root / 'reading')
        rig.shots = os.path.join(rig.dir, 'screens')
        rig.a.base = 'base'
        rig.a.e0cm = str(self.root / 'E0CM.EXE')
        Path(rig.a.e0cm).write_bytes(b'cm')
        rig.qimg = 'unused'
        rig.note = lambda text: None
        rig.stage_uac1 = lambda medium: None
        rig.prepare_legs = lambda medium: None
        with patch.object(M.q, 'image_format', return_value='qcow2'), \
                patch.object(M.q, 'new_overlay'), patch.object(M.q, 'make_fat_image'):
            rig.prepare()
        self.assertTrue((Path(rig.medium) / 'QEMU.TXT').is_file())
        self.assertTrue((Path(rig.medium) / 'QINSTALL.CMD').is_file())

    def test_all_injection_settings(self):
        rig = self.rig()
        names = ('inj01', 'inj05', 'inj06', 'inj08', 'inj26')
        rig.a.legs = ','.join(names)
        rig.a.guest = 'xp'
        rig.a.legs_only = True
        rig.a.ftdi = rig.a.dbgview = rig.a.ctllen = None
        rig.dir = str(self.root)
        rig.note = lambda text: None
        (self.medium / 'E0DATA').mkdir()
        rig.prepare_install(str(self.medium))
        rig.prepare_legs(str(self.medium))
        self.assertEqual([leg['name'] for leg in rig.plan], list(names))
        for name, value in zip(names, ('01010000', '01050000', '01060000', '01080000', '01260000')):
            raw = (self.medium / 'E0DATA' / ('F-' + name + '.REG')).read_bytes()
            self.assertIn(('"RdcUsbQemuInject"=dword:' + value).encode('ascii'), raw)
        self.assertEqual((self.medium / 'E0DATA' / 'LRESET.REG').read_bytes(),
                         M.L.reset_reg().encode('ascii'))

    def test_guest_dispatch(self):
        text = (HERE / 'guest' / 'MLEG.CMD').read_text(encoding='ascii')
        # Follow only install dispatch: these are literal guest batch commands,
        # including branch order, so restoring the old /yes route is detected.
        lines = text.splitlines()
        labels = {line: n for n, line in enumerate(lines) if line.startswith(':')}

        def route(start, markers):
            at = labels[start] + 1
            for _ in range(150):
                line = lines[at]
                at += 1
                if line.startswith('if exist %XC%:') and ' goto ' in line:
                    path, label = line.split(' goto ')
                    if path.split('\\')[-1] in markers:
                        at = labels[':' + label] + 1
                elif '/yes' in line or 'call %XC%:\\QINSTALL.CMD' in line:
                    return line
            self.fail('install command not reached')

        for start in (':ph1a', ':rebind1'):
            self.assertIn('QINSTALL.CMD', route(start, {'QEMU.TXT'}))
            self.assertIn('"%XP%" /yes', route(start, set()))
        self.assertIn('X98\\INSTALL.BAT', route(':ph1a', {'QEMU.TXT', 'X98.TXT'}))
        for label, log, end in ((':ph1q', 'INSTALL.LOG', ':ph1x'),
                                 (':rebindq', 'INSTALL3.LOG', ':rebindy')):
            block = text[text.index(label + '\n'):text.index(end + '\n')]
            self.assertIn('call %XC%:\\QINSTALL.CMD >%XL%\\' + log + ' 2>&1', block)
        self.assertIn(':ph1y\nset "XIE=%ERRORLEVEL%"\n>COM1 echo E0 EXIT install %XIE%', text)
        self.assertLess(text.index('E0 CHECK qemu-install FAIL'), text.index('call :legnext'))
        self.assertIn(':rebindy\n>COM1 echo E0 EXIT reinstall%1 %ERRORLEVEL%', text)
        # 8.1 and 10: after the rescan the return to USBXHCI is checked and the package put back before the devices are read
        self.assertLess(text.index('call :rescanfix\n'), text.index('call :stick stick-rescan'))
        self.assertIn('call :rebind -rescan', text)


if __name__ == '__main__':
    unittest.main()
