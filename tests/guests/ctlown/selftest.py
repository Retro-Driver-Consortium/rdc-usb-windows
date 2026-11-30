"""Host self-test of the other drivers' controllers leg (README.md):
ol_check.py's reader fed reports in the form the USB Tree writes them
(src/tree/rdcutree.c write_report, details_of's K_CTRL case,
details_devnode; src/tree/rdcu_tr_core.c tr_report_node, tr_ctrl_driver),
its verdicts on made-up runs of 2000 or XP and of 98 SE, on a report made
before design record 0044 and on a run with files missing; the controllers
run_ctlown.py adds; and the guest legs' labels and the medium files they
name. No QEMU, no guest. Python 3, standard library only.

  python selftest.py

Exit 0 when every check passes, 1 otherwise; each check is printed.
"""

import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import ol_check as c       # noqa: E402

RESULTS = []


def check(name, got, want):
    ok = got == want
    RESULTS.append(ok)
    print('%s %s%s' % ('PASS' if ok else 'FAIL', name, '' if ok else ': got %r, want %r' % (got, want)))


def node(desc, drv, suffix, hw, driver):
    """One controller's node as the report writes it: its row, then its
    details each led by "| "."""
    return '\n'.join([
        '    %s  (%s)%s' % (desc, drv, suffix),
        '        | USB host controller (%s)' % drv,
        '        |   Opened as:     HCD0',
        '        | ',
        '        | Device Manager entry',
        '        |   Description:   %s' % desc,
        '        |   Instance ID:   %s\\3&13C0B0C5&0&08' % hw,
        '        |   Hardware ID:   %s' % hw,
        '        |   Driver:        %s' % driver,
        '        |   Status:        0x0180200A (started)',
        '',
    ])


XHCI_HW = 'PCI\\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01'
UHCI_HW = 'PCI\\VEN_8086&DEV_7020&SUBSYS_11001AF4&REV_01'
EHCI_HW = 'PCI\\VEN_8086&DEV_24CD&SUBSYS_11001AF4&REV_10'


def rep(*nodes):
    return ('RDC USB Tree 0.1.0.0 - report\n\n  USB\n      | 3 USB host controllers, 0 USB devices.\n\n'
            + '\n'.join(nodes)).replace('\n', '\r\n').encode('latin-1')


NT_NEW = rep(node('USB 3 Controller (RDC)', 'rdcuxhci', ' - 1B36:000D', XHCI_HW, 'rdcuxhci'),
             node('Intel(R) 82371SB PCI to USB Universal Host Controller', 'usbuhci', ' - Intel 8086:7020',
                  UHCI_HW, 'usbuhci'),
             node('Standard Enhanced PCI to USB Host Controller', 'usbehci', ' - Intel 8086:24CD',
                  EHCI_HW, 'usbehci'))
NT_OLD = rep(node('USB 3 Controller (RDC)', 'rdcuxhci', ' - 1B36:000D', XHCI_HW, 'rdcuxhci'),
             node('Intel(R) 82371SB PCI to USB Universal Host Controller', 'Windows', ' - Intel 8086:7020',
                  UHCI_HW, 'usbuhci'),
             node('Standard Enhanced PCI to USB Host Controller', 'Windows', ' - Intel 8086:24CD',
                  EHCI_HW, 'usbehci'))
W2K_NEW = rep(node('USB 3 Controller (RDC)', 'rdcuxhci', ' - 1B36:000D', XHCI_HW, 'rdcuxhci'),
              node('Intel 82371SB PCI to USB Universal Host Controller', 'uhcd', ' - Intel 8086:7020',
                   UHCI_HW, 'uhcd'),
              node('Standard Enhanced PCI to USB Host Controller', 'usbehci', ' - Intel 8086:24CD',
                   EHCI_HW, 'usbehci'))
N9_NEW = rep(node('USB 3 Controller (RDC)', 'rdcuxhci', ' - 1B36:000D', XHCI_HW, 'rdcuxhci'),
             node('Intel 82371SB PCI to USB Universal Host Controller', 'uhcd', ' - Intel 8086:7020',
                  UHCI_HW, 'uhcd'))
OK_LINES = ['E0 PHASE 2 report', 'E0 EXIT report 0', 'E0 END']


def verdict(items, key):
    for k, t, v, d in items:
        if k == key:
            return v
    return None


# The reader: three controllers, each row, details and Driver line.
cs = c.controllers(NT_NEW.decode('latin-1'))
check('reader: three controllers', len(cs), 3)
check('reader: the row\'s name', [x['row_driver'] for x in cs], ['rdcuxhci', 'usbuhci', 'usbehci'])
check('reader: the details\' first line', [x['head_driver'] for x in cs], ['rdcuxhci', 'usbuhci', 'usbehci'])
check('reader: the Driver lines', [x['driver'] for x in cs], ['rdcuxhci', 'usbuhci', 'usbehci'])
check('reader: the kinds by Hardware ID', [c.kind_of(x['hw']) for x in cs], [c.XHCI, c.UHCI, c.EHCI])
check('reader: a row with a location in brackets after the ids',
      c.controllers(rep(node('X', 'usbuhci', ' - Intel 8086:7020 (PCI bus 0)', UHCI_HW, 'usbuhci'))
                    .decode('latin-1'))[0]['row_driver'], 'usbuhci')

# The verdicts.
it = c.verdicts('xp', {'REP1.TXT': NT_NEW}, OK_LINES)
check('xp: every item PASS', sorted(set(v for k, t, v, d in it)), ['PASS'])
check('xp: items', [k for k, t, v, d in it], ['report', c.XHCI, c.UHCI, c.EHCI, 'none-windows', 'row-details'])
it = c.verdicts('xp', {'REP1.TXT': NT_OLD}, OK_LINES)
check('nt, before record 0044: the UHCI FAIL', verdict(it, c.UHCI), 'FAIL')
check('nt, before record 0044: the EHCI FAIL', verdict(it, c.EHCI), 'FAIL')
check('nt, before record 0044: called Windows FAIL', verdict(it, 'none-windows'), 'FAIL')
check('nt, before record 0044: row and Driver line differ, FAIL', verdict(it, 'row-details'), 'FAIL')
check('nt, before record 0044: the xHCI still PASS', verdict(it, c.XHCI), 'PASS')
it = c.verdicts('98se', {'REP1.TXT': N9_NEW}, OK_LINES)
check('98se: every item PASS', sorted(set(v for k, t, v, d in it)), ['PASS'])
check('98se: no EHCI item', c.EHCI in [k for k, t, v, d in it], False)
it = c.verdicts('me', {'REP1.TXT': N9_NEW}, OK_LINES)
check('me: every item PASS', sorted(set(v for k, t, v, d in it)), ['PASS'])
it = c.verdicts('xp', {'REP1.TXT': N9_NEW}, OK_LINES)
check('xp with no EHCI in the report: FAIL', verdict(it, c.EHCI), 'FAIL')
it = c.verdicts('2000', {'REP1.TXT': W2K_NEW}, OK_LINES)
check('2000: every item PASS', sorted(set(v for k, t, v, d in it)), ['PASS'])
it = c.verdicts('2000', {'REP1.TXT': NT_NEW}, OK_LINES)
check('2000 with the UHCI called usbuhci: FAIL', verdict(it, c.UHCI), 'FAIL')
it = c.verdicts('xp', {'REP1.TXT': W2K_NEW}, OK_LINES)
check('xp with the UHCI called uhcd: FAIL', verdict(it, c.UHCI), 'FAIL')
it = c.verdicts('xp', {}, [])
check('nothing read: the report NOT READ', verdict(it, 'report'), 'NOT READ')
check('nothing read: no item PASS', 'PASS' in [v for k, t, v, d in it], False)
it = c.verdicts('xp', {'REP1.TXT': NT_NEW}, ['E0 EXIT report 1'])
check('the report run failed: FAIL', verdict(it, 'report'), 'FAIL')
unread = rep(node('X', 'driver not read', ' - Intel 8086:7020', UHCI_HW, '(none)'))
it = c.verdicts('98se', {'REP1.TXT': unread}, OK_LINES)
check('a driver not read: its row agrees with its (none)', verdict(it, 'row-details'), 'PASS')
check('a driver not read: the UHCI FAIL', verdict(it, c.UHCI), 'FAIL')

# The controllers the rig adds.
sys.path.insert(0, os.path.join(HERE, '..'))
sys.path.insert(0, os.path.join(HERE, '..', 'matrix'))
sys.path.insert(0, os.path.join(HERE, '..', 'tree'))
try:
    import run_ctlown as r
    check('rig: nt adds the UHCI and the EHCI', r.extra_controllers('nt'),
          ['-device', 'piix3-usb-uhci,id=ouh', '-device', 'usb-ehci,id=oeh'])
    check('rig: 9x adds the UHCI alone', r.extra_controllers('9x'), ['-device', 'piix3-usb-uhci,id=ouh'])
    check('rig: families', [r.family_of(g) for g in r.GUESTS], ['9x', '9x', 'nt', 'nt'])
except Exception as e:
    check('rig: run_ctlown imported (%s)' % e, False, True)

# The guest legs: every label called is there, every medium file named is
# in this folder, the Tree's guest folder or the reading's.
G = os.path.join(HERE, 'guest')
MEDIUM = set()
for d in (G, os.path.join(HERE, '..', 'tree', 'guest'), os.path.join(HERE, '..', 'guest'),
          os.path.join(HERE, '..', 'matrix', 'guest')):
    if os.path.isdir(d):
        MEDIUM.update(n.upper() for n in os.listdir(d))
for leg in ('OLEG.CMD', 'OLEG.BAT'):
    t = open(os.path.join(G, leg), 'rb').read()
    check('%s: ASCII with CRLF' % leg, (max(t) < 0x80, t.count(b'\n') == t.count(b'\r\n')), (True, True))
    s = t.decode('ascii')
    labels = set(m.lower() for m in re.findall(r'^:(\w+)', s, re.M))
    called = set(m.lower() for m in re.findall(r'\bgoto (\w+)|\bcall :(\w+)', s) for m in m if m) - {'eof'}
    check('%s: every label called is there' % leg, sorted(called - labels), [])
    named = set(m.upper() for m in re.findall(r'%XC%:\\([A-Za-z0-9_]+\.(?:BAT|VBS|EXE|CMD))', s))
    named.discard('E0CM.EXE')    # built by build-e0cm.cmd, put on the medium by the rig
    check('%s: the medium files it names are there' % leg, sorted(named - MEDIUM), [])
    check('%s: the report to the out disk' % leg, '/report %XO%:\\REP1.TXT' in s, True)
    check('%s: END said' % leg, 'echo E0 END>COM1' in s, True)

print('%d checks, %d failed' % (len(RESULTS), RESULTS.count(False)))
sys.exit(0 if all(RESULTS) else 1)
