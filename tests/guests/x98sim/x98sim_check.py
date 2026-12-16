"""The x98sim judge: pure functions of one leg start's records (README.md,
"Verdicts"). PASS, FAIL or RIG (the rig's own precondition was not met, so
nothing is said of the driver); s1stop also says FAIL-BLOCKED, the old
candidate's symptom. No file is opened here."""
# Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.

import re

import x98sim_legs as XL

# Debugcon labels (rdc-usb-core at src/wdm/core.commit; README.md, "Pattern
# sources"). Every one is XHCI_DBG_VALUE or XHCI_DBG_TEXT and reaches 0xE9.
P = {
    'age_abort': r'check: command outstanding past every watchdog interval - aborting, TRB=',
    'age_reset': (r'check: aborted command outstanding past every watchdog interval - '
                  r'requesting controller reset, TRB='),
    'wd_abort': r'command: timed out, aborting TRB=',
    'wd_stuck': r'command: abort did not complete, CRCR=',
    'wd_reset': r'command: ring will not stop - requesting controller reset, CRCR=',
    'reset_req': r'hcd: controller reset requested, calls=',
    'invalidated': r'hcd: slots invalidated, dropping every device',
    'unpowered': r'teardown: ports unpowered=',
    'reset3_fail': r'hcd: port reset, location/ok/speed=000300[0-9A-F]{2}\b',
    'reset3_ok': r'hcd: port reset, location/ok/speed=000301[0-9A-F]{2}\b',
    'enum7': r'hcd: device enumerated at location=00000007\b',
    'sent_usb2': r'hcd: failing link sent to USB 2\.0, port/PLS=000003[0-9A-F]{2}\b',
    'given_up': r'hcd: SuperSpeed link given up, port=00000003\b',
    'unreadable': r'hcd: (?:hold, )?PORTSC unreadable, recovery, port=00000003\b',
    'hub_not_disabled': r'hcd: hub port not disabled, hub/port=[0-9A-F]{6}01\b',
    'hub_disabled': r'hcd: hub port given up, disabled, hub/port=[0-9A-F]{6}01\b',
    'hub_paired': r'hcd: hub halves look paired, SS slot/HS slot=',
    'readdress': r'hcd: reset port, port/slot/link=',
    'cycled': r'hcd: device cycled, location/reason=',
    'link_keep': r'hcd: link keep, location/why=',
    'link_kept': r'hcd: link keep, location/why=[0-9A-F]{4}0000\b',
    'reset_dev_fail': r'hcd: reset port, Reset Device code=',
    'restore_failed': r'hcd: reset port failed, cycling port=',
    'restore_done': r'hcd: reset port done, endpoint mask=',
}
KEPT_RESET_S = 10.0  # the aborted Stop's own reset: the waiter's next pass
SU_RESULT = re.compile(r'SU ABORT result abort-irp=([0-9A-F]{8}) abort-usbd=([0-9A-F]{8}) '
                       r'abort-ms=(\d+)')
TRACE = re.compile(r'^(?:\d+@[\d.]+:)?(\w+)\s*(.*)$')
CPU = re.compile(r'(?:EIP|RIP)=([0-9A-Fa-f]+) CR0\.PE=(\S+) CPL=(\S+) HLT=(\S+)')
SLACK = 1.5        # host sampling: counters every 1 s, files every 0.5 s
TICK_GAP = 0.4     # two hub re-arm ticks (about 1 s) never share a 0.5 s sample
FREEZE_SAMPLES = 3


# ------------------------------------------------------------ the records

def arrivals(text, sizes):
    """(time, line) for each line of a file the host sampled by size:
    the time is that of the first sample whose size covered the line's end,
    or None when no sample did (the leg's end came first)."""
    out = []
    pos = 0
    sizes = sorted(sizes or [], key=lambda s: s[0])
    j = 0
    for line in text.splitlines(True):
        pos += len(line)
        while j < len(sizes) and sizes[j][1] < pos:
            j += 1
        t = sizes[j][0] if j < len(sizes) else None
        out.append((t, line.rstrip('\r\n')))
    return out


def counter(xs, key):
    """[(t, value)] of one sampled counter, None samples left out."""
    return [(s['t'], s['c'][key]) for s in xs.get('samples', [])
            if isinstance(s.get('c', {}).get(key), int)]


def ckey(path, prop):
    return '%s.%s' % (path.rsplit('/', 1)[-1], prop)


def top(xs, path, prop):
    vals = [v for _, v in counter(xs, ckey(path, prop))]
    return max(vals) if vals else None


def first_reaching(xs, path, prop, n):
    """(time of the first sample at n or more, the last sample below it)."""
    below = None
    for t, v in counter(xs, ckey(path, prop)):
        if v >= n:
            return t, below
        below = (t, v)
    return None, below


def event_time(xs, word):
    for e in xs.get('events', []):
        if e.get('what') == word:
            return e['t']
    return None


def storejet_last_action(events):
    for event in reversed(events):
        # The request marker the guest WANT line records before the action
        # carries no ok flag; only the completed action decides.
        if event.get('what') in ('unplug', 'replug') and 'ok' in event:
            return event['what'] if event['ok'] is True else None
    return None


def seen(lines, key, after=None):
    return count(lines, key, after) > 0


def first(lines, key, after=None):
    """First matching arrival, where the verdict needs a time."""
    for t, line in lines:
        if re.search(P.get(key, key), line) and (after is None or t is None or t >= after):
            need(t is not None, 'RIG', 'arrival time not sampled for %s' % key)
            return t
    return None


def count(lines, key, after=None, before=None):
    return sum(1 for t, line in lines if re.search(P.get(key, key), line)
               and (after is None or t is None or t >= after)
               and (before is None or (t is not None and t < before)))


def trace_events(lines, name, args=None):
    out = []
    for t, line in lines:
        m = TRACE.match(line.strip())
        if m and m.group(1) == name and (args is None or re.search(args, m.group(2))):
            out.append((t, m.group(2)))
    return out


def freeze(regs):
    """Require repeated ring-0 samples in one 64 KiB area per vCPU."""
    if len(regs or []) < FREEZE_SAMPLES or not isinstance(regs[0], dict):
        return False
    cpus = set(regs[0])
    if not cpus or any(not isinstance(s, dict) or set(s) != cpus for s in regs):
        return False
    for cpu in cpus:
        samples = [CPU.search(s[cpu]) for s in regs]
        if any(m is None or m.groups()[1:] != ('1', '0', '0') for m in samples):
            return False
        if len({int(m[1], 16) >> 16 for m in samples}) != 1:
            return False
    return True


def progressed(ctx):
    started = ctx['xs'].get('regs_started')
    return started is not None and any(
        t is not None and t >= started
        for stream in ('serial_lines', 'lines') for t, _ in ctx.get(stream, [])
    )


def exit_of(ctx, key):
    for line in ctx.get('serial', []):
        match = re.match(r'E0 EXIT %s (\S+)' % re.escape(key), line)
        if match:
            return match[1]
    return None


def io_ok_guest(ctx, key):
    """The guest's own write and compare (fc) of a drive the host does not
    read back (the G2 drive)."""
    c = ctx['checks']
    return c.get(key + '-write') == 'PASS' and c.get(key + '-read') == 'PASS'


def io_ok(ctx, key):
    c = ctx['checks']
    return c.get(key + '-write') == 'PASS' and c.get(key + '-read') == 'PASS' and ctx['readback']


class Verdict(Exception):
    def __init__(self, verdict, why):
        Exception.__init__(self, why)
        self.verdict = verdict
        self.why = why


def need(cond, verdict, why):
    if not cond:
        raise Verdict(verdict, why)


# ------------------------------------------------------------ the legs

def sampled(xs, path, prop):
    reading = top(xs, path, prop)
    need(reading is not None, 'RIG', '%s never sampled' % prop)
    return reading


def _x2_common(ctx, leg, notes):
    need(io_ok(ctx, leg['name'] + '-before'), 'RIG', 'the stick did not work before the fault')
    t_arm = event_time(ctx['xs'], 'arm')
    need(t_arm is not None, 'RIG', 'the model was never armed')
    held = top(ctx['xs'], XL.XH, 'stop-ep-held')
    need(held is not None, 'RIG', 'stop-ep-held never sampled')
    need(held >= 1, 'RIG', 'no Stop Endpoint met the hold (the injection fired none)')
    # The model holds at most the one armed; more is the rig's, not the driver's.
    need(held == 1, 'RIG', 'stop-ep-held %d, more than the one armed' % held)
    t_hold, below = first_reaching(ctx['xs'], XL.XH, 'stop-ep-held', 1)
    notes.append('hold seen %.1f s after the arm' % (t_hold - t_arm))
    # Which Stop met the hold is not on the wire; the arming line says the
    # injection's own was due (xhci_testctl.c:3435).
    notes.append('BULK_STOP %s' % ('armed' if seen(ctx['lines'], r'qemu inject: fired=01150000')
                                   else 'not seen armed'))
    return t_arm, t_hold, below


def _after_io(ctx, leg):
    need(io_ok(ctx, leg['name'] + '-after'), 'FAIL', 'the stick did not work after the recovery')


def judge_x2(ctx, leg):
    """x2pcfrz: MFINDEX frozen, the abort ignored, the default 5 s timeout."""
    notes = []
    lines = ctx['lines']
    xs = ctx['xs']
    t_arm, t_hold, below = _x2_common(ctx, leg, notes)
    ignored = sampled(xs, XL.XH, 'abort-ignored')
    need(not seen(lines, 'age_abort', t_arm) and not seen(lines, 'age_reset', t_arm),
         'FAIL', 'the backstop acted with MFINDEX frozen: it is not measured in elapsed time')
    tw = first(lines, 'wd_abort', t_arm)
    need(tw is not None, 'FAIL', 'the ordinary watchdog never aborted the held command')
    need(tw - t_hold >= leg['timeout_ms'] / 1000.0 - SLACK, 'FAIL',
         'the watchdog aborted %.1f s after the hold, before its timeout' % (tw - t_hold))
    need(ignored >= 1, 'FAIL', 'the watchdog wrote no abort the model saw')
    tr = first(lines, 'wd_stuck', tw)
    need(tr is not None and seen(lines, 'reset_req', tw), 'FAIL',
         'the ignored abort did not lead to a controller reset')
    reads = counter(xs, ckey(XL.XH, 'mfindex-reads'))
    polled = [v for t, v in reads if t_hold <= t <= tr]
    if len(polled) > 1:
        notes.append('%d MFINDEX reads (about %d health polls) with the clock frozen'
                     % (polled[-1] - polled[0], (polled[-1] - polled[0]) // 2))
    _after_io(ctx, leg)
    return notes


# The watchdog is armed at the Stop's doorbell and fires its timeout later;
# the hold is sampled at the Stop's arrival. Later than this past the
# timeout is the driver's.
WD_LATE_S = 10.0


def _wd_abort(ctx, leg, notes, t_arm, t_hold, below):
    lines = ctx['lines']
    timeout = leg['timeout_ms'] / 1000.0
    tw = first(lines, 'wd_abort', t_arm)
    need(tw is not None, 'FAIL', 'the held command was never aborted (no watchdog abort line)')
    # From the last sample without the hold, which is no later than the
    # submit, so the edge does not move with a slow sampler.
    need(below is not None, 'RIG', 'no sample before the held Stop')
    need(tw - below[0] >= timeout - SLACK, 'FAIL', 'the watchdog aborted %.1f s after the last '
         'sample before the hold, before its %.0f s timeout' % (tw - below[0], timeout))
    need(tw - t_hold <= timeout + WD_LATE_S, 'FAIL', 'the watchdog aborted %.1f s after the hold, '
         'more than %.0f s past its timeout' % (tw - t_hold, WD_LATE_S))
    need(count(lines, 'reset_req', t_arm, tw) == 0, 'FAIL', 'a controller reset before the abort')
    # The age rung cannot come while the thread waits (README.md, "Limit:
    # the age rung"); a line of it says that limit no longer holds.
    if seen(lines, 'age_abort', t_arm) or seen(lines, 'age_reset', t_arm):
        notes.append('an age-rung line was seen: the limit recorded for this leg no longer holds')
    notes.append('watchdog abort %.1f s after the hold' % (tw - t_hold))
    return tw


def judge_wd(ctx, leg):
    """x2abort and x2reset: the held Stop through the ordinary watchdog
    ladder at RdcUsbXhciCommandTimeoutMs (core xhci_cmd.c:1813-1930)."""
    notes = []
    lines = ctx['lines']
    xs = ctx['xs']
    t_arm, t_hold, below = _x2_common(ctx, leg, notes)
    ignored = sampled(xs, XL.XH, 'abort-ignored')
    tw = _wd_abort(ctx, leg, notes, t_arm, t_hold, below)
    rel = trace_events(ctx['trace'], 'usb_xhci_stop_ep_released', r'abort 1')
    if not leg['abort_hold']:
        need(ignored == 0, 'RIG', 'abort-ignored %d with no abort hold armed' % ignored)
        # The model answers CA with Command Aborted, then Command Ring
        # Stopped, and traces the release (qemu-x98sim hcd-xhci.c, CRCR low).
        need(rel, 'FAIL', 'the controller never saw the abort release the held Stop')
        need(not seen(lines, 'wd_stuck', tw) and not seen(lines, 'wd_reset', tw), 'FAIL',
             'the watchdog asked a reset after the answered abort')
        # The waiter of an aborted Stop Endpoint asks one reset by design
        # (XhciTolAbortKeepsReset, xhci_enumctl.c:652-658; xhci_tol.c:1698-1720):
        # one request after the release is allowed, a second is not. Its cause
        # is not on debugcon; the time tells it from the waiter's real-time
        # give-up (WHY_CMD_NO_VERDICT, xhci_enumctl.c:664-668), which cannot
        # come before submit + the age budget.
        resets = count(lines, 'reset_req', tw)
        need(resets <= 1, 'FAIL', '%d reset requests after the answered abort, more than the '
             'one the aborted Stop owes' % resets)
        if resets:
            t_res = first(lines, 'reset_req', tw)
            t_rel = rel[0][0]
            need(t_rel is not None, 'RIG', 'Stop release arrival time not sampled')
            need(t_res >= t_rel, 'FAIL', 'the reset request came before the abort released the Stop')
            need(t_res - t_rel <= KEPT_RESET_S, 'FAIL',
                 'the reset request came %.1f s after the release, not the kept reset of the '
                 'aborted Stop' % (t_res - t_rel))
            budget = XL.age_ms(leg['timeout_ms']) / 1000.0
            need(t_res - t_hold < budget - SLACK, 'FAIL',
                 'the reset request came %.1f s after the hold, when the real-time give-up of '
                 'the waiter can stand for it' % (t_res - t_hold))
        notes.append('%d reset request(s) after the answered abort (one allowed)' % resets)
        _after_io(ctx, leg)
        return notes
    need(ignored >= 1, 'FAIL', 'the watchdog wrote no abort the model saw')
    need(not rel, 'RIG', 'the model released the Stop with the abort hold armed')
    # Rung 2 (xhci_cmd.c:1872-1904): XHCI_COMMAND_ABORT_MS after the abort,
    # CRR still set (the model keeps the ring running) asks the reset; a
    # stopped ring waits at most XHCI_COMMAND_ABORT_WAITS more intervals.
    ts = first(lines, 'wd_stuck', tw)
    need(ts is not None, 'FAIL', 'the ignored abort was never called stuck')
    least = XL.COMMAND_ABORT_MS / 1000.0
    most = (XL.COMMAND_ABORT_WAITS + 1) * XL.COMMAND_ABORT_MS / 1000.0
    need(ts - tw >= least - SLACK, 'FAIL', 'the abort was called stuck %.1f s after it, before '
         'its %.0f s interval' % (ts - tw, least))
    need(ts - tw <= most + SLACK, 'FAIL', 'the abort was called stuck %.1f s after it, past the '
         '%.0f s of its intervals' % (ts - tw, most))
    need(count(lines, 'reset_req', tw, ts) == 0, 'FAIL', 'a controller reset before the abort '
         'was called stuck')
    need(seen(lines, 'wd_reset', ts), 'FAIL', 'no watchdog reset line after the '
         'stuck abort')
    tr = first(lines, 'reset_req', ts)
    need(tr is not None, 'FAIL', 'the stuck abort did not lead to a controller reset')
    notes.append('stuck %.1f s after the abort, reset requested %.1f s after it'
                 % (ts - tw, tr - tw))
    notes.append('slots invalidated' if seen(lines, 'invalidated', tr)
                 else 'no slots-invalidated line after the reset')
    _after_io(ctx, leg)
    return notes


def judge_age(ctx, leg):
    """x2ageab and x2agers: the command-age ladder's abort before the
    watchdog (33d627008's x2abort and x2reset). On the core pinned here the
    age rung cannot run for the thread-waited Stop (README.md, "Limit: the
    age rung"), so these read RIG (NOT-REACHED) until a core fix lets an
    abort come first. Such a fix may run the rung on real time rather than
    the poll clock, so the abort is told by what the model saw (the
    release, or the ignored CRCR write), not by the age line."""
    notes = []
    lines = ctx['lines']
    xs = ctx['xs']
    t_arm, t_hold, below = _x2_common(ctx, leg, notes)
    ignored = sampled(xs, XL.XH, 'abort-ignored')
    budget = XL.age_ms(leg['timeout_ms']) / 1000.0
    scale = int(leg['mfindex'].split(':')[1]) if leg['mfindex'].startswith('scale:') else 1
    least = budget / scale
    tw = first(lines, 'wd_abort', t_arm)
    rel = trace_events(ctx['trace'], 'usb_xhci_stop_ep_released', r'abort 1')
    if leg['abort_hold']:
        t_ca, _ = first_reaching(xs, XL.XH, 'abort-ignored', 1)
    else:
        t_ca = rel[0][0] if rel and rel[0][0] is not None else None
    # The watchdog's own abort line follows its CRCR write; one within the
    # sampling slack of the model's abort is the watchdog's abort.
    if t_ca is None or (tw is not None and tw <= t_ca + SLACK):
        need(count(lines, 'reset_req', t_arm, tw) == 0 if tw is not None
             else count(lines, 'reset_req', t_arm) == 0, 'FAIL',
             'a controller reset with no abort first')
        raise Verdict('RIG', 'NOT-REACHED: no abort before the ordinary watchdog (the age rung '
                      'did not run for the thread-waited Stop)')
    if seen(lines, 'age_abort', t_arm):
        notes.append('age-rung abort line seen')
    need(count(lines, 'reset_req', t_arm, t_ca) == 0, 'FAIL', 'a controller reset before the abort')
    # From the last sample without the hold, which is no later than the submit.
    need(below is not None, 'RIG', 'no sample before the held Stop')
    need(t_ca - below[0] >= least - SLACK, 'FAIL', 'the abort came %.1f s after the last sample '
         'before the hold, under the %.1f s the budget takes' % (t_ca - below[0], least))
    notes.append('abort %.1f s after the hold, before the watchdog' % (t_ca - t_hold))
    if not leg['abort_hold']:
        need(ignored == 0, 'RIG', 'abort-ignored %d with no abort hold armed' % ignored)
        for key in ('age_reset', 'wd_stuck', 'wd_reset'):
            need(not seen(lines, key, t_ca), 'FAIL',
                 'the command ladder asked a reset after the answered abort (%s)' % key)
        # One reset after the release is the aborted Stop's (judge_wd).
        resets = count(lines, 'reset_req', t_ca)
        need(resets <= 1, 'FAIL', '%d reset requests after the answered abort, more than the '
             'one the aborted Stop owes' % resets)
        t_res = first(lines, 'reset_req', t_ca)
        need(resets == 0 or t_res - t_ca <= KEPT_RESET_S, 'FAIL',
             'the reset request came %.1f s after the release, not the kept reset of the '
             'aborted Stop' % ((t_res or 0) - t_ca))
        need(resets == 0 or t_res - t_hold < budget - SLACK, 'FAIL',
             'the reset request came %.1f s after the hold, when the real-time give-up of '
             'the waiter can stand for it' % ((t_res or 0) - t_hold))
        notes.append('%d reset request(s) after the answered abort (one allowed)' % resets)
        _after_io(ctx, leg)
        return notes
    need(not rel, 'RIG', 'the model released the Stop with the abort hold armed')
    tr = first(lines, 'reset_req', t_ca)
    need(tr is not None, 'FAIL', 'no controller reset after the ignored abort')
    need(tr - t_ca >= least - SLACK, 'FAIL', 'the reset came %.1f s after the abort, at the first '
         'deadline (the second needs %.1f s)' % (tr - t_ca, least))
    ts = first(lines, 'wd_stuck', t_ca)
    need(ts is None or ts > tr, 'FAIL', 'the reset was the watchdog\'s (abort called stuck), not '
         'the age ladder\'s second crossing')
    notes.append('reset %.1f s after the abort' % (tr - t_ca))
    _after_io(ctx, leg)
    return notes


def fixture_exit(ctx, action, reason):
    rc = exit_of(ctx, action)
    if rc == '0':
        return
    log = ctx.get('fixture_logs', {}).get(action, '')
    detail = next((line.strip() for line in reversed(log.splitlines()) if line.strip()), '')
    if detail.startswith(('RDCUDEV: ', 'E0CM: ')):
        detail = detail.split(': ', 1)[1]
    if detail.endswith(' 3758096945'):
        detail += ' (0xE0000231 ERROR_NOT_DISABLEABLE)'
    if detail.endswith(' (0xE000020B)'):
        detail += ' ERROR_NO_SUCH_DEVINST'
    if action == 'xl7keep-update':
        pnp = ctx.get('fixture_logs', {}).get('xl7keep-pnp', '')
        state = '; '.join(line.strip() for line in pnp.splitlines() if line.strip())
        if state:
            detail += ('; ' if detail else '') + '4.1 PnP: ' + state
    raise Verdict('RIG', '%s (exit %s)%s' % (reason, rc or 'missing', ': ' + detail if detail else ''))


def judge_ppcsc(ctx, leg):
    notes = []
    xs = ctx['xs']
    need(io_ok(ctx, leg['name'] + '-before'), 'RIG', 'the stick did not work before the fault')
    legacy = exit_of(ctx, 'cm-kbd-disable') is not None
    if legacy:
        fixture_exit(ctx, 'cm-kbd-disable', 'keyboard devnode disable did not succeed')
    else:
        fixture_exit(ctx, 'cm-fixture-disable', 'port 1 storage devnode disable did not succeed')
    fixture_exit(ctx, 'cm-disable', 'live controller disable did not succeed')
    t_arm = event_time(xs, 'arm')
    need(t_arm is not None, 'RIG', 'the model was never armed')
    stops = trace_events(ctx['trace'], 'usb_xhci_stop')
    need(any(t is not None and t >= t_arm for t, _ in stops), 'RIG',
         'no controller stop was traced after arming')
    fixture_exit(ctx, 'cm-enable', 'live controller enable did not succeed')
    if legacy:
        fixture_exit(ctx, 'cm-kbd-enable', 'keyboard devnode enable did not succeed')
    else:
        fixture_exit(ctx, 'cm-fixture-enable', 'port 1 storage devnode enable did not succeed')
    latched = top(xs, XL.XH, 'pp-csc-latched') or 0
    acked = sampled(xs, XL.XH, 'csc-acked')
    need(latched >= 1, 'RIG', 'no PP change met an attached port (teardown line %s)'
         % ('seen' if seen(ctx['lines'], 'unpowered') else 'not seen'))
    latch = [(t, args) for t, args in trace_events(ctx['trace'], 'usb_xhci_pp_csc',
                                                  r'^port 1, .*portsc 0x[0-9a-f]+$')
             if (t is None or t >= t_arm) and int(args.rsplit(' ', 1)[1], 16) & 0x201 == 1]
    need(latch, 'RIG', 'no trace of PP going off with CCS set on port 1')
    notes.append('CSC latched %d, acknowledged %d' % (latched, acked))
    if acked < latched:
        t_latch = latch[0][0]
        need(t_latch is not None, 'RIG', 'latch arrival time not sampled')
        resets = trace_events(ctx['trace'], 'usb_xhci_reset')
        if not any(t is not None and t >= t_latch for t, _ in resets):
            need(all(t is not None for t, _ in resets), 'RIG', 'controller reset arrival time not sampled')
            raise Verdict('FAIL', 'a latched CSC was neither acknowledged nor cleared by a reset')
        notes.append('the unacknowledged latch ended by the next start\'s controller reset')
    _after_io(ctx, leg)
    return notes


def judge_noprc(ctx, leg):
    notes = []
    xs = ctx['xs']
    lines = ctx['lines']
    t_on = event_time(xs, 'boot' if leg.get('stick_at_boot') else 'arm')
    t_off = event_time(xs, 'clear')
    need(t_on is not None and t_off is not None, 'RIG', 'the switch was not set and cleared')
    sup = top(xs, XL.XH, 'prc-suppressed') or 0
    need(sup >= 1, 'RIG', 'no port reset ended with PRC suppressed')
    t_sup, _ = first_reaching(xs, XL.XH, 'prc-suppressed', 1)
    window = [(t, x) for t, x in lines if t is not None and t_on <= t < t_off]
    fails = count(window, 'reset3_fail')
    oks = count(window, 'reset3_ok')
    outcome = r'(?:%s|%s)' % (P['reset3_fail'], P['reset3_ok'])
    t_first = first(window, outcome)
    if t_first is None:
        need(not seen([(t, x) for t, x in lines if t is None], outcome), 'RIG',
             'port 3 reset outcome arrival time not sampled')
        raise Verdict('FAIL', 'no reset outcome for port 3 while PRC was suppressed (a wait for PRC)')
    need(t_first - t_sup <= 5.0, 'FAIL', 'the first reset outcome came %.1f s after the reset '
         'ended, past the 5 s reading bound' % (t_first - t_sup))
    notes.append('port 3 resets: %d failed, %d succeeded with PRC suppressed' % (fails, oks))
    need(ctx['checks'].get(leg['name'] + '-kbd') == 'PASS', 'FAIL',
         'the keyboard was not served while port 3 was failing')
    _after_io(ctx, leg)
    return notes


def judge_keep(ctx, leg):
    """xl7keep: the UAS drive's SuperSpeed link dropped once behind the
    hub; the link keep readdresses the retained slot: Reset Device, then
    Address Device with BSR 0 (core xhci_enumctl.c:2773-2799), which a
    strict controller must take."""
    notes = []
    xs = ctx['xs']
    lines = ctx['lines']
    name = leg['name']
    fixture_exit(ctx, name + '-stage', 'the UAS INF could not be staged before enumeration')
    attach = next((e for e in xs.get('events', []) if e.get('what') == 'attach-uas'), {})
    need(attach.get('ok') is True, 'RIG', 'the UAS fixture could not attach at 4.1: %s'
         % (attach.get('error') or 'attachment was not recorded'))
    fixture_exit(ctx, name + '-update', 'the UAS driver update did not succeed')
    need(ctx['checks'].get(name + '-started') == 'PASS', 'RIG',
         'the 4.1 devnode was not verified started with rdcuas')
    need(io_ok_guest(ctx, leg['name'] + '-before'), 'RIG', 'the UAS drive did not work before the link drop')
    t_arm = event_time(xs, 'arm')
    need(t_arm is not None, 'RIG', 'the model was never armed')
    refused = top(xs, XL.XH, 'slot-strict-refused')
    need(refused is not None, 'RIG', 'slot-strict-refused never sampled')
    need(refused == 0, 'FAIL', 'the strict controller refused %d slot command(s): %s' % (
        refused, '; '.join(a for _, a in trace_events(ctx['trace'], 'usb_xhci_slot_strict'))[:200]))
    need((top(xs, XL.HUB3, 'x-link-faults') or 0) >= 1, 'RIG', 'the hub link fault never came')
    need(seen(lines, 'link_keep', t_arm), 'RIG', 'NOT-REACHED: the link drop asked no link keep')
    kept = first(lines, 'link_kept', t_arm)
    if kept is None:
        why = [l for t, l in lines if re.search(P['link_keep'], l) and (t is None or t >= t_arm)]
        raise Verdict('RIG', 'NOT-REACHED: the link keep refused the drive (%s; why codes '
                      'xhci_enum.h:471-482)' % why[0].split('=')[-1])
    need(not seen(lines, 'reset_dev_fail', kept), 'FAIL', 'Reset Device refused in the readdress')
    reset_slots = set()
    addressed = False
    for t, line in ctx['trace']:
        if t is not None and t < kept - SLACK:
            continue
        reset = re.search(r'\busb_xhci_slot_reset slotid (\d+)\b', line)
        addr = re.search(r'\busb_xhci_slot_address slotid (\d+), port 4\.1$', line)
        if reset:
            reset_slots.add(reset[1])
        if addr and addr[1] in reset_slots:
            addressed = True
            break
    need(reset_slots, 'FAIL', 'no Reset Device reached the controller in the readdress')
    need(addressed, 'FAIL', 'no Address Device on the retained slot followed Reset Device')
    need(seen(lines, 'restore_done', kept) and not seen(lines, 'restore_failed', kept),
         'FAIL', 'the retained-slot restore did not finish')
    # The drive's own I/O, guest side (fc of a written file and of the
    # image's TESTDATA.BIN); the host reads back only the matrix stick.
    c = ctx['checks']
    need(c.get(leg['name'] + '-after-write') == 'PASS' and c.get(leg['name'] + '-after-read') == 'PASS',
         'FAIL', 'the drive did not read and write after the readdress')
    notes.append('link keep readdressed the retained slot: Reset Device then Address Device, '
                 'nothing refused')
    return notes


def root_moved(trace):
    disabled = False
    for _, line in trace:
        if re.search(r'\busb_xhci_link_disable port 3\b', line):
            disabled = True
        if disabled and re.search(r'\busb_xhci_link_fallback port 3 device now on usb2 port 7\b', line):
            return True
    return False


def root_evidence(ctx, leg, trace, complete=True):
    events = [('x-link-fails', 'usb_xhci_link_fail', r'^port 3\b'),
              ('x-link-disables', 'usb_xhci_link_disable', r'^port 3\b'),
              ('x-link-fallbacks', 'usb_xhci_link_fallback', r'^port 3\b')]
    for prop, event, args in events:
        samples = counter(ctx['xs'], ckey(XL.XH, prop))
        reading = max((value for _, value in samples), default=None)
        need(reading is not None, 'RIG', '%s unavailable from the model' % prop)
        traced = trace_events(trace, event, args)
        if complete:
            need(reading == len(traced), 'RIG', '%s counter (%d) disagrees with the trace (%d)'
                 % (prop, reading, len(traced)))
        else:
            need(reading >= len(traced), 'RIG', '%s counter does not corroborate the trace' % prop)
        if prop == 'x-link-fails':
            need(traced and reading > 0, 'RIG', 'no root link failure corroborated by the model and trace')
            if leg['mode'] == 'flap':
                pls = r'^port 3, pls ([056])\b'
                links = trace_events(trace, 'usb_xhci_port_link', pls)
                states = [int(re.match(pls, args)[1]) for _, args in links]
                need((0, 6) in zip(states, states[1:]), 'RIG',
                     'no post-training SS.Inactive fault reached root port 3')


def driver_evidence(ctx, found, why, count_known=False):
    # On 98 SE the same core lines can reach E9, but there is no Tree
    # report to disambiguate a diagnostic absent from this capture.
    need(found, 'RIG' if ctx.get('profile') == '98se' and not count_known else 'FAIL', why)


def timed_io(ctx, key, after=None, before=None):
    for op in ('read', 'write'):
        match = r'^E0 CHECK %s-%s PASS\b' % (re.escape(key), op)
        arrivals = [t for t, line in ctx.get('serial_lines', []) if re.match(match, line)]
        need(len(arrivals) == 1 and arrivals[0] is not None
             and (after is None or arrivals[0] > after)
             and (before is None or arrivals[0] <= before),
             'RIG', '%s %s not timed in the required interval' % (key, op))


def require_98se_io(ctx, key, readback=True):
    if ctx.get('profile') != '98se':
        return
    need(all(key + '-' + op in ctx['checks'] for op in ('read', 'write')),
         'RIG', 'COM1 comparisons missing for ' + key)
    if readback and io_ok_guest(ctx, key):
        need(ctx.get('readback_present', True), 'RIG', 'no host readback for ' + key)


def switch_98se(ctx, prop):
    return next((e for e in ctx['xs'].get('events', [])
                 if e.get('what') == 'arm' and e.get('prop') == prop and e.get('ok') is True), None)


def judge_root(ctx, leg):
    notes = []
    lines = ctx['lines']
    tr = ctx['trace']
    root_evidence(ctx, leg, tr)
    warm = trace_events(tr, 'usb_xhci_port_reset', r'^port 3, warm 1\b')
    dis = trace_events(tr, 'usb_xhci_link_disable', r'^port 3\b')
    fb = trace_events(tr, 'usb_xhci_link_fallback', r'^port 3\b')
    key = leg['name'] + '-stick'
    if leg['fallback']:
        need(root_moved(tr), 'FAIL', 'root never entered fallback')
        require_98se_io(ctx, key)
        need(io_ok(ctx, key), 'FAIL', 'no USB 2.0 I/O after root fallback')
    notes.append('%d warm resets of port 3, %d host disables, %d USB 2.0 moves'
                 % (len(warm), len(dis), len(fb)))
    need(len(warm) == 3, 'FAIL', 'the port made %d warm resets, expected three' % len(warm))
    if leg['fallback']:
        need(len(dis) == len(fb) == 1, 'FAIL', 'expected one host disable and one USB 2.0 move')
        driver_evidence(ctx, seen(lines, 'sent_usb2'), 'no "sent to USB 2.0" line')
        driver_evidence(ctx, seen(lines, 'enum7'), 'no driver enumeration record for port 7')
        if ctx.get('profile') == '98se':
            need(fb[0][0] is not None, 'RIG', 'root move arrival time not sampled')
            timed_io(ctx, key, after=fb[0][0])
            disabled = False
            for _, record in tr:
                disabled |= re.search(r'\busb_xhci_link_disable port 3\b', record) is not None
                need(not disabled or not re.search(r'\busb_xhci_port_reset port 3, warm 1\b', record),
                     'FAIL', 'a warm reset followed the host disable')
        need(warm[-1][0] is None or dis[0][0] is None or warm[-1][0] <= dis[0][0], 'FAIL',
             'a warm reset followed the fallback')
    else:
        need(not dis and not fb, 'FAIL', 'the port was disabled or migrated with fallback off')
        driver_evidence(ctx, seen(lines, 'given_up'), 'no "link given up" line')
    return notes


def judge_hub(ctx, leg):
    notes = []
    xs = ctx['xs']
    lines = ctx['lines']
    is_98se = ctx.get('profile') == '98se'
    key = leg['name'] + '-ss'
    before_ok = io_ok_guest(ctx, key) if is_98se and leg['reject'] < 3 else io_ok(ctx, key)
    need(before_ok, 'RIG', 'the stick behind the hub did not work at first')
    t_arm = event_time(xs, 'arm')
    if is_98se:
        arm = switch_98se(ctx, 'x-link-fault')
        need(arm is not None, 'RIG', 'the hub fault was not armed')
        timed_io(ctx, key, before=arm['t'])
        # QMP can emit the fault trace before the set reply is sampled.
        t_arm = arm['t'] - SLACK
    need(t_arm is not None, 'RIG', 'the model was never armed')
    need((top(xs, XL.HUB3, 'ss-flap-fails') or 0) >= 1 or seen(lines, 'hub_disabled') or
         seen(lines, 'hub_not_disabled'), 'RIG', 'the hub port never failed')
    need(seen(lines, 'hub_paired'), 'RIG', 'the driver did not pair the hub halves '
         '(no USB 2.0 partner: it gives up by design)')
    target = None
    warm = confirmed = 0
    pending_reset = False
    asks = []
    for t, line in ctx['trace']:
        event = TRACE.match(line.strip())
        if event is None:
            continue
        kind, args = event.groups()
        if target is None:
            if kind == 'usb_hub3_link_fault' and (t is None or t >= t_arm):
                if is_98se:
                    need(t is not None, 'RIG', 'hub fault arrival time not sampled')
                fault = re.fullmatch(r'(dev \d+, port 1, )link 0x6, config error 0', args)
                if fault:
                    target = fault[1]
            continue
        if not args.startswith(target):
            continue
        action = args[len(target):]
        if kind == 'usb_hub3_set_port_feature' and action.startswith('feature bh-reset, argument '):
            need(not asks, 'FAIL', 'a warm reset request followed SS.Disabled')
            warm += 1
            need(warm <= 3, 'FAIL', 'a fourth warm reset of the hub port')
            pending_reset = True
        elif kind == 'usb_hub3_port_reset' and pending_reset and not asks:
            if re.fullmatch(r'warm 1 \(asked warm 1\), link was 0x[0-9a-f]+', action):
                confirmed += 1
            pending_reset = False
        elif kind == 'usb_hub3_ss_disable':
            disable = re.fullmatch(r'SS\.Disabled request rejected ([01])', action)
            if disable:
                need(warm == 3, 'FAIL', 'only %d warm resets before SS.Disabled' % warm)
                asks.append((t, int(disable[1])))
    need(target is not None, 'RIG', 'no injected SS.Inactive trace for hub port 1')
    need(asks, 'FAIL', 'hub recovery gave only %d warm resets and never reached SS.Disabled' % warm)
    need(confirmed == warm, 'RIG', 'only %d of %d warm resets confirmed by the model trace'
         % (confirmed, warm))
    rejected = sampled(xs, XL.HUB3, 'ss-disable-rejected')
    accepted = sampled(xs, XL.HUB3, 'ss-disable-accepted')
    notes.append('%d warm resets before the first SS.Disabled, %d refused, %d carried out'
                 % (warm, rejected, accepted))
    want = [1] * leg['reject'] + ([0] if leg['reject'] < 3 else [])
    need([outcome for _, outcome in asks] == want, 'FAIL',
         'SS.Disabled requests did not match the expected refusal and acceptance sequence')
    times = [t for t, _ in asks]
    for a, b in zip(times, times[1:]):
        if is_98se:
            need(a is not None and b is not None and b - a >= TICK_GAP, 'RIG',
                 'file samples cannot separate the SS.Disabled retry ticks')
        else:
            need(a is None or b is None or b - a >= TICK_GAP, 'FAIL',
                 'two SS.Disabled requests in one re-arm tick (a tight retry)')
    if leg['reject'] == 3:
        need(rejected == 3 and accepted == 0, 'FAIL', 'refused %d, carried out %d; want 3 and 0'
             % (rejected, accepted))
        refused_lines = count(lines, 'hub_not_disabled')
        driver_evidence(ctx, refused_lines == 3, 'not three "hub port not disabled" lines',
                        count_known=refused_lines > 3)
        if is_98se:
            need(event_time(xs, 'migrate') is None, 'RIG', 'the host moved the stick in the exhaustion control')
        return notes
    need(rejected == leg['reject'], 'FAIL', 'refused %d, want %d' % (rejected, leg['reject']))
    need(accepted == 1, 'FAIL', 'SS.Disabled carried out %d times' % accepted)
    driver_evidence(ctx, seen(lines, 'hub_disabled'), 'no "hub port given up, disabled" line')
    migrate = event_time(xs, 'migrate')
    need(migrate is not None, 'RIG', 'the host did not move the stick')
    if is_98se:
        moves = [e for e in xs.get('events', []) if e.get('what') == 'migrate']
        need(len(moves) == 1 and moves[0].get('port') == '8.1',
             'RIG', 'no unique move to the USB 2.0 hub at 8.1')
        need(times[-1] is not None and times[-1] < migrate,
             'RIG', 'the model acceptance was not timed before the host move')
    key = leg['name'] + '-usb2'
    require_98se_io(ctx, key)
    need(io_ok(ctx, key), 'FAIL', 'no USB 2.0 I/O after SS.Disabled')
    if is_98se:
        timed_io(ctx, key, after=migrate)
    return notes


def judge_ones(ctx, leg):
    notes = []
    xs = ctx['xs']
    lines = ctx['lines']
    t_request = event_time(xs, 'arm-request')
    if t_request is None:
        t_request = event_time(xs, 'arm')
    trace = ctx['trace']
    root_trace = [(t, line) for t, line in trace
                  if t_request is None or (t is not None and t <= t_request)]
    root_evidence(ctx, leg, root_trace, complete=t_request is None)
    if not root_moved(root_trace):
        need(not root_moved(root_trace + [(t, line) for t, line in trace if t is None]),
             'RIG', 'root fallback arrival time not sampled')
        raise Verdict('FAIL', 'root never entered fallback')
    key = leg['name'] + '-fb'
    require_98se_io(ctx, key, readback=False)
    need(io_ok_guest(ctx, key), 'FAIL', 'no USB 2.0 I/O after root fallback')
    need(event_time(xs, 'arm') is not None, 'RIG', 'the model was never armed')
    if ctx.get('profile') == '98se':
        arm = switch_98se(ctx, 'x-portsc-ones')
        need(arm is not None, 'RIG', 'the all-ones switch was not armed')
        move = trace_events(root_trace, 'usb_xhci_link_fallback', r'^port 3 device now on usb2 port 7\b')
        timed_io(ctx, key, after=move[-1][0], before=t_request)
        unplug = next((e['t'] for e in xs.get('events', [])
                       if e.get('what') == 'unplug-98se' and e.get('ok') is True and e['t'] > arm['t']), None)
        need(unplug is not None, 'RIG', 'stick removal was not confirmed after arming')
    reads = top(xs, XL.XH, 'portsc-ones-reads') or 0
    need(reads >= 1, 'RIG', 'the held port was never read while it read all ones')
    writes = sampled(xs, XL.XH, 'portsc-ones-writes')
    need(writes == 0, 'FAIL', '%d PORTSC write(s) to the port while it read all ones' % writes)
    t_read, _ = first_reaching(xs, XL.XH, 'portsc-ones-reads', 1)
    if ctx.get('profile') == '98se':
        need(t_read >= arm['t'] - SLACK, 'RIG', 'all-ones reads predate the switch')
    t_rec = first(lines, 'unreadable', t_read - SLACK)
    driver_evidence(ctx, t_rec is not None, 'no controller recovery record for the unreadable port')
    need(t_rec - t_read <= 60.0, 'FAIL', 'the recovery came %.1f s after the first unreadable '
         'read, past 50 passes' % (t_rec - t_read))
    notes.append('%d all-ones reads; recovery %.1f s after the first' % (reads, t_rec - t_read))
    key = leg['name'] + '-back'
    if ctx.get('profile') == '98se':
        replug = next((e['t'] for e in xs.get('events', [])
                       if e.get('what') == 'plug-98se' and e.get('ok') is True
                       and e['t'] > max(t_rec, unplug)), None)
        need(replug is not None, 'RIG', 'stick replug was not confirmed after recovery')
    require_98se_io(ctx, key)
    need(io_ok(ctx, key), 'FAIL', 'the device did not come back')
    if ctx.get('profile') == '98se':
        timed_io(ctx, key, after=replug)
    return notes


def judge_s1(ctx, leg):
    notes = []
    lines = ctx['lines']
    xs = ctx['xs']
    need(seen(lines, r'SU PENDING'), 'RIG', 'no stream IN parked (s1uas)')
    t_sent = first(lines, r'SU ABORT sent')
    need(t_sent is not None, 'RIG', 'ABORT_PIPE never sent (s1uas)')
    t_set = None
    for e in xs.get('events', []):
        if e.get('what') == 'react' and e.get('prop') == 'x-stop-ep-fail' and e.get('ok'):
            t_set = e['t']
            break
    need(t_set is not None and t_set < t_sent, 'RIG', 'the failing Stops were not armed before '
         'the abort')
    failed = top(xs, XL.XH, 'stop-ep-failed') or 0
    need(failed >= 1, 'RIG', 'no Stop Endpoint met the failing switch')
    notes.append('%d Stop(s) answered Context State Error' % failed)
    if seen(lines, r'SU ABORT STUCK'):
        raise Verdict('FAIL-BLOCKED', 'ABORT_PIPE did not complete in 40 s: the work sequence '
                      'waits (the candidate without the S1 fix)')
    m = None
    for _, line in lines:
        m = SU_RESULT.search(line) or m
    if m is None:
        # s1uas.sys prints its result before the stream IN's end and SU END
        # (s1fix/rig/s1uas/s1uas.c). A fragment of the result, or a later
        # SU line, with no whole result line is a line two writers of 0xE9
        # broke (README.md, s1stop "RIG"): the rig's, not the driver's.
        broken = (seen(lines, r'abort-irp=|abort-usbd=|abort-ms=|SU ABORT res', t_sent)
                  or seen(lines, r'SU (?:IN ended|END|SURPRISE|AGAIN)', t_sent))
        need(not broken, 'RIG', 'the ABORT_PIPE result line is not whole on debugcon '
             '(interleaved with another writer of port 0xE9)')
        raise Verdict('FAIL', 'no ABORT_PIPE result')
    usbd, ms = m.group(2), int(m.group(3))
    notes.append('abort usbd %s in %d ms' % (usbd, ms))
    need(ms <= 10000, 'FAIL', 'ABORT_PIPE took %d ms, past 10 s' % ms)
    need(usbd == '80000800', 'FAIL', 'ABORT_PIPE ended %s, not USBD_STATUS_INTERNAL_HC_ERROR' % usbd)
    need(seen(lines, 'cycled', t_sent) or seen(lines, r'SU AGAIN', t_sent),
         'FAIL', 'no device cycle or recovery after the abort')
    need(io_ok(ctx, leg['name'] + '-stick'), 'FAIL', 'another device did not work afterwards')
    return notes


def xl12_arm(xs):
    return next((e for e in xs.get('events', []) if e.get('what') == 'arm'
                 and e.get('prop') == 'x-iso-stop-at' and e.get('value') == '2'
                 and e.get('path') == XL.XH and e.get('ok') is True), None)


def judge_xl12(ctx, leg):
    from x98sim_check_g2 import overwritten, report_state, tree_report

    xs = ctx['xs']
    need(not seen(ctx['lines'] + ctx.get('serial_lines', []),
                  r'\b(?:STOP:\s*0x|bugcheck\s*(?:code|:))'), 'FAIL', 'guest STOP')
    serial = ctx.get('serial_lines', [])
    prefix = '^E0 EXIT ' + re.escape(leg['name'])
    need(not seen(serial, prefix + r'-tone1 (?!0$)\d+$'), 'FAIL', 'tone 1 playback failed')
    ev = xl12_arm(xs)
    need(ev is not None, 'RIG', 'interior Stop switch was not armed')
    arm = ev['t']
    complete = first(serial, prefix + '-tone2 0$', arm)
    note = '^E0 NOTE ' + re.escape(leg['name']) + '-tone2 begin$'
    playback = first(serial, note, arm)
    need(event_time(xs, 'audio-timeout') is None and
         (complete is None or complete - arm <= XL.XL12_RECOVERY_S),
         'FAIL', 'tone 2 did not finish within 60 s after arm')
    counts = counter(xs, ckey(XL.XH, 'iso-stop-interior'))
    baseline = [n for t, n in counts if t < arm]
    need(bool(baseline) and set(baseline) == {0}, 'RIG', 'no clean interior Stop baseline')
    hits = max((n for t, n in counts if t >= arm), default=0)
    need(hits > 0, 'RIG', 'no interior Stop was counted after arm')
    need(hits == 1, 'FAIL', 'interior Stop counted more than once')
    stops = trace_events(ctx['trace'], 'usb_xhci_iso_stop_interior')
    need(len(stops) == 1, 'RIG', 'expected a single interior Stop trace line')
    stop_time = stops[0][0]
    need(stop_time is not None and stop_time >= arm and
         (playback is None or stop_time <= playback + SLACK),
         'RIG', 'interior Stop trace was outside the arm and playback window')
    stop = re.fullmatch(r'slot (\d+) ep \d+, stopped on TRB 0x[0-9a-fA-F]+ '
                        r'\(TRB 2 of the submission\), code 26, \d+ events before it', stops[0][1])
    need(stop is not None, 'RIG', 'missing trace of the interior Stop on TRB 2')
    need(ctx.get('tones') is not None, 'RIG', 'audio capture unavailable')
    need(ctx['tones'][0], 'RIG', 'tone 1 was not heard before arming')
    need(playback is not None and complete is not None and playback <= complete and ctx['tones'][1],
         'FAIL', 'tone 2 did not play after stopping tone 1')
    need(seen(ctx['lines'], r'URBs refused - malformed=00000000\b'), 'RIG',
         'missing zero malformed-URB sample')
    need(not seen(ctx['lines'], r'URBs refused - malformed=(?!00000000\b)[0-9A-F]{8}\b'),
         'FAIL', 'malformed URBs observed')
    before, after = ctx.get('report_before', ''), ctx.get('report', '')
    need(all(report_state(r) == 'ok' and not overwritten(r) for r in (before, after)),
         'RIG', 'complete before and after controller log reports are required')
    pattern = r'(?m)^[ \t]*xfer\.unmatched=%04X[0-9A-F]{4}\b' % int(stop[1])
    before_log = tree_report.xhci_log_text(before)
    after_log = tree_report.xhci_log_text(after)
    need(len(re.findall(pattern, after_log)) == len(re.findall(pattern, before_log)),
         'FAIL', 'new xfer.unmatched on the isochronous device slot')
    return ['one interior Stop, both tones heard, no new unmatched event for slot ' + stop[1]]


JUDGES = {'x2': judge_x2, 'x2wd': judge_wd, 'x2age': judge_age, 'x2ppcsc': judge_ppcsc, 'x2noprc': judge_noprc, 'x2noprb': judge_noprc,
          'xl7keep': judge_keep, 'x29r': judge_root, 'x29hub': judge_hub,
          'x29ones': judge_ones, 's1stop': judge_s1, 'xl12': judge_xl12}


def judge(name, ctx):
    """ctx: begun, lines and trace ((time, line) lists), checks, readback,
    xs (the host's samples and events), serial (the start's E0 lines)."""
    leg = XL.BY_NAME[name]
    if not ctx.get('begun'):
        if ctx.get('profile') == '98se':
            return dict(name=name, brief=leg['brief'], verdict='RIG',
                        detail=['98 SE did not reach a leg boot with the swapped xHCI driver'])
        return dict(name=name, brief=leg['brief'], verdict='NOT RUN', detail=['no start recorded'])
    ended = any(re.match(r'E0 LEG %s end\b' % re.escape(name), line)
                for line in ctx.get('serial', []))
    try:
        if ctx.get('profile') == '98se':
            checks = ctx['checks']
            need(checks.get(name + '-driver') != 'FAIL', 'RIG', '98 SE xHCI image not installed')
            need(ctx.get('swap_queued'), 'RIG', '98 SE release binding and WININIT swap handoff missing')
            need(checks.get('s98-test-image') == 'PASS', 'RIG', '98 SE QEMU xHCI image not verified')
            need(checks.get('s98-test-bind') == 'PASS', 'RIG', '98 SE QEMU xHCI binding not verified')
            need(ctx.get('pci_match'), 'RIG', '98 SE guest xHCI PCI identity did not match QMP')
        if not ctx['lines']:
            raise Verdict('RIG', 'debugcon missing or empty')
        if not ended and freeze(ctx['xs'].get('regs')):
            need(ctx['xs'].get('regs_started') is not None, 'RIG', 'register sampling start not recorded')
            if not progressed(ctx):
                raise Verdict('FAIL', 'FREEZE: all vCPUs stayed in ring-0 code without later guest progress')
        if ctx.get('profile') == '98se' and leg.get('sj_hot'):
            x98sim_check_g2.require_fresh_reads(ctx, leg)
        notes = JUDGES[leg['steps']](ctx, leg)
        if not ended:
            raise Verdict('FAIL', 'the leg did not reach its end')
        return dict(name=name, brief=leg['brief'], verdict='PASS', detail=notes)
    except Verdict as v:
        return dict(name=name, brief=leg['brief'], verdict=v.verdict, detail=[v.why])


# The G2 legs register their judges here (x98sim_check_g2.py).
import x98sim_check_g2  # noqa: E402,F401
