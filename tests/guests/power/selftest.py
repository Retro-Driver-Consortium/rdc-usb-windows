"""Host self-test of run_power.py (README.md): its parsers fed known text,
its QEMU command line built for a set-up start and a leg start, and the
labels guest\\PLEG.CMD calls checked against the ones it defines. No QEMU,
no guest. Python 3, standard library only.

  python selftest.py

Exit 0 when every check passes, 1 otherwise; each check is printed.
"""

import argparse
import os
import re
import sys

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
    check('profile display by default', 'VGA,id=e0vga,addr=0x2' in devs, True)
    a.vga = 'cirrus-vga'
    rv = rp.Power(a)
    rv.disk, rv.medium, rv.stick = 'disk.qcow2', 'medium', 'stick.qcow2'
    vd = rv.qemu_args('b2')
    check('--vga replaces the display', 'cirrus-vga,id=e0vga,addr=0x2' in vd and 'VGA,id=e0vga,addr=0x2' not in vd,
          True)
    check('--vga leaves the shared profile alone', rp.run_e0.PROFILES['xp']['vga'], 'VGA')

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

    import tempfile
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
    check('PLEG.CMD ASCII', all(ord(ch) < 0x80 for ch in text), True)

    n = len(RESULTS)
    bad = RESULTS.count(False)
    print('%d checks, %d failed' % (n, bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
