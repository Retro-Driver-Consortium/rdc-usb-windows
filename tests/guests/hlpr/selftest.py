"""Host self-test of hl_check.py (README.md): the report's counters read in
both of the Tree's layouts, a counter not listed read as 0, the start
decision's record read from a port 0xE9 line, the timer's test words, and
the plans' shape. No guest. Python 3, standard library only.

  python selftest.py
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hl_check as h   # noqa: E402

fails = 0
n = 0


def ok(cond, what):
    global fails, n
    n += 1
    if not cond:
        fails += 1
        print('FAIL ' + what)


# The two layouts a report lists counters in: the snapshot's box and the
# plain list after it; the first listing of a name stands.
REPORT = '\r\n'.join([
    'xHCI98 USB Tree 0.1.0.0 - report',
    '          |     IntrDelivery                         2',
    '          |     IntrReason                           8',
    '          |     Msi86State                           3',
    '          |     HlprTimerVerdict                     1',
    '          |     TmrSource                            1',
    '          |     TmrHolds                             4',
    '          |     TmrReleases                          4',
    '  IntrDelivery               7',
    '  TmrDesired                 10000',
    '  Version 1.2',
    ''])
c, listed = h.counters(REPORT)
ok(c['IntrDelivery'] == 2, 'the first listing stands')
ok(c['TmrDesired'] == 10000, 'the plain layout read')
ok(c['TmrHeld'] == 0 and 'TmrHeld' not in listed, 'a counter not listed is 0')
ok('Version' not in c, 'a line not a counter of the list is not taken')
UNIFIED = ('RDC USB Tree 0.1.8.0 - report\r\nMade by: /report\r\n\r\n'
           'USB host controllers (1)\r\n========================\r\n'
           'Controller 1 of 1: QEMU xHCI\r\nrdcuxhci driver log\r\n'
           '    IntrDelivery                         2\r\n'
           "Setup's log\r\n===========\r\n  IntrDelivery 7\r\n"
           'The device tree\r\n===============\r\n  TmrHeld 1\r\nEnd of the report.\r\n')
flat, names = h.counters(UNIFIED)
ok(flat['IntrDelivery'] == 2 and flat['TmrHeld'] == 0 and names == ['IntrDelivery'],
   'unified counters come from the USB host controllers part')
ok(h.judge(h.NT5_FINE, dict(c, HlprMsiVerdict=4, TmrSwitch=1)) == [], 'N1 as the source says: %s'
   % h.judge(h.NT5_FINE, dict(c, HlprMsiVerdict=4, TmrSwitch=1)))
ok(h.judge({'timer': 'paired'}, dict(c, TmrHolds=3, TmrReleases=2, TmrHeld=1)) == [], 'one still held is paired')
ok(h.judge({'timer': 'paired'}, dict(c, TmrHolds=3, TmrReleases=1, TmrHeld=1)) != [], 'a hold not given back')
ok(h.judge({'timer': 'paired'}, dict(c, TmrHolds=0, TmrReleases=0, TmrHeld=0)) != [], 'no hold is not paired')
ok(h.judge({'timer': 'none'}, dict(c, TmrHolds=1)) != [], 'a hold where none is wanted')
ok(h.judge({'Msi86State': 2}, c) == ['Msi86State 3 (wanted 2)'], 'a counter not as wanted is named')

# The record of docs/testing/rdcuxhci-helper-and-32bit-nt.md, Vista to 8.1.
LINE = 'rdcuxhci: M86 S 0001 0001 000E 00000000 00000002 00000003 00000003 00000004 00000004 0000000A 00000000 c06'
r = h.m86(LINE + '\nrdcuxhci: something else\n')
ok(r == [[0, 2, 3, 3, 4, 4, 10, 0]], 'the start decision read: %s' % r)

# The start that read a case: its record judged; no tag, no log or no
# record each fails.
import tempfile
with tempfile.TemporaryDirectory() as d:
    with open(os.path.join(d, 'debugcon-b3.log'), 'w') as f:
        f.write('rdcuxhci: M86 S 0001 0001 0002 00000002 00000001 00000000 00000002 0000000D '
                '00000002 00000008 00000000 c00' + chr(10))
    with open(os.path.join(d, 'debugcon-b4.log'), 'w') as f:
        f.write('nothing' + chr(10))
    case = ('fine', 2, 1, '-', h.NT5_FINE)
    ok(h.judge_start(d, 'b3', case, h.NT5_FINE, {}) == [], 'a start record as the case wants: %s'
       % h.judge_start(d, 'b3', case, h.NT5_FINE, {}))
    ok(h.judge_start(d, None, case, h.NT5_FINE, {}) != [], 'no R CASE line fails')
    ok(h.judge_start(d, 'b4', case, h.NT5_FINE, {}) != [], 'no record fails')
    ok(h.judge_start(d, 'b9', case, h.NT5_FINE, {}) != [], 'no log fails')
    ok(h.judge_start(d, 'b3', ('x', '-', '-', '-', {}), {}, {}) == ['start record: mode 2 (wanted 0)'],
       'a mode not the case is named')
    ok(any('delivery' in x for x in h.judge_start(d, 'b3', case, dict(h.NT5_FINE, IntrDelivery=1), {})),
       'a delivery not the expected one is named')

for plan, cases in h.PLANS.items():
    names = [x[0] for x in cases]
    ok(len(set(names)) == len(names) and 'base' not in names, '%s: names unique, none "base"' % plan)
    for x in cases:
        ok(len(x) == 5, '%s %s: five fields' % (plan, x[0]))
        for v in x[1:4]:
            ok(v == '-' or (isinstance(v, int) and 0 <= v <= 10), '%s %s: a value or "-"' % (plan, x[0]))
        ok(all(k == 'timer' or k in h.NAMES for k in x[4]), '%s %s: every expected counter is read' % (plan, x[0]))
    ok(plan in h.BASE, '%s: a case 0' % plan)

print('hlpr selftest: %d checks, %d failures' % (n, fails))
sys.exit(1 if fails else 0)
