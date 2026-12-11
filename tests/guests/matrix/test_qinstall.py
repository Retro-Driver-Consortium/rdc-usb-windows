"""QEMU install medium and guest dispatch checks; no guest is started."""

import argparse
import ctypes
import hashlib
import json
import os
from pathlib import Path
import ssl
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch

sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parent
TEST_CERT = HERE.parents[2] / 'releases' / '0.1.6.0' / 'nt-x64' / 'rdcutest.cer'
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
        rig = self.rig(guest='xp64', arch='amd64')
        (self.pkg / 'rdcutest.cer').write_bytes(TEST_CERT.read_bytes())
        rig.dir = str(self.root / 'reading')
        rig.shots = os.path.join(rig.dir, 'screens')
        rig.a.base = 'base'
        rig.a.e0cm = str(self.root / 'E0CM.EXE')
        Path(rig.a.e0cm).write_bytes(b'cm')
        rig.qimg = 'unused'
        rig.t0 = M.time.time()
        rig.events = []
        rig.stage_uac1 = lambda medium: None
        rig.prepare_legs = lambda medium: None
        with patch.object(M.q, 'image_format', return_value='qcow2'), \
                patch.object(M.q, 'new_overlay'), patch.object(M.q, 'make_fat_image'), \
                patch.object(rig, 'guest_helper', return_value='win32-helper.exe'):
            rig.prepare()
        self.assertTrue((Path(rig.medium) / 'QEMU.TXT').is_file())
        self.assertTrue((Path(rig.medium) / 'QINSTALL.CMD').is_file())
        self.assertTrue((Path(rig.medium) / 'E0RUN.VBS').is_file())
        self.assertTrue((Path(rig.medium) / 'MCERT.VBS').is_file())
        self.assertFalse((Path(rig.medium) / 'E0HELP.EXE').exists())
        self.assertTrue((Path(rig.medium) / 'E0DATA' / 'CERT.REG').is_file())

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

    def test_9x_batch_files_use_crlf(self):
        for script in (HERE.parent / 'guest' / 'E0LEG.BAT', HERE / 'guest' / 'MLEG.BAT'):
            with self.subTest(script=script.name):
                raw = script.read_bytes()
                self.assertTrue(raw.endswith(b'\r\n'))
                remainder = raw.replace(b'\r\n', b'')
                self.assertNotIn(b'\r', remainder)
                self.assertNotIn(b'\n', remainder)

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


class ResumeRecord(unittest.TestCase):
    def test_older_and_current_records_can_omit_prompt_fields(self):
        reading = {'usbd_copy_events': ['seen'], 'usbd_prompt': 'seen',
                   'usbd_existed_before_prompt': 'no',
                   'copy_skips': ['COPY-SKIP: hidclass.sys (copy.png)']}
        for previous, current in ((reading, {}), ({}, reading), (reading, reading)):
            with self.subTest(previous=previous, current=current), tempfile.TemporaryDirectory() as work:
                self.check_resume(work, previous, current)

    def check_resume(self, work, previous, current):
        rig = object.__new__(M.Matrix)
        rig.dir = rig.medium = work
        rig.a = argparse.Namespace(guest='98se', base='base', cdrom=None)
        rig.pkg, rig.plan, rig.ct_segments = [], [], {}
        rig.fixture_failure = None
        rig.t0 = M.time.time()
        rig.qimg = rig.stick = None
        rig.boots_this_run = Mock(return_value=['again1'])
        rig.leg_boots = Mock(return_value={})
        rig.qemu_args = Mock(return_value=[])
        rig.ended = Mock(return_value=False)
        result = Path(work) / 'result.json'
        result.write_text(json.dumps(previous))
        expected_events = previous.get('usbd_copy_events', []) + current.get('usbd_copy_events', [])
        expected_skips = previous.get('copy_skips', []) + current.get('copy_skips', [])
        with patch.object(M.run_e0.Reading, 'finish', side_effect=lambda: result.write_text(
                json.dumps(current))), patch.object(M.q, 'sha256_file', return_value=''), \
                patch.object(M.q, 'fat_read_file', return_value=None):
            for _ in range(2):
                rig.finish()
                merged = json.loads(result.read_text())
                self.assertEqual(merged['usbd_copy_events'], expected_events)
                self.assertEqual(merged['copy_skips'], expected_skips)
                self.assertEqual(merged['usbd_prompt'], 'seen')
                self.assertEqual(merged['usbd_existed_before_prompt'], 'no')
                self.assertEqual(len(merged['attempts']), 2 if previous else 1)


class SigningCertificate(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.medium = Path(tmp.name)
        (self.medium / 'E0DATA').mkdir()
        (self.medium / 'PKG').mkdir()
        self.registry = self.medium / 'E0DATA' / 'CERT.REG'
        self.cert = TEST_CERT.read_bytes()

    def staged_blobs(self):
        M.stage_signing_certificate(self.medium)
        raw = self.registry.read_bytes()
        self.assertEqual(raw.count(b'\n'), raw.count(b'\r\n'))
        header, *entries = raw.decode('ascii').rstrip().split('\r\n\r\n')
        self.assertEqual(header, 'REGEDIT4')
        self.assertEqual(len(entries), 2)
        thumbprint = hashlib.sha1(self.cert).hexdigest().upper()
        for store, entry in zip(('Root', 'TrustedPublisher'), entries):
            key, value = entry.split('\r\n', 1)
            self.assertEqual(key, (r'[HKEY_LOCAL_MACHINE\SOFTWARE\Microsoft\SystemCertificates'
                                   r'\%s\Certificates\%s]') % (store, thumbprint))
            self.assertTrue(value.startswith('"Blob"=hex:'))
            yield bytes.fromhex(value.split(':', 1)[1].replace(',\\\r\n  ', ',').replace(',', ' '))

    def check_round_trip(self):
        for blob in self.staged_blobs():
            offset = 0
            props = []
            while offset < len(blob):
                prop, marker, length = struct.unpack_from('<III', blob, offset)
                self.assertEqual(marker, 1)
                offset += 12
                self.assertLessEqual(offset + length, len(blob))
                props.append((prop, blob[offset:offset + length]))
                offset += length
            self.assertEqual(props, [(3, hashlib.sha1(self.cert).digest()), (0x20, self.cert)])

    def test_package_der_round_trip(self):
        (self.medium / 'PKG' / 'rdcutest.cer').write_bytes(self.cert)
        self.check_round_trip()

    def test_control_pem_round_trip(self):
        (self.medium / 'PKG' / 'rdcutest.cer').write_bytes(b'unselected certificate')
        (self.medium / 'X98.TXT').touch()
        control = self.medium / 'X98' / 'nt-x64'
        control.mkdir(parents=True)
        pem = ssl.DER_cert_to_PEM_cert(self.cert).encode('ascii')
        for prefix in (b'', b'\r\n\t ', b'\xef\xbb\xbf\r\n '):
            with self.subTest(prefix=prefix):
                (control / 'xhci98-test.cer').write_bytes(prefix + pem + b'\t \r\n')
                self.check_round_trip()

    def test_missing_control_certificate_does_not_stage_the_native_certificate(self):
        (self.medium / 'PKG' / 'rdcutest.cer').write_bytes(self.cert)
        (self.medium / 'X98.TXT').touch()
        M.stage_signing_certificate(self.medium)
        self.assertFalse(self.registry.exists())

    @unittest.skipUnless(sys.platform == 'win32', 'requires Windows Script Host')
    def test_mcert_parses_generated_store_keys_and_blob(self):
        (self.medium / 'PKG' / 'rdcutest.cer').write_bytes(self.cert)
        thumbprint = hashlib.sha1(self.cert).hexdigest().upper()
        for store, blob in zip(('Root', 'TrustedPublisher'), self.staged_blobs()):
            with self.subTest(store=store):
                result = subprocess.run(
                    ['cscript.exe', '//nologo', str(HERE / 'guest' / 'MCERT.VBS'),
                     str(self.registry), store, '/parse'], capture_output=True, text=True, timeout=15)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                key = (r'HKLM\SOFTWARE\Microsoft\SystemCertificates'
                       r'\%s\Certificates\%s\Blob') % (store, thumbprint)
                self.assertEqual(result.stdout.splitlines(), [key, blob.hex()])

        self.registry.write_bytes(self.registry.read_bytes().replace(b'"Blob"=hex:', b'"Blob"=hex:ZZ'))
        result = subprocess.run(
            ['cscript.exe', '//nologo', str(HERE / 'guest' / 'MCERT.VBS'),
             str(self.registry), 'Root', '/parse'], capture_output=True, text=True, timeout=15)
        self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
        self.assertIn('missing or malformed', result.stdout)

    def test_unsigned_package(self):
        M.stage_signing_certificate(self.medium)
        self.assertFalse(self.registry.exists())

    @unittest.skipUnless(sys.platform == 'win32', 'requires Windows CryptoAPI')
    def test_matches_windows_serialized_certificate(self):
        from ctypes import wintypes as wt

        crypto = ctypes.WinDLL('crypt32', use_last_error=True)
        create = crypto.CertCreateCertificateContext
        create.argtypes = (wt.DWORD, ctypes.c_char_p, wt.DWORD)
        create.restype = ctypes.c_void_p
        get_prop = crypto.CertGetCertificateContextProperty
        serialize = crypto.CertSerializeCertificateStoreElement
        for func in (get_prop, serialize):
            func.argtypes = (ctypes.c_void_p, wt.DWORD, ctypes.c_void_p, ctypes.POINTER(wt.DWORD))
            func.restype = wt.BOOL
        free = crypto.CertFreeCertificateContext
        free.argtypes = (ctypes.c_void_p,)
        free.restype = wt.BOOL

        context = create(1, self.cert, len(self.cert))  # X509_ASN_ENCODING
        self.assertTrue(context, ctypes.WinError(ctypes.get_last_error()))
        self.addCleanup(free, context)

        # Reading the SHA-1 property caches it in the certificate context.
        thumbprint = ctypes.create_string_buffer(20)
        length = wt.DWORD(len(thumbprint))
        self.assertTrue(get_prop(context, 3, thumbprint, ctypes.byref(length)))
        self.assertTrue(serialize(context, 0, None, ctypes.byref(length)))
        serialized = ctypes.create_string_buffer(length.value)
        self.assertTrue(serialize(context, 0, serialized, ctypes.byref(length)))

        (self.medium / 'PKG' / 'rdcutest.cer').write_bytes(self.cert)
        self.assertEqual(list(self.staged_blobs()), [serialized.raw, serialized.raw])


if __name__ == '__main__':
    unittest.main()
