"""Host self-test of run_ss.py (README.md): its parsers fed known text, the
plan of each start, its QEMU command line and synthetic case verdicts,
and the labels guest\\SLEG.CMD calls checked against the ones it defines.
No QEMU, no guest. Python 3, standard library only.

  python selftest.py

Exit 0 when every check passes, 1 otherwise; each check is printed.
"""

import argparse
from contextlib import contextmanager
import copy
import json
import os
from pathlib import Path
import re
import shutil
import sys
import tempfile
from types import SimpleNamespace
from unittest.mock import MagicMock, patch
from uuid import uuid4

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_ss as rs        # noqa: E402

RESULTS = []


def check(name, got, want):
    ok = got == want
    RESULTS.append(ok)
    print('%s %s%s' % ('PASS' if ok else 'FAIL', name, '' if ok else ': got %r, want %r' % (got, want)))


@contextmanager
def result_dir():
    # Inherit the temp root's ACL so a restricted Windows token can write.
    root = Path(tempfile.gettempdir()) / ('ss-selftest-' + uuid4().hex)
    root.mkdir()
    try:
        yield root
    finally:
        shutil.rmtree(root)


def check_cases(args):
    c = rs.cases
    args = copy.copy(args)
    args.real = None
    args.timeout_switch = 'x-test-timeout'
    for case in ('paired', 'unpaired', 'hub', 'timeout', 'recover', 'td-size'):
        r = rs.SsReading(argparse.Namespace(**dict(vars(args), case=case)))
        r.disk, r.medium = 'disk.qcow2', 'medium'
        opts = r.qemu_args('b2')
        xhci = next(a for a in opts if a.startswith('qemu-xhci,'))
        check(case + ': QEMU arguments',
              {'paired': 'streams=off', 'unpaired': 'p2=2', 'hub': 'x-split-ports=on',
               'timeout': 'x-test-timeout=on', 'recover': 'x-route-check=on',
               'td-size': 'x-hciversion=0x0096'}[case] in xhci.split(','), True)
        if case == 'td-size':
            check('TD boots differ only in logging paths and HCIVERSION',
                  [x.replace('b2', 'b3').replace('0x0096', '0x0100') for x in opts], r.qemu_args('b3'))
        if case in ('paired', 'timeout', 'hub'):
            port = '4' if case == 'hub' else '3'
            check(case + ': model can observe a host disable', 'x-link-fail=' + port + ':0:ok' in xhci.split(','), True)
        if case == 'unpaired':
            check(case + ': no paired-only model option', 'x-link-fail=' in xhci, False)
    for guest in rs.CASE_GUESTS:
        r = rs.SsReading(argparse.Namespace(**dict(vars(args), guest=guest, case='recover')))
        r.disk, r.medium = 'disk.qcow2', 'medium'
        opts = r.qemu_args('b2')
        serial = [opts[i + 1] for i, v in enumerate(opts) if v == '-serial']
        check(guest + ': x86 recovery profile with COM2', (r.p['arch'], len(serial), serial[-1][:4]), ('x86', 2, 'tcp:'))

    tid = r'USB\RDCUXHCI_NOXPORT&VID_46F4&PID_0003\RDCUUAS0001'
    pdo = ('device ' + tid + '\n  status = 00000400, problem = 28 (not started)\n'
           '  service = \n  driver = \n  location = Port_#0001.Hub_#0002\n')
    check('refused PDO includes serial and empty driver', c.uas_devices(pdo, True)[0].get('driver'), '')
    check('refused PDO ignores another serial', c.uas_devices(pdo.replace('0001\n', '0002\n'), True), [])
    reason = 'hcd: UAS-only at SuperSpeed without streams, port/where='
    disable = 'usb_xhci_link_disable port 3 disabled by the host\n'
    high = 'usb_xhci_slot_speed slotid 1, root port 7, route 0x00000, slot context speed 3\n'
    super_ = 'usb_xhci_slot_speed slotid 1, root port 3, route 0x00000, slot context speed 4\n'
    fallback = 'usb_xhci_link_fallback port 3 device now on usb2 port 7 (0: no usb2 side)\n'
    hold = 'usb_xhci_sendback_hold port 3\n'
    rearm = 'usb_xhci_link_rearm port 3 re-armed (RxDetect) after its hold\n'
    timeout = 'hcd: send-back never reached USB 2.0, released, port/companion=00000307\n'
    hub = 'usb_xhci_slot_speed slotid 2, root port 4, route 0x00001, slot context speed 4\n'
    for case, trace, dbg in (
        ('paired', super_ + disable + fallback + high, reason + '00030000'),
        ('unpaired', super_, reason + '00030001'),
        ('hub', hub, reason + '00040002'),
        ('timeout', super_ + disable + hold + rearm + super_, reason + '00030000\n' + timeout),
    ):
        check(case + ': topology evidence', c.topology_trace(trace, dbg, case),
              {'refusal_reason': True, 'route': True})
    check('timeout: arrival invalidates timeout evidence',
          c.topology_trace(super_ + disable + hold + rearm + super_ + fallback, timeout, 'timeout')['route'], False)
    check('hub: root disable invalidates child-only refusal',
          c.topology_trace(hub + disable.replace('port 3', 'port 4'), reason + '00040002', 'hub')['route'], False)

    ready = ['R WANT recover F: 000123AB', 'R NOTE recovered F: 000123AB']
    check('recovery: same volume', c.handle_identity(ready), True)
    check('recovery: changed volume', c.handle_identity(ready[:1] + ['R NOTE recovered F: 000123AC']), False)
    check('recovery: changed letter', c.handle_identity(ready[:1] + ['R NOTE recovered G: 000123AB']), False)
    addr = 'usb_xhci_slot_address slotid 2, port 4.1\n'
    fault = 'usb_hub3_link_fault dev 1, port 1, link 0x8, config error 0\n'
    deferred = 'usb_xhci_link_defer slot 2 endpoint 5 stream 1\n'
    up = 'usb_hub3_link dev 1, port 1, link 0x8 -> 0x0 (timed-recovery)\n'
    start = ('usb_xhci_xfer_start 0x10: slotid 2, epid 5, streamid 1\n'
             'usb_xhci_xfer_success 0x10: len 65536\n')
    recovery = addr + fault + deferred + up + start
    check('recovery: trace shows deferred and resumed traffic', c.recovery_trace(recovery, 1)['pass'], True)
    check('recovery: missing deferral', c.recovery_trace(addr + fault + up + start, 1)['pass'], False)
    check('recovery: another stream resumes', c.recovery_trace(recovery.replace('streamid 1', 'streamid 0'), 1)['pass'], False)
    check('recovery: transfer starts while down',
          c.recovery_trace(addr + fault + deferred + start + up + start, 1)['pass'], False)
    check('recovery: another bulk endpoint starts while down',
          c.recovery_trace(addr + fault + deferred + start.replace('epid 5', 'epid 6') + up + start, 1)['pass'], False)
    check('recovery: only a start without completion', c.recovery_trace(recovery.split('usb_xhci_xfer_success')[0], 1)['pass'], False)
    check('recovery: child detach', c.recovery_trace(recovery + 'usb_hub3_detach dev 1, port 1\n', 1)['pass'], False)
    check('recovery: ignore faults before the monitor command', c.recovery_trace(recovery, 1, len(recovery))['pass'], False)

    def trb(addr, kind, param, status, control):
        return ('usb_xhci_fetch_trb addr 0x%x, %s, p 0x%x, s 0x%x, c 0x%x\n'
                % (addr, kind, param, status, control))

    for version, size in (('0x0096', 24), ('0x0100', 16)):
        trace = ('usb_xhci_cap_read off 0x0000, ret 0x%08x\n' % ((int(version, 16) << 16) | 0x40)
                 + 'usb_xhci_slot_address slotid 1, port 4\n'
                 + trb(0x1f0, 'TR_NORMAL', 0x10000, (size << 17) | 16384, 0x411)
                 + trb(0x200, 'TR_LINK', 0x700, 0, 0x1813)
                 + trb(0x700, 'TR_NORMAL', 0x20000, 8192, 0x420)
                 + 'usb_xhci_xfer_start 0x10: slotid 1, epid 3, streamid 0\n'
                 + 'usb_xhci_xfer_success 0x10: len 24576\n')
        rows = c.td_sizes(trace)
        check(version + ': decoded TD size and expected forms', [(r['got'], r['kib'], r['packets']) for r in rows],
              [(size, 24, 16)])
        check(version + ': version register', c.hci_versions(trace), [version])
        check(version + ': TD verdict', c.td_verdict(rows, version)['pass'], True)
        other = '0x0100' if version == '0x0096' else '0x0096'
        check(version + ': other encoding fails', c.td_verdict(rows, other)['pass'], False)
        check(version + ': partial I/O discarded', c.td_sizes(trace.replace('len 24576', 'len 24575')), [])
        check(version + ': wrong cycle discarded', c.td_sizes(trace.replace('c 0x420', 'c 0x421')), [])
        check(version + ': wrong endpoint discarded', c.td_sizes(trace.replace('epid 3', 'epid 2')), [])
    check('TD Size: saturation cannot be the witness',
          c.td_verdict([dict(got=31, kib=31, packets=20)], '0x0096')['pass'], False)


# As QEMU's "info usb" prints it (hw/usb/bus.c).
INFO = ('  Device 0.1, Port 4, Speed 5000 Mb/s, Product QEMU USB MSD, ID: rstick\r\n'
        '  Device 0.2, Port 3, Speed 5000 Mb/s, Product QEMU USB UAS, ID: ruas\r\n'
        '  Device 0.3, Port 1, Speed 12 Mb/s, Product QEMU USB Mouse\r\n')

SHOW = ('device USB\\VID_46F4&PID_0001\\E0STICK0001\n'
        '  status = 0180600A, problem = 0 (started)\n'
        '  description = USB Mass Storage Device\n'
        '  location = Port_#0004.Hub_#0001\n'
        '  driver = {36FC9E60-C465-11CF-8056-444553540000}\\0005\n')

TRACE = '\n'.join([
    'usb_xhci_port_link port 4, pls 0',
    'usb_xhci_xfer_start 0x5555aaaa0000: slotid 1, epid 2, streamid 0',
    'usb_xhci_xfer_start 0x5555aaaa0040: slotid 2, epid 3, streamid 1',
    'usb_xhci_xfer_start 0x5555aaaa0080: slotid 2, epid 4, streamid 2',
    'usb_uas_command dev 2, tag 0x1, lun 0, lun64 0x00000000-0x00000000',
    'usb_xhci_xfer_start 0x5555aaaa00c0: slotid 2, epid 3, streamid 1',
    'usb_xhci_port_link port 8, pls 7',
    'usb_xhci_port_link port 8, pls 0',
]) + '\n'


def check_evaluator():
    working = ('device USB\\VID_46F4&PID_0003\\RDCUUAS0001\n'
               '  status = 0180600A, problem = 0 (started)\n'
               '  service = rdcuas\n  driver = class\\0001\n  location = Port 1\n')
    refused = ('device USB\\RDCUXHCI_NOXPORT&VID_46F4&PID_0003\\RDCUUAS0001\n'
               '  status = 00000400, problem = 28 (not started)\n  service = \n  driver = \n')
    controller = ('device PCI\\VEN_1B36&DEV_000D\\1\n'
                  '  status = 0180600A, problem = 0 (started)\n  service = rdcuxhci\n')
    no_working = 'RDCUDEV: no present device starts with USB\\VID_46F4&PID_0003\n'
    no_refused = 'RDCUDEV: no present device starts with USB\\RDCUXHCI_NOXPORT&VID_46F4&PID_0003\n'

    def usb(port, speed, device='ruas', addr=2):
        return 'Device 0.%d, Port %s, Speed %s Mb/s, Product QEMU, ID: %s\n' % (addr, port, speed, device)

    def slot(port, route, speed):
        return ('usb_xhci_slot_speed slotid 2, root port %d, route 0x%05x, slot context speed %d\n'
                % (port, route, speed))

    ss = slot(3, 0, 4)
    disable = 'usb_xhci_link_disable port 3 disabled by the host\n'
    fallback = 'usb_xhci_link_fallback port 3 device now on usb2 port 7\n'
    hold = 'usb_xhci_sendback_hold port 3\n'
    command = 'usb_uas_command dev 2, tag 0x1, lun 0, lun64 0x00000000-0x00000000\n'
    reason = 'hcd: UAS-only at SuperSpeed without streams, port/where='
    released = 'hcd: send-back never reached USB 2.0, released, port/companion=00000307\n'
    recover_trace = ('usb_xhci_slot_address slotid 2, port 4.1\n'
                     'usb_hub3_link_fault dev 1, port 1, link 0x8, config error 0\n'
                     'usb_xhci_link_defer slot 2 endpoint 5 stream 1\n'
                     'usb_hub3_link dev 1, port 1, link 0x8 -> 0x0 (timed-recovery)\n'
                     'usb_xhci_xfer_start 0x10: slotid 2, epid 5, streamid 1\n'
                     'usb_xhci_xfer_success 0x10: len 65536\n')
    read_break = ("blkdebug: Suspended request 'rigread'\n"
                  "blkdebug: Resuming request 'rigread'\n")

    def td_trace(version, size):
        return ('usb_xhci_cap_read off 0x0000, ret 0x%s0040\n' % version
                + 'usb_xhci_slot_address slotid 1, port 4\n'
                + 'usb_xhci_fetch_trb addr 0x100, TR_NORMAL, p 0x10000, s 0x%x, c 0x411\n'
                % ((size << 17) | 16384)
                + 'usb_xhci_fetch_trb addr 0x110, TR_NORMAL, p 0x20000, s 0x2000, c 0x421\n'
                + 'usb_xhci_xfer_start 0x10: slotid 1, epid 3, streamid 0\n'
                + 'usb_xhci_xfer_success 0x10: len 24576\n')

    for case in ('paired', 'unpaired', 'hub', 'timeout', 'recover', 'td-size'):
        rec = dict(case=case, lines=['R END'], usbinfo={'uas-before': usb('3', '5000')})
        files = {'logs/loc-test-controller.txt': controller,
                 'logs/loc-test-refused.txt': refused,
                 'logs/loc-test-uas.txt': no_working}
        trace = debug = ''
        failures = []
        if case == 'paired':
            trace = ss + disable + fallback + slot(7, 0, 3) + command
            debug = reason + '00030000\n'
            files.update({'logs/loc-test-uas.txt': working, 'logs/loc-test-refused.txt': no_refused})
            rec.update(usbinfo={'uas-before': usb('3', '480')}, uas_readback_sha256='hash', rand_sha256='hash',
                       lines=['R CHECK uas-write PASS', 'R CHECK uas-read PASS', 'R END'])
            failures += [('also refused', {}, {'logs/loc-test-refused.txt': no_refused + refused}),
                         ('missing refusal listing', {}, {'logs/loc-test-refused.txt': None}),
                         ('wrong speed', {'usbinfo': {'uas-before': usb('3', '5000')}}, {}),
                         ('swapped port and speed', {'usbinfo': {'uas-before': usb('480', '3')}}, {}),
                         ('no UAS command', {}, {'trace-b2.log': trace.replace(command, '')}),
                         ('unexpected streams', {}, {'trace-b2.log': trace + 'usb_xhci_xfer_start 0x10: slotid 2, epid 5, streamid 1\n'}),
                         ('wrong disk read-back', {'uas_readback_sha256': 'wrong'}, {})]
        elif case == 'unpaired':
            trace, debug = ss, reason + '00030001\n'
        elif case == 'hub':
            trace, debug = slot(4, 1, 4), reason + '00040002\n'
            rec['usbinfo']['uas-before'] = usb('4.1', '5000')
            failures.append(('hub root disable', {}, {'trace-b2.log': trace + disable.replace('port 3', 'port 4')}))
        elif case == 'timeout':
            held_trace = ss + disable + hold
            rearm = 'usb_xhci_link_rearm port 3 re-armed (RxDetect) after its hold\n'
            trace, debug = held_trace + rearm + ss, reason + '00030000\n' + released
            failures += [('held forever', {}, {'trace-b2.log': held_trace}),
                         ('missing re-arm', {}, {'trace-b2.log': held_trace + ss}),
                         ('missing second SuperSpeed enumeration', {}, {'trace-b2.log': held_trace + rearm}),
                         ('re-arm before hold', {}, {'trace-b2.log': ss + disable + rearm + hold + ss}),
                         ('monitor release to High Speed', {},
                          {'trace-b2.log': held_trace + fallback + slot(7, 0, 3)}),
                         ('fallback after re-arm', {}, {'trace-b2.log': trace + fallback}),
                         ('companion arrived during hold', {},
                          {'trace-b2.log': held_trace + slot(7, 0, 3) + rearm + ss}),
                         ('no timeout reason', {}, {'debugcon-b2.log': reason + '00030000\n'}),
                         ('wrong snapshot speed', {'usbinfo': {'uas-before': usb('3', '480')}}, {})]
        elif case == 'recover':
            trace = recover_trace
            info = usb('4', '5000', 'rh3', 1) + usb('4.1', '5000')
            rec.update(usbinfo={'uas-before': info, 'uas-after': info},
                       lines=['R WANT recover F: 000123AB', 'R NOTE read pending at drop',
                              'R NOTE recovered F: 000123AB', 'R CHECK handle PASS', 'R END'],
                       fault=dict(sent=True, read_held=True, block_start=0,
                                  trace_start=trace.index('usb_hub3_link_fault'),
                                  trace_end=len(trace)), uas_readback_sha256='hash', recover_sha256='hash')
            files.update({'logs/loc-test-uas.txt': working, 'logs/loc-test-uas-after.txt': working,
                          'logs/loc-test-refused.txt': '', 'qemu-b2.out': read_break})
            failures += [('missing suspend', {}, {'qemu-b2.out': read_break.split('\n')[1]}),
                         ('stale suspend', {'fault': dict(rec['fault'], block_start=len(read_break))}, {}),
                         ('no pending read', {'lines': [line for line in rec['lines'] if 'pending' not in line]}, {}),
                         ('changed letter', {'lines': [line.replace('recovered F:', 'recovered G:') for line in rec['lines']]}, {}),
                         ('duplicate after recovery', {}, {'logs/loc-test-uas-after.txt': working * 2}),
                         ('missing deferral', {}, {'trace-b2.log': trace.replace('usb_xhci_link_defer', 'ignored_event')})]
        else:
            trace = td_trace('0096', 24)
            files.update({'logs/loc-test-controller_2.txt': controller, 'trace-b3.log': td_trace('0100', 16),
                          'serial-b2.log': 'R CHECK td-io PASS\n', 'serial-b3.log': 'R CHECK td-io PASS\n'})
            rec.update(lines=['R CHECK td-version-source PASS', 'R END'],
                       case_usbinfo={tag: {'td-stick': usb('4', '480', 'rstick')} for tag in ('b2', 'b3')})
            failures += [('missing registry setup', {'lines': ['R END']}, {}),
                         ('second controller stopped', {}, {'logs/loc-test-controller_2.txt': ''}),
                         ('second I/O absent', {}, {'serial-b3.log': None}),
                         ('wrong register', {}, {'trace-b3.log': td_trace('0096', 16)}),
                         ('wrong TD Size', {}, {'trace-b3.log': td_trace('0100', 24)})]
        if case in ('unpaired', 'hub', 'timeout'):
            failures += [('working devnode', {}, {'logs/loc-test-uas.txt': no_working + working}),
                         ('duplicate working devnodes', {}, {'logs/loc-test-uas.txt': no_working + working * 2}),
                         ('duplicate refused devnodes', {}, {'logs/loc-test-refused.txt': refused * 2}),
                         ('missing UAS listing', {}, {'logs/loc-test-uas.txt': None}),
                         ('missing refusal property', {}, {'logs/loc-test-refused.txt': refused.replace('  driver = \n', '')}),
                         ('missing refusal reason', {}, {'debugcon-b2.log': None})]
        files.update({'trace-b2.log': trace, 'debugcon-b2.log': debug})
        failures += [('controller stopped', {}, {'logs/loc-test-controller.txt': controller.replace('(started)', '(not started)')}),
                     ('missing END', {'lines': [line for line in rec['lines'] if line != 'R END']}, {}),
                     ('missing trace', {}, {'trace-b2.log': None}),
                     ('truncated trace', {}, {'trace-b2.log': trace[:len(trace) // 2]})]

        with result_dir() as root:
            (root / 'logs').mkdir()
            fixtures = [('complete evidence', {}, {})] + failures + [('baseline after failures', {}, {})]
            for name, record_edit, file_edit in fixtures:
                fixture = dict(rec, **record_edit)
                (root / 'result.json').write_text(json.dumps(fixture), encoding='ascii')
                for path, contents in dict(files, **file_edit).items():
                    if contents is None:
                        (root / path).unlink(missing_ok=True)
                    else:
                        (root / path).write_bytes(contents.encode('ascii'))
                _, result = rs.evaluate(root)
                expected = 'PASS' if name in ('complete evidence', 'baseline after failures') else 'FAIL'
                check(case + ': ' + name, result['verdict'], expected)
                if name.startswith('duplicate '):
                    check(case + ': ' + name + ' reported', result['duplicate_devnodes'], True)


def check_recovery_handshake():
    command = 'qom-set /machine/peripheral/rh3 x-link-drop 1:2000'
    before = ('Device 0.1, Port 4, Speed 5000 Mb/s, Product QEMU, ID: rh3\n'
              'Device 0.2, Port 4.1, Speed 5000 Mb/s, Product QEMU, ID: ruas\n')

    for name, suspended, pending in (('pending read', True, b'P'),
                                     ('no suspension', False, b'P'),
                                     ('probe not pending', True, b''),
                                     ('background read before signal', True, b'P')):
        events = []
        with result_dir() as root:
            r = SimpleNamespace(a=SimpleNamespace(recover_command=command), fault={}, qmp=12345,
                                usbinfo={'uas-before': before}, boots=['b2'], dir=root,
                                trace_path=lambda tag: root / ('trace-%s.log' % tag),
                                note=lambda line: None)
            r.wait_recovery_idle = lambda: rs.SsReading.wait_recovery_idle(r)
            trace = r.trace_path('b2')
            out = root / 'qemu-b2.out'
            trace.touch()
            out.write_bytes((rs.RECOVERY_SUSPENDED + '\n').encode('ascii'))
            serial = MagicMock()
            serial.__enter__.return_value = serial
            serial.recv.return_value = pending

            def suspend():
                with out.open('ab') as stream:
                    stream.write((rs.RECOVERY_SUSPENDED + '\n').encode('ascii'))

            def send(value):
                events.append(value)
                if value == b'G' and suspended:
                    suspend()

            def monitor(port, value, timeout):
                if value == command:
                    events.append('drop')
                    trace.write_bytes(b'usb_hub3_link_fault dev 1, port 1, link 0x8\n'
                                      b'usb_hub3_link dev 1, port 1, link 0x8 -> 0x0\n')
                else:
                    op = value.split('"')[1]
                    events.append(op)
                    if op == 'break read_aio rigread' and name == 'background read before signal':
                        suspend()
                return ''

            def stats(port, value, timeout):
                events.append(value)
                idle = 0 if events.count(value) == 1 else 2_000_000_000
                return [{'qdev': 'other', 'stats': {'idle_time_ns': 3_000_000_000}},
                        {'qdev': rs.RECOVERY_DISK, 'stats': {'idle_time_ns': idle}}]

            serial.sendall.side_effect = send
            with patch.object(rs.socket, 'create_connection', return_value=serial), \
                    patch.object(rs.q, 'hmp', side_effect=monitor), \
                    patch.object(rs.q, 'qmp', side_effect=stats), \
                    patch.object(rs.time, 'sleep'), \
                    patch.object(rs.time, 'monotonic', side_effect=iter(range(60))):
                rs.SsReading.recover_link(r)

            expected = ['query-blockstats', 'query-blockstats', 'break read_aio rigread']
            if name == 'pending read':
                expected += [b'G', b'C', 'drop', b'D', 'resume rigread']
            elif name == 'no suspension':
                expected += [b'G', 'remove_break rigread']
            elif name == 'probe not pending':
                expected += [b'G', b'C', 'remove_break rigread']
            else:
                expected += ['remove_break rigread']
            check('recover handshake: ' + name, events, expected)
            check('recover handshake: %s records the hold' % name,
                  r.fault.get('read_held', False), name == 'pending read')


def check_bad_record():
    with result_dir() as root:
        (root / 'result.json').write_text('{"case":', encoding='ascii')
        with patch.object(rs, 'SsReading') as reading:
            reading.return_value.dir = root
            reading.return_value.case = 'paired'
            reading.return_value.leg.return_value = True
            check('one: malformed result returns exit 1', rs.one(None), 1)


def main():
    argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter).parse_args()
    u = rs.parse_usbinfo(INFO)
    check('info usb count', len(u), 3)
    check('info usb stick', u[0], {'bus': 0, 'addr': 1, 'port': '4', 'mbps': '5000', 'product': 'QEMU USB MSD',
                                   'id': 'rstick'})
    check('info usb no id', (u[2]['id'], u[2]['mbps'], u[2]['product']), (None, '12', 'QEMU USB Mouse'))
    check('usb_of', rs.usb_of(INFO, 'ruas')['port'], '3')
    check('usb_of missing', rs.usb_of(INFO, 'rmouse4'), None)
    check('locations', rs.locations(SHOW), ['Port_#0004.Hub_#0001'])
    sc = rs.stream_counts(TRACE)
    check('stream_counts', sc, {'xfers': 4, 'stream_xfers': 3, 'streams': [1, 2], 'endpoints': [(2, 3), (2, 4)]})
    check('link_ports', rs.link_ports(TRACE), [(4, [0]), (8, [7, 0])])
    loc = ['Port_#0004.Hub_#0001']
    check('pairing same', rs.pairing(loc, loc, loc), 'one location for all three: Port_#0004.Hub_#0001')
    check('pairing differ', rs.pairing(loc, ['Port_#0008.Hub_#0001'], loc),
          'locations differ: ss Port_#0004.Hub_#0001, usb2 Port_#0008.Hub_#0001, hs Port_#0004.Hub_#0001')
    check('pairing missing', rs.pairing(loc, [], loc).startswith('not read'), True)
    check('pairing all empty', rs.pairing([''], [''], ['']).startswith('reported empty'), True)
    check('locations empty value', rs.locations('  location = \n'), [''])
    check('checks_of', rs.checks_of(['R CHECK uas-write PASS F:\\UASR.BIN', 'R CHECK uas-read FAIL fc exit 1']),
          {'uas-write': ('PASS', 'F:\\UASR.BIN'), 'uas-read': ('FAIL', 'fc exit 1')})
    dbg = ('rdcuxhci: port speed decoded - superspeed=00000004\n'
           'rdcuxhci: hcd: streams asked, endpoint << 16 | requested=00030010\n'
           'rdcuxhci: hcd: streams open, endpoint << 16 | granted=00030010\n')
    c = rs.debug_counts(dbg)
    check('debug_counts', (c['speed-super'], c['speed-high'], c['streams-asked'], c['streams-open']), (1, 0, 1, 1))

    # The plan of each start, from the lines of the starts before it.
    p1 = ['R BOOT', 'R PHASE 1 install', 'R EXIT install-havedisk 0']
    p2 = p1 + ['R BOOT', 'R PHASE 2 superspeed', 'R RESTART']
    p3 = p2 + ['R BOOT', 'R PHASE 3 highspeed', 'R NOTE uas served: uaspstor.sys present', 'R WANT uasboot',
               'R RESTART']
    check('plan: set-up and phase 1', rs.boot_plan([]), (True, False))
    check('plan: phase 2 start', rs.boot_plan(p1), (True, False))
    check('plan: phase 3 start, no USB 3 ports', rs.boot_plan(p2), (False, False))
    check('plan: phase 4 start, UAS drive', rs.boot_plan(p3), (True, True))

    # The command line.
    a = argparse.Namespace(guest='10', elevate=None, work=os.path.join(HERE, 'no-such-work'), name=None,
                           port=48990, qemu='qemu-system-x86_64', tool='tool', package='pkg', uninstall='remove',
                           device=None)
    r = rs.SsReading(a)
    r.disk, r.medium, r.uasimg = 'disk.qcow2', 'medium', 'uas.qcow2'
    plain = r.qemu_args('b2')
    r.uas = True
    uas = r.qemu_args('b4')
    devs = [uas[i + 1] for i, x in enumerate(uas) if x == '-device']
    check('uas start: usb-uas on its port', 'usb-uas,id=ruas,bus=xh.0,port=3' in devs, True)
    check('uas start: scsi-hd behind it', any(x.startswith('scsi-hd,bus=ruas.0,') for x in devs), True)
    check('uas start: xfer trace', 'usb_xhci_xfer_start' in uas, True)
    check('plain start: no usb-uas', any('usb-uas' in x for x in plain), False)
    check('plain start: no xfer trace', 'usb_xhci_xfer_start' in plain, False)
    check('trace file', plain[plain.index('-D') + 1].endswith('trace-b2.log'), True)
    check('q35 controller behind its root port', any(x.startswith('qemu-xhci,id=xh,p2=4,p3=4,bus=rpx') for x in devs),
          True)
    check('mouse4 device', rs.run_rdcu.DEVICES['mouse4'], {'driver': 'usb-mouse', 'id': 'rmouse4', 'port': '4'})

    for leg in ('SLEG.CMD', 'NLEG.CMD'):
        with open(os.path.join(HERE, 'guest', leg)) as f:
            text = f.read()
        defined = set(m.lower() for m in re.findall(r'^:(\w+)', text, re.M))
        used = set(m.lower() for m in re.findall(r'(?:call|goto)\s+:?(\w+)', text, re.I)) - {'eof'}
        check('%s labels' % leg, sorted(used - defined), [])
        check('%s ASCII' % leg, all(ord(ch) < 0x80 for ch in text), True)
        if leg == 'NLEG.CMD':
            wants = set(re.findall(r'R WANT (plug|unplug) ([^\s>]+)', text))
            check('NLEG.CMD: plugs and unplugs the real device and the mouse only', sorted(wants),
                  [('plug', 'mouse4'), ('plug', 'rtl'), ('unplug', 'mouse4'), ('unplug', 'rtl')])
            check('NLEG.CMD: no stick and no UAS drive', 'plug stick' in text.lower() or 'uasboot' in text, False)

    # --real: the libusb rule and the real device's verdict.
    ign, oth = rs.libusb_lines(['x libusb_kernel_driver_active: -12 [NOT_SUPPORTED]\nother\n',
                                'libusb: error [winusbx_submit] -1 [IO]\n'])
    check('libusb: the ignored line counted apart', (ign, len(oth)), (1, 1))
    info = 'Device 0.1, Port 4, Speed 5000 Mb/s, Product USB 10/100/1G/2.5G/5G LAN, ID: rrtl\n'
    logs = {'loc-rtl-ss': 'name = x\n  status = 0180200a\n  problem = 28\n  location = Port_#0004.Hub_#0001\n'}
    lines = ['R EXIT install 0', 'R END']

    def speed_of(text):
        def speed(name, did):
            u = rs.usb_of({'rtl-ss': text}.get(name, ''), did)
            return '%s Mb/s on bus port %s' % (u['mbps'], u['port']) if u else '-'
        return speed
    clean = {'ignored': 32, 'other': [], 'stopped': False}
    good = rs.evaluate_real({'real': 'rtl8157', 'libusb': clean}, lines, logs, {'rtl-ss': info}, speed_of(info))
    check('real: 5000 Mb/s, listed, END, no other libusb line: PASS', good['verdict'], 'PASS')
    stopped = {'ignored': 32, 'other': ['libusb x'], 'stopped': True}
    bad = rs.evaluate_real({'real': 'rtl8157', 'libusb': stopped}, lines, logs, {'rtl-ss': info}, speed_of(info))
    check('real altered: another libusb line: FAIL', bad['verdict'], 'FAIL')
    hs = info.replace('5000', '480')
    bad = rs.evaluate_real({'real': 'rtl8157', 'libusb': clean}, lines, logs, {'rtl-ss': hs}, speed_of(hs))
    check('real altered: 480 Mb/s on the SuperSpeed port: FAIL', bad['verdict'], 'FAIL')
    bad = rs.evaluate_real({'real': 'rtl8157', 'libusb': clean}, lines[:1], logs, {'rtl-ss': info}, speed_of(info))
    check('real altered: no END: FAIL', bad['verdict'], 'FAIL')
    bad = rs.evaluate_real({'real': 'rtl8157', 'libusb': clean}, lines, {}, {'rtl-ss': info}, speed_of(info))
    check('real altered: the guest did not list it: FAIL', bad['verdict'], 'FAIL')
    a.real = 'rtl8157'
    check('real: the reading takes --real', rs.SsReading(a).real, 'rtl8157')
    check_cases(a)
    check_evaluator()
    check_recovery_handshake()
    check_bad_record()

    n = len(RESULTS)
    bad = RESULTS.count(False)
    print('%d checks, %d failed' % (n, bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
