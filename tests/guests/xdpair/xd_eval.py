"""Offline X28 verdicts from phase-scoped debugcon, QEMU and Alpine evidence."""
import argparse
from collections import defaultdict
from decimal import Decimal
import json
from pathlib import Path
import re
import uuid

CASES = ('rediscover-v1', 'rediscover-v2', 'uuid-cached', 'uuid-cold',
         'teardown', 'drops', 'login-id')
PASS, FAIL, RIG = 'PASS', 'FAIL', 'NOT READ (RIG)'
NOT_READ = 'NOT READ'
BASELINE_NOT_READ = 'NOT READ (baseline)'
EXIT_STATUS = {PASS: 0, FAIL: 2, RIG: 3, BASELINE_NOT_READ: 3}
NEAR_UUID = '11223344-5566-7788-99aa-bbccddeeff00'
FIRE = re.compile(r'reply fault rule (\d+) fired: pdf (\d+) len \d+ acts=(\S+) vm_ns=\d+')
LOGIN_ID_POKE = re.compile(r'poke=16:0x([0-9a-f]{1,8})', re.I)
NET_REQUEST = re.compile(
    r'usb4_ctl_tx CM->fabric xdomain-req pdf 6 route 0x0000000000000001 len \d+: '
    r'(?:[0-9a-f]{8} ){3}9e588f79 478a1636 6456c697 ddc820a9 '
    r'(?:[0-9a-f]{8} ){8}(00000000|00000002) ([0-9a-f]{8})\b', re.I)
PROPERTY_REPLY = re.compile(
    r'^usb4_ctl_tx CM->fabric xdomain-resp pdf 7 route 0x[0-9a-f]+ len \d+: '
    r'(?:[0-9a-f]{8} ){3}0ed738b6 bb40ff42 e290c297 07ffb2c0 00000004 '
    r'(?:[0-9a-f]{8} ){4}((?:[0-9a-f]{8} ){4})[0-9a-f]{8} (5a5a[0-9a-f]{4})\b',
    re.I | re.M)
CONNECTED = 'ICM port 1: XDomain connected sent'
DISCONNECTED = 'ICM port 1: XDomain disconnected sent'
GUEST_DISCONNECTED = 'cm.xdp.disconnected'
APPROVE = re.compile(r'ICM command 0x10 flags|XDomain approve:')
UUID = re.compile(r'remote UUID\b[^\n]*?\b([0-9a-f]{8}(?:-[0-9a-f]{4}){3}-[0-9a-f]{12})\b', re.I)
MAILBOX = re.compile(r'ICM mailbox command (0x1[01]) data 0x0000000([12]) ok 1\b')
RECORD = re.compile(r'^(cm\.[\w.-]+|flush\.[\w.-]+)=([0-9a-f]{8})$', re.I)
STAMPED_LINE = re.compile(r'^\[(\d+(?:\.\d+)?)\]\s*(.*)$')
NOPEER = 'cm.icm.xd.nopeer.'
UNANNOUNCED = ('cm.icm.xd.unannounced', 'cm.net.unannounced')
COUNTER_MASK = 0xffffff


def records(debug):
    for stamp, line in debug:
        match = RECORD.fullmatch(line.strip())
        if match:
            yield stamp, match[1].lower(), int(match[2], 16)


def values(debug, name):
    return [value for _, label, value in records(debug) if label == name]


def fires(trace):
    return [(int(m[1]), int(m[2]), m[3]) for m in FIRE.finditer(trace)]


def baseline_markers(debug, trace):
    starts = [stamp for stamp, label, _ in records(debug) if label == 'cm.start']
    generations = []
    # Property replies carry the destination UUID at DW 12-15 and the
    # generation at DW 17. The trace prints each UUID dword little-endian.
    for words, generation in PROPERTY_REPLY.findall(trace):
        remote = uuid.UUID(bytes=b''.join(bytes.fromhex(word)[::-1] for word in words.split()))
        generations.append({'remote_uuid': str(remote), 'generation': int(generation, 16)})
    return {'driver_starts': len(starts), 'driver_start_ms': starts,
            'near_generations': generations}


def backward_generation(baseline):
    previous = {}
    for entry in baseline.get('near_generations', ()):
        remote, current = entry['remote_uuid'], entry['generation']
        earlier = previous.get(remote)
        if earlier is not None and current < earlier:
            return earlier, current
        previous[remote] = current
    return None


def baseline_detail(baseline):
    starts = ', '.join('?' if ms is None else str(ms) for ms in baseline['driver_start_ms'])
    generations = ', '.join(f"{entry['generation']:#010x}@{entry['remote_uuid']}"
                            for entry in baseline['near_generations'])
    return (f"driver starts {baseline['driver_starts']}, guest ms [{starts}], "
            f"near generations [{generations}]")


def no_loss(debug):
    for name in ('flush.dropped', 'flush.truncated'):
        counts = values(debug, name)
        if not counts or any(counts):
            return False
    return True


def discover_requests(debug):
    # xHCI98 src/cm/tbt_icm.c:3922-3931; tbt_xdp.h:90,97,130.
    return [v for v in values(debug, 'cm.icm.xd.nopeer.type') if v >> 8 in (0x201, 0x20c)]


def evaluate_logs(case, debug_text, trace_text, *, traffic=None, window_complete=False):
    """Judge rediscover-v1 or rediscover-v2 from one phase's captures.

    Start the phase before the port 1 disconnect and end it before cleanup.
    The trace must cover announcements and approvals with only the plan's
    code 6 drop rule armed. Start scoring at the guest's decoded disconnect.
    Debug records are name=8 hex digits, optionally prefixed with
    [elapsed seconds] from a reliable common clock.

    The caller can supply the v1 bidirectional ping result as traffic.
    For v2, window_complete confirms observation through the planned wait.
    """
    debug = []
    for line in debug_text.splitlines():
        timestamped = STAMPED_LINE.fullmatch(line.strip())
        if timestamped:
            debug.append((Decimal(timestamped[1]), timestamped[2]))
        else:
            debug.append((None, line))
    return _judge_rediscovery(case, debug, trace_text, traffic, window_complete)


def _judge_rediscovery(case, debug, trace, traffic, window_complete, *,
                       end_debug=(), receipt_times=False):
    if case not in ('rediscover-v1', 'rediscover-v2'):
        raise ValueError('unknown rediscovery case ' + case)
    if trace.count(DISCONNECTED) != 1:
        return NOT_READ, 'expected one port 1 disconnect in the phase trace'
    replug_trace = trace.split(DISCONNECTED, 1)[1]
    expected_fire = (0, 10, 'drop')  # ICM event PDF 10, rule matching event code 6.
    if any(fire != expected_fire for fire in fires(trace)):
        return NOT_READ, 'unexpected fault fired in rediscovery phase'
    drops = fires(replug_trace).count(expected_fire)
    announcements = replug_trace.count(CONNECTED)
    if not drops or announcements < drops:
        return NOT_READ, 'missing trace evidence that the replug announcement was dropped'
    if case == 'rediscover-v1' and drops != 1:
        return NOT_READ, 'expected one dropped announcement for v1'
    if case == 'rediscover-v2' and announcements != drops:
        return NOT_READ, 'the v2 trace contains an announcement without a matching drop'

    all_records = list(records(debug))
    disconnects = [i for i, (_, name, _) in enumerate(all_records)
                   if name == GUEST_DISCONNECTED]
    if len(disconnects) != 1:
        return NOT_READ, 'expected one decoded guest disconnect in rediscovery debug'
    phase_records = all_records[disconnects[0] + 1:]
    labels = [name for _, name, _ in phase_records]
    if case == 'rediscover-v2' and ('cm.net.up' in labels or APPROVE.search(replug_trace)):
        return FAIL, 'network up or approval observed without an announcement'

    routes = defaultdict(list)
    for stamp, label, value in phase_records:
        if label == NOPEER + 'ask':
            routes[value].append(stamp)
    timing_missing = False
    for route, times in routes.items():
        if len(times) > 6:
            return FAIL, 'route %08x requested rediscovery %d times (limit 6)' % (route, len(times))
        for earlier, later in zip(times, times[1:]):
            if earlier is None or later is None or later < earlier:
                timing_missing = True
                continue
            gap = later - earlier
            # Receipt timestamps can be shared by a flush batch. Within
            # 250 ms of the threshold, receipt timing cannot decide the
            # boundary; use cm.ms to judge the exact 10-second minimum.
            if receipt_times and (gap == 0 or 9.75 <= gap < 10.25):
                timing_missing = True
            elif gap < 10:
                return FAIL, 'route %08x requested rediscovery %.3f seconds apart (minimum 10)' % (route, gap)

    if any(value for _, name, value in list(records(end_debug)) + all_records
           if name in ('flush.dropped', 'flush.truncated')):
        return NOT_READ, 'debug console reported dropped or truncated records'

    if case == 'rediscover-v1':
        if traffic is False:
            return FAIL, 'bidirectional ping failed after replug'
        order = iter(labels)
        required = (NOPEER + 'route', NOPEER + 'type', NOPEER + 'ask', 'cm.xdp.connected')
        if not all(label in order for label in required):
            verdict = FAIL if window_complete or traffic is True else NOT_READ
            return verdict, 'missing ordered no-peer route, type, ask and connection records'
        if traffic is not True:
            return NOT_READ, 'bidirectional ping result missing'
        return PASS, 'one dropped announcement followed by ordered rediscovery, connection and both pings'

    if not window_complete or not routes:
        return NOT_READ, 'complete observation window and at least one rediscovery ask required'
    if timing_missing:
        return NOT_READ, 'ask timestamps do not establish the per-route 10-second spacing'
    end_labels = {name for _, name, _ in records(end_debug)}
    missing = []
    if 'cm.xdp.adopt' not in labels:
        missing.append('cm.xdp.adopt')
    if not any(name in labels or name in end_labels for name in UNANNOUNCED):
        missing.append('an unannounced diagnostic')
    if missing:
        return FAIL, 'missing ' + ' and '.join(missing)
    return PASS, 'bounded per-route asks and remembered-peer adoption without approval or network up'


def mailbox_order(replug_trace):
    """Find successful stages 1 and 2 for the same command before reannouncement."""
    before, connected, _ = replug_trace.partition(CONNECTED)
    if not connected:
        return False
    # xHCI98 src/cm/tbt_icm.c:2886-2905; usb4-emu docs/XDOMAIN.md:312-314.
    stage1 = set()
    for command, stage in MAILBOX.findall(before):
        if stage == '1':
            stage1.add(command)
        elif command in stage1:
            return True
    return False


def evaluate(case, evidence):
    """Judge a phase-scoped capture, with cleanup counters in end_debug.

    debug and end_debug contain (timestamp, line) pairs. trace and dmesg
    cover the scored phase. prepared verifies the Windows package. armed
    verifies the case's QEMU options and rule readback. traffic is the
    result of both directional pings, when measured. For reconnect cases,
    baseline describes the initial clean connection and replug confirms
    the cable readback. Teardown takes two ctl-out samples and a control-
    transmit observation while unplugged.
    """
    if case not in CASES:
        raise ValueError('unknown case ' + case)
    baseline = evidence.get('baseline', {})
    if step := backward_generation(baseline):
        earlier, current = step
        return (BASELINE_NOT_READ, f"backward generation {earlier:#010x}->{current:#010x}, "
                + baseline_detail(baseline))
    verdict, reason = _evaluate_phase(case, evidence, baseline)
    if 'driver_starts' in baseline:
        reason += '; baseline ' + baseline_detail(baseline)
    return verdict, reason


def _evaluate_phase(case, evidence, baseline):
    if 'error' in evidence:
        return RIG, str(evidence['error'] or 'capture failed')
    if evidence.get('prepared') is not True or evidence.get('armed') is not True:
        return RIG, 'Windows package or QMP arm/readback unverified'
    debug, end, trace = (evidence.get(key) for key in ('debug', 'end_debug', 'trace'))
    if not isinstance(debug, list) or not isinstance(end, list) or not isinstance(trace, str):
        return RIG, 'missing debug, cleanup or trace capture'
    replug_trace = trace
    if case in ('rediscover-v1', 'rediscover-v2', 'uuid-cached', 'teardown'):
        if not (baseline.get('traffic') is True and baseline.get('connected') is True
                and baseline.get('fires') in ([], ())):
            return RIG, 'missing clean baseline login and bidirectional traffic'
        if trace.count(DISCONNECTED) != 1 or not evidence.get('replug'):
            return RIG, 'expected one firmware disconnect and physical replug readback'
        replug_trace = trace.split(DISCONNECTED, 1)[1]
    if not no_loss(debug + end):
        return RIG, 'debugcon flush loss or incomplete flush evidence'

    # xHCI98 src/cm/tbt_icm.c:3843-3895,3919-3959; tbt_icm.h:513-514.
    # INFERRED: the observed QEMU fault models the missing announcement in bench issue 28:100-139.
    if case.startswith('rediscover-'):
        guest_clock = evidence.get('debug_clock') == 'guest-ms'
        if guest_clock:
            debug = [(None if ms is None else Decimal(ms) / 1000, line) for ms, line in debug]
        verdict, reason = _judge_rediscovery(
            case, debug, trace, evidence.get('traffic'), evidence.get('window_complete', False),
            end_debug=end, receipt_times=not guest_clock)
        return (RIG if verdict == NOT_READ else verdict), reason

    if case.startswith('uuid-'):
        return _judge_uuid(case, debug, end, replug_trace, evidence.get('dmesg'), evidence.get('window_complete', False))
    if case == 'teardown':
        return _judge_teardown(debug, replug_trace, evidence)
    if case == 'drops':
        return _judge_drops(debug, end, fires(trace))
    return _judge_login_id(debug, end, trace, evidence.get('traffic'))


def _judge_uuid(case, debug, end, trace, dmesg, window_complete=False):
    # G4-PLAN section 2, X28.4. x-xd-fw-link=off lets the guest answer.
    # xHCI98 src/cm/tbt_icm.c:3964-3986; usb4-emu docs/XDOMAIN.md:209-214,235-244.
    # The firmware option is a model choice for exposing the guest's cache.
    announcements = trace.count(CONNECTED)
    if not announcements or fires(trace).count((0, 10, 'drop')) != announcements:
        return RIG, 'expected every connection announcement in the UUID phase to be dropped'
    replies = values(debug, NOPEER + 'uuid')
    if dmesg is None:
        return RIG, 'missing Linux UUID capture'
    remote = {uuid.lower() for uuid in UUID.findall(dmesg)}
    if case == 'uuid-cold':
        if replies:
            return FAIL, 'guest UUID reply with no cached domain'
        if remote:
            return FAIL, 'Linux reported a remote UUID with no cached domain'
    if not discover_requests(debug):
        return RIG, 'no decoded UUID Request reached the client without a peer'
    if case == 'uuid-cold':
        counts = values(end, NOPEER + 'uuids')
        if not counts:
            # The ICM counters are dumped only beside a record's end (tbt_icm.c tbtIcmXdLogCounters), and a cold
            # peer has no record. The first guest reply logs cm.icm.xd.nopeer.uuid (tbt_icm.c, NoPeerUuid++ == 0),
            # absent above, so with a complete debug console that is zero replies.
            if not no_loss(end):
                return RIG, 'cm.icm.xd.nopeer.uuids was not harvested and the debug console loss is unknown'
            if values(end, NOPEER + 'uuid'):
                return FAIL, 'guest UUID reply with no cached domain (logged during cleanup)'
            if not window_complete:
                return RIG, 'cm.icm.xd.nopeer.uuids was not harvested and the observation window is incomplete'
            return PASS, 'uncached request and no UUID reply logged (the counter is dumped only with a record)'
        if any(counts):
            return FAIL, 'cm.icm.xd.nopeer.uuids is nonzero for the cold control'
        return PASS, 'uncached request and zero UUID replies'
    if replies and remote == {NEAR_UUID}:
        return PASS, 'cm.icm.xd.nopeer.uuid and matching Linux remote UUID'
    return FAIL, 'cached UUID reply or matching Linux remote UUID missing'


def _judge_teardown(debug, trace, evidence):
    # G4-PLAN section 2, X28.6; mbc-report.txt M-C, x-xd-fw-hold=on.
    # xHCI98 src/cm/tbt_icm.c:2940-2968 and
    # docs/issues/28-tbnet-windows11-login-and-replug.md:141-154.
    # The model's retained paths are inferred from the bench behaviour.
    down = evidence.get('down_ctl', [])
    if (not isinstance(down, (list, tuple)) or len(down) != 2
            or any(type(n) is not int for n in down)):
        return RIG, 'missing ctl-out counter during the unplugged interval'
    observed_tx = evidence.get('down_control_tx')
    if down[0] != down[1] or observed_tx is True:
        return FAIL, 'control transmitted while physically unplugged'
    if observed_tx is not False:
        return RIG, 'missing unplugged control trace observation'
    labels = [name for _, name, _ in records(debug)]
    if 'cm.net.teardown.gone' not in labels:
        return FAIL, 'cm.net.teardown.gone missing after disconnect'
    if not mailbox_order(trace):
        return FAIL, 'successful mailbox data 1 then 2 missing before reannouncement'
    after_gone = labels[labels.index('cm.net.teardown.gone') + 1:]
    if 'cm.net.up' not in after_gone or evidence.get('traffic') is False:
        return FAIL, 'new login or bidirectional ping failed after replug'
    if evidence.get('traffic') is not True:
        return RIG, 'bidirectional ping result missing'
    return PASS, 'gone teardown, ordered mailbox before reannouncement, new login and both pings'


def _judge_drops(debug, end, observed):
    # G4-PLAN section 2, X28.1; mbc-report.txt M-B, x-reply-faults.
    # xHCI98 src/cm/tbt_xdp.c:1482-1524 and bench a168a650.
    truncations = observed.count((2, 7, 'trunc=16'))
    if (observed.count((0, 7, 'poke=1:0x2')) != 1 or
            observed.count((1, 7, 'poke=3:0x0')) != 1 or truncations < 20):
        return RIG, 'route/UUID pokes and at least twenty aligned truncations required'
    capture = debug + end
    # ICM dispatches by route before the peer decoder. The unknown protocol
    # UUID on the unmodified route is ignored before peer drop accounting.
    if 0x07000002 not in values(capture, NOPEER + 'route'):
        return FAIL, 'missing ICM no-peer diagnostic for the poked response route'
    drops = values(capture, 'cm.xdp.drop')
    if not drops:
        return FAIL, 'silent drop: cm.xdp.drop missing'
    if len(drops) > 16:
        return FAIL, 'cm.xdp.drop exceeded the 16-line cap'
    malformed = values(end, 'cm.xdp.n.malformed')
    if len(malformed) != 1:
        return RIG, 'missing or ambiguous cm.xdp.n.malformed counter'
    if (malformed[0] & COUNTER_MASK) < truncations:
        return FAIL, 'malformed counter did not account for all truncations'
    return PASS, 'poked route diagnosed, cm.xdp.drop capped and truncations counted'


def _judge_login_id(debug, end, trace, traffic):
    # G4-PLAN section 2, X28.2; mbc-report.txt M-B, x-reply-faults.
    # xHCI98 src/cm/tbt_xdp.c:1953-1977 and
    # docs/issues/28-tbnet-windows11-login-and-replug.md:76-95 (bench 27b06dbd).
    observed = list(FIRE.finditer(trace))
    if len(observed) != 1 or observed[0].group(1, 2) != ('0', '7'):
        return RIG, 'one Login Response ID poke was not served'
    fire = observed[0]
    operand = LOGIN_ID_POKE.fullmatch(fire[3])
    if not operand:
        return RIG, 'one Login Response ID poke was not served'
    poked = int(operand[1], 16)

    # M-B reports the poke at ingress. The near TX dump supplies the
    # USB4NET UUID at DW 3-6, command at DW 15 and ID at DW 16.
    # Use the current port 1 sequence up to ingress, as tbtIdUsed does.
    login_ids = []
    for line in trace[:fire.start()].splitlines():
        if CONNECTED in line or DISCONNECTED in line:
            login_ids.clear()
        elif request := NET_REQUEST.match(line):
            if request[1] == '00000002':  # Logout ends the Login sequence.
                login_ids.clear()
            else:
                login_ids.append(int(request[2], 16))
    if not login_ids:
        return RIG, 'near trace has no Login Request IDs for the poked response'
    first, last = login_ids[0], login_ids[-1]
    if (poked - first) % (1 << 32) <= (last - first) % (1 << 32):
        return RIG, f'poked ID {poked:#x} is within near Login retry range {first:#x}..{last:#x}'
    counters = values(end, 'cm.net.n.loginid')
    if values(debug, 'cm.net.login.none'):
        return FAIL, 'login exhausted its retry window'
    labels = [(name, value & COUNTER_MASK) for _, name, value in records(debug)]
    injected_id = ('cm.net.login.id', poked & COUNTER_MASK)
    if injected_id not in labels:
        return FAIL, 'cm.net.login.id missing the injected ID'
    after_id = labels[labels.index(injected_id) + 1:]
    if not any(name == 'cm.net.up' for name, _ in after_id) or traffic is False:
        return FAIL, 'foreign Login Response ID did not complete a usable login'
    if len(counters) != 1:
        return RIG, 'missing or ambiguous cm.net.n.loginid counter'
    if not counters[0] & COUNTER_MASK:
        return FAIL, 'cm.net.n.loginid did not count the foreign ID'
    if traffic is not True:
        return RIG, 'bidirectional ping result missing'
    return PASS, 'foreign Login Response ID accepted, counted and followed by both pings'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('result', type=Path)
    args = parser.parse_args()
    result = json.loads(args.result.read_text(encoding='ascii'))
    verdict, reason = evaluate(result['case'], result['evidence'])
    print(verdict + ' - ' + reason)
    return EXIT_STATUS[verdict]


if __name__ == '__main__':
    raise SystemExit(main())
