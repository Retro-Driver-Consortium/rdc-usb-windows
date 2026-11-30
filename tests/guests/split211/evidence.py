"""Evidence shared by the hosted and native guest regressions."""

import json
import re
import sys
from pathlib import Path

GUESTS = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(GUESTS / 'matrix'), str(GUESTS)]

import legs

FAULT = legs.inj_value(1, *legs.LEGS['inj05']['fault'])
FAULT_REG = legs.fire_reg('inj05').encode('ascii')
FAULT_OFF = FAULT_REG.replace(b'dword:%08x' % FAULT, b'-')
FIRE = re.compile(r'qemu inject: fired\s*[:=]\s*(?:0x)?([0-9a-f]{8})\b', re.I)
SELF_TEST = re.compile(
    r'no op self-test completion matched trb=[0-9a-f]+[ \t]*\r?\n'
    r'(?:rdcuxhci: )?no op self-test completion code=0*1[ \t]*(?=\r?$)', re.I | re.M)
INVALIDATION = 'hcd: slots invalidated, dropping every device'


def tail(path, offset=0):
    with Path(path).open('rb') as f:
        f.seek(offset)
        return f.read().decode('latin-1')


def ordered(lines, *markers):
    remaining = iter(lines)
    return all(any(line == marker for line in remaining) for marker in markers)


def fault_checks(trace, before_compare):
    fired = list(FIRE.finditer(trace))
    once = len(fired) == 1 and int(fired[0][1], 16) == FAULT

    def recovered(prefix):
        after_fire = prefix[fired[0].end():] if once else ''
        return bool(SELF_TEST.search(after_fire)) and INVALIDATION in after_fire.lower()

    return {
        'one halted-controller injection': once,
        'controller self-test and slot invalidation after the injection': recovered(trace),
        'controller self-test and slot invalidation before the post-fault compare': (
            None if before_compare is None else recovered(before_compare)),
    }


def flavour(image, name):
    if ('RDCUXHCI_FLAVOUR_' + name.upper()).encode('ascii') not in Path(image).read_bytes():
        raise ValueError('%s does not contain the %s flavour marker' % (image, name))


def guest_error(reason, lines):
    return '%s. Last guest lines: %s' % (reason, ' / '.join(lines[-5:]) or '(none)')


def finish(work, details, checks):
    details['checks'] = checks
    details['passed'] = not details.get('error') and all(checks.values())
    Path(work, 'result.json').write_text(json.dumps(details, indent=2) + '\n', encoding='ascii')
    for label, passed in checks.items():
        print('%s %s' % ('UNREAD' if passed is None else 'PASS' if passed else 'FAIL', label), flush=True)
    return 0 if details['passed'] else 1
