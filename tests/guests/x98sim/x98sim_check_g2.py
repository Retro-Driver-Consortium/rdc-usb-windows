"""The G2 legs' judge (README.md, "G2"): UAS streams and IUs. Pure
functions of one leg start's records, as x98sim_check.py's.

Most of what these legs read is not on debugcon. The core's drain and its
dequeue verdicts are log ring notes (XhciLogNote), and the UAS class driver
writes nothing to port 0xE9 in any build of the package. Both come back
only in the USB Tree's report, which the guest takes at the leg's end
(RDCUTR32 /report). A leg whose evidence is ring- or report-only reads RIG
when that report was not read or the ring had overwritten it, never PASS."""
# Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.

import os
import re
import sys

import x98sim_check as C
import x98sim_legs as XL

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))
from rigcore import tree_report

need = C.need
Verdict = C.Verdict
exit_of = C.exit_of

G2P = {
    'cycled': r'hcd: device cycled, location/reason=',
    'cycled_refused': r'hcd: device cycled, location/reason=[0-9A-F]{6}01\b',
    'cycling': r'hcd: cycling port, location=',
    'deq_cycle': r'hcd: stream dequeue refused, cycling location=',
    'reset_req': C.P['reset_req'],
}
# The UAS class driver's failure records, as the Tree prints them
# (src/tree/rdcu_tr_snap.c, ufail_event).
FAST = 'device reset at once (RdcUsbUasFastReset)'
FINAL = 'device reset: the drive answered but its data never arrived'
GIVEUP = "given up: the drive's data never arrived after 3 resets"
REPLAY = 'answered here: the drive refused it before'
TIMEDOUT = re.compile(r'(?m)^ {6}(?:at \d+ s: )?timed out, [^,\r\n]+, tag \d+, CDB ')
UAS_FAILURES = re.compile(
    r'(?m)^ {4}failures: (?:(\d+) recorded, the last (\d+),(?: |\r?\n[ \t]+)oldest first|none recorded)')
TARGET = r'slot (\d+) ep (\d+) stream (\d+)'
DEQ_REFUSAL = re.compile(TARGET + r', Context State Error, restarted ([01]), (\d+) more')
SIBLING_MOVE = re.compile(TARGET + r', dequeue (0x[0-9a-f]+) moved to (0x[0-9a-f]+), \d+ more', re.I)


def arm_trace(ctx, after):
    for t, line in ctx['trace']:
        if t is None or t >= after:
            event = C.TRACE.match(line.strip())
            if event:
                yield event.groups()


def trace_args(ctx, event, after):
    return [args for name, args in arm_trace(ctx, after) if name == event]


def report_state(report):
    """'none' (not read), 'lost' (the ring was unreadable or off), 'ok'."""
    report = report or ''
    if tree_report.CONTROLLERS.search(report) and not tree_report.complete(report):
        return 'lost'
    report = tree_report.xhci_log_text(report)
    heading = "The controller's log, oldest first:"
    if heading in report:
        log = report.split(heading, 1)[1]
        if any(message in log for message in (
            '(nothing is recorded at this level)', '(the log was busy',
            "(the driver's answer does not hold it whole", '(this build hands the log to a debugger',
        )):
            return 'lost'
        return 'ok'
    # The older renderer prints a separate inventory before the ring.
    # Recording can be on even when it withholds the log itself.
    if re.search(r'(?m)^  Log \(\d+ records since the start[^\r\n]*\):\r?$', report):
        return 'lost' if 'lines already handed to' in report else 'ok'
    return 'lost' if 'Recording:  off' in report or 'Recording:  on' in report else 'none'


def ring(report, label, tail=r'[0-9A-F]{8}'):
    return re.search(r'(?m)^[ \t]*%s=%s\b' % (re.escape(label), tail),
                     tree_report.xhci_log_text(report or '')) is not None


def overwritten(report):
    log = tree_report.xhci_log_text(report or '')
    return any(message in log for message in (
        'bytes overwritten by newer ones', '(older lines were given up to make room)',
        '(the oldest lines did not fit the answer)',
    ))


def uas_count(report, word):
    vals = [int(v) for v in re.findall(r'\b%s (\d+)' % re.escape(word), report or '')]
    return max(vals) if vals else None


def lines_after(ctx, key, t):
    return C.count(ctx['lines'], G2P.get(key, key), t)


def _prelude(ctx, leg):
    need(C.io_ok_guest(ctx, leg['name'] + '-before'), 'RIG', 'the UAS drive did not work before '
         'the fault (the class driver bound? %s)' % exit_of(ctx, leg['name'] + '-update'))
    t_arm = C.event_time(ctx['xs'], 'arm')
    need(t_arm is not None, 'RIG', 'the model was never armed')
    return t_arm


def _ring_needed(ctx, what):
    st = report_state(ctx.get('report'))
    need(st == 'ok', 'RIG', 'ring-only evidence (%s) not read: report %s' % (
        what, 'missing' if st == 'none' else 'with the ring unreadable or off'))


def _no_reset(ctx, t_arm):
    need(lines_after(ctx, 'reset_req', t_arm) == 0, 'FAIL', 'a controller reset was asked')


def _after(ctx, leg):
    need(C.io_ok_guest(ctx, leg['name'] + '-after'), 'FAIL', 'the drive did not work afterwards')


def require_fresh_reads(ctx, leg):
    """98 SE: the guest's fresh-file reads are CHECK lines (COMMAND.COM has no
    exit code for COPY): each must be a PASS, and the StoreJet must have
    served data commands after the arm, so the verdict rests on data the
    drive served after the fault was armed."""
    name = leg['name']
    attach = [e for e in ctx['xs'].get('events', []) if e.get('what') == 'attach-98se']
    need(bool(attach) and attach[-1].get('ok') is True, 'RIG', 'the host did not attach the StoreJet')
    for n in (1, 2):
        need(ctx['checks'].get('%s-xread%d' % (name, n)) == 'PASS', 'FAIL',
             'fresh read %d from the drive did not match the host copy' % n)
    t_arm = C.event_time(ctx['xs'], 'arm')
    need(t_arm is not None, 'RIG', 'the model was never armed')
    series = C.counter(ctx['xs'], C.ckey(XL.SJ, 'data-commands'))
    before = [v for t, v in series if t <= t_arm]
    after = [v for t, v in series if t > t_arm]
    need(bool(before) and bool(after), 'RIG', 'no StoreJet data-command samples around the arm')
    need(max(after) > max(before), 'FAIL', 'the StoreJet served no data command after the arm')


def judge_drain(ctx, leg):
    """X22.1, X22.2, X24.1 (zero pointer): hcdStreamHaltDrain (core
    xhci_devev.c:549-559, reached at :693, :727 or :799-801) drains the
    endpoint: Reset Endpoint, every stream's Set TR Dequeue, re-ring
    (xhci_cfgctl.c:4219, 4512, 4541). Its one record is the ring note
    tol.stream.halt=(slot<<16)|(dci<<8)|code."""
    notes = []
    t_arm = _prelude(ctx, leg)
    fired = C.top(ctx['xs'], XL.XH, 'stream-orphan-events') or 0
    need(fired >= 1, 'RIG', 'no stream TD met the orphan event')
    for key in ('cycled', 'cycling', 'deq_cycle'):
        need(lines_after(ctx, key, t_arm) == 0, 'FAIL', 'the device was cycled (%s)' % key)
    _no_reset(ctx, t_arm)
    _ring_needed(ctx, 'tol.stream.halt')
    if not ring(ctx['report'], 'tol.stream.halt', r'[0-9A-F]{6}%02X' % leg['cc']):
        need(not overwritten(ctx['report']), 'RIG', 'the ring overwrote its oldest notes')
        raise Verdict('FAIL', 'no drain recorded (tol.stream.halt with code %02Xh)' % leg['cc'])
    notes.append('drained (tol.stream.halt code %02Xh); no cycle, no controller reset' % leg['cc'])
    _after(ctx, leg)
    return notes


def judge_divergence(ctx, leg):
    """X24.1 code 10 with a ring pointer: the transfer engine refuses code
    10 (core xhci_xfer.c:2052-2063), so the drain at xhci_devev.c:799 is
    skipped and :803 marks the device for a cycle (reason 1, refused code).
    KNOWN-DIVERGENCE while that holds; FIXED once the drain is seen and no
    cycle."""
    t_arm = _prelude(ctx, leg)
    fired = C.top(ctx['xs'], XL.XH, 'stream-orphan-events') or 0
    need(fired >= 1, 'RIG', 'no stream TD met the orphan event')
    _no_reset(ctx, t_arm)
    cycled = any(lines_after(ctx, key, t_arm) for key in ('cycled', 'cycling', 'deq_cycle'))
    _ring_needed(ctx, 'tol.stream.halt')
    drained = ring(ctx['report'], 'tol.stream.halt', r'[0-9A-F]{6}0A')
    need(not drained or not cycled, 'FAIL', 'both drained and cycled')
    if drained:
        _after(ctx, leg)
        raise Verdict('FIXED', 'drained (tol.stream.halt code 0Ah), no device cycle')
    if cycled:
        need(lines_after(ctx, 'cycled_refused', t_arm) == 1 and
             lines_after(ctx, 'cycled', t_arm) == 1 and not lines_after(ctx, 'deq_cycle', t_arm),
             'FAIL', 'the cycle did not have the expected refused-code reason')
    need(not overwritten(ctx['report']), 'RIG', 'the ring overwrote its oldest notes')
    if cycled:
        _after(ctx, leg)
        raise Verdict('KNOWN-DIVERGENCE', 'the device was cycled (refused code 10), not drained')
    raise Verdict('FAIL', 'neither a drain nor a device cycle')


def judge_deq(ctx, leg):
    """X24.3: hcdCfgSetDequeueOne sends, then retries twice after a re-stop
    (core xhci_cfgctl.c:3562, 3168, 3595-3611); the third refusal marks the
    device (:3615-3620) and hcdCfgFault cycles it alone, once (:276-300,
    debugcon :292-293), with no controller reset (:301 not reached)."""
    notes = []
    t_arm = _prelude(ctx, leg)
    refused = C.top(ctx['xs'], XL.XH, 'set-deq-failed') or 0
    hits = [DEQ_REFUSAL.fullmatch(args) for args in trace_args(ctx, 'usb_xhci_set_deq_failed', t_arm)]
    need(refused and len(hits) == refused and all(hits), 'RIG',
         'Set TR Dequeue refusal trace and set-deq-failed counter do not agree')
    targets = {m.groups()[:3] for m in hits}
    need(len(targets) == 1, 'RIG', 'Set TR Dequeue refusal budget was spent on multiple targets')
    slot, ep, stream = next(iter(targets))
    need(int(stream) != 0 and all(m[4] == '1' for m in hits), 'RIG',
         'the refusal did not restart a stream endpoint')
    need([int(m[5]) for m in hits] == [2, 1, 0], 'FAIL',
         '%d refusals of slot %s ep %s stream %s did not exhaust the three-refusal budget in order'
         % (refused, slot, ep, stream))
    cycles = lines_after(ctx, 'deq_cycle', t_arm)
    need(cycles == 1 and lines_after(ctx, 'cycled', t_arm) <= 1 and
         lines_after(ctx, 'cycling', t_arm) <= 1, 'FAIL', 'expected exactly one dequeue cycle')
    _no_reset(ctx, t_arm)
    notes.append('three refusals of slot %s ep %s stream %s, one device cycle, no controller reset'
                 % (slot, ep, stream))
    if report_state(ctx.get('report')) == 'ok':
        notes.append('ring cfg.deq.refused %s' % ('seen' if ring(ctx['report'], 'cfg.deq.refused')
                                                  else 'not seen'))
    _after(ctx, leg)
    return notes


def judge_sibling(ctx, leg):
    """X26.12: after the cancel's own Set TR Dequeue, hcdCfgStreamsPlaced
    reads each sibling (core xhci_cfgctl.c:4948, 3337); one not placed on
    its ring gives the device up with repair on (:4993-5000, cfg.deq.giveup)
    and hcdCfgFault cycles it alone (:292); with repair off it is only noted
    (cfg.deq.verify) and nothing is resent to the sibling. No debugcon line
    names the sibling, so "no sibling rewind" rests on the ring notes and the
    absence of a cycle (repair off) or of a second cycle (repair on)."""
    notes = []
    t_arm = _prelude(ctx, leg)
    need((C.top(ctx['xs'], XL.SJ, 'datahold-held') or 0) >= 1, 'RIG', 'no command was held (no cancel)')
    hits = [SIBLING_MOVE.fullmatch(args) for args in trace_args(ctx, 'usb_xhci_stream_sibling_bad', t_arm)]
    moved = C.top(ctx['xs'], XL.XH, 'stream-sibling-bad')
    need(moved == 1 and len(hits) == 1 and hits[0], 'RIG',
         "the sibling move trace and stream-sibling-bad counter do not show one move")
    hit = hits[0]
    slot, ep, stream = map(int, hit.groups()[:3])
    need(stream and int(hit[4], 16) != int(hit[5], 16), 'RIG', 'the sibling dequeue did not move')
    _ring_needed(ctx, 'cfg.deq.*')
    report = ctx['report']
    # The ring stores only the low four bits of the stream ID.
    endpoint = '%04X%02X' % (slot, ep)
    verify = endpoint + '%X5' % (stream & 15)
    unplaced = ring(report, 'cfg.deq.verify', verify)
    if not unplaced:
        need(not ring(report, 'cfg.deq.verify', r'[0-9A-F]{7}5'), 'RIG',
             'the stopped check found a different unplaced stream')
        move_seen = False
        target = r'slotid %d, epid %d, streamid %d,' % (slot, ep, stream)
        for event, args in arm_trace(ctx, t_arm):
            if event == 'usb_xhci_stream_sibling_bad' and args == hit[0]:
                move_seen = True
            if move_seen and event == 'usb_xhci_ep_set_dequeue' and re.match(target, args):
                raise Verdict('RIG', 'Set TR Dequeue rewrote the injected sibling before it was verified')
        if not trace_args(ctx, 'usb_xhci_ep_set_dequeue', t_arm):
            need(not re.search(r'(?m)^[ \t]*QemuStreamResyncs[ \t]+[1-9]\d*\b',
                               tree_report.xhci_log_text(report)), 'RIG',
                 'legacy trace cannot show the sibling survived post-Stop resync')
        need(not overwritten(report), 'RIG', 'the ring overwrote its oldest notes')
        raise Verdict('FAIL', 'the injected sibling was not noted (cfg.deq.verify code 5)')
    _no_reset(ctx, t_arm)
    cycles = lines_after(ctx, 'deq_cycle', t_arm)
    generic = lines_after(ctx, 'cycled', t_arm)
    cycling = lines_after(ctx, 'cycling', t_arm)
    if leg['sibling']:
        need(cycles == 1 and generic <= 1 and cycling <= 1, 'FAIL',
             'expected one dequeue cycle with no further device cycles')
        gave_up = ring(report, 'cfg.deq.giveup', endpoint + r'[0-9A-F]5')
        need(gave_up or not overwritten(report), 'RIG', 'the ring overwrote its oldest notes')
        need(gave_up, 'FAIL', 'no cfg.deq.giveup note with the unplaced-sibling code 5')
        notes.append('given up and the device alone cycled once')
        _after(ctx, leg)
    else:
        need(cycles == generic == cycling == 0, 'FAIL', 'the device was cycled with repair off')
        need(not ring(ctx['report'], 'cfg.deq.giveup'), 'FAIL', 'given up with repair off')
        need(not overwritten(ctx['report']), 'RIG', 'the ring overwrote its oldest notes')
        notes.append('the unplaced sibling noted, not repaired, no cycle (I/O afterwards not '
                     'required: the sibling is left where the controller put it)')
    return notes


def _uas_report(ctx):
    rep = ctx.get('report') or ''
    if tree_report.CONTROLLERS.search(rep):
        need(tree_report.complete(rep), 'RIG', 'the USB Tree report did not finish')
    need(UAS_FAILURES.search(rep), 'RIG', 'the UAS failure records were not read')
    return rep


def _complete_uas(rep):
    # The UAS failure records have their own retention count, separate from the controller log.
    need(all(not m[1] or m[1] == m[2] for m in UAS_FAILURES.finditer(rep)), 'RIG',
         'the UAS failure records lost their oldest entries')


def abort_task_answered(ctx, t_arm):
    tags = set()
    for name, args in arm_trace(ctx, t_arm):
        if name == 'usb_uas_tmf_abort_task':
            tags.add(args.split(', task-tag ', 1)[0])
        elif name == 'usb_uas_response':
            tag, _, code = args.partition(', code ')
            if tag in tags and code == '0x0':
                return True
    return False


def fast_abort_window(ctx, t_arm, rep):
    # The model logs the response when it queues it. A successful transfer
    # on that status stream is needed to establish delivery to the guest.
    timeouts = [(int(t), int(tag)) for t, tag in re.findall(
        r'(?m)^ {6}at (\d+) s: timed out, [^,\r\n]+, tag (\d+), CDB ', rep)]
    if len(timeouts) != 2:
        return False
    (first_time, first), (second_time, second) = timeouts
    if first == second or not 0 <= second_time - first_time < 120:
        return False

    xfers = {}
    abort = response = delivered = started = False
    for name, args in arm_trace(ctx, t_arm):
        if name == 'usb_xhci_xfer_start':
            m = re.fullmatch(r'(\w+): slotid (\d+), epid (\d+), streamid (\d+)', args)
            if m:
                xfers[m[1]] = tuple(int(v) for v in m.groups()[1:])
        elif name == 'usb_uas_tmf_abort_task':
            m = re.fullmatch(r'dev (\d+), tag (0x[0-9a-f]+), task-tag (0x[0-9a-f]+)', args)
            if m:
                dev, tmf, task = int(m[1]), int(m[2], 16), int(m[3], 16)
                if not abort and task == first:
                    abort = (dev, tmf)
                elif started and dev == abort[0] and task == second:
                    return True
        elif name == 'usb_uas_response' and abort and not response:
            response = args == 'dev %d, tag %#x, code 0x0' % abort
        elif name == 'usb_xhci_xfer_success' and response:
            m = re.fullmatch(r'(\w+): len (\d+)', args)
            transfer = xfers.pop(m[1], None) if m else None
            if transfer is None:
                return False
            slot, dci, stream = transfer
            if slot == abort[0] and dci == 7:
                if delivered or stream != abort[1] or int(m[2]) != 8:
                    return False
                delivered = True
        elif name == 'usb_uas_command' and abort:
            if args.startswith('dev %d, tag %#x,' % (abort[0], second)):
                if not delivered or started:
                    return False
                started = True
    return False


def check_condition_dci(args, rep):
    """Return the DCI if the held data command had a CHECK CONDITION final IU."""
    hold = re.fullmatch(r'dev \d+, tag (0x[0-9a-f]+), data command \d+ (.*), data-(in|out) held', args)
    if not hold:
        return None
    tag, status, direction = hold.groups()
    check = re.fullmatch(r'(?:answered )?(?:CHECK CONDITION|(?:status )?0x0*2)', status, re.I)
    if status == 'answered GOOD':
        # The legacy trace always printed GOOD. Check the class driver's
        # actual status and the leg's injected sense on that same tag.
        check = re.search(
            r'CHECK CONDITION, [^,\r\n]+, tag %d, CDB [^\r\n]*\r?\n'
            r'(?: {10}[^\r\n]*\r?\n)* {8}SRB status [^\r\n]*SCSI status 02h, sense 0?B/00/00\b'
            % int(tag, 16), rep)
    if check:
        return 3 if direction == 'in' else 4
    return None


def judge_fast(ctx, leg):
    """X26.6 (RdcUsbUasFastReset 1): an answered ABORT TASK and a second
    timeout within 120 s with no progress (rdcuasxp.c:2073-2077, 2096-2112),
    or a CHECK CONDITION final IU's data cancel pending 5 s (:1522-1537),
    resets the device at once: failure record 7 and a port reset
    (:1884-1951)."""
    notes = []
    need(C.io_ok_guest(ctx, leg['name'] + '-before'), 'RIG', 'the UAS drive did not work at first')
    need(exit_of(ctx, leg['name'] + '-set') in ('0', '3', '4'), 'RIG',
         'RdcUsbUasFastReset not set by the Tree (exit %s)' % exit_of(ctx, leg['name'] + '-set'))
    events = ctx['xs'].get('events', [])
    for e in events:
        if e.get('what') in ('unplug', 'replug') and e.get('ok') is False:
            raise Verdict('RIG', 'StoreJet %s failed: %s' % (e['what'], e.get('error') or 'no attachment'))
    prefix = 'E0 RIG %s ' % leg['name']
    for line in ctx['serial']:
        if line.startswith(prefix):
            raise Verdict('RIG', line[len(prefix):])
    t_arm = C.event_time(ctx['xs'], 'arm')
    mid = leg['name'] + '-mid'
    need(C.io_ok_guest(ctx, mid), 'RIG', 'StoreJet did not rebind with working guest I/O')
    need(t_arm is not None, 'RIG', 'the model was never armed')
    arm_index = next(i for i, e in enumerate(events) if e.get('what') == 'arm')
    need(C.storejet_last_action(events[:arm_index]) == 'replug', 'RIG',
         'the drive was not successfully plugged again before the arm')
    need(not any(e.get('what') == 'arm' and e.get('ok') is False for e in events),
         'RIG', 'a model arm switch failed')
    rep = _uas_report(ctx)
    if leg['fast'] == 1:
        need(any(e.get('what') == 'arm' and e.get('prop') == 'inject-delay-at' and e.get('ok') is True
                 for e in events), 'RIG', 'status IU delay was not armed after the probe')
        need(len(TIMEDOUT.findall(rep)) >= 2, 'RIG', 'the delayed status IUs did not time out twice')
        if not (abort_task_answered(ctx, t_arm) and (uas_count(rep, 'aborts') or 0) >= 1):
            _complete_uas(rep)
            raise Verdict('FAIL', 'no answered ABORT TASK was recorded after the delayed IUs')
    else:
        dci = None
        stop_held = False
        for name, args in arm_trace(ctx, t_arm):
            if name == 'usb_uas_storejet_datahold':
                dci = check_condition_dci(args, rep)
            elif dci is not None and name == 'usb_xhci_stop_ep_held' and re.match(r'slot \d+ ep %d trb ' % dci, args):
                stop_held = True
                break
        need((C.top(ctx['xs'], XL.SJ, 'datahold-held') or 0) >= 1 and dci is not None, 'RIG',
             'the held CHECK CONDITION final IU was not recorded')
        need((C.top(ctx['xs'], XL.XH, 'stop-ep-held') or 0) >= 1 and stop_held, 'RIG',
             'the held Stop of the data pipe was not recorded')
    if FAST not in rep:
        _complete_uas(rep)
        if leg['fast'] == 1:
            need(fast_abort_window(ctx, t_arm, rep), 'RIG',
                 'no isolated second timeout after delivery of the first ABORT TASK response')
        else:
            need(lines_after(ctx, 'reset_req', t_arm) == 0, 'RIG',
                 'the core recovered first (a controller reset), FastReset not exercised')
        raise Verdict('FAIL', 'no "%s" record' % FAST)
    resets = uas_count(rep, 'port resets') or 0
    need(resets >= 1, 'FAIL', 'FastReset recorded but no port reset counted')
    notes.append('FastReset record, %d port reset(s)' % resets)
    _after(ctx, leg)
    return notes


def judge_final(ctx, leg):
    """X26.8: a GOOD final IU with data outstanding is not aborted; after the
    timeout and 2 s of grace it resets the device (UasFinalTimeoutDue,
    rdcuasdc.c:331-339; rdcuasxp.c:1540-1557): failure record 8."""
    t_arm = _prelude(ctx, leg)
    need((C.top(ctx['xs'], XL.SJ, 'datahold-held') or 0) >= 1, 'RIG', 'no command was held')
    rep = _uas_report(ctx)
    _complete_uas(rep)
    need(FINAL in rep, 'FAIL', 'no "%s" record' % FINAL)
    need(GIVEUP not in rep, 'FAIL', 'the drive was given up')
    need((uas_count(rep, 'port resets') or 0) >= 1, 'FAIL', 'no port reset counted')
    _no_reset(ctx, t_arm)
    _after(ctx, leg)
    return ['final-IU timeout, then the device reset']


def writes_between_held_reads(trace):
    # This leg's sole xHCI device is the StoreJet. Its UAS data-out
    # endpoint 0x02 is DCI 4; a streamed TD must carry actual OUT bytes.
    held = 0
    out = set()
    writes = 0
    for _, line in trace:
        event = C.TRACE.match(line.strip())
        if not event:
            continue
        name, args = event.groups()
        if name == 'usb_uas_storejet_datahold' and args.endswith('data-in held'):
            held += 1
            if held == 4:
                break
        elif name == 'usb_xhci_xfer_start':
            ptr = args.split(':', 1)[0]
            out.discard(ptr)
            if re.search(r', epid 4, streamid [1-9]\d*$', args):
                out.add(ptr)
        elif name == 'usb_xhci_xfer_success':
            ptr, _, length = args.partition(': len ')
            if held and ptr in out and length.isdecimal() and int(length) > 0:
                writes += 1
            out.discard(ptr)
    return writes


def judge_giveup(ctx, leg):
    """X26.9: reads held after every reset; the final timeout after three
    ineffective resets gives the drive up (UasFinalGiveUpDue,
    rdcuasdc.c:341-344; uasGiveUp rdcuasxp.c:1966-2018): record 10, the drive
    dead. The class driver's short circuit returns NO_DEVICE (:1198-1207);
    the guest copy measures whether a later read fails. Only data in the
    timed-out direction clears the streak (:1418-1422)."""
    notes = []
    xs = ctx['xs']
    _prelude(ctx, leg)
    held = C.top(xs, XL.SJ, 'datahold-held') or 0
    need(held >= 1, 'RIG', 'no read was held')
    if leg.get('writes'):
        writes = writes_between_held_reads(ctx['trace'])
        need(writes > 0, 'RIG', 'no StoreJet WRITE data reached the drive between the held reads')
        notes.append('%d StoreJet data-out transfers completed during the read streak' % writes)
    rep = _uas_report(ctx)
    if GIVEUP not in rep:
        _complete_uas(rep)
        raise Verdict('FAIL', 'no give-up record after %d held reads' % held)
    resets = uas_count(rep, 'port resets')
    need(resets == 3, 'FAIL', '%s port resets before the give-up, not 3' % resets)
    need(held >= 4, 'FAIL', '%d held reads: the give-up came before three resets' % held)
    after = exit_of(ctx, leg['name'] + '-read5')
    need(after in ('0', '1'), 'RIG', 'the read after the give-up has no copy result')
    need(after != '0', 'FAIL', 'a read after the give-up still succeeded')
    notes.append('given up after 3 resets; later reads failed')
    return notes


def judge_ata(ctx, leg):
    """X26.10: a drive's refusal of ATA PASS-THROUGH (05/20/00) is recorded
    per LUN (rdcuasxp.c:1305-1314), and the same opcode is then answered
    here, not sent (uasAtaReplay :3768-3774, 3812-3823; uasSrbNoAta
    :2582-2600): failure record 9. The judge does not say the switch caused
    the refusal: stock scsi-hd answers the same; it reads only the cached
    replay and the drive's count of refusals on the wire."""
    notes = []
    xs = ctx['xs']
    _prelude(ctx, leg)
    t_mark = C.event_time(xs, 'mark')
    need(t_mark is not None, 'RIG', 'the first query did not end')
    vals = C.counter(xs, C.ckey(XL.SJ, 'ata-refused'))
    first_round = [v for t, v in vals if t <= t_mark]
    r1 = max(first_round) if first_round else 0
    r2 = max(v for t, v in vals) if vals else 0
    need(r1 >= 1, 'RIG', 'no ATA PASS-THROUGH reached the drive (Windows sent none)')
    need(r2 == r1, 'FAIL', 'the repeat went on the wire (ata-refused %d -> %d)' % (r1, r2))
    rep = _uas_report(ctx)
    need(REPLAY in rep, 'RIG', 'no repeat reached the class driver (no "%s" record)' % REPLAY)
    rep = re.sub(r'\r?\n {10}(?=\S)', ' ', rep)
    need(re.search(r'%s, [^,\r\n]+, tag \d+, CDB (?:85|A1)h[^\r\n]*\r?\n'
                   r' {8}SRB status [^\r\n]*\bsense 5/20/00\b' % re.escape(REPLAY),
                   rep) is not None, 'FAIL', 'the replay record is not ATA PASS-THROUGH with 05/20/00')
    notes.append('refused once on the wire, the repeat answered here (05/20/00)')
    if re.search(r'ATA PASS-THROUGH[^\n]*refused by the drive', rep):
        notes.append('the per-LUN refusal latch is shown')
    _after(ctx, leg)
    return notes


C.JUDGES.update({'g2drain': judge_drain, 'g2div': judge_divergence, 'g2deq': judge_deq,
                 'g2sib': judge_sibling, 'g2fast': judge_fast, 'g2final': judge_final,
                 'g2giveup': judge_giveup, 'g2ata': judge_ata})
