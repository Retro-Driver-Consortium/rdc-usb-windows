"""Read saved steps or print a reference log's request sequence; no guest access."""
import argparse
import json
from pathlib import Path
import re

REFERENCE_START = ['DriverEntry', 'AddDevice', 'FILTER_RESOURCE_REQUIREMENTS',
                   'START_DEVICE', 'QUERY_CAPABILITIES', 'QUERY_PNP_DEVICE_STATE',
                   'QUERY_DEVICE_RELATIONS']


def sequence(text):
    out = []
    for line in text.splitlines():
        m = re.search(r'WT \d+ (.*)', line)
        if not m:
            continue
        s = m[1]
        if s.startswith(('DriverEntry', 'AddDevice', 'Unload')):
            out.append(s.split()[0])
        elif s.startswith('PNP '):
            out.append(s.split()[1])
        elif s.startswith('POWER '):
            out.append(s)
    return out


def ordered(text, *words):
    pos = 0
    for word in words:
        pos = text.find(word, pos)
        if pos < 0:
            return False
        pos += len(word)
    return True


def gateway_reply(out, code):
    # GATETEST returns zero even for a failed control; require the actual
    # bound handle and exact byte count, retaining the raw reply in steps.
    if 'error' in out.lower() or not re.search(r'open RdcuWtst0: bound \(handle [0-9a-fA-F]+\)', out):
        return None
    m = re.search(r'^control ' + code + r': (\d+) bytes: ([0-9a-fA-F]*)\s*$', out, re.M)
    if not m or len(m[2]) != int(m[1]) * 2:
        return None
    return bytes.fromhex(m[2])


def check(step):
    t, out = step.get('debug', ''), step.get('output', '')
    k = step['kind']
    if not step.get('completed'):
        return False, 'step did not finish'
    if k == 'unsupported':
        return True, 'NOT READ: ' + step['reason']
    if k == 'harness':
        return False, 'harness failure: ' + out
    if k == 'debuglog':
        return bool(re.search(r'WT \d+ ', t)), 'driver log through debugcon only'
    if k == 'control':
        if step.get('transport') == 'gateway':
            return gateway_reply(out, '00222404') == b'', 'gateway refusal-setting control'
        return step.get('command_exit') == 0, 'refusal-setting command exit'
    if k == 'install':
        return step.get('command_exit') == 0, 'installation command exit'
    if k == 'start':
        return ordered(t, 'DriverEntry', 'AddDevice', 'PNP START_DEVICE',
                       'PNP-done START_DEVICE st 00000000'), 'entry, add, successful start'
    if k == 'readd':
        return ordered(t, 'AddDevice', 'PNP START_DEVICE',
                       'PNP-done START_DEVICE st 00000000'), 'add and successful start'
    if k == 'log':
        if step.get('transport') == 'gateway':
            data = gateway_reply(out, '00222400')
            return data is not None and bool(re.search(rb'WT \d+ ', data)), 'user-mode log through gateway'
        return bool(re.search(r'WT \d+ ', out)) and 'WCTL log err' not in out, 'user-mode log read'
    if step.get('transport') == 'gateway' and k in ('orderly', 'refused'):
        reply = (bool(re.search(r'^remove: done, CONFIGRET 0\s*$', out, re.M))
                 if k == 'orderly' else
                 bool(re.search(r'^remove: error 5, CONFIGRET [0-9a-fA-F]+\s*$', out, re.M)))
        if not reply:
            return False, 'gateway removal reply missing or unexpected'
    if k == 'refused':
        return (ordered(t, 'PNP QUERY_REMOVE_DEVICE', 'query-remove refused',
                        'PNP CANCEL_REMOVE_DEVICE') and 'PNP REMOVE_DEVICE' not in t), 'query refused, cancelled, device kept'
    if k == 'orderly':
        return ordered(t, 'PNP QUERY_REMOVE_DEVICE', 'PNP REMOVE_DEVICE'), 'query then remove'
    if k == 'noquery':
        return 'PNP REMOVE_DEVICE' in t and 'PNP QUERY_REMOVE_DEVICE' not in t, 'remove without query'
    if k == 'unload':
        return 'Unload' in t, 'last device unloaded'
    if k in ('shutdown', 'restart'):
        ok = bool(re.search(r'POWER .*system S5', t))
        if k == 'restart':
            ok = ok and step.get('guest_shutdown', False)
        return ok, 'S5 power request' + (' and reboot exit' if k == 'restart' else '')
    raise ValueError('unknown step kind ' + k)


def evaluate(folder):
    steps = json.loads((Path(folder) / 'steps.json').read_text())
    failed = False
    names = {s['name'] for s in steps}
    required = ['install', 'orderly-removal', 'last-device-unload', 'refused-removal',
                'b1-shutdown', 'b2-shutdown', 'b3-restart', 'b4-shutdown']
    required += ['b%d-log' % n for n in range(1, 5)]
    required += ['b%d-system-start' % n for n in range(2, 5)]
    if not names.intersection(('first-start', 'b1-system-start')):
        required.append('first-start')
    if not names.intersection(('after-refusal', 'no-query-removal')):
        required.append('no-query-removal')
    for name in required:
        if name not in names:
            print('FAIL %s: step missing' % name)
            failed = True
    for s in steps:
        ok, why = check(s)
        failed |= not ok
        print('%s %s: %s' % ('PASS' if ok else 'FAIL', s['name'], why))
        print('SEQUENCE %s: %s' % (s['name'], ' -> '.join(sequence(s.get('debug', ''))) or '(none)'))
        if s['kind'] == 'start':
            actual = [x for x in sequence(s.get('debug', '')) if not x.startswith('POWER ')]
            print('REFERENCE SE/FE start: ' + ' -> '.join(REFERENCE_START))
            print('COMPARE %s: %s' % (s['name'], 'same request order' if actual == REFERENCE_START
                                     else 'different request order; retain both sequences'))
    return int(failed or not steps)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('path', type=Path)
    p.add_argument('--reference', action='store_true')
    a = p.parse_args()
    if a.reference:
        text = a.path.read_bytes().decode('ascii', 'replace')
        print('SEQUENCE reference: ' + ' -> '.join(sequence(text)))
        return 0 if sequence(text) else 1
    return evaluate(a.path)


if __name__ == '__main__':
    raise SystemExit(main())
