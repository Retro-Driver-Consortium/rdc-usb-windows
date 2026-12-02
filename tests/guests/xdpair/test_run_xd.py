"""Check every X28 launch pair and its ordered QMP requests offline."""
from contextlib import redirect_stderr, redirect_stdout
import io
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from unittest import mock

import run_xd as runner
from xd_eval import NEAR_UUID


ONCE = 'pdf=icm-event code=6 nth=1 act=drop'
REPEAT = 'pdf=icm-event code=6 nth=1 repeat=on act=drop'
DROPS = ('pdf=xdomain-resp dw=3:0x9e588f79 nth=1 act=poke=1:2;'
         'pdf=xdomain-resp dw=3:0x9e588f79 nth=2 act=poke=3:0;'
         'pdf=xdomain-resp dw=3:0x9e588f79 nth=3 repeat=on act=trunc=16')
LOGIN = 'pdf=xdomain-resp dw=15:1 nth=1 act=poke=16:0x7abcdef1'

START = ('near start ', {'execute': 'cont'})


def arm(phase, rule):
    return (f'near {phase} ', {'execute': 'qom-set', 'arguments': {
        'path': '/machine/peripheral/u4', 'property': 'x-reply-faults', 'value': rule,
    }})


REPLUG = [
    ('far unplug after clean baseline ', {'execute': 'qom-set', 'arguments': {
        'path': '/machine/peripheral/xd0', 'property': 'plugged', 'value': False,
    }}),
    ('far replug after unplug interval ', {'execute': 'qom-set', 'arguments': {
        'path': '/machine/peripheral/xd0', 'property': 'plugged', 'value': True,
    }}),
]


class LaunchPlanTest(unittest.TestCase):
    def plan(self, leg, *options, dry_run=True, succeeds=True):
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / 'never created'
            args = [leg, '--bios', 'fake bios', '--near-disk', 'xp,base.qcow2',
                    '--near-package', 'fake package', '--alpine-iso', 'alpine,copy.iso',
                    '--alpine-kernel', 'vmlinuz-lts',
                    '--alpine-initrd', 'initramfs-lts', '--out', str(out), *options]
            if dry_run:
                args.append('--dry-run')
            stream = io.StringIO()
            with (redirect_stdout(stream), redirect_stderr(io.StringIO()),
                  mock.patch.object(subprocess, 'Popen', side_effect=AssertionError),
                  mock.patch('socket.socket', side_effect=AssertionError)):
                if succeeds:
                    self.assertEqual(runner.main(args), 0)
                else:
                    with self.assertRaises(SystemExit) as result:
                        runner.main(args)
                    self.assertEqual(result.exception.code, 2)
                    self.assertEqual(stream.getvalue(), '')
            self.assertFalse(out.exists())
            return out, stream.getvalue().splitlines()

    def check_pair(self, lines, folder, link, hold, plugged):
        far, near = lines
        for command, side, qmp in ((far, 'far', 47391), (near, 'near', 47393)):
            self.assertTrue(command.startswith(side + ' ' + str(Path(runner.QEMU))))
            self.assertIn('-L "fake bios" -accel whpx -smp 2 -m 1024 -nic none', command)
            self.assertIn(f'-monitor none -qmp tcp:127.0.0.1:{qmp},server=on,wait=off', command)
            self.assertIn(f'-device usb4-xdomain,id=xd0,host=u4,port=1,chardev=xdc,plugged={plugged}', command)
            self.assertIn('-trace usb4_xd_* -trace usb4_ctl_* -trace usb4_host_data* '
                          '-trace usb4_host_e2e -trace usb4_hotplug* -trace usb4_icm_* '
                          '-trace usb4_fault_*', command)
            self.assertTrue(command.endswith('-D ' + subprocess.list2cmdline(
                [str(folder / f'{side}-trace.log')])))
        self.assertIn('-machine q35 -display none -kernel vmlinuz-lts -initrd initramfs-lts', far)
        self.assertIn('-append "modules=loop,squashfs,sd-mod,usb-storage '
                      'console=ttyS0,115200 thunderbolt.dyndbg=+p thunderbolt_net.dyndbg=+p"', far)
        self.assertIn('-drive file=alpine,,copy.iso,media=cdrom,readonly=on', far)
        self.assertIn('-serial tcp:127.0.0.1:47392,server=on,wait=off', far)
        self.assertIn('-device usb4-host,id=u4,bus=pcie.0,addr=4.0,profile=usb4-generic', far)
        self.assertNotIn('x-xd-fw-', far)
        self.assertIn('-chardev socket,id=xdc,host=127.0.0.1,port=47390,server=on,wait=off', far)
        self.assertIn('-chardev socket,id=xdc,host=127.0.0.1,port=47390,reconnect-ms=1000', near)
        self.assertIn('-machine q35,sata=off -display sdl -S -rtc base=localtime -snapshot', near)
        for setting in ('ICH9-LPC.acpi-pci-hotplug-with-bridge-support=off',
                        'q35-pcihost.pci-hole64-size=0'):
            self.assertIn('-global ' + setting, near)
            self.assertNotIn('-global ' + setting, far)
        self.assertIn('-drive if=none,id=os,format=qcow2,file=xp,,base.qcow2', near)
        self.assertIn('file=fat:16:' + str(folder / 'medium'), near)
        self.assertIn('-device ide-hd,drive=md0,bus=pide.0,unit=1', near)
        self.assertNotIn('file=fat:16:', far)
        for device in (
            'piix3-ide,id=pide,bus=pcie.0,addr=0x1e',
            'ide-hd,drive=os,bus=pide.0,unit=0,bootindex=0,lcyls=1024,lheads=255,lsecs=63',
            'usb4-tunnel-port,id=tbrp,bus=pcie.0,addr=0x8.0,chassis=1,slot=1,usb4-dvsec=off',
            'usb4-tb3-usp,id=tbusp,bus=tbrp',
            'usb4-tb3-dsp,id=tbd0,bus=tbusp,addr=0.0,chassis=2,slot=0',
            'usb4-tb3-tunnel-dsp,id=tp0,bus=tbusp,addr=1.0,chassis=3,slot=1',
            'usb4-tb3-dsp,id=tbd2,bus=tbusp,addr=2.0,chassis=4,slot=2',
            'usb4-tb3-xhci,id=tbxhci,bus=tbd2,addr=0.0',
            'usb4-host,id=u4,bus=tbd0,addr=0.0,tunnel-port=tp0,'
            f'profile=tb3-alpine-ridge,xhci=tbxhci,uuid={NEAR_UUID}'
            f',x-xd-fw-link={link},x-xd-fw-hold={hold}',
        ):
            self.assertIn(f'-device {device}', near)
        for option, filename in (('-serial', 'near-serial.log'), ('-debugcon', 'debugcon.log')):
            self.assertIn(option + ' ' + subprocess.list2cmdline(['file:' + str(folder / filename)]),
                          near)
        self.assertIn('-global isa-debugcon.iobase=0xe9', near)

    def test_pair_and_ordered_qmp_for_every_leg(self):
        matrix = {
            'X28.3v1': [('rediscover-v1', 'on', 'off', [START, arm('after clean baseline', ONCE), *REPLUG])],
            'X28.3v2': [('rediscover-v2', 'on', 'off', [START, arm('after clean baseline', REPEAT), *REPLUG])],
            'X28.5': [('rediscover-v2', 'on', 'off', [START, arm('after clean baseline', REPEAT), *REPLUG])],
            'X28.4': [
                ('uuid-cached', 'off', 'off', [START, arm('after clean baseline', REPEAT), *REPLUG]),
                ('uuid-cold', 'off', 'off', [arm('before cont', REPEAT), START,
                    ('far plug after XP readiness ', REPLUG[1][1])]),
            ],
            'X28.6': [('teardown', 'on', 'on', [START, *REPLUG])],
            'X28.1': [('drops', 'on', 'off', [arm('before cont', DROPS), START])],
            'X28.2': [('login-id', 'on', 'off', [arm('before cont', LOGIN), START])],
        }
        for leg, cases in matrix.items():
            with self.subTest(leg=leg):
                out, lines = self.plan(leg)
                for case, link, hold, requests in cases:
                    self.assertEqual(lines[0], f'{leg} {case}')
                    plugged = 'off' if case == 'uuid-cold' else 'on'
                    self.check_pair(lines[1:3], out / case, link, hold, plugged)
                    count = 3 + len(requests)
                    actual = []
                    for line in lines[3:count]:
                        phase, payload = line.split('{', 1)
                        actual.append((phase, json.loads('{' + payload)))
                    self.assertEqual(actual, requests)
                    lines = lines[count:]
                self.assertEqual(lines, [])

    def test_custom_launch_options(self):
        _, lines = self.plan('X28.6', '--qemu', 'custom qemu.exe', '--port', '65532',
                             '--near-format', 'raw', '--display', 'none')
        far, near = lines[1:3]
        self.assertTrue(far.startswith('far "custom qemu.exe" '))
        self.assertTrue(near.startswith('near "custom qemu.exe" '))
        self.assertIn('port=65532', far)
        self.assertIn('port=65532', near)
        self.assertIn('-qmp tcp:127.0.0.1:65533', far)
        self.assertIn('-serial tcp:127.0.0.1:65534', far)
        self.assertIn('-qmp tcp:127.0.0.1:65535', near)
        self.assertIn('format=raw', near)
        self.assertIn('-display none', near)

    def test_rejects_invalid_invocations(self):
        self.plan('X28.6', dry_run=False, succeeds=False)
        self.plan('X28.6', '--port', '1023', succeeds=False)
        self.plan('X28.6', '--port', '65533', succeeds=False)
        self.plan('X28.7', succeeds=False)


@unittest.skipUnless(shutil.which('powershell'), 'Windows PowerShell required')
class QueueWrapperTest(unittest.TestCase):
    wrapper = Path(__file__).with_name('x28-leg.ps1').resolve()

    def invoke(self, leg, *, job='xp-x28.1-x28.2', path=None, stub=None, dry_run=True):
        env = dict(os.environ, GUESTQ_ID=job, GUESTQ_MACHINE='local', GUESTQ_PORTBASE='47390')
        if path is not None:
            env['PATH'] = path
        args = [shutil.which('powershell'), '-NoProfile', '-ExecutionPolicy', 'Bypass']
        if stub is None:
            args += ['-File', str(self.wrapper), '-Leg', leg, '-DryRun']
        else:
            invocation = f"& '{self.wrapper.as_posix()}' -Leg '{leg}'"
            if dry_run:
                invocation += ' -DryRun'
            args += ['-Command', stub + '; ' + invocation + '; exit $LASTEXITCODE']
        return subprocess.run(args, env=env, capture_output=True, text=True, timeout=20)

    def test_combined_legs_get_distinct_output_roots(self):
        result = self.invoke('X28.1,X28.2')
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn(r'\x28\xp-x28.1-x28.2\X28.1\drops\far-trace.log', result.stdout)
        self.assertIn(r'\x28\xp-x28.1-x28.2\X28.2\login-id\far-trace.log', result.stdout)
        result = self.invoke('X28.3v2,X28.5', job='xp-x28-aliases')
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        for leg in ('X28.3v2', 'X28.5'):
            self.assertIn(rf'\x28\xp-x28-aliases\{leg}\rediscover-v2\far-trace.log', result.stdout)
        result = self.invoke('X28.4', job='xp-x28.4')
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn(r'\x28\xp-x28.4\X28.4\uuid-cached\far-trace.log', result.stdout)
        self.assertIn(r'\x28\xp-x28.4\X28.4\uuid-cold\far-trace.log', result.stdout)

    def check_private_xp_copy(self, *legs):
        stub = """
function Test-Path { $true }
function New-Item {
    $script:stagedRoot = $args[-1]
    Write-Host "mkdir $stagedRoot"
}
function Copy-Item { Write-Host "copy $($args[1]) $($args[3])" }
function python {
    $disk = $args[[array]::IndexOf($args, '--near-disk') + 1]
    $out = $args[[array]::IndexOf($args, '--out') + 1]
    if ($out -eq $stagedRoot) { throw 'Output root was already staged.' }
    Write-Host "$($args[2]) $disk $out"
    Set-Variable -Scope 1 -Name LASTEXITCODE -Value 0
}
"""
        root = 'E:/rdc-usb-vm/x98simg4'
        job_id = 'xp-' + '-'.join(legs).lower()
        job = f'{root}/x28/{job_id}'
        private = f'{job}/xp-base.qcow2'
        launches = [f'{leg} {private} {job}/{leg}' for leg in legs]
        dry = self.invoke(','.join(legs), job=job_id, stub=stub)
        self.assertEqual(dry.returncode, 0, dry.stdout + dry.stderr)
        self.assertEqual(dry.stdout.splitlines(), launches)
        live = self.invoke(','.join(legs), job=job_id, stub=stub, dry_run=False)
        self.assertEqual(live.returncode, 0, live.stdout + live.stderr)
        self.assertEqual(live.stdout.splitlines(),
                         [f'mkdir {job}', f'copy {root}/bases/xp-sp3-x28.qcow2 {private}', *launches])

    def test_private_xp_copy_is_staged_once_and_used_by_both_legs(self):
        self.check_private_xp_copy('X28.1', 'X28.2')

    def test_single_live_leg_uses_an_uncreated_output_root(self):
        self.check_private_xp_copy('X28.6')

    def test_invalid_output_components_are_rejected(self):
        for leg, job, error in (('X28.1,../X28.2', 'xp-x28', 'Invalid X28 leg'),
                                ('X28.1,X28.1', 'xp-x28', 'may be listed once'),
                                ('X28.6', r'..\elsewhere', 'Invalid GUESTQ_ID'),
                                ('X28.6', 'CON.log', 'Invalid GUESTQ_ID')):
            with self.subTest(leg=leg, job=job):
                result = self.invoke(leg, job=job)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(error, result.stderr)
                self.assertEqual(result.stdout, '')

    def test_python_launch_failure_yields_rig(self):
        result = self.invoke('X28.6', path='')
        self.assertEqual(result.returncode, 3, result.stdout + result.stderr)
        self.assertIn('X28.6: NOT READ (RIG)', result.stdout)

    def test_interpreter_without_status_does_not_reuse_previous_exit(self):
        result = self.invoke('X28.1,X28.2', stub="""
function python {
    if ($args[2] -eq 'X28.1') {
        Set-Variable -Scope 1 -Name LASTEXITCODE -Value 0
    }
}
""")
        self.assertEqual(result.returncode, 3, result.stdout + result.stderr)
        self.assertNotIn('X28.1: NOT READ', result.stdout)
        self.assertIn('X28.2: NOT READ (RIG) - Python did not return an exit status', result.stdout)

    def test_combined_legs_preserve_measured_failure(self):
        result = self.invoke('X28.1,X28.2', stub="""
function python {
    $status = if ($args[2] -eq 'X28.1') { 2 } else { 3 }
    Set-Variable -Scope 1 -Name LASTEXITCODE -Value $status
}
""")
        self.assertEqual(result.returncode, 2, result.stdout + result.stderr)


if __name__ == '__main__':
    unittest.main()
