"""The reading of the other drivers' controllers leg (README.md): the
controllers of the USB Tree's report (RDCUTR32 /report), each with the
driver its row and its details name, held against what design record
0044 says the Tree prints and against the driver its Device Manager
entry names.

Pure functions of text, so that selftest.py feeds them known input; no
QEMU, no guest. Python 3, standard library only. Imported by
run_ctlown.py.
"""

import re

# The controllers the leg puts in the guest, by PCI ids: QEMU's qemu-xhci
# (hw/usb/hcd-xhci-pci.c, 1B36:000D), piix3-usb-uhci (hw/usb/hcd-uhci.c,
# 8086:7020) and usb-ehci (hw/usb/hcd-ehci-pci.c, the ICH4's 8086:24CD).
XHCI = 'VEN_1B36&DEV_000D'
UHCI = 'VEN_8086&DEV_7020'
EHCI = 'VEN_8086&DEV_24CD'

# The driver each is to run on, by guest profile: this project's on the
# xHCI; Windows' own on the others: the UHCI on uhcd (98 SE and ME by the
# driver key's NTMPDriver, uhcd.sys; 2000 by its service) or usbuhci (XP),
# the EHCI on usbehci (2000, XP; docs/testing/usb-stack-detection-facts.md).
WANT = {
    '98se': {XHCI: 'rdcuxhci', UHCI: 'uhcd'},
    'me': {XHCI: 'rdcuxhci', UHCI: 'uhcd'},
    '2000': {XHCI: 'rdcuxhci', UHCI: 'uhcd', EHCI: 'usbehci'},
    'xp': {XHCI: 'rdcuxhci', UHCI: 'usbuhci', EHCI: 'usbehci'},
}

# src/tree/rdcutree.c, details_of's K_CTRL case, and tr_report_node's
# lead of a details line; src/tree/rdcu_tr_core.c, tr_ctrl_driver.
HEAD = re.compile(r'^\s*\| USB host controller \((.*)\)\s*$')
DRIVER = re.compile(r'^\s*\|\s+Driver:\s+(.*?)\s*$')
HWID = re.compile(r'^\s*\|\s+Hardware ID:\s+(\S+)')
NOT_READ = 'driver not read'
OLD = 'Windows'


def controllers(text):
    """Each controller of the report: its row (the line before its details),
    the name in the row's brackets, the name in the details' first line,
    its Hardware ID and its Driver line, in the report's order."""
    lines = (text or '').replace('\r\n', '\n').split('\n')
    out = []
    for i, l in enumerate(lines):
        m = HEAD.match(l)
        if not m:
            continue
        row = lines[i - 1].strip() if i > 0 else ''
        r = re.search(r'  \(([^()]*)\)', row)
        c = {'row': row, 'row_driver': r.group(1) if r else None, 'head_driver': m.group(1),
             'hw': None, 'driver': None}
        for l2 in lines[i + 1:]:
            if HEAD.match(l2) or not l2.strip().startswith('|'):
                break
            h = HWID.match(l2)
            if h and c['hw'] is None:
                c['hw'] = h.group(1)
            d = DRIVER.match(l2)
            if d and c['driver'] is None:
                c['driver'] = d.group(1)
        out.append(c)
    return out


def kind_of(hw):
    for k in (XHCI, UHCI, EHCI):
        if hw and k in hw.upper():
            return k
    return None


def exits(lines):
    out = {}
    for l in lines:
        m = re.match(r'E0 EXIT (\S+) (\S+)', l)
        if m:
            out[m.group(1)] = m.group(2)
    return out


def verdicts(guest, files, lines):
    """The items (key, title, verdict, detail), PASS, FAIL or NOT READ."""
    items = []
    ex = exits(lines)
    rep = files.get('REP1.TXT')
    code = ex.get('report')
    if code is None:
        items.append(('report', 'RDCUTR32 /report', 'NOT READ', 'no exit code'))
    else:
        items.append(('report', 'RDCUTR32 /report', 'PASS' if code == '0' else 'FAIL', 'exit %s' % code))
    if rep is None:
        for k in WANT[guest]:
            items.append((k, 'controller %s' % k, 'NOT READ', 'no REP1.TXT'))
        items.append(('none-windows', 'no controller called Windows', 'NOT READ', 'no REP1.TXT'))
        return items
    cs = controllers(rep.decode('latin-1'))
    for k, want in WANT[guest].items():
        found = [c for c in cs if kind_of(c['hw']) == k]
        if not found:
            items.append((k, 'controller %s' % k, 'FAIL', 'not in the report'))
            continue
        c = found[0]
        ok = c['row_driver'] == want and c['head_driver'] == want and c['driver'] == want
        items.append((k, 'controller %s' % k, 'PASS' if ok else 'FAIL',
                      'row (%s), details (%s), Driver: %s; want %s' % (c['row_driver'], c['head_driver'],
                                                                     c['driver'], want)))
    old = [c for c in cs if OLD in (c['row_driver'], c['head_driver'])]
    unread = [c for c in cs if NOT_READ in (c['row_driver'], c['head_driver'])]
    items.append(('none-windows', 'no controller called Windows', 'FAIL' if old else 'PASS',
                  '%d controllers; %d called Windows; %d "%s"' % (len(cs), len(old), len(unread), NOT_READ)))
    # details_devnode prints "(none)" for a node with no driver read; with
    # no node there is no Device Manager entry, so no Driver line.
    same = [c for c in cs if c['row_driver'] == c['head_driver'] and
            (c['driver'] == c['head_driver'] or
             c['head_driver'] == NOT_READ and c['driver'] in (None, '(none)'))]
    items.append(('row-details', 'each row, details and Driver line agree',
                  'PASS' if cs and len(same) == len(cs) else 'FAIL', '%d of %d' % (len(same), len(cs))))
    return items


def report(items):
    return ''.join('%-9s %-14s %s: %s\n' % (v, k, t, d) for k, t, v, d in items)
