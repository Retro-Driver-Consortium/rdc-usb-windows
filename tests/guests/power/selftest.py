"""Host self-test of run_power.py (README.md): its parsers fed known text,
its QEMU command line built for a set-up start and a leg start, and the
labels guest\\PLEG.CMD calls checked against the ones it defines. No QEMU,
no guest. Python 3, standard library only.

  python selftest.py

Exit 0 when every check passes, 1 otherwise; each check is printed.
"""

import argparse
import contextlib
import io
import json
import os
import re
import sys
import tempfile
from pathlib import Path
from unittest.mock import Mock, patch

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_power as rp     # noqa: E402

RESULTS = []


def check(name, got, want):
    ok = got == want
    RESULTS.append(ok)
    print('%s %s%s' % ('PASS' if ok else 'FAIL', name, '' if ok else ': got %r, want %r' % (got, want)))


TRACE = '\n'.join([
    'usb_xhci_port_link port 1, pls 7',      # 0  kbd attached
    'usb_xhci_port_link port 1, pls 0',      # 1
    'usb_xhci_port_notify port 1, bits 0x1',  # 2
    'usb_xhci_port_link port 4, pls 7',      # 3  hub attached
    'usb_xhci_port_link port 4, pls 0',      # 4
    'usb_xhci_port_link port 2, pls 3',      # 5  mouse suspended, idle
    'usb_xhci_port_link port 1, pls 3',      # 6  kbd suspended, idle
    'usb_xhci_port_link port 2, pls 0',      # 7  mouse resumed, after idle
    'usb_xhci_port_link port 4, pls 3',      # 8  every port at the shut down
    'usb_xhci_port_link port 1, pls 0',      # 9
]) + '\n'


def helper_stage_checks(args):
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        medium = root / 'medium'
        medium.mkdir()
        a = argparse.Namespace(**vars(args))
        a.e0cm = str(root / 'E0CM.EXE')
        rig = rp.Power(a)
        with patch.object(rig, 'install_tool') as install:
            try:
                rig.prepare()
            except SystemExit as e:
                check('missing helper is reported before starting preparation',
                      ('E0HELP.EXE' in str(e), install.called), (True, False))
            else:
                check('missing helper is reported before starting preparation', False, True)
        helper = root / 'E0HELP.EXE'
        helper.write_bytes(b'test E0HELP')
        a.e0help = str(helper)
        try:
            rig.guest_helper()
        except SystemExit as e:
            check('mismatched helper is rejected', 'must be the pinned E0HELP.EXE' in str(e), True)
        else:
            check('mismatched helper is rejected', False, True)
        with patch.object(rp.run_e0, 'HELPER_SHA256', rp.q.sha256_file(helper).lower()):
            rig.stage_guest(str(medium), rig.guest_helper(), matrix=True)
        check('E0HELP staged byte for byte', (medium / 'E0HELP.EXE').read_bytes(), helper.read_bytes())
        check('new medium omits retired autostart scripts',
              any((medium / name).exists() for name in rp.run_e0.LEGACY_POLLER), False)
        check('matrix supplies its own finite legs',
              any((medium / name).exists() for name in ('E0LEG.CMD', 'E0LEG.BAT')), False)
        for name in ('E0SETUP.REG', 'E0SETNT.REG'):
            check(name + ' registers E0HELP',
                  r'"E0LEG"="C:\\E0\\E0HELP.EXE"' in (medium / name).read_text(), True)
        for name in ('E0SETUP.BAT', 'E0SETUP.CMD'):
            setup = (medium / name).read_text()
            check(name + ' installs E0HELP', r'%1:\E0HELP.EXE C:\E0\E0HELP.EXE' in setup, True)
        setup = (medium / 'E0SETUP.CMD').read_text()
        check('E0HELP keeps the highest-level logon task',
              r'/tn E0LEG /tr "C:\E0\E0HELP.EXE" /sc onlogon /rl highest' in setup, True)
        check('E0HELP setup preserves the numeric QXL stage status on COM1',
              '>COM1 echo E0 QXL STAGE %QE%' in setup.splitlines(), True)
        old = root / 'legacy-medium'
        old.mkdir()
        rig.stage_guest(str(old), None)
        check('legacy staging can still supply the old bootstrap and finite legs',
              all((old / name).is_file() for name in rp.run_e0.LEGACY_POLLER + ('E0LEG.CMD',)), True)


def uas_image_checks(args):
    # A distinct MBR signature must leave the partition and payload intact.
    mbr = bytearray(512)
    mbr[440:444] = bytes.fromhex('FA FD 1A BE')
    mbr[446:462] = bytes.fromhex('80 01 01 00 06 0F FF FF 3F 00 00 00 C1 BF 0F 00')
    mbr[510:512] = bytes.fromhex('55 AA')
    original = bytes(mbr) + b'partition and payload'
    for removable in ('on', 'off'):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            medium = root / 'medium'
            medium.mkdir()
            (medium / 'E0DATA').mkdir()
            for name in ('E0LEG.CMD', 'E0LEG.BAT'):
                (medium / name).touch()
            probe = root / 'probe.exe'
            probe.write_bytes(b'test probe')
            a = argparse.Namespace(**vars(args))
            a.uas, a.psleep, a.prun = removable, str(probe), str(probe)
            a.keepbot, a.ss = '0', '0'
            rig = rp.Power(a)
            rig.dir, rig.medium, rig.pkg, rig.qimg = tmp, str(medium), {}, 'qemu-img'
            formats = []

            def convert(command, **kwargs):
                _, _, _, source_format, _, dest_format, source, dest = command
                formats.append((source_format, dest_format))
                if source_format == 'vvfat':
                    check('UAS %s stages the FAT payload' % removable,
                          sorted(p.name for p in Path(source[len('fat:16:'):]).iterdir()),
                          ['PRUN.EXE', 'PRUNDATA.BIN', 'UASHOLD.BIN'])
                    data = original
                else:
                    data = Path(source).read_bytes()
                Path(dest).write_bytes(data)

            with patch.object(rp.run_matrix.Matrix, 'prepare'), patch.object(
                    rp.q.subprocess, 'run', side_effect=convert):
                rig.prepare()
            if removable == 'on':
                expected = original
                expected_formats = [('vvfat', 'qcow2')]
            else:
                expected = original[:440] + b'UAS1' + original[444:]
                expected_formats = [('vvfat', 'raw'), ('raw', 'qcow2')]
            check('UAS %s image conversion path' % removable, formats, expected_formats)
            check('UAS %s MBR and payload bytes' % removable,
                  Path(rig.uas_disk).read_bytes(), expected)


def win7_watch_checks():
    pixels = bytearray(800 * 600 * 3)
    screen = rp.q.Screen(800, 600, pixels)

    def put(x, y, colour):
        i = (y * screen.w + x) * 3
        pixels[i:i + 3] = bytes(colour)

    # The unsigned red banner stays visible behind the foreground notice.
    for y in range(146, 188):
        for x in range(142, 642):
            put(x, y, (220, 0, 0))
    x, y = 228, 141
    put(x, y, (250, 239, 74))
    put(x + 322, y - 4, (232, 166, 153))
    check('other warning with a yellow icon and red Close is ignored',
          rp.win7_wga_foreground(screen), False)
    for row, pattern in zip((0, 5), rp.WGA_CAPTION):
        for col, mark in enumerate(pattern):
            put(x + 12 + col, y + row, (30, 30, 30) if mark == '#' else (170, 195, 220))

    watch = rp.Win7StandbyWatch(48990, 'dvorak', 'nt6', HERE, lambda line: None)
    watch.prefix = 'b1-'
    with patch.object(watch, 'keep', return_value='fixture.png') as keep, \
            patch.object(rp.q, 'send_chord') as chord, patch.object(rp.q, 'hmp') as hmp, \
            patch.object(rp.time, 'sleep'):
        watch.looknt6(screen)
        check('foreground optional update closes before the publisher click',
              (keep.call_args.args[1], chord.call_args.args, hmp.call_count),
              ('optional-update', (48990, 'alt-f4'), 0))

        put(x + 322, y - 4, (191, 195, 200))
        check('inactive optional update caption does not get Alt+F4',
              rp.win7_wga_foreground(screen), False)
        watch.looknt6(screen)
        check('unsigned red without publisher template gets no click',
              (keep.call_args.args[1], chord.call_count, hmp.call_count),
              ('modal-not-recognised', 1, 0))


def windows_2000_checks(args, marks):
    a = argparse.Namespace(**vars(args))
    a.guest, a.standby, a.uas = '2000', None, 'on'
    generic = rp.run_e0.Reading(a)
    power = rp.Power(a)
    matrix = rp.run_matrix.Matrix(a)
    for rig, expected_class, expected_hook in (
            (generic, rp.run_e0.screens.Watcher, None),
            (power, rp.run_matrix.Watch, power.answer_2000_restart),
            (matrix, rp.run_matrix.Watch, None)):
        rig.start = Mock(return_value=Mock(**{'poll.return_value': 0}))
        rig.ended, rig.note = Mock(return_value=True), Mock()
        with patch.object(rp.q, 'stop_qemu'):
            rig.leg()
        check('2000 %s chooses the expected watcher' % type(rig).__name__,
              type(rig.watcher), expected_class)
        check('2000 %s restart hook' % type(rig).__name__,
              getattr(rig.watcher, 'answer_windows_2000_restart', None), expected_hook)

    a.acpi_2000 = a.keepbot = a.ss = a.expect_uas = a.expect_bot = None
    with patch.object(rp, 'Power') as factory, patch.object(rp.os.path, 'isfile', return_value=True):
        mock = factory.return_value
        mock.leg.return_value = mock.standby_pass = True
        for binding, read, expected in (('PASS', 'uas-read PASS', 0), ('PASS', 'uas-s3-read PASS', 1),
                                        ('PASS', 'uas-read FAIL', 1), ('FAIL', 'uas-read PASS', 1)):
            mock.all_lines.return_value = ['E0 CHECK uas-binding ' + binding, 'E0 CHECK ' + read]
            check('2000 verdict with binding %s and %s' % (binding, read), rp.one(a), expected)

    with tempfile.TemporaryDirectory() as tmp:
        d = Path(tmp, '2000')
        d.mkdir()
        lines = ['E0 CHECK uas-binding PASS UAS0001', 'E0 CHECK uas-read PASS F:', 'E0 END']
        shifted = re.sub(r'(port )(\d+)', lambda m: m[1] + str(int(m[2]) + 5), TRACE)
        (d / 'trace-b4.log').write_text(shifted, encoding='ascii')
        for guest in ('xp', '2000'):
            a.guest = guest
            rig = rp.Power(a)
            rig.disk, rig.medium, rig.stick, rig.uas_disk = 'os.qcow2', 'medium', 'bot.qcow2', 'uas.qcow2'
            qemu_args = rig.qemu_args('b4')
            check(guest + ' UAS controller has five USB 3 ports', 'qemu-xhci,id=xh,p2=5,p3=5' in qemu_args, True)
            rec = dict(guest=guest, lines=lines, qemu_args=qemu_args, marks=marks, hub={'plugged': True})
            (d / 'result.json').write_text(json.dumps(rec), encoding='ascii')
            _, result = rp.evaluate(d)
            check(guest + ' UAS summary names USB 2 devices after the USB 3 ports',
                  result['ss'], 'idle: ports in U3 [6, 7] (kbd, mouse); brought back to U0 after it [7]')
            check(guest + ' UAS summary identifies the shifted hub port',
                  result['hub'], 'hub port 9 never in U3 in that start')
        with contextlib.redirect_stdout(io.StringIO()) as summary:
            rp.summary(tmp)
        report = summary.getvalue()
        check('2000 summary reports the direct UAS read', bool(re.search(r'uas-read\s+PASS', report)), True)
        check('2000 summary omits sleep and wake verdicts', bool(re.search(r'\b(s3|s4|sleep|standby|woken)\b',
                                                                          report, re.I)), False)


def main():
    argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter).parse_args()
    links = rp.parse_links(TRACE)
    check('parse_links count', len(links), 9)
    check('parse_links first', links[0], (0, 1, 7))
    check('parse_links skips notify', [x[0] for x in links][:4], [0, 1, 3, 4])
    check('link_reading idle', rp.link_reading(links, 5, 7), {'u3': [1, 2], 'back': []})
    check('link_reading after', rp.link_reading(links, 5, 8), {'u3': [1, 2], 'back': [2]})
    check('link_reading whole', rp.link_reading(links), {'u3': [1, 2, 4], 'back': [1, 2]})
    marks = [{'name': 'idle-start', 'boot': 'b4', 'trace_line': 5},
             {'name': 'idle-end', 'boot': 'b4', 'trace_line': 7},
             {'name': 'ss-done', 'boot': 'b4', 'trace_line': 8}]
    ss = rp.ss_reading(links, marks, True)
    check('ss idle ports', ss['idle_u3'], [1, 2])
    check('ss brought back', ss['back_after'], [2])
    check('ss hub kept out of U3 before ss-done', ss['hub_port_u3'], False)
    check('ss text', ss['text'], 'idle: ports in U3 [1, 2] (kbd, mouse); brought back to U0 after it [2]')
    # A resume during the idle time, and a U3 only after it, are not
    # "brought back after the idle time".
    mixed = rp.parse_links('\n'.join(['usb_xhci_port_link port 4, pls 0', 'usb_xhci_port_link port 1, pls 3',
                                      'usb_xhci_port_link port 1, pls 0', 'x',
                                      'usb_xhci_port_link port 2, pls 3', 'usb_xhci_port_link port 2, pls 0']))
    mm = [{'name': 'idle-start', 'trace_line': 1}, {'name': 'idle-end', 'trace_line': 3},
          {'name': 'ss-done', 'trace_line': 6}]
    ms = rp.ss_reading(mixed, mm, True)
    check('ss resume inside idle and U3 after idle not counted', (ms['idle_u3'], ms['back_after']), ([1], []))
    check('ss no ss-done: not read', rp.ss_reading(links, marks[:2], True)['hub_port_u3'], None)
    check('ss no mark', rp.ss_reading(links, [], True)['idle_u3'], None)
    check('ss no trace: not read', rp.ss_reading([], marks, True)['hub_text'],
          'not read (no link state in the trace)')
    check('ss hub refused: not read', rp.ss_reading(links, marks, False)['hub_text'],
          'not read (the hub was not plugged)')
    nohub = [x for x in links if x[1] != 4]
    check('ss no link on the hub port: not read', rp.ss_reading(nohub, marks, True)['hub_port_u3'], None)
    # A port already in U3 when the idle time starts, brought back after it.
    early = rp.parse_links('\n'.join(['usb_xhci_port_link port 4, pls 0', 'usb_xhci_port_link port 2, pls 3',
                                      'x', 'x', 'usb_xhci_port_link port 2, pls 0']))
    em = [{'name': 'idle-start', 'trace_line': 2}, {'name': 'idle-end', 'trace_line': 3},
          {'name': 'ss-done', 'trace_line': 5}]
    es = rp.ss_reading(early, em, True)
    check('ss U3 before the idle start counted', (es['idle_u3'], es['back_after']), ([2], [2]))
    sv = rp.ss_value_exits(['E0 EXIT ss-machine 0', 'E0 EXIT ss-dev-sel 1 "USB\\VID_0627&PID_0001\\1"',
                            'E0 EXIT ss-dev-sel 0 "USB\\VID_0627&PID_0001\\2"', 'E0 EXIT suspend-s3 0'])
    check('ss_value_exits keeps each device', sv, ['ss-machine 0', 'ss-dev-sel 1 USB\\VID_0627&PID_0001\\1',
                                                    'ss-dev-sel 0 USB\\VID_0627&PID_0001\\2'])

    cold = ['E0 BOOT nt', 'E0 PHASE 2 sleep', 'E0 WANT wake s3', 'E0 NOTE s3 returned',
            'E0 NOTE s4 hibernating']
    resumed = ['E0 BOOT RESUMED s4', 'E0 EXIT suspend-s4 0', 'E0 NOTE s4 returned', 'E0 POWEROFF']
    serials = [('b1', ['E0 BOOT nt', 'E0 PHASE 1 install']), ('b2', cold), ('b3', resumed),
               ('b4', ['E0 BOOT nt', 'E0 PHASE 3 selective', 'E0 END'])]
    check('boot_kinds', rp.boot_kinds(serials), {'b1': 'cold', 'b2': 'cold', 'b3': 'resumed', 'b4': 'cold'})
    check('s4 resumed', rp.s4_reading(serials)['outcome'], 'resumed from hibernation')
    same = [('b2', cold + ['E0 EXIT suspend-s4 1', 'E0 BOOT RESUMED s4', 'E0 NOTE s4 returned'])]
    check('s4 same start', rp.s4_reading(same)['outcome'], 'returned without a restart (no hibernation)')
    coldback = [('b2', cold), ('b3', ['E0 BOOT nt', 'E0 NOTE s4 returned'])]
    check('s4 cold start', rp.s4_reading(coldback)['outcome'], 'returned in a start that began cold')
    check('s4 not read', rp.s4_reading(serials[:1])['outcome'], 'not read')
    check('s4 no return', rp.s4_reading(serials[:2])['outcome'], 'no return seen')
    lines = ['E0 CHECK kbd-s3 PASS token K1 after 5 s', 'E0 CHECK stick-s3-write FAIL copy exit 1, fc exit 2',
             'E0 EXIT suspend-s3 0', 'E0 EXIT ss-dev-sel 0 "USB\\VID_0627&PID_0001\\1"']
    check('checks_of', rp.checks_of(lines), {'kbd-s3': ('PASS', 'token K1 after 5 s'),
                                              'stick-s3-write': ('FAIL', 'copy exit 1, fc exit 2')})
    check('exits_of', rp.exits_of(lines), {'suspend-s3': '0', 'ss-dev-sel': '0'})
    dbg = ('rdcuxhci: hcd: suspend sequence, slot/kind/outcome/state=01010203\n'
           'rdcuxhci: hcd: idle notification held, port=00000002\n'
           'rdcuxhci: hcd: resume keep, restored, port/slot=00020001\n')
    c = rp.debug_counts(dbg)
    check('debug_counts', (c['suspend-sequence'], c['idle-held'], c['resume-keep'], c['power-minor']), (1, 1, 1, 0))
    check('sleep_skipped', rp.sleep_skipped(['E0 NOTE s3 not tried: powercfg exit 1', 'E0 NOTE s3 returned']),
          {'s3': 'powercfg exit 1'})
    check('s3_text returned', rp.s3_text({'suspended_after_s': None, 'returned_after_s': 4}, '2'),
          'not suspended; sleep-call return detected 4 s after the host handled the standby-request marker; no wake sent; suspend exit 2')
    check('s3_text timed out', rp.s3_text({'suspended_after_s': None}, '-'),
          'not suspended within 300 s; no wake sent; suspend exit -')
    check('s3_text slept', rp.s3_text({'suspended_after_s': 12, 'status_after': 'running'}, '0'),
          'suspended after 12 s; woken: status running; suspend exit 0')
    check('nt profiles only', ('xp' in rp.nt_profiles(), '98se' in rp.nt_profiles(), 'me' in rp.nt_profiles()),
          (True, False, False))

    # The command line: devices and the trace on every leg start, none of
    # the devices at the set-up start, never the matrix's cold hub.
    a = argparse.Namespace(guest='xp', layout=None, work=os.path.join(HERE, 'no-such-work'), port=48990,
                           qemu='qemu-system-x86_64', cdrom=None, sleep=30, package=HERE)
    r = rp.Power(a)
    r.disk, r.medium, r.stick = 'disk.qcow2', 'medium', 'stick.qcow2'
    leg = r.qemu_args('b2')
    setup = r.qemu_args('setup')
    devs = [leg[i + 1] for i, x in enumerate(leg) if x == '-device']
    check('leg start: kbd bound to the display',
          'usb-kbd,id=e0kbd,bus=xh.0,port=1,display=e0vga' in devs, True)
    check('leg start: mouse', 'usb-mouse,id=e0mouse,bus=xh.0,port=2' in devs, True)
    check('leg start: stick', any(x.startswith('usb-storage,id=e0stick,bus=xh.0,port=3,drive=e0stk') for x in devs),
          True)
    check('leg start: no hub', any(x.startswith('usb-hub') for x in devs), False)
    check('leg start: trace events', [leg[i + 1] for i, x in enumerate(leg) if x == '-trace'], rp.TRACE_EVENTS)
    check('leg start: trace file', leg[leg.index('-D') + 1].endswith('trace-b2.log'), True)
    check('leg start: controller p3=0', 'qemu-xhci,id=xh,p2=4,p3=0' in devs, True)
    check('set-up start: no USB device', any(x.startswith(('usb-kbd', 'usb-mouse', 'usb-storage'))
                                             for x in [setup[i + 1] for i, x in enumerate(setup) if x == '-device']),
          False)
    check('name', leg[leg.index('-name') + 1], 'pw-xp')
    check('XP install keeps the USB test mouse',
          'usb-mouse,id=e0mouse,bus=xh.0,port=2' in r.qemu_args('b1'), True)
    check('profile display by default', 'VGA,id=e0vga,addr=0x2' in devs, True)
    a.vga = 'cirrus-vga'
    rv = rp.Power(a)
    rv.disk, rv.medium, rv.stick = 'disk.qcow2', 'medium', 'stick.qcow2'
    vd = rv.qemu_args('b2')
    check('--vga replaces the display', 'cirrus-vga,id=e0vga,addr=0x2' in vd and 'VGA,id=e0vga,addr=0x2' not in vd,
          True)
    check('--vga leaves the shared profile alone', rp.run_e0.PROFILES['xp']['vga'], 'VGA')
    windows_2000_checks(a, marks)

    a.standby = 'keep'
    standby_args = r.qemu_args('b2')
    check('standby enables reset trace',
          [standby_args[i + 1] for i, x in enumerate(standby_args) if x == '-trace'],
          rp.TRACE_EVENTS + ['usb_xhci_reset'])
    s3 = {'suspended_after_s': 1, 'status_after': 'running'}
    rec = {'lines': ['E0 EXIT suspend-s3 0', 'E0 CHECK stick-s3-write PASS',
                     'E0 CHECK stick-s3-read PASS', 'E0 CHECK kbd-s3 PASS'],
           'rand_sha256': 'expected', 'stick_readback_sha256': {'RAND2.BIN': 'expected'}}
    for mode, keep, bot, old in [('keep', 1, 2, 'PASS'), ('fallback', 0, 0, 'LOST')]:
        logs = {'standby-settings': ('    RdcUsbXhciResumeReinit    REG_DWORD    0x2\r\n'
                                     '    RdcUsbResumeKeep    REG_DWORD    0x%x\r\n'
                                     '    RdcUsbResumeKeepBot    REG_DWORD    0x%x\r\n' % (keep, bot)),
                'psleep-s3': 'PSLEEP: retained read ' + old}
        reset = ['usb_xhci_reset']
        rows = rp.standby_checks(mode, rec, logs, s3, reset)
        check(mode + ': all standby checks pass', all(rows.values()), True)
        check(mode + ': missing reset after wake fails',
              rp.standby_checks(mode, rec, logs, s3, [])['reinitialized'], False)
        check(mode + ': mismatched retained read fails',
              rp.standby_checks(mode, rec, dict(logs, **{'psleep-s3': 'other'}), s3, reset)['old-handle'], False)
        check(mode + ': missing settings fails',
              rp.standby_checks(mode, rec, {}, s3, reset)['settings'], False)
        check(mode + ': missing sleep status fails',
              rp.standby_checks(mode, rec, logs, {}, reset)['sleep-and-wake'], False)
        lost_io = dict(rec, lines=rec['lines'][:-1], stick_readback_sha256={})
        rows = rp.standby_checks(mode, lost_io, logs, s3, reset)
        check(mode + ': missing fresh checks and readback fail',
              (rows['fresh-io'], rows['host-readback']), (False, False))
        expected = (b'REGEDIT4\r\n\r\n'
                    b'[HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\RdcUsb]\r\n'
                    b'"RdcUsbXhciResumeReinit"=dword:00000002\r\n'
                    b'"RdcUsbResumeKeep"=dword:%08x\r\n'
                    b'"RdcUsbResumeKeepBot"=dword:%08x\r\n' % (keep, bot))
        check(mode + ': emitted settings bytes', rp.standby_reg(mode), expected)

    a.guest = '7'
    a.vga = None
    for removable in ('on', 'off'):
        a.uas = removable
        r7 = rp.Power(a)
        r7.disk, r7.medium, r7.stick, r7.uas_disk = 'os.qcow2', 'medium', 'bot.qcow2', 'uas.qcow2'
        install = r7.qemu_args('b1')
        args = r7.qemu_args('b2')
        check(removable + ': the install can use PS/2',
              (r7.watch_class, 'usb-mouse,id=e0mouse,bus=xh.0,port=2' in install),
              (rp.Win7StandbyWatch, False))
        check(removable + ': the measurement restores the USB test mouse',
              'usb-mouse,id=e0mouse,bus=xh.0,port=2' in args, True)
        check(removable + ': install and measurement keep the guest clock',
              ([cmd[cmd.index('-rtc') + 1] for cmd in (install, args)], a.sleep),
              (['base=localtime', 'base=localtime'], 30))
        check(removable + ': keep USB 2.0 port numbering',
              'qemu-xhci,id=xh,p2=4,p3=0' in args, True)
        check(removable + ': explicit S3 on the pc machine',
              (args[args.index('-machine') + 1], args[args.index('-global') + 1]),
              ('pc', 'PIIX4_PM.disable_s3=0'))
        check(removable + ': UAS on root port 4',
              'usb-uas,id=uas0,bus=xh.0,port=4,serial=UAS0001' in args, True)
        check(removable + ': SCSI disk with requested RMB',
              'scsi-hd,bus=uas0.0,drive=e0uas,serial=UAS0001,removable=' + removable in args, True)
        check(removable + ': no UAS disk at setup',
              not any('uas0' in arg for arg in r7.qemu_args('setup')), True)

    win7_watch_checks()
    helper_stage_checks(a)
    uas_image_checks(a)

    with tempfile.TemporaryDirectory() as tmp:
        source = Path(tmp, 'driver')
        source.mkdir()
        medium = Path(tmp, 'medium')
        medium.mkdir()
        psleep = Path(tmp, 'PSLEEP.EXE')
        psleep.touch()
        qxl = argparse.Namespace(**vars(a))
        qxl.win7_qxl, qxl.psleep, qxl.uas = str(source), str(psleep), None
        qxl.keepbot = qxl.ss = None
        rig = rp.Power(qxl)
        rig.dir = tmp
        rig.disk, rig.stick, rig.medium, rig.pkg = 'os.qcow2', 'bot.qcow2', str(medium), {}
        for tag, display in (('setup', 'VGA'), ('b1', 'VGA'), ('b2', 'qxl-vga'), ('b3', 'qxl-vga')):
            cmd = rig.qemu_args(tag)
            check('QXL display on ' + tag, [arg for arg in cmd if ',id=e0vga,' in arg],
                  [display + ',id=e0vga,addr=0x2'])
            check('QXL guest has one virtual processor on ' + tag, cmd[cmd.index('-smp') + 1], '1')
        hw = rp.run_e0.PROFILES['7']['hw']
        check('QXL leaves the ordinary Windows 7 profile at two processors', hw[hw.index('-smp') + 1], '2')
        check('QXL measurement keeps the screen keyboard',
              'usb-kbd,id=e0kbd,bus=xh.0,port=1,display=e0vga' in cmd, True)
        with patch.object(rp.run_matrix.Matrix, 'prepare') as prepare:
            try:
                rig.prepare()
            except SystemExit as e:
                check('QXL missing package fails before preparing overlay',
                      ('missing QXL package file:' in str(e), prepare.called), (True, False))
            else:
                check('QXL missing package fails before preparing overlay', False, True)
            for name in rp.QXL_FILES:
                (source / name).write_bytes(name.encode('ascii'))
            for name in ('E0LEG.CMD', 'E0LEG.BAT'):
                (medium / name).touch()
            rig.prepare()
        check('QXL files staged intact and inventoried',
              {p.name: rp.q.sha256_file(p) for p in (medium / 'QXL').iterdir()},
              {p.name: rig.pkg.get('QXL/' + p.name) for p in source.iterdir()})
        check('QXL staging uses its own input directory',
              all((medium / 'QXL' / name).read_bytes() == (source / name).read_bytes()
                  for name in rp.QXL_FILES), True)
        xp = argparse.Namespace(**vars(qxl))
        xp.guest, xp.xp_qxl, xp.win7_qxl = 'xp', str(source), None
        xp.rdcudev = tmp
        xp_rig = rp.Power(xp)
        xp_rig.dir = tmp
        xp_rig.disk, xp_rig.stick = 'os.qcow2', 'bot.qcow2'
        xp_medium = Path(tmp, 'xp-medium')
        xp_medium.mkdir()
        xp_rig.medium, xp_rig.pkg = str(xp_medium), {}
        for tag in ('setup', 'b1', 'b2'):
            cmd = xp_rig.qemu_args(tag)
            check('XP QXL display on ' + tag, [arg for arg in cmd if ',id=e0vga,' in arg],
                  ['qxl-vga,id=e0vga,addr=0x2'])
            check('XP QXL advertises S3 on ' + tag, 'PIIX4_PM.disable_s3=0' in cmd, True)
            check('XP QXL has one processor on ' + tag, cmd[cmd.index('-smp') + 1], '1')
        hw = rp.run_e0.PROFILES['xp']['hw']
        check('XP QXL leaves the ordinary XP profile at two processors', hw[hw.index('-smp') + 1], '2')
        check('XP QXL measurement keeps USB input',
              ('usb-kbd,id=e0kbd,bus=xh.0,port=1,display=e0vga' in cmd,
               'usb-mouse,id=e0mouse,bus=xh.0,port=2' in cmd), (True, True))
        with patch.object(rp.run_matrix.Matrix, 'prepare') as prepare:
            try:
                xp_rig.prepare()
            except SystemExit as e:
                check('XP QXL requires its update helper before preparing the overlay',
                      ('requires a built x86 RDCUDEV.EXE' in str(e), prepare.called), (True, False))
            else:
                check('XP QXL requires its update helper before preparing the overlay', False, True)
            helper = Path(xp.rdcudev, 'x86', 'RDCUDEV.EXE')
            helper.parent.mkdir()
            helper.write_bytes(b'test helper')
            prepare.side_effect = lambda: (xp_medium / 'RDCUDEV.EXE').write_bytes(helper.read_bytes())
            for name in ('E0LEG.CMD', 'E0LEG.BAT'):
                (xp_medium / name).touch()
            xp_rig.prepare()
        check('XP QXL marks the medium and inventories the matrix update helper',
              ((xp_medium / 'XPQXL.ON').is_file(), xp_rig.pkg['RDCUDEV.EXE']),
              (True, rp.q.sha256_file(helper)))
    setup = (Path(HERE).parent / 'guest' / 'E0SETUP.CMD').read_text(encoding='ascii')
    check('QXL stage status redirects stdout before the numeric exit code',
          '>COM1 echo E0 QXL STAGE %QE%' in setup.splitlines(), True)

    for keepbot, bot_line in (('0', 'dword:00000000'), ('2', 'dword:00000002'), ('absent', '-')):
        for ss in ('0', '1'):
            reg = rp.standby_reg('keep', keepbot, ss).decode('ascii').splitlines()
            check('registry keepbot=%s ss=%s' % (keepbot, ss), reg[3:],
                  ['"RdcUsbXhciResumeReinit"=dword:00000002', '"RdcUsbResumeKeep"=dword:00000001',
                   '"RdcUsbResumeKeepBot"=' + bot_line, '"RdcUsbSelectiveSuspend"=dword:0000000' + ss])
    a.keepbot, a.ss = 'absent', '1'
    a.expect_bot, a.expect_uas = None, None
    grid_rec = dict(rec, lines=rec['lines'] + ['E0 EXIT install 3', 'E0 EXIT keepbot-delete 0',
                    'E0 CHECK uas-binding PASS', 'E0 CHECK prun-ready PASS',
                    'E0 CHECK uas-s3-read PASS', 'E0 EXIT prun -1073741818'])
    grid_logs = {
        'standby-settings': ('RdcUsbXhciResumeReinit REG_DWORD 0x2\n'
                             'RdcUsbResumeKeep REG_DWORD 0x1\n'
                             'RdcUsbSelectiveSuspend REG_DWORD 0x1'),
        'psleep-s3': ('PSLEEP: PRUN at wake alive\nPSLEEP: wake marker PASS\n'
                      'PSLEEP: retained read PASS\n'
                      'PSLEEP: UAS retained read PASS\n'
                      'PSLEEP: settled retained read PASS\n'
                      'PSLEEP: UAS settled retained read LOST, error 21\n'),
        'wake-ring': 'resume.keep.port=0000040B\npnp.pdo=00041700',
    }
    result, row = rp.standby_grid(a, grid_rec, grid_logs, s3, ['usb_xhci_reset'])
    check('grid completed with lost UAS handle and PRUN exception', all(result.values()), True)
    check('grid old handles are independent', (row['bot_old_handle'], row['uas_old_handle']), ('kept', 'LOST'))
    both_lost = grid_logs['psleep-s3'].replace('settled retained read PASS', 'settled retained read LOST, error 21')
    result, row = rp.standby_grid(a, grid_rec, dict(grid_logs, **{'psleep-s3': both_lost}), s3,
                                  ['usb_xhci_reset'])
    check('grid wake can pass with both old handles lost',
          (result['sleep-and-wake'], row['bot_old_handle'], row['uas_old_handle']), (True, 'LOST', 'LOST'))
    check('grid PRUN signed NTSTATUS', (row['prun_at_wake'], row['prun']), ('alive', 'exit 0xC0000006'))
    check('grid driver ring', row['driver_log'], grid_logs['wake-ring'].splitlines())
    unified_ring = ("USB host controllers (1)\r\nresume.keep.port=0000040B\r\npnp.pdo=00041700\r\n"
                    "Setup's log\r\nresume.keep.port=00000003\r\n")
    check('grid unified driver ring',
          rp.standby_grid(a, grid_rec, dict(grid_logs, **{'wake-ring': unified_ring}), s3,
                          ['usb_xhci_reset'])[1]['driver_log'],
          grid_logs['wake-ring'].splitlines())
    check('grid default rejects a value that was not deleted',
          rp.standby_grid(a, grid_rec, dict(grid_logs, **{'standby-settings': grid_logs['standby-settings'] +
                                                         '\nRdcUsbResumeKeepBot REG_SZ override'}),
                          s3, ['usb_xhci_reset'])[0]['settings'], False)
    a.expect_bot, a.expect_uas = 'dropped', 'dropped'
    result, _ = rp.standby_grid(a, grid_rec, grid_logs, s3, ['usb_xhci_reset'])
    check('grid old-handle expectations', (result['expect-bot'], result['expect-uas']), (False, True))
    a.expect_bot = None
    kept_log = grid_logs['psleep-s3'].replace('LOST, error 21', 'PASS')
    for name, log, prun, expect, outcome in (
        ('clean', kept_log, '0', 'kept', True),
        ('uncached read failed', kept_log, '12', 'kept', False),
        ('in-page error', kept_log, '-1073741818', 'dropped', True),
        ('uncached read proved drop', kept_log, '12', 'dropped', True),
        ('held data mismatch', kept_log, '13', 'dropped', True),
        ('mapped data mismatch', kept_log, '14', 'dropped', True),
        ('NTSTATUS lower bound', kept_log, '2147483648', 'dropped', True),
        ('PSLEEP handle lost with clean PRUN', grid_logs['psleep-s3'], '0', 'dropped', False),
        ('probe died', kept_log, 'died', 'dropped', True),
        ('probe timed out', kept_log, 'timeout', 'dropped', False),
        ('probe gone at wake', kept_log.replace('wake alive', 'wake gone'), '0', 'kept', False),
        ('missing settled read', kept_log.rsplit('PSLEEP:', 1)[0], '0', 'kept', False),
    ):
        a.expect_uas = expect
        case_rec = dict(grid_rec, lines=grid_rec['lines'][:-1] + ['E0 EXIT prun ' + prun])
        case_logs = dict(grid_logs, **{'psleep-s3': log})
        result, _ = rp.standby_grid(a, case_rec, case_logs, s3, ['usb_xhci_reset'])
        check('grid UAS expectation: ' + name, result['expect-uas'], outcome)
    for code, reason in (('17', 'NO_WAKE_PASS (exit 0x00000011)'),
                         ('15', 'TRIM_FAILED (exit 0x0000000F)'),
                         ('16', 'LOG_FAILED (exit 0x00000010)'),
                         ('2147483647', 'exit 0x7FFFFFFF')):
        case_rec = dict(grid_rec, lines=grid_rec['lines'][:-1] + ['E0 EXIT prun ' + code])
        for expect in ('dropped', None):
            a.expect_uas = expect
            result, row = rp.standby_grid(a, case_rec, grid_logs, s3, ['usb_xhci_reset'])
            check('grid PRUN failure %s with expectation %s' % (code, expect),
                  (all(result.values()), result.get('expect-uas'), row['incomplete']),
                  (False, False if expect else None, ['PRUN ' + reason]))
    a.expect_uas = 'dropped'
    for marker, reason in (('FAIL', 'failed'), (None, 'missing')):
        log = grid_logs['psleep-s3'].replace('PSLEEP: wake marker PASS\n',
                                            'PSLEEP: wake marker %s\n' % marker if marker else '')
        result, row = rp.standby_grid(a, grid_rec, dict(grid_logs, **{'psleep-s3': log}),
                                      s3, ['usb_xhci_reset'])
        check('grid wake marker ' + reason,
              (all(result.values()), result['expect-uas'], row['incomplete']),
              (False, False, ['PSLEEP wake marker ' + reason]))
    for device, label in (('bot', 'settled retained read'), ('uas', 'UAS settled retained read')):
        changed = kept_log.replace('PSLEEP: ' + label + ' PASS',
                                   'PSLEEP: ' + label + ' returned different data')
        _, row = rp.standby_grid(a, grid_rec, dict(grid_logs, **{'psleep-s3': changed}),
                                 s3, ['usb_xhci_reset'])
        check('grid %s changed data' % device, row[device + '_old_handle'], 'CHANGED')
    delayed_bot = kept_log.replace('PSLEEP: settled retained read PASS',
                                   'PSLEEP: settled retained read LOST, error 21')
    a.expect_bot = 'dropped'
    result, row = rp.standby_grid(a, grid_rec, dict(grid_logs, **{'psleep-s3': delayed_bot}),
                                  s3, ['usb_xhci_reset'])
    check('grid BOT delayed loss', (row['bot_old_handle'], result['expect-bot']), ('LOST', True))
    check('PRUN clean exit', rp.prun_reading(['E0 EXIT prun 0'], grid_logs['psleep-s3']), ('alive', 0))
    check('PRUN died without an exit file',
          rp.prun_reading(['E0 EXIT prun died'], 'PSLEEP: PRUN at wake gone\n'), ('gone', 'died'))
    check('PRUN missing evidence', rp.prun_reading([], ''), ('not read', 'not read'))
    check('general heartbeat does not establish a PRUN wake',
          rp.prun_reading(['E0 HB 1500 02:30:00'], ''), ('not read', 'not read'))
    check('grid binding failure is fatal',
          rp.standby_grid(a, dict(grid_rec, lines=grid_rec['lines'] + ['E0 CHECK uas-binding FAIL']),
                          grid_logs, s3, ['usb_xhci_reset'])[0]['uas-binding'], False)

    with tempfile.TemporaryDirectory() as tmp:
        r.dir = tmp
        with open(r.trace_path('b2'), 'wb') as trace:
            trace.write(b'first\nusb_xhci_reset')
        check('wake bracket excludes an unterminated pre-wake line', r.trace_lines('b2'), 2)

    # PLEG.CMD: every label called or jumped to is defined.
    with open(os.path.join(HERE, 'guest', 'PLEG.CMD')) as f:
        text = f.read()
    defined = set(m.lower() for m in re.findall(r'^:(\w+)', text, re.M))
    used = set(m.lower() for m in re.findall(r'(?:call|goto)\s+:?(\w+)', text, re.I)) - {'eof'}
    check('PLEG.CMD labels', sorted(used - defined), [])
    check('PLEG.CMD standby probe labels', {'uasbefore', 'uasfresh', 'prunstart', 'prunstop',
                                            'keepbotabs', 'standbyss', 'wakereport'} <= defined & used, True)
    no_standby = text[text.index('if "%XNT5%"=="1" ('):text.index(':ph2ss\n')]
    check('PLEG.CMD 2000 runs the direct UAS read before skipping sleep',
          'call :uasfresh uas-read' in no_standby.split('goto ph2ss')[0], True)
    uasfresh = text[text.index(':uasfresh\n'):text.index(':prunstart\n')]
    check('PLEG.CMD emits the read check passed by the caller', uasfresh.count('echo E0 CHECK %1 '), 3)
    check('PLEG.CMD report follows fresh I/O, stop and trace mark',
          text.index('call :power s3', text.index(':standby\n')) < text.index('call :uasfresh uas-s3-read')
          < text.index('call :prunstop')
          < text.index('mark s3-done') < text.index('call :wakereport'), True)
    check('PLEG.CMD report timeout kills Tree',
          'if %XRW% GEQ 120 goto wakereporttimeout' in text and
          'findstr /b /c:"End of the report." %XL%\\WAKEREP.TXT' in text.replace('\r','') and
          ':wakereporttimeout\ntaskkill /f /im RDCUTR32.EXE' in text, True)
    check('XP QXL is installed on phase 1 before the RDC package',
          text.index('goto ph2') < text.index('call :xpqxl') < text.index('E0MLEG.CMD %XC%')
          and '>COM1 echo E0 EXIT xp-qxl %XQE%' in text, True)
    check('XP QXL reports the sleep states and display service before S3',
          text.index('call :send xp-qxl-state') < text.index('echo E0 WANT wake s3'),
          True)
    check('PLEG.CMD no early arm marker', 'PRUN.ARM' in text, False)
    check('PLEG.CMD ASCII', all(ord(ch) < 0x80 for ch in text), True)

    n = len(RESULTS)
    bad = RESULTS.count(False)
    print('%d checks, %d failed' % (n, bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
