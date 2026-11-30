"""Host cases for external-driver media and evidence boundaries."""
import argparse
import json
import os
import subprocess
from pathlib import Path
import tempfile
import uuid
import shutil
from contextlib import contextmanager

@contextmanager
def workdir():
    parent = Path(tempfile.gettempdir()).resolve()
    target = parent / ("external-" + uuid.uuid4().hex)
    target.mkdir()
    try:
        yield str(target)
    finally:
        if target.resolve().parent != parent:
            raise ValueError("temporary folder escaped")
        shutil.rmtree(target)

import unittest
from unittest.mock import patch
import old_external as E
import build_rdcuext as B


class Media(unittest.TestCase):
    def test_selected_id(self):
        text = E.libinf()
        self.assertEqual(text.count(E.ID), 1)
        self.assertNotIn('USB\\CLASS_', text)
        self.assertIn('*WDMKIT', text)
        self.assertIn('AddService=libusb0,2,Service', text)

    def test_actual_application_status_saved(self):
        text = E.ntcmd('libusb')
        self.assertLess(text.index('HOSTCTL start'), text.index('RDCUEXT libusb'))
        self.assertIn('if errorlevel 1 echo 1', text)
        self.assertIn('if not errorlevel 1 echo 0', text)
        self.assertLess(text.index('APPRC.TXT'), text.index('DONE.TXT'))

    def test_isolated_media(self):
        with workdir() as tmp:
            root = Path(tmp)
            pkg = root / 'pkg'
            pkg.mkdir()
            names = ['rdcuxhci.sys', 'rdcuxhcw.inf', 'RDCUEXT.EXE', 'GATETEST.EXE',
                     'WINWDM.386', 'rdcuusbd.sys', 'ftserial.sys', 'ftsenum.sys']
            for name in names:
                (pkg / name).write_bytes(name.encode('ascii'))
            vendor = pkg / 'ft95'
            vendor.mkdir()
            (vendor / 'FTDIBUS.INF').write_bytes(b'; notice\r\nHKR,,DevLoader,,*ntkern\r\nftdiunin.exe\r\n')
            (vendor / 'FTDIUNIN.EXE').write_bytes(b'not needed')
            args = argparse.Namespace(pkg=str(pkg), system='w95osr2')
            out = root / 'run'
            stage = E.media(args, 'ftdi', out)
            self.assertEqual((stage / 'FTSERIAL.SYS').read_bytes(), b'ftserial.sys')
            text = (stage / 'FTDIBUS.INF').read_text()
            self.assertIn('; notice', text)
            self.assertIn('*WDMKIT', text)
            self.assertNotIn('ftdiunin.exe', text)
            self.assertFalse((stage / 'FTDIUNIN.EXE').exists())
            self.assertFalse((stage / 'RDCULIB.INF').exists())
            hashes = json.loads((out / 'inputs.json').read_text())
            self.assertEqual(hashes['ftserial.sys'], E.W.sha256(str(pkg / 'ftserial.sys')))
            self.assertEqual((vendor / 'FTDIBUS.INF').read_bytes(), b'; notice\r\nHKR,,DevLoader,,*ntkern\r\nftdiunin.exe\r\n')

    def test_root_hub_inf_preplaced(self):
        for driver in ('libusb', 'ftdi'):
            text = E.setup_script(driver)
            self.assertIn('COPY B:\\RDCUXHCW.INF C:\\WINDOWS\\INF\\OTHER\\RDCUXHCW.INF', text)
            self.assertLess(text.index('COPY B:\\RDCUXHCW.INF'), text.index('ECHO ##DONE##'))

    def test_single_driver_stage_never_launches(self):
        with workdir() as tmp:
            root = Path(tmp)
            pkg = root / 'pkg'
            pkg.mkdir()
            for name in ('rdcuxhci.sys', 'rdcuxhcw.inf', 'RDCUEXT.EXE',
                         'GATETEST.EXE', 'WINWDM.386', 'rdcuusbd.sys', 'LIBUSB0.SYS'):
                (pkg / name).write_bytes(b'input')
            args = ['old_external.py', '--system', 'w95osr2', '--pkg', str(pkg),
                    '--run', str(root / 'out'), '--base', 'unused', '--qemu', 'unused',
                    '--stage-only', '--driver', 'libusb']
            with patch('sys.argv', args), patch.object(E.W, 'Guest', side_effect=AssertionError('guest started')):
                self.assertEqual(E.main(), 0)
            self.assertTrue((root / 'out' / 'libusb' / 'media').is_dir())
            self.assertFalse((root / 'out' / 'ftdi').exists())

    def test_vendor_hosted_seed(self):
        reg = E.seed95('REGEDIT4\n\n')
        self.assertIn(r'USB\RDCUXHCI_ROOT_HUB\BA93C6D8&0', reg)
        self.assertIn(r'USB\VID_0403&PID_6001\1-0000:00:05.0-1', reg)
        self.assertIn('"NTMPDriver"="ftserial.sys"', reg)
        self.assertIn('"UpperFilters"=hex(7):66,74,73,65,6e,75,6d,2e,73,79,73,00,00', reg)
        self.assertNotIn('*ntkern', reg)

    def test_95_application_status_and_tree(self):
        for driver, mode in [('libusb', 'gateway'), ('ftdi', 'ftdi95')]:
            text = E.w95cmd(driver)
            self.assertIn('RDCUEXT ' + mode, text)
            self.assertIn('if errorlevel 1 echo 1', text)
            self.assertLess(text.index('TREE.TXT'), text.index('RDCUEXT'))
            self.assertLess(text.index('APPRC.TXT'), text.index('DONE.TXT'))

    def test_direct_probe_keeps_vendor_image(self):
        text = E.ntcmd('ftdi', True)
        self.assertIn('HOSTCTL install ftdibus a:\\ftdibus.sys /inf a:\\ftdibus.inf', text)
        self.assertIn('RDCUEXT ftdiraw', text)
        self.assertNotIn('RDCUEXT ftdi >', text)
        self.assertIn('APPRC.TXT', text)

    def test_probe_import_boundaries(self):
        legacy = os.environ.get('RDCU_EXT_LEGACY_PROBE')
        nt = os.environ.get('RDCU_EXT_NT_PROBE')
        if not legacy or not nt:
            self.skipTest('supply legacy and NT probe binaries to check their imports')
        legacy_names = {name for names in E.W.pe_imports(legacy).values() for name in names}
        nt_names = {name for names in E.W.pe_imports(nt).values() for name in names}
        self.assertGreater(B.check_imports(Path(legacy), 'legacy'), 0)
        self.assertGreater(B.check_imports(Path(nt), 'nt'), 0)
        self.assertNotIn('CancelIo', legacy_names)
        self.assertNotIn('GetOverlappedResult', legacy_names)
        self.assertIn('CancelIo', nt_names)
        self.assertIn('GetOverlappedResult', nt_names)
        for binary, args in [(legacy, ['ftdiraw']), (nt, []), (nt, ['invalid'])]:
            self.assertEqual(subprocess.run([binary] + args, capture_output=True).returncode, 2)

    def test_nt_import_cannot_enter_95_contract(self):
        with patch.object(B, 'allowed', return_value={'KERNEL32.DLL!CancelIo'}):
            with self.assertRaisesRegex(ValueError, '95 RTM'):
                B.check_target_exports('legacy')

    def test_serial_device_and_sink(self):
        args = E.devices('run')
        self.assertIn('usb-serial,bus=xhci.0,port=1,chardev=ftdi', args)
        self.assertTrue(any('ftdi-output.bin' in x for x in args))


if __name__ == '__main__':
    unittest.main()
