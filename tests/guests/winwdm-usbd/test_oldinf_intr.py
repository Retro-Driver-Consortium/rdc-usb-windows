"""Host self-test of run_oldinf.py's mode-4 pieces: --inf-value on both of
the older systems' INF forms, the interrupt notes read from port 0xE9, and
the refusal checks of --expect-refusal. Python 3, standard library only.

  python test_oldinf_intr.py
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import oldinf as O  # noqa: E402
import run_oldinf as R  # noqa: E402

FAILS = []


def ok(name, cond):
    print("%s  %s" % ("PASS" if cond else "FAIL", name))
    if not cond:
        FAILS.append(name)


INF = ("[A]\r\nHKR,,RdcUsbInterruptMode,3,00,00,00,00\r\nHKR,,RdcUsbLogDebugView,3,00,00,00,00\r\n"
       "[B]\r\nHKR,,RdcUsbInterruptMode,0x00010003,0\r\nHKR,,RdcUsbLogDebugView,0x00010003,0\r\n")
out = R.set_inf_values(INF, {"RdcUsbInterruptMode": "4", "RdcUsbLogDebugView": "1"})
ok("the binary form set: 1,04,00,00,00", "HKR,,RdcUsbInterruptMode,1,04,00,00,00\r\n" in out)
ok("the binary form set: 1,01,00,00,00", "HKR,,RdcUsbLogDebugView,1,01,00,00,00\r\n" in out)
ok("the DWORD form set: 0x00010001,4", "HKR,,RdcUsbInterruptMode,0x00010001,4\r\n" in out)
ok("line ends kept", out.count("\r\n") == INF.count("\r\n"))
try:
    R.set_inf_values(INF, {"RdcUsbNoSuch": "1"})
    ok("a name the INF lacks stops the reading", False)
except SystemExit:
    ok("a name the INF lacks stops the reading", True)

refused = R.interrupt_notes("x\nintr.mode.read=00000004\nmsg4.system=00000001\nintr.delivery=00000000\n"
                            "intr.reason=00000016\n")
ok("a refusal before the library: every check PASS",
   all(v == O.PASS for _, v, _ in R.refusal_checks(refused, "4")))
connected = R.interrupt_notes("intr.mode.read=00000004\nmsg4.status=00000000\nmsg4.connect.live=00000000\n"
                              "intr.delivery=00000004\nintr.reason=00000015\n")
v = [v for _, v, _ in R.refusal_checks(connected, "4")]
ok("a connected message under WDMHOST.SYS: delivery and connect checks FAIL", v[1] == O.FAIL and v[2] == O.FAIL)
ok("mode 0 read where 4 was asked: FAIL",
   R.refusal_checks(R.interrupt_notes("intr.mode.read=00000000\n"), "4")[0][1] == O.FAIL)
ok("no notes at all: delivery and refusal checks FAIL",
   [v for _, v, _ in R.refusal_checks({}, "4")] == [O.FAIL, O.FAIL, O.PASS, O.FAIL])

print("%d failed" % len(FAILS))
sys.exit(1 if FAILS else 0)
