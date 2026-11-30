"""Host self-test of run_rdcu.py's interrupt-mode pieces: the INF values set
on the medium (--inf-value), the notes read from a start's port 0xE9 log,
and the verdict of --expect-delivery. Python 3, standard library only.

  python test_rdcu_intr.py
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import run_rdcu as R  # noqa: E402

FAILS = []


def ok(name, cond):
    print('%s  %s' % ('PASS' if cond else 'FAIL', name))
    if not cond:
        FAILS.append(name)


INF = (b'[A]\r\nHKR,,RdcUsbInterruptMode,0x00010003,0\r\nHKR,,RdcUsbLogDebugView,0x00010003,0\r\n'
       b'[B]\r\nHKR,,RdcUsbInterruptMode,0x00010003,0\r\nHKR,,RdcUsbInterruptModeX,0x00010003,7\r\n')
out = R.set_inf_values(INF, {'RdcUsbInterruptMode': '4', 'RdcUsbLogDebugView': '1'})
ok('every RdcUsbInterruptMode line set to a plain DWORD 4',
   out.count(b'HKR,,RdcUsbInterruptMode,0x00010001,4\r\n') == 2)
ok('RdcUsbLogDebugView set to 1', b'HKR,,RdcUsbLogDebugView,0x00010001,1\r\n' in out)
ok('a longer name with the same start is left alone', b'HKR,,RdcUsbInterruptModeX,0x00010003,7\r\n' in out)
ok('line ends kept', out.count(b'\r\n') == INF.count(b'\r\n'))
try:
    R.set_inf_values(INF, {'RdcUsbNoSuchValue': '1'})
    ok('a name the INF lacks stops the reading', False)
except SystemExit:
    ok('a name the INF lacks stops the reading', True)

LOG = ('rdcuxhci: hcd: x\nlog.debugview=00000001\nintr.mode.read=00000004\nintr.mode=00000004\n'
       'msg4.status=00000000\nintr.delivery=00000004\nintr.reason=00000015\n')
n = R.interrupt_notes(LOG)
ok('notes read: mode.read 4, mode 4, delivery 4, reason 0x15, msg4.status 0',
   n.get('intr.mode.read') == [4] and n.get('intr.mode') == [4] and n.get('intr.delivery') == [4]
   and n.get('intr.reason') == [0x15] and n.get('msg4.status') == [0])
ok('msix expected, msix logged: PASS', R.interrupt_verdict([('b1', n)], 'msix')[0] == 'PASS')
ok('msi expected, msix logged: FAIL', R.interrupt_verdict([('b1', n)], 'msi')[0] == 'FAIL')
ok('refused expected, a message delivery logged: FAIL', R.interrupt_verdict([('b1', n)], 'refused')[0] == 'FAIL')
line = R.interrupt_notes('intr.mode.read=00000004\nmsg4.status=00000003\nintr.delivery=00000001\nintr.reason=00000016\n')
ok('refused expected, the line logged: PASS', R.interrupt_verdict([('b1', line)], 'refused')[0] == 'PASS')
ok('no start with intr.delivery: FAIL', R.interrupt_verdict([('b1', {})], 'msix')[0] == 'FAIL')
ok('one start of two wrong: FAIL', R.interrupt_verdict([('b1', n), ('b2', line)], 'msix')[0] == 'FAIL')

print('%d failed' % len(FAILS))
sys.exit(1 if FAILS else 0)
