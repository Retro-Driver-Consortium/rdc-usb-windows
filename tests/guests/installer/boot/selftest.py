"""Host tests for the BOOT evidence and runner staging."""
import hashlib
import os
import subprocess
import struct
import sys
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import Mock, call, patch

from boot_eval import conversion_checks, guest_result, media_checks, setup_checks
from run_boot import (CONVERSION_SECONDS, RECOVERY_SECONDS, Installed, INPUT_SECONDS, PRELOGON_STALL_SECONDS,
                      READY_FILES, X86, active_prep_run, controller_label, preflight, q, read_serial,
                      server_security_updates, shell_taskbar, verify_package,
                      windows2000_no_focused, windows2000_restart_prompt)
import nt_setup
import run_boot


# The probe-owned lines from the two failed r9 prep runs.
R9_PREP = (
    ("2000", """
Preparation wait: 600553 ms
SetupAPI log: idle interval not observed
USBSTOR service: kernel driver
Preparation stick: mounted
HID keyboard: not active
USBD.SYS: present
HIDCLASS.SYS: present
HIDPARSE.SYS: present
USBSTOR.SYS: present
GR1 RC prep 1
"""),
    ("xp", """
Preparation wait: 600250 ms
SetupAPI log: idle interval not observed
USBSTOR service: kernel driver
Preparation stick: mounted
HID keyboard: not active
USBD.SYS: present
HIDCLASS.SYS: present
HIDPARSE.SYS: present
USBSTOR.SYS: present
GR1 RC prep 1
"""),
)
NATIVE_PREP = r"""
#include <windows.h>
#include <setupapi.h>
#include <string.h>

static DWORD ticks;
static const char *observations;

static DWORD fakeTick(void) { return ticks; }
static void fakeSleep(DWORD ms) { ticks += ms; }
static UINT fakeDirectory(LPSTR path, UINT size)
{
    if (size < 13) return 0;
    strcpy(path, "C:\\WINDOWS");
    return (UINT)strlen(path);
}
static UINT fakeDrive(LPCSTR path)
{
    return path[0] == 'D' && observations[1] == '1' ? DRIVE_REMOVABLE : DRIVE_FIXED;
}
static DWORD fakeAttrs(LPCSTR path)
{
    const char *name = strrchr(path, '\\') + 1;
    const char *files[] = {"USBD.SYS", "HIDCLASS.SYS", "HIDPARSE.SYS", "USBSTOR.SYS"};
    unsigned i;
    if (path[0] == 'D') return FILE_ATTRIBUTE_ARCHIVE;
    for (i = 0; i < 4; ++i)
        if (!strcmp(name, files[i]) && observations[i + 2] == '1' && ticks >= 3000)
            return FILE_ATTRIBUTE_ARCHIVE;
    return (DWORD)-1;
}
static LONG fakeOpen(HKEY key, LPCSTR path, DWORD options, REGSAM access, PHKEY result)
{
    (void)key; (void)path; (void)options; (void)access;
    *result = NULL;
    return observations[0] == '1' ? ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
}
static LONG fakeQuery(HKEY key, LPCSTR name, LPDWORD reserved, LPDWORD type,
                      LPBYTE data, LPDWORD size)
{
    (void)key; (void)name; (void)reserved; (void)size;
    *type = REG_DWORD;
    *(DWORD *)data = 1;
    return ERROR_SUCCESS;
}
static LONG fakeClose(HKEY key) { (void)key; return ERROR_SUCCESS; }
static BOOL fakeWindows(WNDENUMPROC callback, LPARAM arg)
{
    (void)callback; (void)arg;
    return TRUE;
}
/* The captured HID enumeration never returned an active interface.
 * No SetupAPI observation was made. Model a readable, static log. */
static HDEVINFO fakeDevices(const GUID *guid, LPCSTR name, HWND owner, DWORD flags)
{
    (void)guid; (void)name; (void)owner; (void)flags;
    return INVALID_HANDLE_VALUE;
}
static BOOL fakeLog(LPCSTR path, GET_FILEEX_INFO_LEVELS level, LPVOID data)
{
    (void)path; (void)level;
    memset(data, 0, sizeof(WIN32_FILE_ATTRIBUTE_DATA));
    return TRUE;
}
#define GetTickCount fakeTick
#define Sleep fakeSleep
#define GetSystemDirectoryA fakeDirectory
#define GetWindowsDirectoryA fakeDirectory
#define GetDriveTypeA fakeDrive
#define GetFileAttributesA fakeAttrs
#define GetFileAttributesExA fakeLog
#define RegOpenKeyExA fakeOpen
#define RegQueryValueExA fakeQuery
#define RegCloseKey fakeClose
#define EnumWindows fakeWindows
#define SetupDiGetClassDevsA fakeDevices
#define main readerMain
#include "rdcuread.c"
#undef main

int main(int argc, char **argv)
{
    if (argc != 2 || strlen(argv[1]) != 6) return 2;
    observations = argv[1];
    return prepareWindows("P0123456.TAG", 600) ? 0 : 1;
}
"""


class NativePrepTest(unittest.TestCase):
    def test_r9_readiness_replay(self):
        here = Path(__file__).resolve().parent
        native = Path(os.environ.get('RDCU_BOOT_NATIVE_SOURCE', here / 'rdcuread.c')).resolve()
        core = here.parents[3] / 'src/bootconv'
        configured = os.environ.get('RDCU_BOOT_NATIVE_KIT') or os.environ.get('RDCU_MSVC6')
        kit = Path(configured or core.parents[1] / 'tools/MSVC600').resolve()
        vc = kit / 'VC98'
        if not (core / 'rdcubcp.c').is_file():
            self.skipTest('native fixture requires the full source tree')
        if not configured and not (vc / 'BIN/cl.exe').is_file():
            self.skipTest('no MSVC 6.0 kit, set RDCU_BOOT_NATIVE_KIT or RDCU_MSVC6')
        env = dict(os.environ, INCLUDE=str(vc / 'INCLUDE'), LIB=str(vc / 'LIB'))
        env['PATH'] = os.pathsep.join((str(vc / 'BIN'), str(kit / 'Common/MSDev98/Bin'),
                                       env.get('PATH', '')))
        with TemporaryDirectory() as folder:
            work = Path(folder)
            harness = work / 'fixture.c'
            harness.write_text(NATIVE_PREP.replace('"rdcuread.c"', '"' + native.as_posix() + '"'),
                               encoding='ascii')
            exe = work / 'fixture.exe'
            build = subprocess.run([str(vc / 'BIN/cl.exe'), '/nologo', '/MT', '/I' + str(core),
                                    '/Fe' + str(exe), str(harness), str(core / 'rdcubcp.c'),
                                    'advapi32.lib', 'user32.lib', 'setupapi.lib'],
                                   cwd=work, env=env, capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stdout + build.stderr)
            positive = ('USBSTOR service: kernel driver', 'Preparation stick: mounted',
                        'USBD.SYS: present', 'HIDCLASS.SYS: present',
                        'HIDPARSE.SYS: present', 'USBSTOR.SYS: present')
            for system, reading in R9_PREP:
                with self.subTest(system=system):
                    lines = reading.splitlines()
                    self.assertIn('GR1 RC prep 1', lines)
                    mask = ''.join('1' if value in lines else '0' for value in positive)
                    result = subprocess.run([str(exe), mask], capture_output=True, text=True)
                    self.assertEqual(result.returncode, 0, result.stdout)
                    self.assertIn('Preparation wait: 3000 ms', result.stdout.splitlines())
                    self.assertIn('GR1 PREP MOUNTED P0123456.TAG', result.stdout.splitlines())
                    for value in positive:
                        self.assertIn(value, result.stdout.splitlines())
            for i, missing in enumerate(positive):
                with self.subTest(missing=missing):
                    mask = '1' * i + '0' + '1' * (len(positive) - i - 1)
                    result = subprocess.run([str(exe), mask], capture_output=True, text=True)
                    self.assertEqual(result.returncode, 1, result.stdout)
                    self.assertIn('Preparation wait: 600000 ms', result.stdout.splitlines())


class NtSetupTest(unittest.TestCase):
    def test_usb_disk_and_keyboard_share_the_only_usb_controller(self):
        for system, controller, model in (('nt4', 'ehci', 'ich9-usb-ehci1'),
                                          ('nt4', 'xhci', 'qemu-xhci'),
                                          ('nt35', 'ehci', 'ich9-usb-ehci1'),
                                          ('nt351', 'ehci', 'ich9-usb-ehci1')):
            with self.subTest(system=system, controller=controller):
                a = SimpleNamespace(system=system, controller=controller, port=41000, cd=Path('nt.iso'))
                args = nt_setup.qemu_args(a, Path('target.raw'), None)
                self.assertIn('file=target.raw,format=raw,if=none,id=usbd', args)
                self.assertFalse(any('target.raw' in arg and 'if=ide' in arg for arg in args))
                self.assertTrue(any(arg.startswith(f'{model},id={controller}') for arg in args))
                self.assertIn(f'usb-storage,bus={controller}.0,port=2,id=ustick,drive=usbd', args)
                self.assertIn(f'usb-kbd,bus={controller}.0,port=1,id=ukbd,display=' + nt_setup.DISPLAY, args)

    def test_device_tree_checks_controller_ancestry(self):
        tree = """dev: qemu-xhci, id "xhci"
  bus: xhci.0
    dev: usb-kbd, id "ukbd"
    dev: usb-storage, id "ustick"
      bus: ustick.0
        dev: scsi-hd, id ""
          drive = "usbd"
"""
        self.assertTrue(nt_setup.attached(tree, 'xhci'))
        self.assertFalse(nt_setup.attached(tree.replace('    dev: usb-kbd', 'dev: usb-kbd'), 'xhci'))
        self.assertFalse(nt_setup.attached(tree.replace('"usbd"', '"other"'), 'xhci'))
        self.assertFalse(nt_setup.attached(tree, 'ehci'))

    def test_only_usb_response_completes_the_reading(self):
        action = nt_setup.setup_action
        scan = ['To skip mass storage device detection, press S', 'ENTER=Continue']
        self.assertEqual(action(scan, False, False), ('keys', ['ret']))
        self.assertEqual(action(['Insert the manufacturer-supplied disk'], False, False)[0], 'oem')
        self.assertEqual(action(['Please insert the disk labeled RDC USB driver disk'], True, True),
                         ('oem', ('ret',)))
        self.assertEqual(action(['RDC USB drivers under WINWDM'], False, False)[0], 'pick')
        disk = ['Unpartitioned space', 'C=Create Partition']
        prompt = ['Create partition of size (in MB):  512', 'ENTER=Create  ESC=Cancel']
        self.assertEqual(action(disk, True, False), ('usb', ('c',)))
        self.assertNotEqual(action(prompt, True, False)[0], 'partition')
        self.assertEqual(action(prompt, True, True)[0], 'partition')
        self.assertEqual(action(['This portion of Setup has completed successfully'], True, True)[0],
                         'completed')
        self.assertEqual(action(['Setup did not find any hard disk drives'], True, False)[0], 'failed')

    def test_xhci_leg_requires_the_ready_image(self):
        with TemporaryDirectory() as work:
            with self.assertRaisesRegex(ValueError, 'RDCUNT4X.IMG'):
                nt_setup.media(Path(work), 'nt4', 'xhci', None, {})


class EvaluatorTest(unittest.TestCase):
    def test_session_requires_unique_ordered_markers(self):
        begin, end = 'GR1 BEGIN t', 'GR1 END t'
        self.assertEqual(guest_result(['noise', begin, 'evidence', end], 't'), ['evidence'])
        for lines in ([begin], [end, begin], [begin, end, end]):
            with self.assertRaises(ValueError):
                guest_result(lines, 't')

    def test_conversion(self):
        route = 'OS 6, width x86, route BOOT/SETUP-NT/X86'
        header = [route, 'Disk IDE disk fixture', r'Controller PCI\VEN_1B36']
        registry = r'SYSTEM\ControlSet001\Services\rdcuxhci'
        file_state = 'type 128, size 17, SHA-256 ' + 'a' * 64
        rows = [
            (r'System32\drivers\rdcuxhci.sys', 'absent', file_state),
            (r'System32\drivers\USBSTOR.SYS', file_state, file_state),
            (registry, 'absent', 'type 0, size 0'),
            (registry + r'\Start', 'absent', 'type 4, size 4, bytes 00000000'),
        ]
        operations = [f'{path}  {old} -> {new}' for path, old, new in rows]
        old_states = [f'{path}  {old}' for path, old, _ in rows]
        new_states = [f'{path}  {new}' for path, _, new in rows]
        undo = [f'{path}  {"already restored: " if old == new else ""}{new} -> {old}'
                for path, old, new in reversed(rows)]
        sessions = {
            'convert': header + operations + ['GR1 RC list 0'] + old_states
            + ['GR1 RC before 0'] + header + operations
            + ['Conversion applied. Restart required.', 'GR1 RC convert 3']
            + new_states + ['GR1 RC applied 0'],
            'usb1': ['GR1 WRITE token'],
            'usb2': ['GR1 READ token'],
            'restore': header + undo + ['Restore complete.', 'GR1 RC restore 0']
            + old_states + ['GR1 RC restored 0'] + header + operations + ['GR1 RC after 0'],
        }
        after = sessions['restore'].index('GR1 RC restored 0') + 1
        sessions['after'] = sessions['restore'][after:]
        sessions['restore'] = sessions['restore'][:after]
        self.assertTrue(all(conversion_checks(sessions, 6, 'token').values()))
        diagnostic = dict(sessions, restore=['fixture  false -> row', 'GR1 RC restore-services 0']
                          + sessions['restore'])
        self.assertTrue(all(conversion_checks(diagnostic, 6, 'token').values()))
        diagnostic['restore'].insert(0, 'GR1 RC restore-services 0')
        self.assertFalse(conversion_checks(diagnostic, 6, 'token')['IDE restore completed'])
        for os_number in (6, 7):
            amd64_route = f'OS {os_number}, width amd64, route BOOT/SETUP-NT/X64'
            amd64 = {tag: [amd64_route if line == route else line for line in lines]
                     for tag, lines in sessions.items()}
            with self.subTest(os_number=os_number):
                self.assertTrue(all(conversion_checks(amd64, os_number, 'token', amd64=True).values()))
                self.assertFalse(all(conversion_checks(amd64, os_number, 'token').values()))
        resumed = header + [line.replace('  ', '  already restored: ', 1)
                            if 'already restored:' not in line else line for line in undo]
        resumed += ['Restore complete.', 'GR1 RC restore 0'] + old_states + ['GR1 RC restored 0']
        interrupted = dict(sessions, resume=resumed,
                           restore=header + undo + ['GR1 RC restore 6'] + new_states + ['GR1 RC restored 0'])
        self.assertTrue(all(conversion_checks(interrupted, 6, 'token').values()))
        interrupted['resume'] = resumed[:len(header)] + resumed[len(header) + 1:]
        self.assertTrue(all(conversion_checks(interrupted, 6, 'token').values()))
        interrupted['resume'] = resumed[:len(header) + 1] + resumed[len(header) + 2:]
        self.assertFalse(conversion_checks(interrupted, 6, 'token')['undo covers the same operations and original values'])
        self.assertFalse(all(conversion_checks(sessions, 7, 'token').values()))
        self.assertFalse(all(conversion_checks(sessions, 6, 'wrong').values()))
        for tag in sessions:
            with self.subTest(tag=tag):
                self.assertFalse(all(conversion_checks(
                    {k: v for k, v in sessions.items() if k != tag}, 6, 'token').values()))
        def changed(tag, old, new, check):
            trial = dict(sessions)
            trial[tag] = list(sessions[tag])
            index = len(trial[tag]) - trial[tag][::-1].index(old) - 1
            trial[tag][index:index + 1] = new
            self.assertFalse(conversion_checks(trial, 6, 'token')[check])

        for i in (0, 2, 3):
            changed('convert', new_states[i], [old_states[i]],
                    'installed state matches listed new state')
        changed('convert', new_states[0], [], 'installed state matches listed new state')
        changed('convert', operations[-1], [operations[-2]],
                'listed conversion matches the applied plan')
        already_old = dict(sessions, restore=[
            line.replace('  ', '  already restored: ', 1) if line == undo[0] else line
            for line in sessions['restore']])
        self.assertTrue(all(conversion_checks(already_old, 6, 'token').values()))
        changed('restore', undo[0], [undo[1]], 'undo covers the same operations and original values')
        changed('restore', old_states[0], [new_states[0]], 'restored state matches listed old state')
        changed('after', operations[-1], [operations[-2]],
                'post-restore plan reads the original states')

    def test_folder(self):
        names = ['RDCUXHCI.SYS', 'TXTSETUP.OEM']
        lines = ['GR1 RC list 0', 'GR1 EMPTY', 'GR1 RC write 0',
                 'Setup files copied and read back successfully.',
                 'GR1 RC repeat 5',
                 'Choose an existing, empty folder on a removable stick with enough space.',
                 'GR1 FILE rdcuxhci.sys', 'GR1 FILE txtsetup.oem',
                 'GR1 RC fc-RDCUXHCI.SYS 0', 'GR1 RC fc-TXTSETUP.OEM 0']
        self.assertTrue(all(media_checks(lines, 'folder', names).values()))
        self.assertFalse(all(media_checks(lines[:-1], 'folder', names).values()))
        self.assertFalse(all(media_checks(lines + ['GR1 FILE EXTRA'], 'folder', names).values()))
        self.assertFalse(all(media_checks([line for line in lines if line != 'GR1 EMPTY'],
                                          'folder', names).values()))

    def test_floppy(self):
        lines = ['GR1 RC list 0', 'A: is a 1.44 MB floppy (media change count 0).',
                 'The floppy was written and read back successfully.', 'GR1 RC write 0']
        for before, after, want in [('a', 'b', True), ('b', 'b', False), ('a', 'c', False)]:
            self.assertEqual(all(media_checks(lines, 'floppy', [], before, after, 'b').values()), want)
        self.assertFalse(all(media_checks(lines[:-1], 'floppy', [], 'a', 'b', 'b').values()))

    def test_setup(self):
        wanted = 'RDC USB Full Boot'
        usb = ['4095 MB Disk 0 at Id 0 on bus 0 on disk [MBR]']
        tree = ('bus: main-system-bus\n'
                '  dev: i440FX-pcihost, id ""\n'
                '    bus: pci.0\n'
                '      dev: qemu-xhci, id "xhci"\n'
                '        bus: xhci.0\n'
                '          type usb-bus\n'
                '          dev: usb-storage, id "ustick"\n'
                '            drive = ""\n'
                '            addr 0.0, port 4, speed 5000, name QEMU USB MSD, attached\n'
                '            bus: ustick.0\n'
                '              dev: scsi-hd, id ""\n'
                '                drive = "usbd"\n')
        result = {'steps': [{'what': 'choice', 'wanted': wanted, 'listed': [wanted]},
                            {'what': 'partitions', 'disks': usb}, {'what': 'setup-copying'},
                            {'what': 'text-mode-complete'}],
                  'stage1': 'PASS', 'loaded': [wanted],
                  'usb_disks': usb, 'qemu_qtree': tree}
        self.assertTrue(all(setup_checks(result, wanted).values()))
        for part, wrong in [('loaded', ['another option']), ('steps', result['steps'][:-1]),
                            ('usb_disks', ['4095 MB Disk 0 at Id 0 on bus 0 on atapi [MBR]']),
                            ('qemu_qtree', ''), ('qemu_qtree', tree.replace('qemu-xhci', 'usb-ehci')),
                            ('qemu_qtree', tree.replace('drive = "usbd"', 'drive = "other"')),
                            ('qemu_qtree', tree.replace(', attached', '')),
                            ('qemu_qtree', tree.replace('        bus: xhci.0',
                                                       '      dev: piix3-usb-uhci, id ""\n'
                                                       '        bus: xhci.0')),
                            ('stage1', 'FAIL')]:
            self.assertFalse(all(setup_checks(dict(result, **{part: wrong}), wanted).values()))


class RunnerTest(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.package = self.root / 'package with spaces'
        self.package.mkdir()
        self.tool = self.root / 'RDCUDEV.EXE'
        self.probe = self.root / 'RDCUREAD.EXE'
        self.base = self.root / 'base.qcow2'
        for path in (self.tool, self.probe, self.base):
            path.write_bytes(b'fixture')
        for name in READY_FILES:
            self.package_file(X86 / name, b'ready')
        self.package_file('BOOT/IMAGES/RDCUXP.IMG', bytes(1474560))
        self.package_file('BOOT/CONVERT/RDCUBOOT.EXE', b'converter')
        self.package_file('example directory/file name.txt', b'example')
        sums = [f'{hashlib.sha256(p.read_bytes()).hexdigest()}  '
                f'{p.relative_to(self.package).as_posix()}'
                for p in self.package.rglob('*') if p.is_file()]
        self.manifest = self.package_file('SHA256.TXT', '\n'.join(sums).encode('ascii'))

    def package_file(self, name, content):
        path = self.package / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(content)
        return path

    def args(self, feature, system='xp', prep_overlay=None):
        return SimpleNamespace(feature=feature, system=system, base=self.base, work=self.root / system,
                               port=48940, qemu='qemu.exe', layout='qwerty',
                               package=self.package, tool=self.tool, probe=self.probe, target='xp',
                               timeout=1200, desktop_timeout=1200, settle=0, cd=None,
                               prep_overlay=prep_overlay)

    def stage(self, feature, system='xp'):
        rig = Installed(self.args(feature, system), verify_package(self.package))
        rig.token = '0123456789abcdef'
        with patch('run_boot.q.new_overlay'), patch('run_boot.q.image_format'), \
                patch('run_boot.q.qemu_version', return_value='fixture'), patch('run_boot.q.make_fat_image'):
            rig.prepare()
        return rig

    def test_server_preparation_seed_is_copied_and_rebased(self):
        seed = self.root / 'seed.qcow2'
        seed.write_bytes(b'portable seed')
        args = self.args('convert', '2003x64', seed)
        rig = Installed(args, verify_package(self.package))
        with patch('run_boot.q.new_overlay') as new, \
                patch('run_boot.q.image_format', return_value='raw') as image_format, \
                patch('run_boot.q.qemu_version', return_value='fixture'), \
                patch('run_boot.q.make_fat_image'), \
                patch('run_boot.subprocess.run') as run:
            rig.prepare()
        image_format.assert_called_once_with(rig.qimg, args.base)
        new.assert_not_called()
        run.assert_called_once_with([rig.qimg, 'rebase', '-u', '-f', 'qcow2',
                                     '-F', 'raw', '-b', str(self.base), rig.disk], check=True)
        self.assertEqual(Path(rig.disk).read_bytes(), seed.read_bytes())
        self.assertEqual(rig.result['prep_overlay_sha256'],
                         hashlib.sha256(b'portable seed').hexdigest())

    def test_server_preparation_seed_is_required_and_specific_to_server(self):
        args = self.args('convert', '2003x64')
        with self.assertRaisesRegex(ValueError, 'requires --prep-overlay'):
            preflight(args)
        self.package_file('BOOT/CONVERT/X64/RDCUBOOT.EXE', b'fixture')
        args.prep_overlay = self.root / 'missing-seed.qcow2'
        with self.assertRaisesRegex(ValueError, 'missing input: .*missing-seed.qcow2'):
            preflight(args)
        argv = ['run_boot.py', 'convert', '--system', 'xp64',
                '--package', str(self.package), '--work', str(args.work),
                '--qemu', args.qemu, '--port', str(args.port),
                '--prep-overlay', str(args.prep_overlay)]
        with patch.object(sys, 'argv', argv), patch('sys.stderr') as stderr:
            with self.assertRaises(SystemExit) as raised:
                run_boot.main()
        self.assertEqual(raised.exception.code, 2)
        self.assertIn('--prep-overlay requires Server 2003 x64 conversion',
                      ''.join(c.args[0] for c in stderr.write.call_args_list))

    def test_prep_disables_screen_saver_before_usb_attachment(self):
        for system in ('2000', 'xp', '2003', 'xp64', '2003x64'):
            with self.subTest(system=system):
                rig = self.stage('convert', system)
                medium = Path(rig.medium)
                script = (medium / 'NOSAVER.VBS').read_text('ascii')
                for profile in (r'HKEY_USERS\.DEFAULT', 'HKEY_CURRENT_USER'):
                    self.assertIn(r'shell.RegWrite "%s\Control Panel\Desktop\ScreenSaveActive", '
                                  r'"0", "REG_SZ"' % profile, script)
                prep = (medium / 'PREP.CMD').read_text('ascii')
                disable = r'cscript //nologo "%~dp0NOSAVER.VBS" >COM1 2>&1'
                self.assertLess(prep.index(disable), prep.index('GR1 PREP READY'))
                self.assertLess(prep.index('goto prep_end'), prep.index('GR1 PREP READY'))
                self.assertLess(prep.index(':prep_end'), prep.index('GR1 END'))

    def test_conversion_staging(self):
        rig = self.stage('convert')
        medium = Path(rig.medium)
        self.assertTrue((medium / 'G0123456.TAG').is_file())
        self.assertEqual((medium / 'RDCUREAD.EXE').read_bytes(), b'fixture')
        self.assertEqual(rig.launch_line('convert'),
                         r'cmd /c for %d in (D E F G H I J) do @if exist %d:\G0123456.TAG call %d:\CONVERT.CMD')
        self.assertEqual(rig.launch_line('usb1'), r'cmd /c C:\GR1\USB1.CMD')
        batch = (medium / 'CONVERT.CMD').read_bytes()
        lines = batch.decode('ascii').split('\r\n')
        self.assertIn('>COM1 echo GR1 BEGIN 0123456789abcdef-convert', lines)
        self.assertIn('>COM1 echo GR1 END 0123456789abcdef-convert', lines)
        self.assertIn(r'copy /y "%~dp0USB?.CMD" C:\GR1\ >nul', lines)
        self.assertIn(r'copy /y "%~dp0RDCUREAD.EXE" C:\GR1\ >nul', lines)
        self.assertIn(r'type C:\GR1\LIST.LOG >COM1', lines)
        self.assertIn(r'"%~dp0PKG\BOOT\CONVERT\RDCUBOOT.EXE" /convert /list /source:%~dp0PKG'
                      r' >C:\GR1\LIST.LOG 2>&1', lines)
        self.assertIn(r'C:\GR1\RDCUREAD.EXE C:\GR1\LIST.LOG >C:\GR1\CMD.LOG 2>&1', lines)
        self.assertEqual([line.split()[4] for line in lines if line.startswith('>COM1 echo GR1 RC ')],
                         ['list', 'before', 'convert', 'applied'])
        restore = (medium / 'RESTORE.CMD').read_text(encoding='ascii')
        self.assertIn(r'C:\GR1\RDCUREAD.EXE C:\GR1\LIST.LOG', restore)
        self.assertIn('>COM1 echo GR1 RC restored %RC%', restore)
        self.assertIn('>COM1 echo GR1 READ %%t', (medium / 'USB2.CMD').read_text(encoding='ascii'))
        usb1 = (medium / 'USB1.CMD').read_text(encoding='ascii')
        self.assertIn('>COM1 echo GR1 BEGIN 0123456789abcdef-usb1', usb1)
        self.assertIn('>COM1 echo GR1 END 0123456789abcdef-usb1', usb1)
        self.assertIn(r'>C:\GR1\WRITE.TXT echo 0123456789abcdef', usb1)
        args = rig.qemu_args('usb1')
        self.assertTrue(any(s.startswith('if=none,id=hd0,') for s in args))
        self.assertTrue(any(s.startswith('qemu-xhci,id=xh,') for s in args))
        self.assertTrue(any(s.startswith('usb-storage,bus=xh.0,port=4,drive=hd0,') for s in args))
        self.assertFalse(any(s.startswith(('ide-hd,', 'if=none,id=md0,', 'order=c')) for s in args))
        self.assertNotIn('-boot', args)
        for tag in ('convert', 'restore', 'resume', 'after'):
            args = rig.qemu_args(tag)
            self.assertTrue(any(s.startswith('ide-hd,drive=hd0,') for s in args))
            self.assertEqual(controller_label(args), 'no USB controller' if tag in ('restore', 'resume')
                             else 'qemu-xhci')

    def test_prep_has_its_own_usb_disk_and_gates_conversion(self):
        rig = self.stage('convert')
        prep = (Path(rig.medium) / 'PREP.CMD').read_text(encoding='ascii')
        self.assertTrue((rig.output / 'prep-stick' / 'P0123456.TAG').is_file())
        self.assertIn(r'C:\GR1\RDCUREAD.EXE /prepare P0123456.TAG 600', prep)
        self.assertIn('>COM1 echo GR1 RC prep %RC%', prep)
        self.assertNotIn('/convert', prep)
        args = rig.qemu_args('prep')
        self.assertTrue(any(s.startswith('ide-hd,drive=hd0,') for s in args))
        self.assertTrue(any(s.startswith('piix3-usb-uhci,id=prepuhci') for s in args))
        self.assertFalse(any(s.startswith('usb-storage,') for s in args))
        self.assertFalse(any(s.startswith('usb-kbd,') for s in args))
        rig.a.cd = self.root / 'matching media.iso'
        cd = f'file={rig.a.cd},format=raw,media=cdrom,if=ide,index=2'
        args_with_cd = rig.qemu_args('prep')
        self.assertEqual(args_with_cd[-2:], ['-drive', cd])
        self.assertFalse(any(s.startswith('qemu-xhci,') for s in args))
        self.assertEqual(controller_label(args), 'PIIX UHCI')
        for system in ('2000', 'xp', 'xp64', '2003x64'):
            with self.subTest(system=system):
                staged = rig if system == 'xp' else self.stage('convert', system)
                staged.a.cd = rig.a.cd
                hotplug = staged.qemu_args('prep')
                self.assertIn(cd, hotplug)
                self.assertEqual(cd in staged.qemu_args('convert'), staged.amd64)
                for tag in ('usb1', 'usb2', 'restore', 'resume', 'after'):
                    self.assertNotIn(cd, staged.qemu_args(tag))
                self.assertEqual(controller_label(hotplug), 'PIIX UHCI')
                self.assertTrue(any('id=prepstick' in arg for arg in hotplug))
                self.assertFalse(any(arg.startswith('usb-storage,') for arg in hotplug))
                prep = (Path(staged.medium) / 'PREP.CMD').read_text(encoding='ascii')
                self.assertLess(prep.index('GR1 PREP READY'), prep.index('/prepare'))
                self.assertIn('/prepare P0123456.TAG 600 >COM1 2>&1', prep)
                self.assertLess(prep.rindex('if not "%RC%"=="0" goto :eof'),
                                prep.index('RDCUDEV.EXE restart-clean'))
                self.assertEqual('bootcfg /raw "/SOS /BOOTLOG" /A /ID 1' in prep,
                                 system == '2003x64')
                if system == '2003x64':
                    self.assertLess(prep.index('GR1 RC prep'), prep.rindex('goto prep_end'))
                    self.assertLess(prep.index('GR1 RC bootcfg'), prep.index('restart-clean'))
                convert = (Path(staged.medium) / 'CONVERT.CMD').read_text(encoding='ascii')
                self.assertNotIn('GR1 PREP READY', convert)
                self.assertNotIn('/close-startup', convert)
                if system == '2003x64':
                    self.assertLess(prep.index('/close-startup'), prep.index('GR1 PREP READY'))
                else:
                    self.assertNotIn('/close-startup', prep)
        for tag in ('convert', 'usb1', 'usb2', 'restore'):
            self.assertFalse(any('prepuhci' in arg or 'prepstick' in arg for arg in rig.qemu_args(tag)))
            self.assertNotIn(cd, rig.qemu_args(tag))

        def fail_prep(tag):
            rig.sessions[tag] = ['GR1 RC prep 1']

        with patch.object(rig, 'prepare'), patch.object(rig, 'session', side_effect=fail_prep) as session:
            self.assertEqual(rig.go(), 2)
        session.assert_called_once_with('prep')
        self.assertFalse(rig.result['checks']['Windows USB prerequisites installed'])

        def pass_prep(tag):
            if tag == 'prep':
                rig.sessions[tag] = ['GR1 RC prep 0']
            else:
                raise RuntimeError('fixture stops after prep')

        with patch.object(rig, 'prepare'), patch.object(rig, 'session', side_effect=pass_prep) as session:
            self.assertEqual(rig.go(), 2)
        self.assertEqual([c.args[0] for c in session.call_args_list], ['prep', 'convert'])
        self.assertTrue(rig.result['checks']['Windows USB prerequisites installed'])

    def test_x64_uses_native_reader_and_worker_with_tcg_profile(self):
        for system in ('xp64', '2003x64'):
            with self.subTest(system=system):
                rig = self.stage('convert', system)
                medium = Path(rig.medium)
                self.assertIn('/prepare P0123456.TAG 600', (medium / 'PREP.CMD').read_text('ascii'))
                self.assertTrue((rig.output / 'prep-stick' / 'P0123456.TAG').is_file())
                self.assertEqual(controller_label(rig.qemu_args('prep')), 'PIIX UHCI')
                convert = (medium / 'CONVERT.CMD').read_text('ascii')
                restore = (medium / 'RESTORE.CMD').read_text('ascii')
                self.assertIn(r'BOOT\CONVERT\X64\RDCUBOOT.EXE" /convert /list', convert)
                self.assertIn(r'BOOT\CONVERT\RDCUBOOT.EXE" /convert /yes', convert)
                self.assertIn(r'BOOT\CONVERT\X64\RDCUBOOT.EXE" /restore /yes', restore)
                self.assertIn('tcg,thread=multi', rig.qemu_args('convert'))
                self.assertNotIn('whpx', rig.qemu_args('convert'))
                def prep_success(tag):
                    if tag == 'prep':
                        rig.sessions[tag] = ['GR1 RC prep 0']
                    else:
                        raise RuntimeError('fixture stops at conversion')

                with patch.object(rig, 'prepare'), patch.object(rig, 'session',
                        side_effect=prep_success) as session:
                    self.assertEqual(rig.go(), 2)
                self.assertEqual([c.args[0] for c in session.call_args_list], ['prep', 'convert'])
                self.assertTrue(rig.result['checks']['Windows USB prerequisites installed'])

    def test_2000_msgina_uses_default_button(self):
        rig = self.stage('convert', '2000')
        proc = Mock()
        proc.poll.return_value = None
        with patch('run_boot.q.grab', side_effect=['gina', 'taskbar', 'taskbar']), \
                patch('run_boot.msgina_failure', return_value=True), \
                patch('run_boot.shell_taskbar', side_effect=[False, True, True]), \
                patch.object(run_boot.load_ehci_screens(), 'xp_boot', return_value=False), \
                patch('run_boot.q.send_chord') as keys, patch('run_boot.time.sleep'), \
                patch.object(rig, 'note'), patch.object(rig, 'shot'):
            self.assertTrue(rig.desktop(proc, 'prep'))
        keys.assert_called_once_with(rig.qmp, 'ret')

    def test_usb_start_wakes_once_when_logo_hides_taskbar(self):
        rig = self.stage('convert', '2003x64')
        proc = Mock()
        proc.poll.return_value = None
        taskbar, blank, logo = object(), object(), object()
        frames = [taskbar, blank, logo, logo, taskbar, taskbar]
        clock = [0]

        def advance(seconds):
            clock[0] += seconds

        with patch('run_boot.q.grab', side_effect=frames), \
                patch('run_boot.shell_taskbar', side_effect=lambda frame: frame is taskbar), \
                patch.object(run_boot.load_ehci_screens(), 'xp_boot',
                             side_effect=lambda frame: frame is not blank) as xp_boot, \
                patch('run_boot.q.send_chord') as keys, \
                patch('run_boot.time.monotonic', side_effect=lambda: clock[0]), \
                patch('run_boot.time.sleep', side_effect=advance):
            self.assertTrue(rig.desktop(proc, 'usb2'))
        self.assertEqual([call.args[0] for call in xp_boot.call_args_list], [blank, logo])
        keys.assert_called_once_with(rig.qmp, 'shift')

    def test_prep_attaches_keyboard_before_delayed_mount(self):
        for system in ('2000', 'xp', 'xp64', '2003x64'):
            with self.subTest(system=system):
                rig = self.stage('convert', system)
                proc = Mock(returncode=0)
                proc.poll.return_value = None
                token = rig.token
                tree = 'dev: piix3-usb-uhci, id "prepuhci"\n  bus: prepuhci.0'
                attached = tree + ('\n    dev: usb-storage, id ""'
                                   '\n      addr 0.0, port 1, speed 12, name QEMU USB MSD, attached'
                                   '\n      bus: scsi.0\n        dev: scsi-hd, id ""'
                                   '\n          drive = "prepstick"'
                                   '\n    dev: usb-kbd, id "prepkbd"')
                calls = Mock()
                begin = ['GR1 BEGIN ' + token + '-prep', 'GR1 PREP READY ' + token]
                mounted = begin + ['GR1 PREP MOUNTED ' + rig.prep_marker]
                complete = mounted + ['GR1 RC prep 0',
                                      'GR1 RC bootcfg 0', 'GR1 END ' + token + '-prep']
                clock = [0]
                def advance(seconds):
                    clock[0] += seconds

                def serial(_path):
                    if clock[0] < 20:
                        return begin
                    if clock[0] < 52:
                        return mounted
                    return complete

                calls.qmp.side_effect = lambda _, action, args: (
                    self.assertLess(clock[0], 20)
                    if action == 'device_add' and args['driver'] == 'usb-kbd' else None)
                with patch.object(rig, 'start', return_value=proc), patch('run_boot.q.stop_qemu'), \
                        patch.object(rig, 'desktop', return_value=True), patch.object(rig, 'shot'), \
                        patch('run_boot.q.hmp', side_effect=[tree, attached]), \
                        patch('run_boot.q.qmp', calls.qmp), patch.object(rig, 'launch_guest', calls.launch), \
                        patch('run_boot.read_serial', side_effect=serial), \
                        patch('run_boot.time.monotonic', side_effect=lambda: clock[0]), \
                        patch('run_boot.time.sleep', side_effect=advance), \
                        patch.object(rig, 'wait_off', return_value=True) as wait_off:
                    rig.session('prep')
                    wait_off.assert_called_once()
                path = rig.output / 'serial-prep.log'
                expected = [
                    call.launch(proc, path, 'prep'),
                    call.qmp(rig.qmp, 'device_add', {'driver': 'usb-kbd', 'id': 'prepkbd',
                                                    'bus': 'prepuhci.0', 'port': '2',
                                                    'display': 'rvga', 'usb_version': 1}),
                    call.qmp(rig.qmp, 'device_add', {'driver': 'usb-storage', 'bus': 'prepuhci.0',
                                                    'port': '1', 'drive': 'prepstick', 'removable': True}),
                ]
                if system == '2000':
                    expected.insert(0, call.qmp(rig.qmp, 'set-action', {'reboot': 'shutdown'}))
                self.assertEqual(calls.mock_calls, expected)
                self.assertIn('prep-with-keyboard', rig.result['qemu_qtree'])

    def test_r7_prep_result_without_stick_rejects_conversion(self):
        rig = self.stage('convert', '2000')
        token = rig.token
        # Replay the r7 failure with the current run's token.
        result = ['GR1 INPUT ' + token + '-dvorak', 'GR1 BEGIN ' + token + '-prep',
                  'USBSTOR service: missing or invalid', 'Preparation stick: not mounted',
                  'USBD.SYS: present', 'HIDCLASS.SYS: missing', 'HIDPARSE.SYS: missing',
                  'USBSTOR.SYS: missing', 'GR1 RC prep 1', 'GR1 END ' + token + '-prep']
        proc = Mock(returncode=0)
        proc.poll.return_value = None
        tree = 'dev: piix3-usb-uhci, id "prepuhci"\n  bus: prepuhci.0'
        with patch.object(rig, 'prepare'), patch.object(rig, 'start', return_value=proc) as start, \
                patch.object(rig, 'launch_guest'), patch.object(rig, 'desktop', return_value=True), \
                patch.object(rig, 'shot'), patch('run_boot.q.stop_qemu'), \
                patch('run_boot.q.hmp', return_value=tree), patch('run_boot.q.qmp') as qmp, \
                patch('run_boot.read_serial', return_value=result):
            self.assertEqual(rig.go(), 2)
        start.assert_called_once_with('prep')
        qmp.assert_called_once_with(rig.qmp, 'set-action', {'reboot': 'shutdown'})
        self.assertIn('ended before attachment', rig.result['error'])

    def test_prep_terminal_gates(self):
        rigs = {system: self.stage('convert', system) for system in ('2000', '2003x64')}
        for system, mount_seen, prep, bootcfg, error in (
                ('2000', False, None, None, 'could not disable the screen saver'),
                ('2000', False, 1, None, 'mount was not reported'),
                ('2000', False, 0, None, 'mount was not reported'),
                ('2000', True, 1, None, 'readiness check failed after mount'),
                ('2003x64', True, 0, 1, 'bootcfg did not enable'),
                ('2003x64', True, 0, 0, None)):
            with self.subTest(system=system, mount_seen=mount_seen, prep=prep, bootcfg=bootcfg):
                rig = rigs[system]
                rig.sessions.clear()
                proc = Mock(returncode=0)
                proc.poll.return_value = None
                tree = 'dev: piix3-usb-uhci, id "prepuhci"\n  bus: prepuhci.0'
                attached = tree + ('\n    dev: usb-storage, id ""\n      addr 0.0, port 1, speed 12, name QEMU USB MSD, attached'
                                   '\n      bus: scsi.0\n        dev: scsi-hd, id ""'
                                   '\n          drive = "prepstick"'
                                   '\n    dev: usb-kbd, id "prepkbd"')
                ready = ['GR1 BEGIN ' + rig.token + '-prep', 'GR1 PREP READY ' + rig.token]
                result = ready.copy()
                if prep is None:
                    ready[1] = 'GR1 PREP SCREEN SAVER WRITE FAILED'
                    ready.append('GR1 END ' + rig.token + '-prep')
                if mount_seen:
                    result.append('GR1 PREP MOUNTED ' + rig.prep_marker)
                if prep is not None:
                    result.append('GR1 RC prep %d' % prep)
                if bootcfg is not None:
                    result.append('GR1 RC bootcfg %d' % bootcfg)
                result.append('GR1 END ' + rig.token + '-prep')
                with patch.object(rig, 'start', return_value=proc), patch('run_boot.q.stop_qemu'), \
                        patch.object(rig, 'desktop', return_value=True), patch.object(rig, 'shot'), \
                        patch('run_boot.q.hmp', side_effect=[tree, attached]), \
                        patch('run_boot.q.qmp') as qmp, patch.object(rig, 'launch_guest'), \
                        patch('run_boot.read_serial', side_effect=[ready, result]), \
                        patch.object(rig, 'wait_off', return_value=True) as wait_off:
                    if error:
                        with self.assertRaisesRegex(RuntimeError, error):
                            rig.session('prep')
                        wait_off.assert_not_called()
                    else:
                        rig.session('prep')
                        wait_off.assert_called_once()
                if prep is None:
                    self.assertNotIn('device_add', [c.args[1] for c in qmp.call_args_list])
                    continue
                # Both devices attach before the terminal records are read.
                self.assertEqual([c.args[2]['driver'] for c in qmp.call_args_list
                                  if c.args[1] == 'device_add'], ['usb-kbd', 'usb-storage'])
                self.assertEqual(rig.sessions['prep'], result[1:-1])

    def test_prelogon_stall_requires_unchanged_convert_screen(self):
        rig = self.stage('convert', '2003x64')
        proc = Mock()
        proc.poll.return_value = None
        blank = Mock(w=1024, h=768)
        blank.digest.return_value = 'blank'
        changed = Mock(w=1024, h=768)
        changed.digest.return_value = 'changed'
        clock = [0]
        stalled_at = 2 * PRELOGON_STALL_SECONDS - 5

        def grab(*_args):
            return blank if clock[0] < PRELOGON_STALL_SECONDS - 5 else changed

        def advance(seconds):
            clock[0] += seconds

        with patch('run_boot.q.grab', side_effect=grab), \
                patch('run_boot.q.write_png') as shot, \
                patch('run_boot.shell_taskbar', return_value=False), \
                patch.object(run_boot.load_ehci_screens(), 'xp_boot', return_value=False), \
                patch('run_boot.time.monotonic', side_effect=lambda: clock[0]), \
                patch('run_boot.time.sleep', side_effect=advance):
            with self.assertRaisesRegex(RuntimeError, 'pre-logon display unchanged'):
                rig.desktop(proc, 'convert')
            self.assertEqual(clock[0], stalled_at)
            shot.assert_called_once_with(Path(rig.shots) / 'convert-prelogon-stalled.png', changed)
            clock[0] = 0
            self.assertFalse(rig.desktop(proc, 'prep'))
            self.assertEqual(clock[0], rig.a.desktop_timeout)

    def test_prelogon_stall_ignores_other_resolutions_and_taskbar(self):
        rig = self.stage('convert', '2003x64')
        proc = Mock()
        proc.poll.return_value = None
        for w, h, taskbar, expected in ((800, 600, False, False), (1024, 768, True, True)):
            clock = [0]
            with self.subTest(w=w, h=h, taskbar=taskbar), \
                    patch('run_boot.q.grab', return_value=Mock(w=w, h=h)), \
                    patch('run_boot.shell_taskbar', return_value=taskbar), \
                    patch.object(run_boot.load_ehci_screens(), 'xp_boot', return_value=False), \
                    patch('run_boot.time.monotonic', side_effect=lambda: clock[0]), \
                    patch('run_boot.time.sleep', side_effect=lambda seconds: clock.__setitem__(0, clock[0] + seconds)):
                self.assertEqual(rig.desktop(proc, 'convert'), expected)
                self.assertEqual(clock[0], 5 if taskbar else rig.a.desktop_timeout)

    def test_prep_requires_run_focus_before_typing_and_enter(self):
        rig = self.stage('convert', '2003x64')
        proc = Mock()
        proc.poll.return_value = None
        screen = bytearray(1024 * 768 * 3)
        def color(x, y, rgb):
            i = (y * 1024 + x) * 3
            screen[i:i + 3] = bytes(rgb)

        for y, xs in enumerate(((10, 11, 12, 13, 14), (10, 11, 14, 15),
                                (10, 11, 14, 15), (10, 11, 14, 15),
                                (10, 11, 12, 13, 14), (10, 11, 13, 14),
                                (10, 11, 14, 15), (10, 11, 15, 16)), 565):
            for x in xs:
                color(x, y, (255, 255, 255))
        color(65, 641, (255, 255, 255))
        color(305, 641, (255, 255, 255))
        color(250, 570, (132, 158, 198))
        color(90, 570, (132, 130, 132))
        inactive = q.Screen(1024, 768, bytes(screen))
        self.assertFalse(active_prep_run(inactive))
        color(90, 570, (33, 65, 132))
        active = q.Screen(1024, 768, bytes(screen))
        self.assertTrue(active_prep_run(active))
        for submit in (False, True):
            with self.subTest(submit=submit), patch('run_boot.q.grab',
                    side_effect=[inactive, inactive, active, active, active if submit else inactive]), \
                    patch('run_boot.q.send_chord') as keys, \
                    patch('run_boot.q.send_text') as typed, patch('run_boot.time.sleep'), \
                    patch('run_boot.q.write_png') as capture:
                actions = Mock()
                actions.attach_mock(keys, 'key')
                actions.attach_mock(capture, 'capture')
                focused_path = Path(rig.shots) / 'prep-run-focused.png'
                self.assertEqual(rig.prep_run_box(proc, 'fixture', focused_path), submit)
                if submit:
                    self.assertEqual(actions.mock_calls[-2:], [
                        call.key(rig.qmp, 'ret'), call.capture(focused_path, active)])
                else:
                    capture.assert_not_called()
                typed.assert_called_once_with(rig.qmp, 'fixture', rig.layout)
                self.assertEqual(call(rig.qmp, 'ret') in keys.call_args_list, submit)
        with patch('run_boot.q.grab', return_value=inactive), \
                patch('run_boot.time.monotonic', side_effect=[0, 1, 16]), \
                patch('run_boot.q.send_chord'), patch('run_boot.time.sleep'), \
                patch('run_boot.q.send_text') as typed:
            self.assertFalse(rig.prep_run_box(proc, 'fixture'))
            typed.assert_not_called()
        with patch('run_boot.q.grab', side_effect=[inactive, active, inactive]), \
                patch('run_boot.q.send_chord') as keys, patch('run_boot.time.sleep'), \
                patch('run_boot.q.send_text') as typed:
            self.assertFalse(rig.prep_run_box(proc, 'fixture'))
            typed.assert_not_called()
            self.assertNotIn(call(rig.qmp, 'ret'), keys.call_args_list)

    def test_prep_waits_for_ready_and_live_stick(self):
        rig = self.stage('convert', 'xp64')
        proc = Mock(returncode=0)
        tree = 'dev: piix3-usb-uhci, id "prepuhci"\n  bus: prepuhci.0'
        calls = Mock()
        calls.serial.return_value = ['GR1 PREP READY ' + rig.token]
        with patch.object(rig, 'start', return_value=proc), patch('run_boot.q.stop_qemu'), \
                patch.object(rig, 'desktop', return_value=True), patch.object(rig, 'shot'), \
                patch('run_boot.q.hmp', return_value=tree), patch('run_boot.q.qmp', calls.qmp), \
                patch.object(rig, 'launch_guest', calls.launch), \
                patch.object(rig, 'wait_serial', calls.serial):
            with self.assertRaisesRegex(RuntimeError, 'scratch stick missing from live UHCI bus'):
                rig.session('prep')
        path = rig.output / 'serial-prep.log'
        self.assertEqual(calls.mock_calls[:4], [
            call.launch(proc, path, 'prep'),
            call.serial(proc, path, 'GR1 PREP READY ' + rig.token, INPUT_SECONDS,
                        stop='GR1 END ' + rig.token + '-prep'),
            call.qmp(rig.qmp, 'device_add', {'driver': 'usb-kbd', 'id': 'prepkbd',
                                            'bus': 'prepuhci.0', 'port': '2',
                                            'display': 'rvga', 'usb_version': 1}),
            call.qmp(rig.qmp, 'device_add', {'driver': 'usb-storage', 'bus': 'prepuhci.0',
                                            'port': '1', 'drive': 'prepstick', 'removable': True}),
        ])

    def test_prep_rejects_storage_tree_without_keyboard(self):
        rig = self.stage('convert', 'xp64')
        proc = Mock()
        tree = 'dev: piix3-usb-uhci, id "prepuhci"\n  bus: prepuhci.0'
        attached = tree + ('\n    dev: usb-storage, id ""\n'
                           '      addr 0.0, port 1, speed 12, name QEMU USB MSD, attached'
                           '\n      bus: scsi.0\n        dev: scsi-hd, id ""'
                           '\n          drive = "prepstick"')
        with patch.object(rig, 'start', return_value=proc), \
                patch('run_boot.q.stop_qemu'), \
                patch.object(rig, 'desktop', return_value=True), \
                patch.object(rig, 'shot'), \
                patch('run_boot.q.hmp', side_effect=[tree, attached]), \
                patch('run_boot.q.qmp'), \
                patch.object(rig, 'launch_guest'), \
                patch.object(rig, 'wait_serial', return_value=['GR1 PREP READY ' + rig.token]):
            with self.assertRaisesRegex(RuntimeError, 'keyboard missing from live UHCI tree'):
                rig.session('prep')

    def test_prep_launch_routes_proof_and_batch_through_focus_gate(self):
        for system in ('2000', 'xp', 'xp64', '2003x64'):
            rig = self.stage('convert', system)
            for submit in (False, True):
                with self.subTest(system=system, submit=submit):
                    rig.layout = 'qwerty'
                    proc = Mock()
                    proc.poll.return_value = None
                    path = rig.output / 'serial-prep.log'
                    with patch.object(rig, 'prep_run_box', side_effect=[False, True, submit]) as focus, \
                            patch.object(rig, 'run_box') as unchecked, patch.object(rig, 'shot'), \
                            patch.object(rig, 'note'), patch('run_boot.q.send_chord'), \
                            patch.object(rig, 'finish_server_startup') as finish, \
                            patch('run_boot.time.sleep'), patch.object(rig, 'wait_serial',
                                side_effect=[['input'], ['begin']]) as wait:
                        if submit:
                            rig.launch_guest(proc, path, 'prep')
                        else:
                            with self.assertRaisesRegex(RuntimeError, 'Run lost focus before batch launch'):
                                rig.launch_guest(proc, path, 'prep')
                    unchecked.assert_not_called()
                    self.assertEqual(finish.call_args_list, [call(proc)] if system == '2003x64' else [])
                    self.assertEqual(focus.call_args_list, [
                        call(proc, 'cmd /c >COM1 echo GR1 INPUT ' + rig.token + '-qwerty'),
                        call(proc, 'cmd /c >COM1 echo GR1 INPUT ' + rig.token + '-dvorak'),
                        call(proc, rig.launch_line('prep'), Path(rig.shots) / 'prep-run-focused.png'),
                    ])
                    expected = [call(proc, path, 'GR1 INPUT ' + rig.token + '-dvorak', INPUT_SECONDS)]
                    if submit:
                        expected.append(call(proc, path, 'GR1 BEGIN ' + rig.token + '-prep', 120))
                    self.assertEqual(wait.call_args_list, expected)

    def test_ide_conversion_starts_check_for_hardware_wizard(self):
        rig = self.stage('convert', 'xp64')
        proc = Mock(returncode=0)
        for tag in ('convert', 'after'):
            lines = ['GR1 %s %s-%s' % (marker, rig.token, tag)
                     for marker in ('BEGIN', 'END')]
            with self.subTest(tag=tag), \
                    patch.object(rig, 'start', return_value=proc), \
                    patch.object(rig, 'desktop', return_value=True), \
                    patch.object(rig, 'shot'), patch.object(rig, 'launch_guest') as launch, \
                    patch.object(rig, 'wait_serial', return_value=lines), \
                    patch.object(rig, 'wait_off', return_value=True), \
                    patch('run_boot.q.stop_qemu'), \
                    patch('run_boot.run_rdcu.screens.Watcher') as watcher:
                watcher.return_value.cancel_fnh.return_value = 'no dialog'
                rig.session(tag)
                watcher.assert_called_once_with(rig.qmp, rig.layout, 'xp', rig.shots, rig.note)
                self.assertEqual(watcher.return_value.prefix, tag + '-')
                watcher.return_value.cancel_fnh.assert_called_once_with(3)
                launch.assert_called_once_with(proc, rig.output / ('serial-' + tag + '.log'), tag)

    def test_restore_and_resume_refuse_a_live_xhci_controller(self):
        rig = self.stage('convert')
        tree = 'bus: main-system-bus\n  dev: qemu-xhci, id "xh"'
        with patch.object(rig, 'start'), patch('run_boot.q.stop_qemu'), \
                patch('run_boot.q.hmp', return_value=tree), patch.object(rig, 'desktop') as desktop:
            for tag in ('restore', 'resume'):
                with self.subTest(tag=tag), self.assertRaisesRegex(RuntimeError, 'without xHCI'):
                    rig.session(tag)
                self.assertEqual(rig.result['qemu_qtree'][tag], tree)
        desktop.assert_not_called()

    def test_restore_and_resume_accept_plain_ide_tree(self):
        rig = self.stage('convert')
        proc = Mock(returncode=0)
        tree = 'bus: main-system-bus\n  dev: i440FX, id ""'
        with patch.object(rig, 'start', return_value=proc), patch('run_boot.q.stop_qemu'), \
                patch('run_boot.q.hmp', return_value=tree), \
                patch.object(rig, 'desktop', return_value=True) as desktop, \
                patch.object(rig, 'shot'), patch.object(rig, 'launch_guest'), \
                patch.object(rig, 'wait_serial', side_effect=lambda proc, path, marker, timeout: [
                    marker.replace(' END ', ' BEGIN '), 'GR1 RC restore 0', marker]), \
                patch.object(rig, 'wait_off', return_value=True):
            for tag in ('restore', 'resume'):
                with self.subTest(tag=tag):
                    rig.session(tag)
                    self.assertEqual(rig.result['qemu_qtree'][tag], tree)
                    self.assertIn('GR1 RC restore 0', rig.sessions[tag])
        self.assertEqual(desktop.call_args_list, [call(proc, 'restore'), call(proc, 'resume')])

    def test_restore_resume_needed_is_unknown_without_exit(self):
        rig = self.stage('convert')
        for lines in ([], ['GR1 RC restore broken'], ['GR1 RC restore 0', 'GR1 RC restore 6']):
            with self.subTest(lines=lines):
                rig.sessions['restore'] = lines
                with patch.object(rig, 'session') as session:
                    rig.recover()
                    session.assert_called_once_with('restore')
                self.assertIsNone(rig.result['restore_resume_needed'])

    def test_conversion_preflight_checks_probe_pe_machine(self):
        args = self.stage('convert').a
        args.work = self.root / 'unused'
        (args.package / 'BOOT/CONVERT/X64').mkdir()
        self.package_file('BOOT/CONVERT/X64/RDCUBOOT.EXE', b'worker')
        args.cd = None
        dos = bytearray(64)
        dos[:2] = b'MZ'
        struct.pack_into('<I', dos, 60, 64)
        with patch('run_boot.shutil.which', return_value=args.qemu), \
                patch('run_boot.verify_package', return_value=True):
            for system, machine in (('xp', 0x14c), ('xp64', 0x8664)):
                args.system = system
                for actual in (0x14c, 0x8664, None):
                    with self.subTest(system=system, actual=actual):
                        args.probe.write_bytes(dos + (struct.pack('<IH', 0x4550, actual)
                                                     if actual else b'PE'))
                        if machine == actual:
                            self.assertTrue(preflight(args))
                        else:
                            with self.assertRaisesRegex(ValueError, 'native RDCUREAD PE machine'):
                                preflight(args)

    def test_deadline_preserves_restore_and_records_resume(self):
        rig = self.stage('convert')
        start = 42
        clock = [start]

        def session(tag):
            if tag == 'usb1':
                self.assertEqual(rig.deadline, start + CONVERSION_SECONDS - RECOVERY_SECONDS)
                clock[0] = rig.deadline
                rig.remaining(tag)
            if tag in ('restore', 'resume', 'after'):
                self.assertEqual(rig.remaining(tag), RECOVERY_SECONDS)
            command, rc = {'prep': ('prep', 0), 'convert': ('convert', 3), 'restore': ('restore', 6),
                           'resume': ('restore', 0), 'after': ('after', 0)}[tag]
            rig.sessions[tag] = [f'GR1 RC {command} {rc}']

        with patch.object(rig, 'prepare'), patch.object(rig, 'session', side_effect=session) as run, \
                patch('run_boot.time.monotonic', side_effect=lambda: clock[0]), patch.object(rig, 'note'):
            self.assertEqual(rig.go(), 2)
        self.assertEqual([c.args[0] for c in run.call_args_list],
                         ['prep', 'convert', 'usb1', 'restore', 'resume', 'after'])
        self.assertIn('deadline reached', rig.result['usb_error'])
        self.assertTrue(rig.result['restore_resume_needed'])

    def test_media_staging(self):
        for feature in ('folder', 'floppy'):
            with self.subTest(feature=feature):
                rig = self.stage(feature)
                lines = (Path(rig.medium) / 'MEDIA.CMD').read_text(encoding='ascii').splitlines()
                self.assertIn(r'call "%~dp0PKG\INSTALL.BAT" /console /boot:disk /bootsys:xp '
                              r'/bootmedia:' + feature + r' /bootdst:%DST% /nopause /list >C:\GR1\CMD.LOG 2>&1',
                              lines)
                args = rig.qemu_args('media')
                self.assertFalse(any(s.startswith('qemu-xhci,') for s in args))
                self.assertTrue(any(s.startswith('ide-hd,drive=hd0,') for s in args))
                if feature == 'folder':
                    self.assertIn(r'for %%d in (D E F G H I J) do if exist %%d:\GR1DST.TAG set DST=%%d:\MEDIA', lines)
                    self.assertIn(r'fc /b "%DST%\TXTSETUP.OEM" "%~dp0PKG\BOOT\SETUP-NT\X86\TXTSETUP.OEM"'
                                  r' >C:\GR1\CMD.LOG 2>&1', lines)
                    self.assertIn('usb-storage,drive=stick,removable=on', args)
                    self.assertIn('-usb', args)
                else:
                    self.assertIn('set DST=A:\\', lines)
                    self.assertIn(f'file={rig.floppy},format=raw,if=floppy,index=0', args)
                    self.assertNotEqual(rig.before, rig.expected)

    def test_layout_retry_stops_at_start_marker(self):
        rig = self.stage('convert')
        proc = Mock()
        proc.poll.return_value = None
        with patch.object(rig, 'run_box') as run_box, \
                patch.object(rig, 'wait_serial', side_effect=[None, ['input'], ['begin']]) as wait, \
                patch.object(rig, 'note'), patch.object(rig, 'shot'):
            path = rig.output / 'serial-convert.log'
            rig.launch_guest(proc, path, 'convert')
        self.assertEqual([c.args[0] for c in run_box.call_args_list],
                         ['cmd /c >COM1 echo GR1 INPUT 0123456789abcdef-qwerty',
                          'cmd /c >COM1 echo GR1 INPUT 0123456789abcdef-dvorak',
                          rig.launch_line('convert')])
        self.assertEqual(wait.call_args_list[1].args,
                         (proc, path, 'GR1 INPUT 0123456789abcdef-dvorak', INPUT_SECONDS))
        wait.assert_called_with(proc, path, 'GR1 BEGIN 0123456789abcdef-convert', 120)

    def test_launch_does_not_replay_an_unacknowledged_batch(self):
        rig = self.stage('convert')
        proc = Mock()
        proc.poll.return_value = None
        with patch.object(rig, 'run_box') as run_box, \
                patch.object(rig, 'wait_serial', side_effect=[['input'], None]), \
                patch.object(rig, 'shot'):
            with self.assertRaisesRegex(RuntimeError, 'COM1 work but no batch'):
                rig.launch_guest(proc, rig.output / 'serial-convert.log', 'convert')
        self.assertEqual(run_box.call_count, 2)

    def test_partial_serial_line_is_held_back(self):
        path = self.root / 'serial.log'
        self.assertEqual(read_serial(path), [])
        path.write_bytes(b'GR1 INPUT fixture-dvorak\r\nGR1 BEGIN fixture-usb1')
        self.assertEqual(read_serial(path), ['GR1 INPUT fixture-dvorak'])
        with path.open('ab') as stream:
            stream.write(b'\r\n')
        self.assertEqual(read_serial(path)[-1], 'GR1 BEGIN fixture-usb1')

    def test_shell_taskbar_signatures(self):
        w, h = 640, 480
        bg = bytes((95, 106, 112))
        for pixels in (bytes(3 * w * h), bg * (w * h),
                       bytes((5, 45, 150)) * (w * 78) +
                       bytes((90, 124, 211)) * (w * (h - 156)) +
                       bytes((13, 60, 139)) * (w * 78)):
            self.assertFalse(shell_taskbar(q.Screen(w, h, pixels)))
        blue, green = bytes((26, 76, 214)), bytes((37, 130, 38))
        luna = bg * (w * (h - 30)) + (green * 97 + blue * (w - 97)) * 30
        self.assertTrue(shell_taskbar(q.Screen(w, h, luna)))
        edge, face, ink = bytes((242, 242, 242)), bytes((212, 208, 200)), bytes((20, 20, 20))
        classic = (bg * (w * (h - 30)) + edge * w + face * w * 8
                   + face * 12 + ink * 35 + face * (w - 47) + face * w * 20)
        self.assertTrue(shell_taskbar(q.Screen(w, h, classic)))
        for w, h in ((1024, 768), (1280, 800)):
            # A wide Start button and a foreground task cover multiple samples,
            # including the centre used by the old signature.
            middle = w // 2
            row = green * 155 + blue * (middle - 230) + ink * 150 + blue * (middle - 75)
            pixels = bg * (w * (h - 30)) + row * 30
            self.assertTrue(shell_taskbar(q.Screen(w, h, pixels)))

    def test_manifest_rejects_traversal_and_bad_records(self):
        self.assertIn('EXAMPLE DIRECTORY/FILE NAME.TXT', verify_package(self.package))
        for line in ('not a sum', 'a' * 64 + '  ../escape', 'a' * 64 + r'  C:\escape'):
            self.manifest.write_text(line, encoding='ascii')
            with self.assertRaises(ValueError):
                verify_package(self.package)

    def test_server_startup_fallback_waits_for_late_page(self):
        rig = self.stage('convert', '2003x64')
        proc = Mock()
        proc.poll.return_value = None
        for late in (False, True):
            with self.subTest(late=late):
                clock = [0]
                calls = Mock()
                with patch('run_boot.q.grab', side_effect=lambda *_: (
                            'page' if late and clock[0] == 3 else 'desktop')), \
                        patch('run_boot.server_security_updates', side_effect=lambda screen: screen == 'page'), \
                        patch('run_boot.button_focus_dots', return_value=True), \
                        patch('run_boot.time.monotonic', side_effect=lambda: clock[0]), \
                        patch('run_boot.time.sleep', side_effect=lambda n: clock.__setitem__(0, clock[0] + n)), \
                        patch('run_boot.q.send_chord', calls.key), patch('run_boot.q.write_png', calls.capture):
                    rig.finish_server_startup(proc)
                expected = [call.key(rig.qmp, 'ret'),
                            call.capture(Path(rig.shots) / 'prep-post-setup-security.png', 'page')]
                self.assertEqual(calls.mock_calls, expected if late else [])
                self.assertEqual(clock[0], 4 if late else 8)

    def test_run_field_tolerates_vertical_shift(self):
        top = 280
        ink = (250, 250, 250)
        classic = ('#####', '##..##', '##..##', '##..##',
                   '#####', '##.##', '##..##', '##...##')
        luna = ('#####', '##...#', '##...##', '##...##', '##...#',
                '#####', '##..#', '##..##', '##...##', '##....#')
        for glyph, offset, blue in ((classic, 76, (10, 45, 130)),
                                    (luna, 79, (32, 83, 220))):
            for shift in (-2, 0, 2):
                with self.subTest(offset=offset, shift=shift):
                    pixels = {(90, top + 5): blue, (250, top + 5): blue}
                    for y, row in enumerate(glyph, top):
                        for x, point in enumerate(row, 10):
                            if point == '#':
                                pixels[x, y] = ink
                    screen = Mock(w=640, h=480)
                    screen.px.side_effect = lambda x, y: pixels.get((x, y), (0, 0, 0))
                    self.assertFalse(active_prep_run(screen))
                    pixels[65, top + offset + shift] = ink
                    pixels[305, top + offset + shift] = ink
                    self.assertTrue(active_prep_run(screen))
                    pixels[250, top + 5] = (128, 128, 128)
                    self.assertFalse(active_prep_run(screen))

    def read_capture(self, path):
        sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tray'))
        try:
            from tray_check import read_png
        finally:
            sys.path.pop(0)
        png = read_png(str(path))
        rgb = bytes(channel for y in range(png.h) for x in range(png.w) for channel in png.px(x, y))
        return q.Screen(png.w, png.h, rgb)

    def fixture(self, stage, leg, name):
        path = (Path(os.environ['RDCU_BOOT_CAPTURE_ROOT']) / ('WCV1' + stage + '-stage')
                / 'results' / ('final.wininst.' + leg) / 'screens' / (name + '.png'))
        return self.read_capture(path)

    @unittest.skipUnless(os.environ.get('RDCU_BOOT_CAPTURE_ROOT'), 'RDCU_BOOT_CAPTURE_ROOT not set')
    def test_server_second_usb_start_wakes_from_captured_screen_saver(self):
        captures = Path(os.environ['RDCU_BOOT_CAPTURE_ROOT']) / 'r10-2003x64'
        saver = self.read_capture(captures / 'usb2-no-shell.png')
        desktop = self.read_capture(captures / 'r2003/screens/prep-desktop.png')
        blank = q.Screen(saver.w, saver.h, bytes(len(saver.rgb)))
        self.assertTrue(shell_taskbar(desktop))
        self.assertFalse(server_security_updates(desktop))
        rig = self.stage('convert', '2003x64')
        proc = Mock()
        proc.poll.return_value = None
        clock = [0]
        with patch('run_boot.q.grab', side_effect=[blank, saver, saver, desktop, desktop]), \
                patch('run_boot.q.send_chord') as keys, \
                patch('run_boot.time.monotonic', side_effect=lambda: clock[0]), \
                patch('run_boot.time.sleep', side_effect=lambda n: clock.__setitem__(0, clock[0] + n)):
            self.assertTrue(rig.desktop(proc, 'usb2'))
        keys.assert_called_once_with(rig.qmp, 'shift')

    @unittest.skipUnless(os.environ.get('RDCU_BOOT_CAPTURE_ROOT'), 'RDCU_BOOT_CAPTURE_ROOT not set')
    def test_saved_run_focus(self):
        for leg in ('wininst-boot-convert-xp-r8', 'wcx2-convert-xp64-r8',
                    'wcx2-convert-2003x64-r8'):
            with self.subTest(leg=leg):
                self.assertTrue(active_prep_run(self.fixture('i', leg, 'prep-batch-focus')))
        for stage, leg in (('g', 'wcx2-convert-2003x64-r7'),
                           ('j', 'wininst-boot-convert-2000-r9'),
                           ('j', 'wininst-boot-convert-xp-r9')):
            with self.subTest(leg=leg):
                self.assertTrue(active_prep_run(self.fixture(stage, leg, 'prep-run-focused')))
        for stage, leg in (('g', 'wcx2-convert-xp64-r7'), ('e', 'wcx2-convert-2003x64-r5')):
            for layout in ('dvorak', 'qwerty'):
                with self.subTest(leg=leg, layout=layout):
                    self.assertFalse(active_prep_run(self.fixture(stage, leg, 'prep-launch-' + layout)))

    @unittest.skipUnless(os.environ.get('RDCU_BOOT_CAPTURE_ROOT'), 'RDCU_BOOT_CAPTURE_ROOT not set')
    def test_windows2000_restart_prompt_defers_and_rechecks_run(self):
        rig = self.stage('convert', '2000')
        proc = Mock()
        proc.poll.return_value = None
        prompt = self.fixture('i', 'wininst-boot-convert-2000-r8', 'prep-focus-qwerty')
        self.assertTrue(windows2000_restart_prompt(
            self.fixture('i', 'wininst-boot-convert-2000-r8', 'prep-focus-dvorak')))
        visible_run = self.fixture('j', 'wininst-boot-convert-2000-r9', 'prep-run-focused')
        self.assertTrue(windows2000_restart_prompt(prompt))
        self.assertFalse(windows2000_no_focused(prompt))
        self.assertFalse(active_prep_run(prompt))
        # Move the captured focus dots from Yes to No in the post-Tab frame.
        no = Mock(w=prompt.w, h=prompt.h, rgb=prompt.rgb)
        no.px.side_effect = lambda x, y: prompt.px(x - 81 if y == 428 and 523 <= x < 539 else x, y)
        calls = Mock()
        with patch('run_boot.q.grab', side_effect=[prompt, no, visible_run, visible_run,
                                                  visible_run, visible_run]), \
                patch('run_boot.q.send_chord', calls.key), patch('run_boot.q.send_text', calls.text), \
                patch('run_boot.q.write_png'), patch('run_boot.time.sleep'):
            self.assertTrue(rig.prep_run_box(proc, 'proof'))
        self.assertEqual(calls.mock_calls, [
            call.key(rig.qmp, 'tab'), call.key(rig.qmp, 'ret'),
            call.key(rig.qmp, 'home'), call.key(rig.qmp, 'shift-end'),
            call.text(rig.qmp, 'proof', rig.layout), call.key(rig.qmp, 'ret'),
        ])
        with patch('run_boot.q.grab', return_value=prompt), patch('run_boot.q.send_chord') as keys, \
                patch('run_boot.q.send_text') as typed, patch('run_boot.q.write_png'), \
                patch('run_boot.time.sleep'):
            with self.assertRaisesRegex(RuntimeError, 'No button did not take focus'):
                rig.prep_run_box(proc, 'proof')
        keys.assert_called_once_with(rig.qmp, 'tab')
        typed.assert_not_called()

    @unittest.skipUnless(os.environ.get('RDCU_BOOT_CAPTURE_ROOT'), 'RDCU_BOOT_CAPTURE_ROOT not set')
    def test_server_post_setup_finish_precedes_run(self):
        rig = self.stage('convert', '2003x64')
        proc = Mock()
        proc.poll.return_value = None
        startup = self.fixture('i', 'wcx2-convert-2003x64-r8', 'prep-desktop')
        inactive = self.fixture('i', 'wcx2-convert-2003x64-r8', 'prep-batch-focus')
        closed = q.Screen(1024, 768, bytes(1024 * 768 * 3))
        self.assertTrue(server_security_updates(startup))
        self.assertTrue(server_security_updates(inactive))
        calls = Mock()
        calls.focus.return_value = True
        with patch('run_boot.q.grab', side_effect=[closed, startup, closed]), \
                patch('run_boot.q.send_chord', calls.key), patch('run_boot.q.write_png'), \
                patch('run_boot.time.sleep'), patch.object(rig, 'prep_run_box', calls.focus), \
                patch.object(rig, 'wait_serial', return_value=['proof']):
            rig.launch_guest(proc, rig.output / 'serial-prep.log', 'prep')
        self.assertEqual(calls.mock_calls[:2], [call.key(rig.qmp, 'ret'), call.key(rig.qmp, 'meta_l-m')])
        self.assertEqual(calls.mock_calls[2][0], 'focus')
        with patch('run_boot.q.grab', return_value=inactive), patch('run_boot.q.send_chord') as keys, \
                patch('run_boot.q.write_png'):
            with self.assertRaisesRegex(RuntimeError, 'Finish is not focused'):
                rig.finish_server_startup(proc)
        keys.assert_not_called()


if __name__ == '__main__':
    unittest.main()
