"""The checks and the verdict of the Windows 8.1 x64 kept-child reading
(README.md), pure: what the run's records say, not how the run was made.

The records are rdcucm.sys's own, read from the emulator's debug console
(port 0xE9) in the qemu flavour: `label=XXXXXXXX`, the value of a kept-child
note being (event << 28) | (irql << 24) | (depth << 16) | bdf (CmRegKeptNote,
src/wdm/cm/rdcu_cm_reenum.c). The kept child is NT 6.3's alone: Windows 8.1
and Server 2012 R2, where a child the bridge's BusRelations attached stays
attached after its logical removal and is destroyed once the object below it
is deleted (src/wdm/cm/rdcu_cm_filt.c, design record 0136 and 0224).

The records this reading counts, and where they are written:

  cm.kept.made       cmChildCreate, a kept child made and prepared (its work item
                     allocated, before the attach)
  cm.kept.allocfail  cmChildCreate, IoAllocateWorkItem returned NULL and the
                     child was refused (STATUS_INSUFFICIENT_RESOURCES)
  cm.kept.queued     cmKeptLast, the last release above PASSIVE_LEVEL queued
                     the destruction (written before IoQueueWorkItem)
  cm.kept.work       cmKeptWork, the work item ran
  cm.kept.final      cmKeptDestroy, the child destroyed, queued or inline
  cm.kept.zero       cmKeptLast, a release that was neither (not expected)

A child is destroyed inline when no cm.kept.work comes right before its
cm.kept.final (the same depth and bdf, nothing between), queued when one does.
Every row is True, False or None (not read), as cm_eval.py's.
"""
import collections
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'cmrig'))
import cm_eval as E            # noqa: E402

LABELS = ('cm.kept.made', 'cm.kept.allocfail', 'cm.kept.queued', 'cm.kept.work',
          'cm.kept.final', 'cm.kept.zero')
FACTS_NT = E.FACTS_NT
LOW_RESOURCES = 0x4 | 0x40000     # randomized and systematic low resources simulation
STANDARD_FLAGS = 0x209BB


def kept_counts(recs):
    """(counts by label, number of finals that were queued, number inline)."""
    counts = dict((l, 0) for l in LABELS)
    queued = inline = 0
    prev = None
    for n, v in recs:
        if n in counts:
            counts[n] += 1
        if n == 'cm.kept.final':
            if prev is not None and prev[0] == 'cm.kept.work' and (prev[1] & 0xFFFFFF) == (v & 0xFFFFFF):
                queued += 1
            else:
                inline += 1
        if n.startswith('cm.kept.') and n not in ('cm.kept.pdo', 'cm.kept.switch'):
            prev = (n, v)       # other records (cm.ms, flush.*) may come between
    return counts, queued, inline


def kept_pdos(recs):
    """{label: Counter of the device object addresses} for the kept-child notes
    that the log gave an address record after (cm.kept.pdo, written with each
    note at the levels that carry address records). The address names the child
    where the note's own bus, device and function is not yet known (a child made
    before its attach has bdf FFFF)."""
    out = {}
    for i, (n, v) in enumerate(recs[:-1]):
        if n in LABELS and recs[i + 1][0] == 'cm.kept.pdo':
            out.setdefault(n, collections.Counter())[recs[i + 1][1]] += 1
    return out


def irql_of(v):
    return (v >> 24) & 0xF


def verifier_state(text):
    """(flags or None, whether rdcucm.sys is a verified driver, the count of
    allocations Driver Verifier failed deliberately or None) from the text
    of `verifier /query` (Windows 8.1: "Flags: 0x...", "Verified drivers:"
    and a "Name: rdcucm.sys, loads: ..." section, "AllocationsFailedDeliberately:")."""
    flags = None
    m = re.search(r'^\s*Flags:\s*0x([0-9A-Fa-f]+)', text or '', re.MULTILINE)
    if m:
        flags = int(m.group(1), 16)
    listed = bool(re.search(r'^\s*Name:\s*rdcucm\.sys', text or '', re.IGNORECASE | re.MULTILINE))
    m = re.search(r'AllocationsFailedDeliberately:\s*(\d+)', text or '')
    return flags, listed, (int(m.group(1)) if m else None)


def checks(ring_text, serial_lines, logs, host, verify):
    """Every check. ring_text: the debug console of the start that took the
    plug cycles. serial_lines: every 'R ' line of the guest's COM1. logs: the
    guest's named logs (the sections between R LOG-BEGIN and R LOG-END).
    host: the host's own record: cycles [{n, plugged, pulled, offsets...}],
    ended (the guest's R END seen), scenario_error, plugs and pulls the
    monitor accepted. verify: Driver Verifier was asked for."""
    cs = []

    def add(name, ok, detail):
        cs.append([name, ok, detail])

    recs = E.ring_records(ring_text)
    complete = E.lossless(recs)
    cycles = host.get('cycles') or []
    want = host.get('want_cycles') or 0
    done = [c for c in cycles if c.get('plug') and c.get('pull') and c.get('removed')]
    if host.get('scenario_alive'):
        add('cycles-done', None, 'the cycle worker was still running when the run ended')
    else:
        add('cycles-done', (len(done) == want and want > 0) if not host.get('scenario_error') else False,
            '%d of %d plug and pull cycles done (removal confirmed)%s' % (
                len(done), want, ('; stopped: ' + host['scenario_error']) if host.get('scenario_error') else ''))

    if not recs:
        add('log-read', None, 'the debug console held no record: the log was not emitted, the image is not the '
                              'qemu flavour, or the driver did not start')
        return cs
    add('log-read', True, '%d records' % len(recs))
    starts = E.values(recs, 'cm.start')
    add('driver-started', bool(starts), '%d cm.start records' % len(starts))
    facts = E.values(recs, 'cm.plat.facts')
    # Answer NT, form NT in the low 16 bits; the code selector (bits 16 to 31) is read on x86 only
    # and is 0 in a 64-bit image (src/wdm/rdcuplat.h).
    add('platform-facts', ((facts[-1] & 0xFFFF) == (FACTS_NT & 0xFFFF)) if facts else None,
        ('cm.plat.facts=%s (want %04X in the low 16 bits)' % (E.hx(facts[-1]), FACTS_NT & 0xFFFF)) if facts
        else 'no cm.plat.facts record')
    failed = E.values(recs, 'cm.failed')
    add('no-failure', (not failed) if complete else (False if failed else None),
        'no cm.failed record' if not failed else 'cm.failed=%s' % ', '.join(E.hx(f) for f in failed))

    counts, queued_finals, inline_finals = kept_counts(recs)
    made, finals = counts['cm.kept.made'], counts['cm.kept.final']
    queued, work = counts['cm.kept.queued'], counts['cm.kept.work']
    allocfail = counts['cm.kept.allocfail']
    detail = ('made %d, final %d (queued %d, inline %d), cm.kept.queued %d, cm.kept.work %d, '
              'alloc failures %d, cm.kept.zero %d'
              % (made, finals, queued_finals, inline_finals, queued, work, allocfail, counts['cm.kept.zero']))
    add('kept-counts', None if made + finals == 0 else True, detail)

    # The kept child is made, by cycle: every plug gives at least one.
    if not made:
        add('kept-made', None if not complete else False,
            'no cm.kept.made record: no kept child was made (the route is 8.1\'s: cm.plat.facts says what ran)')
    else:
        per = []
        fails = []
        for c in cycles:
            seg = (ring_text or '')[c.get('ring_start', 0):c.get('ring_end', len(ring_text or ''))]
            per.append(len([1 for n, _ in E.ring_records(seg) if n == 'cm.kept.made']))
            fails.append(len([1 for n, _ in E.ring_records(seg) if n == 'cm.kept.allocfail']))
        refused = host.get('fail_alloc') or 0
        short = [i + 1 for i, n in enumerate(per) if c_done(cycles[i]) and n < 1]
        if refused:
            # The switch refuses the first children: the cycles that met a refusal may make none, every
            # later cycle makes one, and as many children are made as the refusals left room for.
            # every completed cycle that made no child recorded a refusal of its own
            bare = [i + 1 for i, n in enumerate(per) if c_done(cycles[i]) and n < 1 and fails[i] < 1]
            ok = made >= max(1, len(cycles) - refused) and bool(per) and per[-1] >= 1 and not bare
            add('kept-made', ok, 'made per cycle %s, refused per cycle %s (the switch refuses the first %d children)%s' % (
                per, fails, refused, ('; no child and no refusal in cycle %s' % bare) if bare else ''))
        else:
            add('kept-made', not short, 'made per cycle %s%s' % (per, ('; none in cycle %s' % short) if short else ''))

    # Destroyed once per child: no leak (every made child ends in one
    # cm.kept.final; a child refused by an allocation failure was never made)
    # and no stray release.
    if not made:
        add('kept-destroyed', None, 'no kept child was made')
    else:
        ok = (finals == made and counts['cm.kept.zero'] == 0)
        how = 'by totals'
        pd = kept_pdos(recs)
        if 'cm.kept.made' in pd and 'cm.kept.final' in pd and sum(pd['cm.kept.made'].values()) == made \
                and sum(pd['cm.kept.final'].values()) == finals:
            # every created child, by its device object, destroyed exactly once
            ok = ok and pd['cm.kept.made'] == pd['cm.kept.final']
            how = 'by device object'
        add('kept-destroyed', ok if complete is not False else None,
            'made %d, destroyed %d (%s), cm.kept.zero %d%s'
            % (made, finals, how, counts['cm.kept.zero'],
               '' if ok else ' (a child is left, destroyed twice or released out of order; a failed attach shows '
                             'as made without a final)'))

    # The queued route: the item queued, run, and the child destroyed by it.
    if queued == 0:
        add('queued-route', None, 'no destruction was queued: every last release came at PASSIVE_LEVEL and '
                                  'destroyed the child inline (%d finals); the queued route was not reached' % finals)
    else:
        ok = (work == queued and queued_finals == queued)
        if host.get('force_queued'):
            # every release queued, and at least one queued at PASSIVE_LEVEL: that is the path the switch adds
            ok = ok and queued == finals and inline_finals == 0 and 0 in set(
                irql_of(v) for n, v in recs if n == 'cm.kept.queued')
        irqls = sorted(set(irql_of(v) for n, v in recs if n == 'cm.kept.queued'))
        add('queued-route', ok, 'queued %d (at IRQL %s), the item ran %d times, %d of %d finals followed it%s' % (
            queued, irqls, work, queued_finals, finals,
            ' (ForceQueuedRelease on: every release is queued)' if host.get('force_queued') else ''))

    # The allocation failure: refused and handled, with Driver Verifier's
    # low-resources simulation.
    if host.get('fail_alloc'):
        n = host['fail_alloc']
        seg_fails = 0
        for c in cycles:
            seg = (ring_text or '')[c.get('ring_start', 0):c.get('ring_end', len(ring_text or ''))]
            seg_fails += len([1 for nm, _ in E.ring_records(seg) if nm == 'cm.kept.allocfail'])
        last_fail = max([i for i, (nm, _) in enumerate(recs) if nm == 'cm.kept.allocfail'] or [-1])
        made_after = any(nm == 'cm.kept.made' for nm, _ in recs[last_fail + 1:]) if last_fail >= 0 else False
        ok = (allocfail == n and seg_fails == n and made_after and made > 0 and finals == made
              and not host.get('bugcheck'))
        add('alloc-failure-path', ok if host.get('ended') else None,
            '%d refusals, %d of them during the plug cycles (the switch asked for %d); %d children made and %d '
            'destroyed, one made after the last refusal: %s; %s' % (
                allocfail, seg_fails, n, made, finals, made_after, 'the guest reached its end' if host.get('ended')
                else 'the run did not end: not read'))
    elif verify:
        if allocfail:
            add('alloc-failure-path', (not host.get('bugcheck')) if host.get('ended') or host.get('bugcheck') else None,
                '%d refusals (IoAllocateWorkItem returned NULL); the guest went on: %s' % (
                    allocfail, 'a bugcheck is recorded' if host.get('bugcheck') else
                    ('no bugcheck' if host.get('ended') else 'the run did not end: not read')))
        else:
            add('alloc-failure-path', None, 'Driver Verifier failed no IoAllocateWorkItem call in this run: '
                                            'the allocation-failure path was not reached')

    # Driver Verifier on rdcucm.sys, as asked: the standard flags and a low
    # resources simulation, read from the query at the end of the cycles (the
    # one after the start is the fallback).
    vq = logs.get('verifier-query-end') or logs.get('verifier-query') or ''
    if verify:
        flags, listed, failed = verifier_state(vq)
        if not vq:
            add('verifier-on', None, 'no verifier /query output was sent')
        else:
            ok = bool(listed and flags is not None and (flags & STANDARD_FLAGS) == STANDARD_FLAGS
                      and flags & LOW_RESOURCES)
            add('verifier-on', ok, 'flags %s, rdcucm.sys %s, low resources simulation %s, allocations failed '
                                   'deliberately %s' % (
                ('0x%X' % flags) if flags is not None else 'unread', 'verified' if listed else 'not listed',
                'on' if (flags or 0) & LOW_RESOURCES else 'off', failed))

    # The guest's own liveness through the cycles.
    snaps = [l for l in serial_lines if l.startswith('R SNAP ')]
    running = [l for l in snaps if 'rdcucm=1' in l]
    add('driver-running', (len(running) == len(snaps)) if snaps else None,
        '%d of %d snapshots had rdcucm running' % (len(running), len(snaps)))
    if host.get('bugcheck'):
        add('no-bugcheck', False, host.get('bugcheck_why') or 'a bugcheck is recorded')
    else:
        add('no-bugcheck', True if host.get('ended') else None,
            'the guest reached its end with no bugcheck event' if host.get('ended')
            else 'the guest did not reach its end: not read')
    ev = logs.get('events-final') or ''
    sec = re.search(r'--- bugcheck 1001\s*(.*?)--- kernel-power', ev, re.DOTALL)
    if not sec:
        add('system-log', None, 'the System log was not read')
    elif re.search(r'Event ID:\s*1001', sec.group(1)):
        add('system-log', False, 'a BugCheck (1001) event is in the System log')
    elif sec.group(1).strip():
        add('system-log', None, 'the bugcheck query printed something that is not an event (a failed query?): '
            + sec.group(1).strip()[:120])
    else:
        add('system-log', True, 'no BugCheck (1001) event in the System log (the query printed nothing)')

    # The image the guest ran is the one under test.
    hs = None
    m = re.search(r'--- rdcucm\.sys\s+SHA256 hash of file[^\n]*\n\s*([0-9A-Fa-f ]{64,95}?)\s*\n', logs.get('hashes') or '')
    if m and len(m.group(1).replace(' ', '')) == 64:
        hs = m.group(1).replace(' ', '').lower()
    if not host.get('image_sha'):
        pass
    elif not hs:
        add('image-hash', None, 'no installed rdcucm.sys hash was sent')
    else:
        add('image-hash', hs == host['image_sha'].lower(),
            'installed %s, package %s' % (hs, host['image_sha'].lower()))

    # The last tree: the NVMe gone after the last pull, the controller at problem 0.
    t = device_tree(logs.get('tree-final'))
    if t is None:
        add('final-tree', None, 'no whole device tree "final" was read')
    else:
        nhi = E.find_id(t, E.NHI_ID)
        nv = E.find_id(t, E.NVME_ID)
        if nhi is None:
            add('final-tree', None, 'the NHI is not in the tree: not read whole')
        else:
            ok = (nhi[1] == 0) and nv is None
            add('final-tree', ok, 'NHI problem %s; NVMe %s' % (nhi[1], 'still listed' if nv else 'gone'))
    return cs


def c_done(c):
    return bool(c.get('plug') and c.get('pull'))


def device_tree(text):
    """{instance id (upper case): problem} of an RDCUDEV tree log, None where
    it holds no device row (the tool failed or the log was not sent)."""
    out = {}
    for l in (text or '').splitlines():
        m = re.match(r'\s*\d+ \| status=[0-9A-Fa-f-]+ \| problem=(\d+|-) \| ([^|]+?) \|', l)
        if m:
            out[m.group(2).strip().upper()] = None if m.group(1) == '-' else int(m.group(1))
    return out or None


def verdict(cs):
    """Prefer a proved FAIL, then incomplete evidence."""
    bad = [c[0] for c in cs if c[1] is not True]
    if not bad:
        return 'PASS', []
    if any(c[1] is False for c in cs):
        return 'FAIL', bad
    return 'INCOMPLETE', bad
