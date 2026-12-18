"""Host self-test of run_f6install.py (no QEMU, no guest): python selftest.py"""

import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_f6install as r   # noqa: E402

fails = []
n = [0]


def check(ok, what):
    n[0] += 1
    if not ok:
        fails.append(what)
        print('FAIL', what)


def screen(*lines):
    return list(lines) + [''] * 5


check(r.install_screen(screen('Windows XP Professional Setup', 'Setup is copying files...')) == 'copying', 'copying')
check(r.install_screen(screen('Setup is creating a list of files to be copied...')) == 'listing', 'listing')
check(r.install_screen(screen('Please wait while Setup formats the partition', 'C: Partition1')) == 'formatting',
      'formatting')
check(r.install_screen(screen('The partition you selected is not formatted.',
                              'Format the partition using the NTFS file system (Quick)',
                              'ENTER=Continue  ESC=Cancel')) == 'format', 'format question')
check(r.install_screen(screen('The following list shows the existing partitions and',
                              'unpartitioned space on this computer.')) == 'partitions', 'partitions')
check(r.install_screen(screen('This portion of Setup has completed successfully.',
                              'To restart your computer, press ENTER.')) == 'restart', 'restart')
check(r.install_screen(screen('Welcome to Setup')) is None, 'other screens: None')
check(r.usb_only_disks(['8189 MB Disk 0 at Id 0 on bus 0 on atapi [MBR]',
                        '4096 MB Disk 1 at Id 0 on bus 0 on rdcuxhci [MBR]']) == [
    '4096 MB Disk 1 at Id 0 on bus 0 on rdcuxhci [MBR]'], 'a disk not on atapi')


def partition_cells(ide_header, usb_header, selected, usb_first=False):
    rows = [(ide_header, 'Unpartitioned space                         8189 MB'),
            (usb_header, 'C:  FAT (QEMU VVFAT)                        504 MB')]
    if usb_first:
        rows.reverse()
    text = ['The following list shows the existing partitions and', '']
    for header, entry in rows:
        text.extend([header, '', entry, ''])
    text.append('ENTER=Install   F3=Quit')
    return [(row, bytes([0x71 if i in (selected, 10) else 0x17]) * len(row))
            for i, row in enumerate(text)]


for ide, usb in (
    ('8190 MB Disk 0 at Id 0 on bus 0 on atapi', '504 MB Disk on unknown adapter'),
    ('8190 MB Disk 0 at Id 0 on bus 0 on atapi [MBR]', '504 MB Disk on disk [MBR]'),
):
    check(r.ide_partition_action(partition_cells(ide, usb, 8)) == ('up', 4), 'move from USB to IDE')
    check(r.ide_partition_action(partition_cells(ide, usb, 4, usb_first=True)) == ('down', 8),
          'move from USB to IDE when the USB disk is first')
    check(r.ide_partition_action(partition_cells(ide, usb, 4)) == ('ret', 4), 'Enter selects IDE free space')
    check(r.ide_partition_action(partition_cells(ide, usb, None)) == (None, None),
          'ambiguous selection never presses Enter')
    check(r.ide_partition_action(partition_cells('8190 MB Disk on disk [MBR]', usb, 4)) == (None, None),
          'an unpartitioned USB disk is not taken for IDE')

xp_found = (r'#I022 Found "PCI\VEN_1B36&DEV_000D" in C:\WINDOWS\inf\oem0.inf; '
            'Device: "USB 3 Controller (Red Hat QEMU xHCI) (RDC)"; '
            'Driver: "USB 3 Controller (Red Hat QEMU xHCI) (RDC)"; '
            'Provider: "Retro Driver Consortium"; Mfg: "Retro Driver Consortium"; Section name: "Xhci.Dev5".')
xp_oem = r'#I063 Selected driver installs from section [Xhci.Dev5] in "C:\windows\inf\oem0.inf".'
xp_complete = (r'#I121 Device install of "PCI\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01\3&267A616A&0&18" '
               'finished successfully.')
win2k_found = (r'Found PCI\VEN_1B36&DEV_000D in C:\WINNT\inf\oem0.inf; '
               'Device: USB 3 Controller (Red Hat QEMU xHCI) (RDC); '
               'Driver: USB 3 Controller (Red Hat QEMU xHCI) (RDC); '
               'Provider: Retro Driver Consortium; Mfg: Retro Driver Consortium; Section: Xhci.Dev')
win2k_oem = r'Selected driver installs from section Xhci.Dev in C:\winnt\inf\oem0.inf.'
win2k_complete = r'Device install finished successfully (PCI\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01\2&EBB567F&0&18).'
for guest, found, selected, complete in (
    ('XP', xp_found, xp_oem, xp_complete),
    ('Windows 2000', win2k_found, win2k_oem, win2k_complete),
):
    rows = [found, selected, complete]
    check(r.offline.setupapi_evidence('\n'.join(['[Driver Install]'] + rows)) == rows,
          guest + ': selected OEM INF and completed controller operation')
    other_inf = found.replace('oem0.inf', 'oem1.inf')
    other_provider = found.replace('Retro Driver Consortium', 'Other', 1)
    check(not r.offline.setupapi_evidence('\n'.join((other_inf, other_provider, selected, complete))),
          guest + ': RDC provider belongs to a different INF')
    class_found = found.replace(r'PCI\VEN_1B36&DEV_000D', r'PCI\CC_0C0330')
    other_hardware = r'Searching for hardware ID(s): pci\ven_1b36&dev_0001&subsys_11001af4'
    class_compatible = r'Searching for compatible ID(s): pci\cc_0c0330,pci\cc_0c03'
    check(not r.offline.setupapi_evidence(
        '\n'.join((other_hardware, class_compatible, class_found, selected, complete))),
        guest + ': a class candidate from a search for another device cannot bind the controller')

xp64_hardware = (r'#-019 Searching for hardware ID(s): pci\ven_1b36&dev_000d&subsys_11001af4&rev_01,'
                 r'pci\ven_1b36&dev_000d&cc_0c0330')
xp64_compatible = (r'#-018 Searching for compatible ID(s): pci\ven_1b36&dev_000d,'
                   r'pci\cc_0c0330,pci\cc_0c03')
xp64_found = xp_found.replace(r'PCI\VEN_1B36&DEV_000D', r'PCI\CC_0C0330').replace(
    'USB 3 Controller (Red Hat QEMU xHCI)', 'USB 3 Controller')
xp64_rows = (xp64_hardware, xp64_compatible, xp64_found, xp_oem, xp_complete)
check(r.offline.setupapi_evidence('\n'.join(xp64_rows)) == list(xp64_rows),
      'XP x64: the selected OEM INF matches a searched compatible ID')
for rows, reason in (
    ((xp64_hardware.replace('dev_000d', 'dev_0001'),) + xp64_rows[1:],
     'the searched hardware IDs belong to another device'),
    ((xp64_hardware, xp64_compatible.replace(r'pci\cc_0c0330,', '')) + xp64_rows[2:],
     'the class ID is absent from the search'),
    (xp64_rows[:3] + (xp_oem.replace('oem0.inf', 'oem1.inf'), xp_complete),
     'the class candidate belongs to a different INF'),
    (xp64_rows[2:], 'a class candidate without a search cannot bind the controller'),
):
    check(not r.offline.setupapi_evidence('\n'.join(rows)), 'XP x64: ' + reason)

win2k_installed = (r'An unsigned or incorrectly signed driver (C:\WINNT\OemDir\rdcuxhci.sys) '
                   'was installed for USB 3 Controller (Red Hat QEMU xHCI) (RDC).')
check(not r.offline.setupapi_evidence('\n'.join((win2k_found, win2k_oem, win2k_installed))),
      'Windows 2000: a signing message precedes device completion')
check(not r.offline.setupapi_evidence('\n'.join((win2k_installed, win2k_complete))),
      'Windows 2000: completion requires a driver binding')
check(not r.offline.setupapi_evidence('\n'.join((win2k_found, win2k_oem,
                                               win2k_complete.replace('DEV_000D', 'DEV_0001')))),
      'Windows 2000: an unrelated device completion is not xHCI evidence')
xp_selected = r'#I063 Selected driver installs from section [Xhci.Dev5] in "C:\WINDOWS\OemDir\rdcuxhci.inf".'
check(not r.offline.setupapi_evidence(xp_selected + '\n[other install]\n' + xp_complete),
      'unrelated install transaction cannot provide a success')
check(not r.offline.setupapi_evidence(xp_selected + '\n' + xp_complete.replace('finished successfully', 'failed')),
      'an xHCI install failure is not evidence of success')
check(not r.offline.setupapi_evidence(xp_selected + '\n' + xp_complete.replace('DEV_000D', 'DEV_0001')),
      'an unrelated device completion is not xHCI evidence')
check(not r.offline.setupapi_evidence(xp_selected + '\n' + xp_complete + '\nDevice install failed'),
      'an explicit failure disqualifies the transaction')
check(r.offline.setupapi_evidence(xp_selected + '\n' + xp_complete) == [xp_selected, xp_complete],
      'XP: selected driver INF and completed controller operation')
xp_service = '#I123 Device service: "rdcuxhci"'
check(r.offline.setupapi_evidence(xp_service + '\n' + xp_complete) == [xp_service, xp_complete],
      'XP: RDC controller service and completed controller operation')
other_service = xp_service.replace('rdcuxhci', 'otherxhci')
for services in ((other_service,), (xp_service, other_service)):
    rows = (*xp64_rows[:-1], *services, xp_complete)
    check(not r.offline.setupapi_evidence('\n'.join(rows)),
          'XP x64: a conflicting service overrides the selected OEM INF')
    check(not r.offline.setupapi_evidence('\n'.join((*xp64_rows, '[Driver Install]', *rows))),
          'XP x64: a successful reinstall with a conflicting service supersedes RDC')
xp_other_inf = xp_selected.replace('rdcuxhci.inf', 'usbxhci.inf')
xp_rdc_install = (xp_selected, xp_complete)
other_complete = xp_complete.replace('DEV_000D', 'DEV_0001')
for rows, why in (
    ((xp_other_inf, xp_complete, xp_selected, other_complete),
     "a later device's INF does not bind the controller"),
    ((xp_selected, other_complete, xp_complete),
     "a previous device's completion consumes its selection"),
    ((xp_other_inf, xp_selected, xp_complete),
     'conflicting selections leave the binding ambiguous'),
    ((xp_selected, r'#I123 Doing full install of "PCI\VEN_1B36&DEV_0001".', xp_complete),
     'the install start identifies another device'),
    ((xp_other_inf, xp_complete, xp_service, other_complete),
     "a later device's service does not bind the controller"),
):
    check(not r.offline.setupapi_evidence('\n'.join(('[Driver Install]', *rows))), 'XP: ' + why)
rows = (xp_selected, xp_complete, xp_other_inf, other_complete)
check(r.offline.setupapi_evidence('\n'.join(('[Driver Install]', *rows))) == list(xp_rdc_install),
      "XP: a later device's binding does not replace the controller's")
for completion, want, why in (
    (xp_complete.lower(), [], 'later successful binding to another INF supersedes RDC'),
    (xp_complete.replace('&0&18', '&0&19'), list(xp_rdc_install), 'another instance keeps its own binding'),
    (xp_complete.replace('finished successfully', 'failed'), list(xp_rdc_install),
     'a failed reinstall keeps the last successful binding'),
):
    rows = (*xp_rdc_install, '[Driver Install]', xp_other_inf, completion)
    check(r.offline.setupapi_evidence('\n'.join(rows)) == want, 'XP: ' + why)
other_id = r'PCI\VEN_1B36&DEV_0001\3&267A616A&0&18'
other_start = '#I123 Doing full install of "%s".' % other_id
other_failure = '#E122 Device install failed. Error 0xe0000219.'
named_failure = '#E122 Device install of "%s" failed.' % other_id
null_start = '#I125 Installing NULL driver for "%s".' % other_id
controller_null_start = null_start.replace(other_id, xp_complete.split('"')[1])
for before in ((), xp_rdc_install):
    rows = (*before, '[Driver Install]', xp_selected, controller_null_start, xp_complete)
    check(not r.offline.setupapi_evidence('\n'.join(rows)),
          'XP: successful NULL driver install supersedes an RDC selection and any prior binding')
rows = (*xp_rdc_install, '[Driver Install]', xp_selected, controller_null_start, other_failure)
check(r.offline.setupapi_evidence('\n'.join(rows)) == list(xp_rdc_install),
      'XP: failed NULL driver install preserves the prior RDC binding')
for failure in ((other_start, other_failure), (null_start, other_failure), (named_failure,)):
    rows = (*xp_rdc_install, '[Driver Install]', xp_other_inf, xp_complete, *failure)
    check(not r.offline.setupapi_evidence('\n'.join(rows)),
          'XP: a subsequent unrelated failure cannot hide a successful non-RDC rebind')
    rows = ('[Driver Install]', *xp_rdc_install, *failure)
    check(r.offline.setupapi_evidence('\n'.join(rows)) == list(xp_rdc_install),
          'XP: a subsequent unrelated failure cannot hide a successful RDC binding')
rows = ('[Driver Install]', other_start, xp_other_inf, other_failure, *xp_rdc_install)
check(r.offline.setupapi_evidence('\n'.join(rows)) == list(xp_rdc_install),
      'XP: a preceding failed operation cannot contaminate the next binding')
win2k_other = win2k_complete.replace('DEV_000D', 'DEV_0001')
check(not r.offline.setupapi_evidence('\n'.join(
    ('[Driver Install]', win2k_oem, win2k_complete, xp_selected, win2k_other))),
    'Windows 2000: a later selection under the same header cannot bind the controller')
win2k_rebind = (win2k_found, win2k_oem, win2k_complete, '[Driver Install]',
                win2k_oem.replace('oem0.inf', 'oem1.inf'), win2k_complete)
check(not r.offline.setupapi_evidence('\n'.join(win2k_rebind)),
      'Windows 2000: later successful binding to another INF supersedes RDC')
xp_actual = r'#I023 Actual install section: [Xhci.Dev5]. Rank: 0. File: C:\WINDOWS\OemDir\rdcuxhci.inf'
win2k_inf = r'Install section [Xhci.Dev5] from C:\WINNT\OemDir\rdcuxhci.inf'
for row in (xp_actual, win2k_inf):
    check(not r.offline.setupapi_evidence('\n'.join((row, xp_other_inf, xp_complete))),
          'an install section from another INF does not show which driver was selected')
xp_candidate = r'#I022 Found "PCI\VEN_1B36&DEV_000D" in C:\WINDOWS\OemDir\rdcuxhci.inf.'
xp_copy = r'#I120 Copied C:\WINDOWS\OemDir\rdcuxhci.sys to C:\WINDOWS\system32\drivers\rdcuxhci.sys.'
check(not r.offline.setupapi_evidence('\n'.join((xp_candidate, xp_other_inf, xp_complete))),
      'XP: an RDC INF candidate with a different selected INF is rejected')
check(not r.offline.setupapi_evidence('\n'.join((xp_other_inf, xp_copy, xp_complete))),
      'XP: an RDC file copy with a different selected INF is rejected')
check(r.offline.stop_details(['STOP: c000026c {Unable to Load Device Driver}']) == {'code': 'c000026c'},
      'issue 0044: the NTSTATUS STOP heading')
check(r.offline.stop_details(['*** STOP: 0xC000026C (0x00000000)']) == {'code': 'c000026c'},
      'issue 0044: STOP with hex prefix and upper case')
check(r.offline.stop_details(['*** STOP: 0x0000007B (0xC000026C)']) == {'code': '0000007b'},
      'a STOP parameter is not the stop code')
check(r.offline.stop_details(['The log mentioned c000026c']) is None, 'no STOP heading')

def flat(rgb, w=64, h=48, text=None):
    px = bytearray(bytes(rgb) * (w * h))
    if text:
        for i in range(0, len(px) // 10, 3):
            px[i:i + 3] = bytes(text)
    return r.q.Screen(w, h, bytes(px))


# XP's graphical STOP screen, white text on (0, 0, 128) (the colours of the
# smoke's stage2-001.png); graphical Setup's blue (78, 111, 214); black.
check(r.stop_blue(flat([0, 0, 128], text=[255, 255, 255])), 'graphical STOP screen: blue')
check(not r.stop_blue(flat([78, 111, 214])), 'graphical Setup blue: not a STOP screen')
check(not r.stop_blue(flat([0, 0, 0])), 'black: not a STOP screen')
check(not r.stop_blue(None), 'no screen: not a STOP screen')
check(r.stage2_verdict(3, True, 0) == ('PASS', None), 'stage 2: changing screens and the trace pass')
check(r.stage2_verdict(3, True, 1)[0] == 'NOT READ', 'stage 2: a dump not taken or read never passes')
check(r.stage2_verdict(1, True, 0)[0] == 'FAIL', 'stage 2: one screen throughout fails')
check(r.stage2_verdict(3, False, 0)[0] == 'NOT READ', 'stage 2: no trace line is not read')


def kept(fail_png, fail_copy):
    """keep_dump in a folder of its own, with the PNG writer and the copy
    made to fail as asked: the name it returns and whether that file holds
    the judged pixels."""
    import shutil
    import tempfile
    d = tempfile.mkdtemp(prefix='f6i-')
    scr = flat([0, 0, 128])
    ppm = os.path.join(d, 'stage2.ppm')
    with open(ppm, 'wb') as f:
        f.write(b'P6 %d %d 255\n' % (scr.w, scr.h) + scr.rgb)
    saved = r.q.write_png, r.shutil.copyfile

    def fail(*args):
        raise OSError('planted')
    try:
        if fail_png:
            r.q.write_png = fail
        if fail_copy:
            r.shutil.copyfile = fail
        name = r.keep_dump(d, 7, ppm, scr)
    finally:
        r.q.write_png, r.shutil.copyfile = saved
    path = os.path.join(d, name)
    same = os.path.exists(path) and (name.endswith('.png') or r.q.read_ppm(path).rgb == scr.rgb)
    shutil.rmtree(d)
    return name, same


check(kept(False, False) == ('stage2-007.png', True), 'dump kept as its PNG')
check(kept(True, False) == ('stage2-007.ppm', True), 'PNG not written: the PPM copy holds the judged pixels')
check(kept(True, True) == ('stage2.ppm', True), 'neither written: the judged PPM itself is named')


class A(object):
    pass


a = A()
a.guest, a.mode, a.work, a.qemu, a.port = 'xp', 'install', os.path.join(HERE, 'w'), 'qemu-system-x86_64', 48780
a.cd, a.usb_mb = 'cd.iso', 4096
i = r.Install(a)
i.disk, i.floppy = 'usb.qcow2', 'f6.img'
s1, s2 = i.args(), i.args2()
check(not any('ide-hd' in x for x in s1 + s2) and not any('if=ide,index=0' in x for x in s1 + s2),
      'no IDE disk')
check(any('media=cdrom' in x for x in s1) and not any('media=cdrom' in x for x in s2), 'the CD in stage 1 only')
check(any('if=floppy' in x for x in s1) and not any('if=floppy' in x for x in s2), 'the floppy in stage 1 only')
check(any(x.startswith('usb-storage') and 'bootindex=1' in x for x in s2), 'stage 2 starts from the USB disk')
check(any(x.startswith('usb-storage') and 'port=4' in x for x in s1), 'the disk is on root port 4')

# ---------------------------------------------------------------- --stage3
import re               # noqa: E402
import shutil           # noqa: E402
import struct           # noqa: E402
import tempfile         # noqa: E402
from contextlib import redirect_stderr  # noqa: E402
from io import BytesIO, StringIO  # noqa: E402
from pathlib import Path  # noqa: E402
from types import SimpleNamespace  # noqa: E402
from unittest.mock import patch  # noqa: E402
import rfb              # noqa: E402
import ustor_check as u  # noqa: E402

# Stage 3's sessions' arguments.
a.stage3, a.leg = True, 'replug'
i.stick = 'stick.qcow2'
s2, s3, s4 = i.args_s(2), i.args_s(3), i.args_s(4)
check(all('-no-shutdown' in s and '-no-reboot' in s for s in (s2, s3, s4)), 'stage 2-4: the guest\'s end is held')
check(all(any(x.startswith('127.0.0.1:') for x in s) for s in (s2, s3, s4)), 'stage 2-4: a VNC server')
check(any('serial-stage3.log' in x for x in s3) and any('e9-stage4.log' in x for x in s4),
      'each stage its own serial and trace file')
check(all(any('media=cdrom' in x and 'bootindex' not in x for x in s) for s in (s2, s3, s4)),
      'the CD stays in its drive in every start from the disk, never a boot device')
check(not any('stk2' in x for x in s2 + s3 + s4), 'the replug stick not on a command line (a -drive goes with its device)')
check(not any('ide-hd' in x or 'if=ide,index=0' in x for x in s2 + s3 + s4), 'stage 2-4: no IDE disk')
ide_install = r.Install(a)
ide_install.target = 'ide'
ide_install.disk, ide_install.ide_stick, ide_install.floppy = 'ide.qcow2', 'stick.qcow2', 'f6.img'
is1, is2, is3 = ide_install.args(), ide_install.args_s(2), ide_install.args_s(3)
check(all(any(x.startswith('usb-storage') and 'port=4' in x and 'bootindex' not in x for x in args)
          for args in (is1, is2, is3)), 'the stick stays at root port 4')
check(all(any(x.startswith('ide-hd') and 'bootindex=1' in x for x in args) for args in (is2, is3)),
      'IDE is the boot disk in graphical Setup and at the desktop')
check(any('media=cdrom' in x for x in is2) and not any('if=floppy' in x for x in is2),
      'IDE graphical Setup keeps the CD, which it copies files from, and not the floppy')
check(any('media=cdrom' in x for x in is3) and not any('if=floppy' in x for x in is3),
      'IDE desktop start with the CD left in its drive and no floppy')

install_args = ['--guest', 'xp', '--stage3', '--cd', 'cd.iso', '--floppy', 'f6.img',
                '--work', a.work, '--keys', 'unused.csv', '--key-image', 'fixture']
for leg in ('persist', 'replug'):
    for flags, message in ((['--judge', 'offline'], '--judge offline cannot be used'),
                           (['--target', 'ide'], '--target ide cannot be used')):
        with redirect_stderr(StringIO()) as stderr:
            try:
                r.parse_args(install_args + flags + ['--leg', leg])
            except SystemExit as exc:
                rejected = exc.code == 2 and message in stderr.getvalue()
            else:
                rejected = False
        check(rejected, '%s: refuses the %s leg at argument parsing' % (' '.join(flags), leg))

xp64_args = ['--guest', 'xp64', '--stage3', '--cd', 'cd.iso', '--floppy', 'f6.img',
             '--work', a.work, '--keys', 'unused.csv']
with redirect_stderr(StringIO()) as stderr:
    try:
        r.parse_args(xp64_args + ['--target', 'usb'])
    except SystemExit as exc:
        check(exc.code == 2 and 'requires --target ide' in stderr.getvalue(), 'xp64: USB stage3 refused')
    else:
        check(False, 'xp64: USB stage3 refused')
xp64 = r.Install(r.parse_args(xp64_args + ['--target', 'ide', '--leg', 'none']))
xp64.target, xp64.offline_mode = 'ide', True
check(xp64.a.choice == 'RDCUXHCI' and xp64.a.key_image == 'winxp/winxp-pro-sp2-vl-x64.iso',
      'xp64: IDE stage3 uses the release F6 option and the XP x64 SP2 media row')

signing_rows = ['Hardware Installation', 'has not passed Windows Logo testing', 'Continue Anyway']
key_rows = ['Type the Volume License Product Key below:']
check(r.xp_setup_prompt(signing_rows) == 'unsigned-driver', 'xp64: recognize the unsigned-driver prompt')
check(r.xp_setup_prompt(['Installing Devices']) is None and r.xp_setup_prompt(['Continue Anyway']) is None,
      'xp64: progress or button text alone is insufficient')
check(r.xp_setup_prompt(['A Setup parameter is missing or invalid.', *key_rows]) == 'product-key-message',
      'xp64: the modal takes precedence over the product-key page behind it')
check(r.xp_setup_prompt(['The Product Id you entered is not valid.']) == 'product-key-message',
      'xp64: recognize the invalid-key modal')
check(r.xp_setup_prompt(key_rows) == 'product-key', 'xp64: recognize the volume-license key page')

with tempfile.TemporaryDirectory(prefix='f6i-xp64-') as folder:
    xp64.dir, xp64.qimg, xp64.disk = folder, 'qemu-img', 'ide.qcow2'
    xp64.seven_zip = 'path-7z.exe'
    xp64.result.update(ps2_after_cd=0, usb_keys_after_cd=4, choice_loaded=True, stage1='PASS',
                       floppy_rdcuxhci_sha256='fixture', xp64_ps2=dict(
                           issue='0038', keyboard='QEMU PS/2 send-key', unsigned_driver_answers=0,
                           product_key_presses=0, logon_presses=0))
    xp64.g = SimpleNamespace()
    xp64.note = lambda message: None
    sent = []
    xp64.g.cmd = lambda name, **args: sent.append((name, [k['data'] for k in args['keys']]))
    xp64.ended = iter([None] * 7 + ['guest-reset']).__next__
    xp64.screen_now = iter([flat([78, 111, 214])] * 6 + [flat([77, 111, 214])]).__next__
    screenshots = []
    with patch.object(r.offline, 'ocr_rows', side_effect=[signing_rows, signing_rows, [], signing_rows,
                                                          ['A Setup parameter is missing or invalid.'], key_rows,
                                                          ['Installing Components']]), \
            patch.object(r.time, 'sleep'), patch.object(r.time, 'monotonic', side_effect=range(7)), \
            patch.object(r, 'read_key', return_value='Ab9'), \
            patch.object(r.q, 'write_png', side_effect=lambda path, scr: screenshots.append(path)):
        xp64.loop_setup(2)
    check(sent == [('send-key', ['alt', 'c'])] * 2 + [('send-key', [k]) for k in ('ret', 'a', 'b', '9', 'ret')],
          'xp64: unsigned prompts and key page use PS/2, with repeat polling of a prompt debounced')
    check(xp64.result['xp64_ps2']['unsigned_driver_answers'] == 2 and xp64.result['stage2'] == 'PASS',
          'xp64: the issue 0038 workaround and count are recorded without failing stage 2')
    check(xp64.result['xp64_ps2']['product_key_presses'] == 5 and xp64.result['usb_keys_after_cd'] == 4,
          'xp64: graphical PS/2 input is accounted for separately from USB input')
    check(len(screenshots) == 2, 'xp64: screen saving ends when the product key is typed')
    xp64.result.update(stage3_desktop=True, stage3_end='guest-shutdown')
    with patch.object(r.offline, 'disk_evidence', return_value={'reasons': []}) as evidence:
        check(xp64.offline_result() == 'PASS' and evidence.call_args.kwargs ==
              dict(guest='xp64', seven_zip='path-7z.exe'),
              'xp64: offline verdict accepts the documented PS/2 input')
        xp64.result['ps2_after_cd'] += 1
        check(xp64.offline_result() == 'FAIL', 'xp64: unaccounted PS/2 input still fails the offline verdict')


xp_key_rows = ['Windows XP Professional Setup', 'Your Product Key', 'Type the Volume License',
               'Product Key below:', 'Product Key:', '< Back', 'Next >']
xp_key_message = ['The Product Key you entered is not valid.', *xp_key_rows]
xp_signing_rows = ['Software Installation', 'Continue Anyway', 'STOP Installation']
check(r.xp_setup_prompt(xp_key_rows) == 'product-key', 'XP: recognize the wrapped VL key instruction')
check(r.xp_setup_prompt(xp_key_message) == 'product-key-message', 'XP: recognize the modal over the key page')
check(r.xp_setup_prompt(xp_signing_rows) == 'unsigned-driver', 'XP: recognize the software installation dialog')


def xp_key_frame(caret=False, populated=False):
    frame = flat([212, 208, 200], w=640, h=480)
    pixels = bytearray(frame.rgb)
    for left in (186, 270, 354, 438, 522):
        for y in range(299, 319):
            i = (y * frame.w + left) * 3
            pixels[i:i + 60 * 3] = b'\xff' * (60 * 3)
    if caret or populated:
        for y in range(301, 314):
            x = 190 if populated else 187
            i = (y * frame.w + x) * 3
            pixels[i:i + 3] = b'\x00' * 3
    return r.q.Screen(frame.w, frame.h, bytes(pixels))


def run_xp_setup(frames, rows, moments):
    args = ['--guest', 'xp', '--stage3', '--target', 'ide', '--judge', 'offline', '--leg', 'none',
            '--cd', 'cd.iso', '--floppy', 'f6.img', '--work', a.work, '--keys', 'unused.csv',
            '--key-image', 'fixture', '--key-static', '0', '--choice', 'RDCUXW2K']
    xp = r.Install(r.parse_args(args))
    xp.target, xp.offline_mode = 'ide', True
    xp.qimg, xp.disk, xp.seven_zip = 'qemu-img', 'ide.qcow2', 'path-7z.exe'
    xp.result.update(ps2_after_cd=0, usb_keys_after_cd=4, choice_loaded=True, stage1='PASS',
                     floppy_rdcuxhci_sha256='fixture')
    xp.note = lambda message: None
    sent, screenshots = [], []
    xp.g = SimpleNamespace(cmd=lambda name, **kw: sent.append(
        (name, '-'.join(k['data'] for k in kw['keys']))))
    xp.ended = iter([None] * len(frames) + ['guest-reset']).__next__
    xp.screen_now = iter(frames).__next__
    with patch.object(r.offline, 'ocr_rows', side_effect=rows), patch.object(r.time, 'sleep'), \
            patch.object(r.time, 'monotonic', side_effect=moments), patch.object(r, 'read_key', return_value='Ab9'), \
            patch.object(r.q, 'write_png', side_effect=lambda path, scr: screenshots.append(path)), \
            patch.object(r.f6, 'read_output', return_value=''), \
            patch.object(r.f6.Run, 'usb', side_effect=lambda keys, gap: sent.append(('usb', keys))):
        xp.loop_setup(2)
    return xp, sent, screenshots


message_screen = flat([212, 208, 200])
xp, sent, _ = run_xp_setup([message_screen] * 4, [xp_key_message] * 4, [0, 10, 30, 60])
check(sent == [('usb', ['ret']), ('usb', ['ret']), ('send-key', 'ret')]
      and xp.result['xp_ps2']['product_key_presses'] == 1
      and xp.result['usb_key_failed'] and xp.result['usb_key_failed_reason']
      and xp.result['steps'][-2]['keyboard'] == 'ps2',
      'XP: four unchanged product-key message samples end with a recorded PS/2 Enter')
for rows, prompt in ((xp_key_message, 'product-key-message'), (xp_key_rows, 'product-key'),
                     (xp_signing_rows, 'unsigned-driver')):
    xp, _, _ = run_xp_setup([message_screen], [rows], [0])
    check(xp.result['stage2'] == 'NOT READ' and prompt in xp.result.get('stage2_why', ''),
          'XP: a restart with %s on the last screen is NOT READ' % prompt)

early_reset, _, _ = run_xp_setup([], [], [])
check(early_reset.result['stage2_end'] == 'guest-reset'
      and early_reset.result['stage2_screens_read'] == 0
      and early_reset.result['stage2'] == 'NOT READ',
      'offline Setup: a reset before the first screen sample is NOT READ')

xp, _, _ = run_xp_setup([message_screen], [ValueError('Windows OCR failed')], [0])
check(xp.result['stage2_end'] == 'guest-reset' and xp.result['stage2_screens_read'] == 0
      and xp.result['stage2'] == 'NOT READ' and xp.result['steps'][-1]['screens_unread'],
      'XP: a reset after an OCR error on the only frame is NOT READ')

xp, _, _ = run_xp_setup([message_screen] * 2, [xp_key_message, []], [0, 10])
check(xp.result['stage2_end'] == 'guest-reset' and xp.result['stage2'] == 'NOT READ'
      and 'product-key-message' in xp.result.get('stage2_why', ''),
      'XP: a reset after empty OCR on the same blocking frame is NOT READ')

changed_frame = flat([78, 111, 214])
xp, _, _ = run_xp_setup([message_screen, changed_frame],
                        [xp_key_message, ['Windows XP Professional Setup']], [0, 10])
check(xp.result['stage2_end'] == 'guest-reset' and xp.result['stage2'] == 'NOT READ'
      and 'product-key-message' in xp.result.get('stage2_why', ''),
      'XP: a changed frame with only the Setup header leaves the blocking prompt unresolved')

empty_key, blinking_key, partial_key = xp_key_frame(), xp_key_frame(caret=True), xp_key_frame(populated=True)
check(r.xp_key_fields_empty(empty_key) and r.xp_key_fields_empty(blinking_key)
      and not r.xp_key_fields_empty(partial_key), 'XP: distinguish empty fields, the caret and entered characters')
progress = flat([78, 111, 214])
signing = flat([212, 208, 200])
xp, sent, screenshots = run_xp_setup(
    [progress, signing, signing, signing, progress, empty_key, blinking_key, empty_key, blinking_key, progress],
    [['Installing Devices'], xp_signing_rows, [], xp_signing_rows, xp_key_message,
     xp_key_rows, xp_key_rows, xp_key_rows, xp_key_rows, ['Installing Components']],
    [0, 10, 20, 40, 50, 60, 70, 90, 120, 130])
key_input = ['a', 'b', '9', 'ret']
check(sent == [('usb', ['alt-c']), ('send-key', 'alt-c'), ('usb', ['ret']),
               ('usb', key_input), ('usb', r.CLEAR + key_input)]
      + [('send-key', k) for k in r.CLEAR + key_input],
      'XP: prompts start on USB and the third key attempt uses PS/2 after two unchanged empty pages')
check(xp.result['usb_key_failed'] and xp.result['usb_key_failed_reason']
      and xp.result['product_key_keyboard'] == 'ps2', 'XP: receipt records the key fallback and reason')
check([(step['what'], step['keyboard']) for step in xp.result['steps'] if 'keyboard' in step] == [
    ('unsigned-driver-answer', 'usb'), ('unsigned-driver-answer', 'ps2'), ('product-key-message', 'usb'),
    ('product-key', 'usb'), ('product-key', 'usb'), ('product-key', 'ps2')],
      'XP: receipt records each prompt answer and its keyboard')
check(len(screenshots) == 2 and xp.result['stage2_screens_read'] == 10 and xp.result['stage2'] == 'PASS',
      'XP: Setup restart passes with all screen samples counted, including those kept only in memory')
check(xp.result['xp_ps2'] == dict(unsigned_driver_answers=1, product_key_presses=len(r.CLEAR + key_input)),
      'XP: receipt counts PS/2 answers and keypresses')
xp.result.update(stage3_desktop=True, stage3_end='guest-shutdown')
with patch.object(r.offline, 'disk_evidence', return_value={'reasons': []}):
    check(xp.offline_result() == 'PASS', 'XP: documented PS/2 fallback is offline evidence')
    xp.result['ps2_after_cd'] += 1
    check(xp.offline_result() == 'FAIL', 'XP: unexpected PS/2 input still fails the offline verdict')

for frames, rows in (
        ([empty_key, partial_key, partial_key], [xp_key_rows] * 3),
        ([empty_key, progress, empty_key, empty_key], [xp_key_rows, xp_key_message, xp_key_rows, xp_key_rows])):
    xp, sent, _ = run_xp_setup(frames, rows, range(0, len(frames) * 30, 30))
    check(not xp.result['usb_key_failed'] and xp.result['product_key_keyboard'] == 'usb'
          and xp.result['stage2_key_tries'] == 3 and all(route == 'usb' for route, _ in sent),
          'XP: a populated page or intervening modal does not qualify for key fallback')


def disk_fixture(folder, guest, driver, expected):
    log = r'WINDOWS\setupapi.log'
    sysfile = r'WINDOWS\System32\Drivers\rdcuxhci.sys'
    hidfile = r'WINDOWS\System32\Drivers\hidclass.sys'
    members = {log: ('[controller]\n' + xp_selected + '\n' + xp_complete).encode('utf-16'), hidfile: b'hid'}
    if driver is not None:
        members[sysfile] = driver

    def run(args, **kwargs):
        if args[1] == 'convert':
            Path(args[-1]).touch()
            return SimpleNamespace(stdout=b'')
        if args[1] == 'l':
            names = [log] if args[-1].lower().endswith('setupapi.log') else [n for n in members if n.endswith('.sys')]
            return SimpleNamespace(stdout=''.join('Path = %s\r\n' % n for n in names).encode('ascii'))
        return SimpleNamespace(stdout=members[args[-1]])

    with patch.object(r.offline.subprocess, 'run', side_effect=run):
        return r.offline.disk_evidence('qemu-img', 'ide.qcow2', folder, expected, seven_zip='path-7z.exe', guest=guest)


with tempfile.TemporaryDirectory(prefix='f6i-disk-') as folder:
    driver = b'fixture x64 driver'
    expected = r.hashlib.sha256(driver).hexdigest()
    disk = disk_fixture(folder, 'xp64', driver, expected)
    check(not disk['reasons'] and disk['rdcuxhci_hash_matches'] and disk['setupapi_path'] == r'WINDOWS\setupapi.log',
          'xp64: WINDOWS SetupAPI log and matching driver pass')
    check(disk['drivers']['hidclass.sys']['present'] and not disk['drivers']['hidparse.sys']['present']
          and not disk['drivers']['usbd.sys']['present'], 'xp64: optional helpers recorded present or absent')
    check(bool(disk_fixture(folder, 'xp64', b'wrong', expected)['reasons']), 'xp64: wrong driver bytes fail')
    check(bool(disk_fixture(folder, 'xp64', None, expected)['reasons']), 'xp64: missing driver fails')
    check(bool(disk_fixture(folder, 'xp', driver, expected)['reasons']), 'xp: absent helpers still fail')
    check(not Path(folder, 'offline-system.raw').exists(), 'offline raw image removed after the read')

ide_install.note = lambda message: None
ide_install.record_stop(2, r.offline.stop_details(['STOP: c000026c']), graphical=True, shot=None)
check(ide_install.result['issue_0044_stop_c000026c'] and ide_install.result['stage2'] == 'FAIL'
      and ide_install.result['stops'][0]['code'] == 'c000026c', 'result names issue 0044 and fails the stage')

a.leg = 'f6'


class FakeQmp(object):
    def __init__(self):
        self.calls = []

    def cmd(self, name, **kw):
        self.calls.append((name, kw))


i.g = FakeQmp()
i.result['steps'] = []
i.log = open(os.devnull, 'w')
saved_sleep = r.time.sleep
r.time.sleep = lambda s: None
try:
    i.replug()
finally:
    r.time.sleep = saved_sleep
    i.log.close()
calls = i.g.calls
check([c[0] for c in calls] == ['blockdev-add', 'device_add', 'device_del', 'device_add'] and
      calls[0][1].get('node-name') == 'stk2' and calls[1][1] == calls[3][1] and calls[1][1].get('drive') == 'stk2'
      and calls[0][1]['file'].get('filename') == 'stick.qcow2',
      'replug: one block node, plugged, unplugged and plugged again on it')

# The trace judges' strings are the driver's own (never invented): each is
# a string literal "ustor: <name>" of rdcu_hcd_ustor.c or rdcu_hcd_pdo.c.
src = ''
for fn in ('rdcu_hcd_ustor.c', 'rdcu_hcd_pdo.c'):
    with open(os.path.join(HERE, '..', '..', '..', 'src', 'wdm', fn), 'r') as f:
        src += f.read()
for name in (u.LOOK_START, u.LOOK_SHUTDOWN, u.RUN_ENDS, u.ROUTINES, u.REGISTERED, u.REL_STATUS, u.REL_COUNT,
             u.REL_KEPT, u.DROPPED, u.MATCHES, u.USBSTOR, u.BUS, u.START, u.ADMITTED, u.VERDICT, u.SET,
             u.FLUSHED):
    check('"ustor: %s"' % name in src, 'the driver traces "ustor: %s"' % name)
with open(os.path.join(HERE, '..', '..', '..', 'src', 'wdm', 'rdcu_ustor.h'), 'r') as f:
    hdr = f.read()
for what, val in (('RDCU_USTOR_WRITE', u.WRITE), ('RDCU_USTOR_NOT_USB', u.NOT_USB),
                  ('RDCU_USTOR_VALUE_ZERO', u.VALUE_ZERO), ('RDCU_USTOR_BUS_USB', u.BUS_USB)):
    m = re.search(r'#define %s\s+(\d+)UL' % what, hdr)
    check(m is not None and int(m.group(1)) == val, '%s is %d in rdcu_ustor.h' % (what, val))


def L(name, v):
    """One line as rdc-usb-core's XhciDbgValue writes it."""
    return 'rdcuxhci: ustor: %s=%08X' % (name, v)


def T(*parts):
    return '\r\n'.join(parts) + '\r\n'


REL = [L('BusRelations at a device PDO, status', 0), L('its count (kept when the list is)', 2), L('list kept', 1)]
REL_BAD = [L('BusRelations at a device PDO, status', 0xC0000001), L('its count (kept when the list is)', 2),
           L('list kept', 1)]
DROP = [L('list dropped, count', 2)]
OTHER = 'rdcuxhci: hcd: device PDO PnP minor=00000007'
START0 = [L('look at start', 0), L('Start', 0), L('matches', 1), L('verdict', 13)]
WROTE = [L('look at shutdown', 0), L('matches', 1), L("the PDO is usbstor's", 1), L('Start', 3),
         L('admitted', 1), L('verdict', 0), L('Start set to 0, status', 0), L('key flushed, status', 0)]
HEAD = [L('routines found', 1), L('shutdown registered, status', 0)]


def install_with_unread_trace(leg, missing, empty=None):
    with tempfile.TemporaryDirectory() as folder:
        run = r.Install(r.parse_args(install_args + ['--leg', leg]))
        run.dir = folder
        run.offline_mode = False
        traces = {'e9.log': T(OTHER), 'e9-stage2.log': T(*(HEAD + START0 + WROTE)),
                  'e9-stage3.log': T(*(START0 + REL + DROP + REL + WROTE)), 'e9-stage4.log': T(*START0)}
        for name, content in traces.items():
            if name != missing:
                Path(folder, name).write_bytes((b'' if name == empty else content.encode('ascii')))

        def text_setup():
            run.result['stage1'] = 'PASS'
            return True

        def session(stage, loop):
            run.result['stage%d' % stage] = 'PASS'
            return True

        with patch.object(run, 'prepare'), patch.object(run, 'args'), patch.object(run, 'note'), \
                patch.object(run, 'loop1', side_effect=text_setup), patch.object(run, 'session', side_effect=session), \
                patch.object(run, 'offline_result', return_value='PASS') as offline_result, \
                patch.object(r.q, 'start_qemu', return_value=SimpleNamespace(pid=1)), \
                patch.object(r.ntvm, 'Qmp'), patch.object(r.q, 'stop_qemu'):
            code = run.install()
        check(code == 1 and run.result['verdict'] == 'NOT READ' and run.result['judge'] == 'trace'
              and not run.offline_mode and not offline_result.called,
              '%s: missing or empty trace keeps the trace judge and gives NOT READ' % leg)
        return run.result


install_with_unread_trace('f6', 'e9.log')
for leg in ('persist', 'replug'):
    result = install_with_unread_trace(leg, 'e9-stage4.log', empty='e9-stage3.log')
    check(result.get('stage4') == 'PASS'
          and [j['verdict'] for j in result.get('ustor', [])] == ['PASS', 'NOT READ', 'NOT READ', 'NOT READ'],
          '%s: stage 4 runs and the missing and empty traces are NOT READ' % leg)


def shut(**kw):
    """WROTE with lines changed (None: left out)."""
    names = {'matches': 'matches', 'usbstor': "the PDO is usbstor's", 'start': 'Start', 'admitted': 'admitted',
             'verdict': 'verdict', 'set': 'Start set to 0, status', 'flushed': 'key flushed, status'}
    vals = dict(matches=1, usbstor=1, start=3, admitted=1, verdict=0, set=0, flushed=0)
    vals.update(kw)
    out = [L('look at shutdown', 0)]
    for k in ('matches', 'usbstor', 'start', 'admitted', 'verdict', 'set', 'flushed'):
        if vals[k] is not None:
            out.append(L(names[k], vals[k]))
    return out


UCASES = [
    ('rel', T(*(REL + [L('look at start', 0), L('bus type', 3), L('verdict', 7)])), 'PASS', 'rel: kept, IDE'),
    ('rel', T(*([L('BusRelations at a device PDO, status', 0), L('its count (kept when the list is)', 2),
                 L('list kept', 0), L('look at start', 0), L('bus type', 3), L('verdict', 7)])), 'FAIL',
     'rel: no list kept'),
    ('rel', T(*(REL + [L('look at start', 0), L('bus type', 3), L('verdict', 7),
                       L('Start set to 0, status', 0)])), 'FAIL', 'rel: a write'),
    ('rel', T(*(REL + [L('look at start', 0), L('verdict', 4)])), 'FAIL', 'rel: the link not followed'),
    ('rel', T(*(REL + [L('look at start', 0), L('bus type', 3), L('verdict', 9)])), 'FAIL',
     'rel: not the bus verdict'),
    ('rel', T(*REL), 'NOT READ', 'rel: no look'),
    ('rel', T(*(REL + [L('look at start', 0), L('bus type', 3), L('verdict', 7), L('look at shutdown', 0),
                       L('verdict', 0)])), 'FAIL', 'rel: a look admitted a write'),
    ('rel', T(*(REL_BAD + [L('look at start', 0), L('bus type', 3), L('verdict', 7)])), 'FAIL',
     'rel: a failed relations request'),
    ('setup', T(*(HEAD + START0 + WROTE)), 'PASS', 'setup: written and flushed'),
    ('setup', T(*(HEAD + START0 + [OTHER] + REL + shut(flushed=None))), 'FAIL', 'setup: no flush'),
    ('setup', T(*(HEAD + shut(matches=2, usbstor=None, start=None, admitted=None, verdict=10, set=None,
                              flushed=None))), 'FAIL', 'setup: two matches'),
    ('setup', T(*(HEAD + shut(matches=2))), 'FAIL', 'setup: two matches, though written'),
    ('setup', T(*(HEAD + shut(start=0, admitted=None, verdict=13, set=None, flushed=None))), 'NOT READ',
     'setup: already 0'),
    ('setup', T(*([L('shutdown registered, status', 0)] + WROTE)), 'FAIL', 'setup: routines not found'),
    ('setup', T(*([L('routines found', 1)] + WROTE)), 'FAIL', 'setup: not registered'),
    ('setup', T(*(HEAD + shut(admitted=0))), 'FAIL', 'setup: not admitted'),
    ('setup', T(*(HEAD + [L('look at start', 0), L('matches', 1), L("the PDO is usbstor's", 1), L('Start', 3),
                          L('admitted', 1), L('verdict', 0), L('Start set to 0, status', 0),
                          L('key flushed, status', 0)])), 'FAIL', 'setup: the write at start is not the shutdown\'s'),
    ('setup', T(*(HEAD + shut(usbstor=0))), 'FAIL', 'setup: not usbstor\'s'),
    ('setup', T(*(HEAD + shut(set=0xC0000022, flushed=None))), 'FAIL', 'setup: the write failed'),
    ('setup', T(*(HEAD + START0 + [OTHER] + WROTE[:3] + REL + [OTHER] + WROTE[3:])), 'PASS',
     'setup: other lines among the look\'s'),
    ('next', T(*START0), 'PASS', 'next: 0 read at start'),
    ('next', T(*[L('look at start', 0), L('Start', 3), L('verdict', 0)]), 'FAIL', 'next: 3 at start'),
    ('next', T(*[L('look at start', 0), L('Start', 3), L('verdict', 13)]), 'FAIL', 'next: not 0'),
    ('next', T(*HEAD), 'NOT READ', 'next: no look'),
    ('next', T(*([L('look at start', 0), L('verdict', 4), L('thread run ends, tries', 1)] + START0)), 'PASS',
     'next: a try ended at the link, then 0 read'),
    ('next', T(*[L('look at start', 0), L('verdict', 4)]), 'NOT READ', 'next: no look read the value'),
    ('setup', T(*(HEAD + WROTE[:2] + [L('thread run ends, tries', 1), L('thread run ends, last verdict', 13)] +
                  WROTE[2:])), 'PASS', 'setup: the thread\'s run end inside the shutdown look'),
    ('replug', T(*(START0 + REL + DROP + WROTE + REL)), 'FAIL', 'replug: kept again only after the look'),
    ('persist', T(*(START0 + WROTE)), 'PASS', 'persist: written over 3'),
    ('persist', T(*(START0 + shut(start=0))), 'FAIL', 'persist: not the 3 set by hand'),
    ('persist', T(*(START0 + shut(flushed=0xC0000001))), 'FAIL', 'persist: flush failed'),
    ('replug', T(*(START0 + REL + DROP + REL + WROTE)), 'PASS', 'replug: dropped, kept again, written'),
    ('replug', T(*(START0 + REL + REL + WROTE)), 'FAIL', 'replug: no drop'),
    ('replug', T(*(START0 + REL + WROTE + DROP + REL)), 'FAIL', 'replug: the unplug after the look'),
    ('replug', T(*(START0 + REL + DROP + WROTE)), 'FAIL', 'replug: not kept again'),
    ('replug', T(*(START0 + REL + [L('list dropped, count', 0)] + REL + WROTE)), 'FAIL', 'replug: nothing dropped'),
]


def ustor_cases(m):
    """The cases' names whose verdict m's judges get wrong."""
    bad = []
    for judge, text, want, what in UCASES:
        try:
            got = m.JUDGES[judge](text)[0]
        except Exception as e:  # noqa: BLE001 - an altered copy may raise
            got = 'raised %s' % e
        if got != want:
            bad.append('%s (got %s, want %s)' % (what, got, want))
    return bad


for what in ustor_cases(u):
    check(False, 'ustor_check: ' + what)
check(u.events('rdcuxhci: ustor: verdict=0000000D\r\nrdcuxhci: other=00000001\r\n') == [('verdict', 13)],
      'events: hex value, other lines left out')


FLOPPY_OEM = b'[scsi]\r\nRDCUXHCI = "RDC Controller"\r\nRDCUXW2K = "RDC USB"\r\n'


def flop(driver=None):
    """A floppy of tests/guests/nt/floppy.py with two files, its path and
    folder."""
    d = tempfile.mkdtemp(prefix='f6s-')
    Path(d, 'TXTSETUP.OEM').write_bytes(FLOPPY_OEM)
    Path(d, 'RDCUXHCI.SYS').write_bytes(driver if driver is not None else bytes(range(256)) * 5)
    img = os.path.join(d, 'f.img')
    r.floppy.make(img, [os.path.join(d, 'TXTSETUP.OEM'), os.path.join(d, 'RDCUXHCI.SYS')], label='RDCU_F6')
    return img, d


def prepare_case(target, flavour, stage3, judge='auto', leg='f6', *, choice=True,
                 path_zip='path-7z.exe', default_zip=True, package_oem=FLOPPY_OEM):
    driver = ('RDCUXHCI_FLAVOUR_' + flavour.upper()).encode('ascii')
    image, folder = flop(driver)
    args = ['--guest', 'xp', '--target', target, '--judge', judge, '--leg', leg,
            '--cd', 'cd.iso', '--floppy', image, '--work', folder]
    if stage3:
        args += ['--stage3', '--keys', 'unused.csv', '--key-image', 'fixture']
    if choice:
        args += ['--choice', 'RDCUXW2K']
        if package_oem is not None:
            package = Path(folder, 'package')
            package.mkdir()
            (package / 'txtsetup.oem').write_bytes(package_oem)
            args += ['--oem-from', str(package)]
    run = r.Install(r.parse_args(args))
    try:
        default = Path(folder, 'default-7z.exe')
        if default_zip:
            default.touch()
        with patch.object(r.subprocess, 'run') as create, patch.object(r.q, 'make_fat_image'), \
                patch.object(r.q, 'qemu_version'), patch.object(run, 'note'), \
                patch.object(r.offline, 'SEVEN_ZIP', str(default)), \
                patch.object(r.shutil, 'which', return_value=path_zip):
            try:
                run.prepare()
            except SystemExit as exc:
                return str(exc), Path(run.dir).exists() or create.called
            if run.offline_mode:
                return 'offline', create.called, getattr(run, 'seven_zip', None) == (path_zip or str(default))
            return 'trace', create.called
    finally:
        if run.log:
            run.log.close()
        shutil.rmtree(folder)


for target, flavour, stage3, judge, leg, want in (
    ('usb', 'qemu', False, 'auto', 'f6', ('trace', True)),
    ('usb', 'release', False, 'auto', 'f6', ('a floppy without the qemu flavour marker requires --stage3', False)),
    ('ide', 'qemu', False, 'auto', 'f6', ('--target ide requires --stage3', False)),
    ('ide', 'release', False, 'auto', 'f6', ('--target ide requires --stage3', False)),
    ('usb', 'release', True, 'auto', 'f6', ('offline', True, True)),
    ('ide', 'qemu', True, 'auto', 'f6', ('offline', True, True)),
    ('usb', 'qemu', True, 'auto', 'f6', ('trace', True)),
    ('usb', 'qemu', True, 'offline', 'f6', ('offline', True, True)),
    ('usb', 'qemu', True, 'auto', 'persist', ('trace', True)),
    ('usb', 'qemu', True, 'auto', 'replug', ('trace', True)),
):
    check(prepare_case(target, flavour, stage3, judge, leg) == want,
          'prepare: %s %s, stage3=%s, judge=%s, leg=%s' % (target, flavour, stage3, judge, leg))

check(prepare_case('ide', 'release', True, package_oem=None) == ('offline', True, True),
      'prepare: x86 resolves the explicit choice from the floppy without --oem-from')
for package_oem in (b'[scsi]\r\nRDCUXW2K = "RDC Controller"\r\n',
                    FLOPPY_OEM.replace(b'\r\n', b'\n')):
    result = prepare_case('ide', 'release', True, package_oem=package_oem)
    check(result == ('--oem-from txtsetup.oem differs from the floppy', False),
          'prepare: a byte-different OEM file is rejected before creating the run')

for target, flavour, judge in (('usb', 'qemu', 'offline'), ('ide', 'qemu', 'auto'),
                               ('usb', 'release', 'auto'), ('usb', 'unknown', 'auto')):
    result = prepare_case(target, flavour, True, judge, choice=False)
    check('--choice' in result[0] and not result[1],
          'prepare: x86 offline %s/%s/%s requires a choice before creating the run' % (target, flavour, judge))
check(prepare_case('usb', 'qemu', True, choice=False, path_zip=None, default_zip=False) == ('trace', True),
      'prepare: a trace-only run needs neither a choice nor 7-Zip')
check(prepare_case('ide', 'release', True, path_zip=None) == ('offline', True, True),
      'prepare: offline mode can use 7-Zip from the default path')
result = prepare_case('ide', 'release', True, path_zip=None, default_zip=False)
check('7z.exe' in result[0] and not result[1], 'prepare: offline mode refuses to start without 7-Zip')

for leg in ('persist', 'replug'):
    for flavour in ('release', 'unknown'):
        check(prepare_case('usb', flavour, True, leg=leg)
              == ('--leg persist or replug requires a qemu-flavour floppy', False),
              'prepare: refuses a %s floppy for %s before creating the run' % (flavour, leg))


for poll_first in (True, False):
    with tempfile.TemporaryDirectory(prefix='f6i-desktop-') as folder:
        run = r.Install(r.parse_args(install_args))
        run.dir = folder
        run.note = lambda message: None
        run.screen_now = lambda: flat([78, 111, 214])
        serial = Path(folder, 'serial-stage3.log')
        version = b'Microsoft Windows XP [Version 5.1.2600]\r\n'
        ends = iter([None, 'guest-shutdown'] if poll_first else ['guest-shutdown'])

        def ended():
            reason = next(ends)
            if reason:
                serial.write_bytes(version)
            return reason

        run.ended = ended
        with patch.object(r.time, 'sleep'), patch.object(r.q, 'write_png'):
            run.loop_desktop(3)
        result = run.result
        check(result['stage3_desktop'] and result['stage3_serial'] == [version.decode('ascii').strip()],
              'desktop: final COM1 read supplies the logon line')
        check(result['stage3_screens_read'] == int(poll_first)
              and result['stage3'] == ('PASS' if poll_first else 'NOT READ'),
              'desktop: screen coverage is independent of the logon line')


def rig_cases(m):
    """The rig's verdict logic and its answer file and floppy, checked on
    module m: the names of the checks that fail."""
    bad = []

    def ok(c, what):
        if not c:
            bad.append(what)
    ok(m.setup_verdict(True, 'guest-reset', 0, True, screens_read=1) == ('PASS', None), 'setup verdict: restart passes')
    ok(m.setup_verdict(False, 'guest-shutdown', 0, True, screens_read=1)[0] == 'FAIL', 'setup verdict: a power-off fails')
    ok(m.setup_verdict(False, None, 0, True, screens_read=1)[0] == 'FAIL', 'setup verdict: time out fails')
    ok(m.setup_verdict(True, 'guest-reset', 2, True, screens_read=1)[0] == 'NOT READ', 'setup verdict: unread screens')
    ok(m.setup_verdict(True, 'guest-reset', 0, False, screens_read=1)[0] == 'NOT READ', 'setup verdict: no trace')
    ok(m.desktop_verdict(True, 'guest-shutdown', 0, screens_read=1) == ('PASS', None), 'desktop verdict: passes')
    ok(m.desktop_verdict(True, 'guest-reset', 0, screens_read=1) == ('PASS', None), 'desktop verdict: a restart passes')
    ok(m.desktop_verdict(False, 'guest-shutdown', 0, screens_read=1)[0] == 'FAIL', 'desktop verdict: no logon line fails')
    ok(m.desktop_verdict(True, 'gone', 0, screens_read=1)[0] == 'FAIL', 'desktop verdict: QEMU gone fails')
    ok(m.desktop_verdict(True, None, 0, screens_read=1)[0] == 'FAIL', 'desktop verdict: time out fails')
    ok(m.desktop_verdict(True, 'guest-shutdown', 1, screens_read=1)[0] == 'NOT READ', 'desktop verdict: unread screen')
    ok(m.overall(['PASS', 'PASS'], ['PASS']) == 'PASS', 'overall: all pass')
    ok(m.overall(['PASS', 'NOT READ'], ['FAIL']) == 'FAIL', 'overall: a failed judge fails')
    ok(m.overall(['PASS', 'NOT READ'], ['PASS']) == 'NOT READ', 'overall: a stage not read')
    ok(m.overall(['PASS'], ['NOT READ']) == 'NOT READ', 'overall: a judge not read')
    ok(m.leg_judges('f6') == [('e9-stage2.log', 'setup'), ('e9-stage3.log', 'next')], 'judges: f6')
    for leg in ('persist', 'replug'):
        ok(m.leg_judges(leg) == [('e9-stage2.log', 'setup'), ('e9-stage3.log', 'next'), ('e9-stage3.log', leg),
                                 ('e9-stage4.log', 'next')], 'judges: ' + leg)
    ok(m.leg_judges('none') == [], 'judges: none')
    base = flat([212, 208, 200], w=40, h=30)
    caret = bytearray(base.rgb)
    for y in range(5, 18):
        o = (y * 40 + 10) * 3
        caret[o:o + 3] = b'\0\0\0'
    caret = r.q.Screen(40, 30, bytes(caret))
    wide = bytearray(base.rgb)
    for y in range(5, 18):
        for x in range(10, 16):
            o = (y * 40 + x) * 3
            wide[o:o + 3] = b'\0\0\0'
    wide = r.q.Screen(40, 30, bytes(wide))
    ok(m.caret_only(base, base) and m.caret_only(base, caret), 'still: the same screen, or a caret of 13 pixels')
    ok(not m.caret_only(base, wide), 'still: a change 6 pixels wide is not a caret')
    ok(not m.caret_only(base, flat([212, 208, 200], w=40, h=31)), 'still: another size is a change')
    tall = flat([212, 208, 200], w=40, h=80)

    def patch(pw, ph):
        px = bytearray(tall.rgb)
        for y in range(ph):
            for x in range(pw):
                o = (y * 40 + x) * 3
                px[o:o + 3] = b'\0\0\0'
        return r.q.Screen(40, 80, bytes(px))
    ok(m.caret_only(tall, patch(1, 1)) and m.caret_only(tall, patch(4, 16)),
       'still: one pixel, and 4 wide by 16 high (64 pixels), are a caret')
    ok(not m.caret_only(tall, patch(5, 1)), 'still: 5 wide, one pixel high, is not a caret (the width limit alone)')
    ok(not m.caret_only(tall, patch(1, 65)), 'still: 1 wide, 65 high, is not a caret (the count limit alone)')
    ok(m.key_presses(0, list('AB12')) == ['ret', 'a', 'b', '1', '2', 'ret'], 'key: first try')
    ok(m.key_presses(1, list('A'))[:5] == ['tab'] * 4 + ['end'] and m.key_presses(1, list('A'))[-2:] == ['a', 'ret'],
       'key: second try empties the boxes first')
    ok(m.key_presses(2, list('A'))[0] == 'ret' and len(m.KEY_TRIES) == 3, 'key: three tries')
    ok(m.answer_file('xp64', 'none') == m.answer_file('xp', 'none'), 'xp64: same WINNT.SIF format as XP')
    for guest, leg in (('xp', 'f6'), ('xp', 'persist'), ('xp', 'replug'), ('2000', 'f6'), ('xp64', 'none')):
        t = m.answer_file(guest, leg)
        s = t.decode('ascii')
        ok(b'\r\n' in t and b'\n' not in t.replace(b'\r\n', b''), 'sif %s %s: CRLF' % (guest, leg))
        ok('productkey' not in s.lower() and 'productid' not in s.lower(), 'sif %s %s: no key' % (guest, leg))
        ok('"cmd /c ver > COM1"' in s, 'sif %s %s: the logon line' % (guest, leg))
        ok('DriverSigningPolicy=Ignore' in s and 'AutoPartition=0' in s and 'FileSystem=LeaveAlone' in s,
           'sif %s %s: unsigned drivers, the partition and format asked' % (guest, leg))
        two = leg in ('persist', 'replug')
        ok(('AutoLogonCount=2' in s) == two and ('AutoLogonCount=1' in s) != two,
           'sif %s %s: logons' % (guest, leg))
        ok(('/d 3 /f' in s) == two, 'sif %s %s: Start 3 only for persist and replug' % (guest, leg))
        if guest == '2000':
            ok('reg ' not in s and 'shutdown' not in s, 'sif 2000: no reg or shutdown')
        elif two:
            ok(s.index('/d 3 /f') < s.index('shutdown -r'), 'sif %s: Start 3 before the restart' % leg)
            ok(('shutdown -r -t 150' in s) == (leg == 'replug'), 'sif %s: time for the replug' % leg)
        else:
            ok('shutdown -s -t 20' in s and 'shutdown -r' not in s, 'sif xp f6: shuts down')
    img, d = flop()
    try:
        before = open(img, 'rb').read()
        files = m.packaged_files(img)
        data = bytes(range(256)) * 3
        m.add_root_file(img, 'WINNT.SIF', data)
        after = open(img, 'rb').read()
        ok(m.packaged_files(img) == dict(files, **{'WINNT.SIF': data}), 'floppy: the file added, the rest kept')
        S = m.floppy.SECTOR
        fat1 = after[S * m.floppy.RESERVED:S * (m.floppy.RESERVED + m.floppy.FAT_SECTORS)]
        fat2 = after[S * (m.floppy.RESERVED + m.floppy.FAT_SECTORS):S * (m.floppy.RESERVED + 2 * m.floppy.FAT_SECTORS)]
        ok(fat1 == fat2, 'floppy: both FATs alike')
        ok(after[:S] == before[:S], 'floppy: boot sector unchanged')
        changed = [k for k in range(0, len(after), S) if after[k:k + S] != before[k:k + S]]
        ok(len(changed) == 2 + 1 + 2, 'floppy: only two FAT sectors, the root and two data sectors change')
        try:
            m.add_root_file(img, 'WINNT.SIF', data)
            ok(False, 'floppy: a second WINNT.SIF refused')
        except ValueError:
            pass
    finally:
        shutil.rmtree(d)
    return bad


for what in rig_cases(r):
    check(False, 'rig: ' + what)

ev = r.EvQmp.__new__(r.EvQmp)
ev.events = [{'event': 'STOP'}, {'event': 'SHUTDOWN', 'data': {'guest': True, 'reason': 'guest-reset'}}]
check(ev.shutdown_reason() == 'guest-reset', 'the SHUTDOWN event\'s reason')
ev.events = []
check(ev.shutdown_reason() is None, 'no SHUTDOWN event: none')


def vnc_reply(w, h, pix):
    """One RFB 3.8 session with a bell and two raw rectangles in BGRX."""
    msg = b'RFB 003.008\n\x01\x01' + bytes(4)
    msg += struct.pack('>HH', w, h) + bytes(16) + struct.pack('>I', 4) + b'test'
    msg += b'\x02' + struct.pack('>BxH', 0, 2)
    top = h // 2
    for y0, rh in ((0, top), (top, h - top)):
        msg += struct.pack('>HHHHi', 0, y0, w, rh, 0)
        for y in range(y0, y0 + rh):
            for x in range(w):
                rr, gg, bb = pix(x, y)
                msg += bytes((bb, gg, rr, 0))
    return BytesIO(msg)


reply = vnc_reply(5, 3, lambda x, y: (x * 40, y * 80, 200))
sent = []
stream = SimpleNamespace(recv=reply.read, sendall=sent.append, settimeout=lambda sec: None, close=reply.close)
with patch.object(rfb.socket, 'create_connection', return_value=stream):
    w, h, rgb = rfb.grab(5900)
want = bytes(v for y in range(3) for x in range(5) for v in (x * 40, y * 80, 200))
check((w, h, rgb) == (5, 3, want), 'VNC: the screen read into memory, a bell skipped, two rectangles')
check(sent[:3] == [b'RFB 003.008\n', b'\x01', b'\x01']
      and sent[3:] == [bytes(4) + rfb.PIXEL_FORMAT, struct.pack('>BBHi', 2, 0, 1, 0),
                       struct.pack('>BBHHHH', 3, 0, 0, 0, 5, 3)], 'VNC: the client requests a full raw update')


def altered(path, changes, cases):
    """Each change applied alone to a copy of the file at path, loaded
    under the file's own name and folder, must fail at least one case."""
    with open(path, 'r') as f:
        text = f.read()
    for tag, what, old, new in changes:
        if text.count(old) != 1:
            check(False, 'altered %s: its text is not found once in %s' % (tag, os.path.basename(path)))
            continue
        mod = type(sys)('alt_' + tag)
        mod.__file__ = path
        try:
            exec(compile(text.replace(old, new), path, 'exec'), mod.__dict__)
            failed = cases(mod)
        except Exception as e:  # noqa: BLE001
            failed = ['raised %s' % e]
        check(bool(failed), 'altered %s (%s) is caught' % (tag, what))


altered(os.path.join(HERE, 'ustor_check.py'), [
    ('u1', 'the value read as decimal', 'int(m.group(2), 16)', 'int(m.group(2), 10) if m.group(2).isdigit() else 0'),
    ('u2', 'a write on a non-USB disk not failed',
     "    if value_of(ev, SET):\n        bad.append('a write of Start on a system whose disk is not USB')\n", ''),
    ('u3', 'any verdict taken for the bus', 'x[VERDICT] == NOT_USB and ', ''),
    ('u4', 'a failed relations request kept', "r.get('status') == 0 and ", ''),
    ('u5', 'the flush not required', ' and look.get(FLUSHED) == 0', ''),
    ('u6', 'the admission not required at setup',
     "    if last.get(ADMITTED) != 1:\n        bad.append('the write was not admitted')\n    if not wrote(last):\n"
     "        bad.append('Start was not set to 0 and flushed (verdict %s, set",
     "    if not wrote(last):\n        bad.append('Start was not set to 0 and flushed (verdict %s, set"),
    ('u7', 'every look taken for the shutdown\'s', "cur = {'when': 'start' if name == LOOK_START else 'shutdown'}",
     "cur = {'when': 'shutdown'}"),
    ('u8', 'persist: the 3 set by hand not required',
     "    if last.get(START) != 3:\n        bad.append('the shutdown look read Start %s, not the 3 set by hand'",
     "    if False:\n        bad.append('the shutdown look read Start %s, not the 3 set by hand'"),
    ('u9', 'next: the 0 at start not required', '    if first.get(START) != 0:', '    if False:'),
    ('u10', 'replug: a list kept after the shutdown look counted', 'between = relations(ev[drops[-1]:end])',
     'between = relations(ev[drops[-1]:])'),
    ('u11', 'replug: an empty drop counted', 'if n == DROPPED and v >= 1', 'if n == DROPPED'),
    ('u12', 'replug: a list kept before the drop counted', 'between = relations(ev[drops[-1]:end])',
     'between = relations(ev[:end])'),
    ('u16', 'the thread\'s run end closes a look at shutdown too',
     "            if cur is not None and cur['when'] == 'start':\n                cur = None",
     "            if True:\n                cur = None"),
    ('u17', 'next: a retried look before the value taken', " and VERDICT in x and START in x]", " and VERDICT in x]"),
    ('u13', 'rel: no look made a failure, not unread', "return result(bad, ['no look", "return result(bad + ['no look"),
    ('u14', 'setup: a value already 0 not marked unread',
     '    if last.get(START) == 0 and last.get(VERDICT) == VALUE_ZERO:', '    if False:'),
    ('u15', 'setup: the match count not required',
     "    if last.get(MATCHES) != 1:\n        bad.append('the shutdown look matched %s PDOs, not 1' % "
     "last.get(MATCHES))\n    elif",
     "    if False:\n        pass\n    elif"),
], ustor_cases)

altered(os.path.join(HERE, 'run_f6install.py'), [
    ('r1', 'Setup\'s power-off taken for its restart',
     "    if not reset:\n        return 'FAIL', 'Setup ended with %s, not a restart' % reason\n", ''),
    ('r2', 'unread screens of Setup ignored',
     "    if unread:\n        return 'NOT READ', '%d screen(s) could not be read: a STOP",
     "    if False:\n        return 'NOT READ', '%d screen(s) could not be read: a STOP"),
    ('r3', 'the desktop not required', '    if not desktop:\n', '    if False:\n'),
    ('r4', 'any end taken as the guest\'s', "    if reason not in ('guest-shutdown', 'guest-reset'):", '    if False:'),
    ('r5', 'a failure not kept', "return 'FAIL' if 'FAIL' in vs else 'NOT READ'", "return 'NOT READ'"),
    ('r6', 'stage 4 not judged', "('e9-stage3.log', leg),\n                ('e9-stage4.log', 'next')]",
     "('e9-stage3.log', leg)]"),
    ('r7', 'one FAT written', 'for k in range(floppy.FATS):', 'for k in range(1):'),
    ('r8', 'the key typed as given', 'out += [c.lower() for c in chars]', 'out += list(chars)'),
    ('r9', 'the new file\'s first cluster not recorded', 'free[0] if free else 0, len(data)', '0, len(data)'),
    ('r11', 'any change taken for a caret', '    return n <= 64 and box[2] - box[0] < 4', '    return True'),
    ('r12', 'a caret taken for a change', '    return n <= 64 and box[2] - box[0] < 4', '    return False'),
    ('r13', 'the width of a caret not limited', '    return n <= 64 and box[2] - box[0] < 4', '    return n <= 64'),
    ('r14', 'the pixels of a caret not limited', '    return n <= 64 and box[2] - box[0] < 4',
     '    return box[2] - box[0] < 4'),
    ('r10', 'Start 3 set in the f6 leg too', "        if leg in ('persist', 'replug'):\n            runs += [",
     "        if True:\n            runs += ["),
], rig_cases)

print('%d checks, %d failed' % (n[0], len(fails)))
sys.exit(1 if fails else 0)
