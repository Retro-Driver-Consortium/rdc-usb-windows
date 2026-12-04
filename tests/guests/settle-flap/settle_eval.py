"""Evaluate an XP or 98 SE first-settle leg from COM1 captures and QMP events."""
import argparse
import json
from pathlib import Path
import re

INSTANCE = r'\\VID_0627&PID_0001[^\\\s]*\\[^\s;\])]+'
ID = r'(?:USB|HID)' + INSTANCE
HID = re.compile(r'HID' + INSTANCE, re.I)
TERMINAL = re.compile(r'\[(settled after|settle unsteady after) (\d+) ms[^\r\n]*\]')
LINE_PREFIX = r'[ \t]*(?:\[\d\d:\d\d:\d\d\.\d{3}\][ \t]*)?'
WRAP = r'[ \t]*\r?\n' + LINE_PREFIX
DEVICE = re.compile(
    r'^' + LINE_PREFIX + r'Last device seen changing or unreadable:(?:'
    r'[^\r\n]*?(?:[ \t]+|' + WRAP + r')\((?P<named>' + ID + r')\)|'
    r'(?:[ \t]+|' + WRAP + r')(?P<bare>' + ID + r'))[ \t]*\r?$', re.I | re.M)
WAITING = re.compile(r'\[settle waiting after \d+ ms: .*' + ID, re.I)
REASON = re.compile(
    r'(?:Locate failed|Status failed|Child failed|Sibling failed|DeviceId failed|'
    r'tree depth bound|tree node bound|appeared|disappeared|status/problem changed) on ' + ID,
    re.I)
REFUSED = 'First settle unsteady: stopped without /allowunsteady.'
OVERRIDE = 'Warning: /allowunsteady continued after the unsteady first settle.'
STALE = re.compile(r'Windows changed the devices while Setup waited, so the plan\s+'
                   r'(?:\[\d\d:\d\d:\d\d\.\d+\] )?shown is out\s+'
                   r'(?:\[\d\d:\d\d:\d\d\.\d+\] )?of date\. Nothing was changed:')
HUB = re.compile(r'^USB\\RDCUXHCI_ROOT_HUB\\[^\s]+$', re.I | re.M)
PENDING_FIRST = re.compile(
    r'Windows is still installing something after a minute, usually a Found New\s+'
    + LINE_PREFIX + r'Hardware window\s+' + LINE_PREFIX + r'waiting for an answer\.')
SUCCESS = (0, 3)
MIN_CYCLES = 12
MIN_CYCLES_GUARD = 10


def pending_first(log):
    return bool(PENDING_FIRST.search(log) and not TERMINAL.search(log))


def evaluate(record, logs):
    leg = record['leg']
    code = record.get('exit')
    log = logs.get('install-log', '')
    console = logs.get('install-screen', '')
    terminal = TERMINAL.search(log)
    evidence = []
    errors = []
    retries = {}
    retry_notes = []
    if 'pending_retry' in record:
        retry = retries['pending_retry'] = record['pending_retry']
        retry_notes.append('retried after pending install (first exit %s in %s/)' %
                           (retry['first_exit'], retry['first_folder']))
    if 'setup_retry' in record:
        retry = retries['setup_retry'] = record['setup_retry']
        retry_notes.append('retried setup after shutdown timeout (%s/ to %s/)' %
                           (retry['first_folder'], retry['retry_folder']))
    if record.get('measured_look_error') and record['measured_look_error'] != record.get('error'):
        evidence.append(record['measured_look_error'])

    def require(ok, description):
        if not ok:
            errors.append(description)

    def keep(label, match):
        if match:
            evidence.append(label + ': ' + match[0])

    def result(verdict):
        outcome = verdict if not errors else 'reading failed'
        return {'guest': record['guest'], 'leg': leg, 'pass': not errors,
                'outcome': ' | '.join([outcome] + retry_notes),
                'evidence': evidence, 'errors': errors, **retries}

    if record.get('setup_completed') is False:
        errors.append(record.get('error') or 'guest set-up did not complete')
        return result('')
    require(record.get('prime_exit') in SUCCESS, 'initial package install did not succeed')
    if record['guest'] == '98se':
        require(record.get('bind_exit') == 0 and HUB.search(logs.get('bind-hub', '')),
                '98 SE xHCI root hub was not enumerated before keyboard warm-up')
    require(record.get('ended'), 'guest did not complete its evidence capture')
    if record.get('error'):
        errors.append(record['error'])
        return result('')
    require(HID.search(logs.get('warm-hid', '')), 'keyboard was not enumerated before the run')
    require(console and log, 'console output or installer log is missing')
    if code == 4 and pending_first(log):
        evidence.append('installer exit: 4')
        keep('pending install', PENDING_FIRST.search(log))
        errors.append('Windows still reported a pending install at first settle')
        return result('')
    require(terminal, 'first settle outcome is missing from the installer log')
    keep('first settle', terminal)
    require(code is not None, 'installer exit is missing')
    evidence.append('installer exit: %s' % code)
    events = record['flaps']
    expected = 'settled' if leg in 'cd' else 'unsteady'
    require(record.get('first') == expected, 'missing or wrong live first-settle marker')
    verdict = 'first settle stopped without consent'
    if leg == 'c':
        require(not events, 'control had QMP flap events')
        require(terminal and terminal[1] == 'settled after', 'first settle did not settle')
        require(REFUSED not in log and OVERRIDE not in log, 'control logged an unsteady decision')
        require(code in SUCCESS, 'control did not finish successfully')
        verdict = 'settled and completed'
    elif leg == 'd':
        # The reconnect loop (about every 0.3 s) runs through the whole first
        # settle: the guard holds the port, so the tree stands still.
        run = record.get('run_at')
        end = record.get('first_at')
        if end is not None:
            events = [event for event in events if event[0] < end]
        if run is None or end is None or len(events) < 2:
            errors.append('no continuous flap evidence around the measured run')
        else:
            gaps = [b[0] - a[0] for a, b in zip(events, events[1:])]
            cycles = sum(t >= run and op == 'del' and next_op == 'add'
                         for (t, op), (_, next_op) in zip(events, events[1:]))
            require(cycles >= MIN_CYCLES_GUARD,
                    'fewer than %d completed flap cycles during the measured run' % MIN_CYCLES_GUARD)
            require(max(gaps) <= 1.0, 'QMP cadence of the fast loop had a gap over one second')
            require(events[0][0] < run + 3.0 and 0 <= end - events[-1][0] < 3.0,
                    'the loop did not span the run through the first-settle marker')
            evidence.append('QMP: %d cycles, longest gap %.2f s, %d failed attempts' %
                            (cycles, max(gaps), record.get('flap_failures', 0)))
        require(terminal and terminal[1] == 'settled after', 'first settle did not settle under the loop')
        require(REFUSED not in log and OVERRIDE not in log, 'the loop run logged an unsteady decision')
        require(code in SUCCESS, 'the loop run did not finish successfully')
        verdict = 'settled under a 0.3 s reconnect loop and completed'
    else:
        run = record.get('run_at')
        end = record.get('first_at')
        # A command already in flight can complete while the host reads COM1.
        if end is not None:
            events = [event for event in events if event[0] < end]
        if run is None or end is None or len(events) < 2:
            errors.append('missing continuous flap evidence around the measured run')
        else:
            gaps = [b[0] - a[0] for a, b in zip(events, events[1:])]
            require(all(op == ('del' if i % 2 == 0 else 'add')
                        for i, (_, op) in enumerate(events)),
                    'QMP transitions did not alternate delete/add')
            cycles = sum(t >= run and op == 'del' and next_op == 'add'
                         for (t, op), (_, next_op) in zip(events, events[1:]))
            require(cycles >= MIN_CYCLES,
                    'fewer than %d completed flap cycles during the measured run' % MIN_CYCLES)
            first_del = events[0][0]
            starts_on_time = (0 <= first_del - run < 3.0 if record['guest'] == '98se'
                              else first_del < run)
            require(starts_on_time and run < end and max(gaps) <= 5.0 and
                    0 <= end - events[-1][0] < 3.0,
                    'QMP cadence did not span the run through the first-settle marker')
            if terminal:
                require(end - run >= int(terminal[2]) / 1000 - 2,
                        'QMP time did not cover the guest settle duration')
            evidence.append('QMP: %d measured cycles, longest gap %.2f s, %d failed attempts' %
                            (cycles, max(gaps), record.get('flap_failures', 0)))
        require(terminal and terminal[1] == 'settle unsteady after', 'first settle was not unsteady')
        waiting = WAITING.search(log, 0, terminal.start() if terminal else 0)
        keep('waiting', waiting)
        require(waiting and REASON.search(waiting[0]), 'no earlier reason identifies the keyboard')
        require(terminal and REASON.search(terminal[0]), 'final reason does not identify the keyboard')
        after = log[terminal.end():] if terminal else ''
        logged = DEVICE.search(after)
        shown = DEVICE.search(console)
        keep('log device', logged)
        keep('console device', shown)
        require(logged and shown and
                (logged['named'] or logged['bare']).lower() ==
                (shown['named'] or shown['bare']).lower(),
                'console and log do not name the same keyboard instance')
        if leg == 'a':
            require(code == 4 and REFUSED in after and OVERRIDE not in log,
                    'expected exit 4 and refusal without the override')
            if REFUSED in after:
                evidence.append(REFUSED)
        else:
            require(OVERRIDE in after and REFUSED not in log, 'override was not logged after first settle')
            if OVERRIDE in after:
                evidence.append(OVERRIDE)
            stale = STALE.search(after.partition(OVERRIDE)[2])
            if stale:
                require(code == 4, 'plan-out-of-date stop did not return exit 4')
                keep('plan check', stale)
                verdict = 'continued past first settle and stopped at the plan check'
            else:
                require(code in SUCCESS, 'override run did not finish successfully')
                verdict = 'continued past first settle and completed'
    return result(verdict)


def check(folder):
    record = json.loads((folder / 'result.json').read_text(encoding='ascii'))
    logs = {p.stem: p.read_text(encoding='latin-1') for p in (folder / 'logs').glob('*.txt')}
    result = evaluate(record, logs)
    (folder / 'check.json').write_text(json.dumps(result, indent=2) + '\n', encoding='ascii')
    print('%s %s-%s: %s' % ('PASS' if result['pass'] else 'FAIL',
                            result['guest'], result['leg'], result['outcome']))
    for line in result['evidence'] + result['errors']:
        print('  ' + line)
    return 0 if result['pass'] else 1


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path)
    raise SystemExit(check(parser.parse_args().folder))
