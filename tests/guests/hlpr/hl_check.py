"""The plans of the helper's reading and its check (README.md).

A plan is the list of cases one guest reads after case 0, the system as
the install left it. A case is (name, RdcUsbInterruptMode,
RdcUsbPollFineTimer, RdcUsbQemuHlprInject, what the source says it gives);
"-" deletes a value. The expectations are read from this repository's
source at the commit the reading runs, not from a reading:

  src/wdm/xhci_hlpr.c, XhciHlprAccept: the channel's verdict (accepted, or
      refused 1 the IRP failed, 2 the length, 3 the identity) and one
      verdict per service (0 none, 1 accepted, 2 not offered, 3 malformed,
      4 not asked: the MSI service below NT 6)
  src/wdm/hlpr/rdcu_hlpr_entry.c and xhci_hlpr.h, XHCI_HLPR_INJ_*: the
      injections (1 the helper does not load, 2 the query refused, 3 the
      next major, 4 an answer of 0x30 bytes, 5 MSI with no DisconnectEx,
      6 a wrong signature, 7 no timer, 8 the timer bit with no address,
      9 no MSI, 10 no routine lookup: the rig checks that the driver's
      message and timer services are still accepted under it)
  src/wdm/rdcu_hcd_msi86.c: the binding (Msi86State 0 not looked, 1
      absent, 2 refused, 3 bound); on 2000 and XP the only look is the
      timer thread's, the first time it would hold
  src/wdm/rdcu_hcd_tmr.c and rdc-usb-core's src/xhci/xhci_poll.h at the
      pin: TmrSource 0 none (switch off), 1 the helper, 3 not found; a
      hold only while the controller is polled (IntrDelivery 2) and active
  rdc-usb-core's xhci_poll.h: IntrDelivery 1 the line, 2 polling, 4 MSI-X

The report lists nonzero counters only, so a counter it does not list is 0.
"""

import json
import os
import re
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))
from rigcore import tree_report

# What a case should show: counter -> value, or a test word for the
# timer's requests: 'paired' (at least one hold, each given back but the
# one held now), 'none' (no hold).
NT5_BASE = {'IntrDelivery': 1, 'Msi86State': 0, 'TmrSource': 0, 'timer': 'none'}
NT5_FINE = {'IntrDelivery': 2, 'IntrReason': 8, 'Msi86State': 3, 'HlprMsiVerdict': 4,
            'HlprTimerVerdict': 1, 'TmrSwitch': 1, 'TmrSource': 1, 'TmrDesired': 10000, 'timer': 'paired'}
NT5_I7 = {'IntrDelivery': 2, 'Msi86State': 3, 'HlprMsiVerdict': 4, 'HlprTimerVerdict': 2,
          'TmrSwitch': 1, 'TmrSource': 3, 'timer': 'none'}
NT5_I8 = dict(NT5_I7, HlprTimerVerdict=3)

NT6_BASE = {'IntrDelivery': 4, 'Msi86State': 3, 'HlprMsiVerdict': 1, 'HlprTimerVerdict': 1,
            'TmrSource': 0, 'timer': 'none'}


def nt6(delivery, state, msi, timer, refusal=0, source=None, holds=None, switch=None):
    e = {'IntrDelivery': delivery, 'Msi86State': state, 'HlprMsiVerdict': msi,
         'HlprTimerVerdict': timer, 'Msi86Refusal': refusal}
    if source is not None:
        e['TmrSource'] = source
    if holds is not None:
        e['timer'] = holds
    if switch is not None:
        e['TmrSwitch'] = switch
    return e


PLANS = {
    # 2000 and XP: xHCI98's leg N1 (the timer through the helper in mode 2)
    # and N3's 7 and 8 there.
    'nt5': [
        ('fine', 2, 1, '-', NT5_FINE),
        ('fine-i7', 2, 1, 7, NT5_I7),
        ('fine-i8', 2, 1, 8, NT5_I8),
    ],
    # 7 (and Vista) x86: N3's 7, 8 and 9 in mode 0 (the message) and in
    # mode 2 with the finer timer (the timer).
    'nt6a': [
        ('m0-i7', '-', '-', 7, nt6(4, 3, 1, 2)),
        ('m0-i8', '-', '-', 8, nt6(4, 3, 1, 3)),
        ('m0-i9', '-', '-', 9, nt6(1, 3, 2, 1)),
        ('m2-fine', 2, 1, '-', nt6(2, 3, 1, 1, source=1, holds='paired', switch=1)),
        ('m2-i7', 2, 1, 7, nt6(2, 3, 1, 2, source=3, holds='none', switch=1)),
        ('m2-i8', 2, 1, 8, nt6(2, 3, 1, 3, source=3, holds='none', switch=1)),
        ('m2-i9', 2, 1, 9, nt6(2, 3, 2, 1, source=1, holds='paired', switch=1)),
    ],
    # 7 (and Vista) x86: N3's re-read of 1 to 6, and 10, in mode 0.
    'nt6b': [
        ('m0-i1', '-', '-', 1, nt6(1, 1, 0, 0)),
        ('m0-i2', '-', '-', 2, nt6(1, 2, 0, 0, refusal=1)),
        ('m0-i3', '-', '-', 3, nt6(1, 2, 0, 0, refusal=3)),
        ('m0-i4', '-', '-', 4, nt6(1, 2, 0, 0, refusal=2)),
        ('m0-i5', '-', '-', 5, nt6(1, 3, 3, 1)),
        ('m0-i6', '-', '-', 6, nt6(1, 2, 0, 0, refusal=3)),
        ('m0-i10', '-', '-', 10, nt6(4, 3, 1, 1)),
    ],
}

BASE = {'nt5': NT5_BASE, 'nt6a': NT6_BASE, 'nt6b': NT6_BASE}

NAMES = ('IntrMode', 'IntrDelivery', 'IntrReason', 'Msi86State', 'Msi86Looks', 'Msi86Status',
         'Msi86Refusal', 'Msi86HelperVersion', 'HlprMsiVerdict', 'HlprTimerVerdict', 'TmrSwitchRead',
         'TmrSwitch', 'TmrSource', 'TmrThread', 'TmrHeld', 'TmrHolds', 'TmrReleases', 'TmrReleasesForced',
         'TmrHoldsRaced', 'TmrDesired', 'TmrActualHeld', 'TmrActualReleased', 'TmrReleaseCause',
         'TmrHeldMs', 'MsiMessages', 'PollRuns')


def counters(text):
    """The named counters of a report, each its first listing; 0 for a
    counter the report does not list (it lists nonzero ones only)."""
    out = dict((n, 0) for n in NAMES)
    seen = set()
    part = tree_report.controller_part(text)
    for line in (text if part is None else part).splitlines():
        m = re.match(r'^[\s|]*([A-Za-z][A-Za-z0-9]+)\s+(\d+)\s*$', line)
        if m and m.group(1) in out and m.group(1) not in seen:
            out[m.group(1)] = int(m.group(2))
            seen.add(m.group(1))
    return out, sorted(seen)


def m86(text):
    """The test build's start-decision records on port 0xE9
    (rdcu_hcd_msi86.c, HcdMsiTraceStart): mode, grant, helper, class,
    outcome, delivery, reason, status, each in hex."""
    out = []
    for line in text.splitlines():
        p = line.split()
        if 'M86' in p and 'S' in p:
            i = p.index('S')
            f = p[i + 4:i + 12]
            if len(f) == 8:
                try:
                    out.append([int(x, 16) for x in f])
                except ValueError:
                    pass
    return out


def judge(expect, c):
    bad = []
    for k, v in expect.items():
        if k == 'timer':
            h, r, held = c['TmrHolds'], c['TmrReleases'], c['TmrHeld']
            if v == 'paired' and not (h >= 1 and r == h - held):
                bad.append('timer: holds %d, releases %d, held %d (paired wanted)' % (h, r, held))
            if v == 'none' and h != 0:
                bad.append('timer: holds %d (none wanted)' % h)
        elif c.get(k) != v:
            bad.append('%s %s (wanted %s)' % (k, c.get(k), v))
    return bad


def judge_start(d, tag, case, expect, item):
    """The start that read the case (its R CASE line) and that start's last
    start-decision record on port 0xE9: present, its status 0, its mode the
    case's (0 where the value is deleted), its delivery and reason the
    expected ones where the case names them. The record's helper field is
    not judged: on 2000 and XP the binding is made later, by the timer
    thread's look, so the start's record shows none there."""
    if not tag:
        return ['no R CASE line: the start that read this case is not known']
    dbg = os.path.join(d, 'debugcon-%s.log' % tag)
    if not os.path.exists(dbg):
        return ['no port 0xE9 log of start %s' % tag]
    with open(dbg, encoding='latin-1') as f:
        recs = m86(f.read())
    item['m86'] = recs
    if not recs:
        return ['no start-decision record (M86 S) in start %s' % tag]
    mode, grant, helper, klass, outcome, delivery, reason, status = recs[-1]
    bad = []
    want_mode = 0 if case[1] == '-' else case[1]
    if status != 0:
        bad.append('start record: status %08X' % status)
    if mode != want_mode:
        bad.append('start record: mode %d (wanted %d)' % (mode, want_mode))
    if 'IntrDelivery' in expect and delivery != expect['IntrDelivery']:
        bad.append('start record: delivery %d (wanted %d)' % (delivery, expect['IntrDelivery']))
    if 'IntrReason' in expect and reason != expect['IntrReason']:
        bad.append('start record: reason %d (wanted %d)' % (reason, expect['IntrReason']))
    return bad


def check_dir(d):
    with open(os.path.join(d, 'result.json')) as f:
        rec = json.load(f)
    plan = rec.get('plan')
    cases = [('base', '-', '-', '-', BASE.get(plan, {}))] + [tuple(x) for x in rec.get('cases', [])]
    starts = rec.get('case_starts', {})
    lines = rec.get('lines', [])
    items = []
    text = 'helper reading %s, plan %s\n' % (rec.get('name'), plan)
    for c in cases:
        name, expect = c[0], c[4]
        rep = os.path.join(d, 'logs', 'rep-%s.txt' % name)
        stick = [l for l in lines if l.startswith('R CHECK stick-%s-write' % name)]
        item = {'case': name, 'set': list(c[1:4]), 'start': starts.get(name)}
        if not os.path.exists(rep):
            item.update(verdict='NOT READ', detail='no report')
        else:
            with open(rep, encoding='latin-1') as f:
                cnt, listed = counters(f.read())
            item['counters'] = cnt
            item['listed'] = listed
            bad = judge(expect, cnt)
            bad += judge_start(d, starts.get(name), c, expect, item)
            if not listed:
                bad.append('no counter listed: the report holds no snapshot')
            if not stick or ' PASS ' not in stick[0] + ' ':
                bad.append('stick: %s' % (stick[0] if stick else 'no line'))
            item.update(verdict='FAIL' if bad else 'PASS', detail='; '.join(bad) or 'as the source says')
        items.append(item)
        cn = item.get('counters', {})
        text += '%-8s %-9s %s  delivery %s reason %s state %s refusal %s msi %s timer %s source %s holds %s ' \
                'releases %s held %s  %s\n' % (
                    item['verdict'], name, ' '.join(str(x) for x in c[1:4]), cn.get('IntrDelivery'),
                    cn.get('IntrReason'), cn.get('Msi86State'), cn.get('Msi86Refusal'), cn.get('HlprMsiVerdict'),
                    cn.get('HlprTimerVerdict'), cn.get('TmrSource'), cn.get('TmrHolds'), cn.get('TmrReleases'),
                    cn.get('TmrHeld'), item['detail'])
    return items, text
