"""Pure debugcon and matrix-result judge; see README.md for trace limits."""
# Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.

import re

NAMES = ('x11e460', 'x12busy', 'x12dead', 'x31ring', 'x30aud')
NZ = r'(?!00000000\b)[0-9A-F]{8}'
ENUM = r'hcd: device enumerated at location=00000003\b'
FAIL = r'hcd: enumeration failed, port/cause='
MESSAGE_DELIVERY = {3: 'MSI', 4: 'MSI-X', 5: 'message'}
MALFORMED = r'URBs refused - malformed=(?!00000000\b)[0-9A-F]{8}\b'
SHORT = r'hcd: URB header short, served, function/length=00010000\b'
# Notes written by XhciLogNote do not reach debugcon. These are the
# available witnesses, not substitutes proving those internal decisions.
PATTERNS = {
    'x11e460': ([r'hcd: device enumerated at location=00000003\b',
                 r'port speed decoded - superspeed=' + NZ + r'\b'],
                [FAIL + r'0003[0-9A-F]{4}\b']),
    # The keyboard attached at power-on meets the hold (root port 1).
    'x12busy': ([ENUM, r'hcd: device enumerated at location=00000001\b'],
                [FAIL + r'[0-9A-F]{4}0002\b']),
    'x12dead': ([ENUM], []),
    'x31ring': ([ENUM], []),
    'x30aud': ([r'URBs refused - malformed=00000000\b'], [MALFORMED]),
}


def patterns(name, profile):
    required, forbidden = PATTERNS[name]
    required = list(required)
    if name == 'x30aud' and profile == '2000':
        required.append(SHORT)
    return required, list(forbidden)


def trace_failures(name, profile, text):
    required, forbidden = patterns(name, profile)
    return (['missing required pattern: ' + p for p in required
             if re.search(p, text) is None] +
            ['forbidden pattern: ' + p for p in forbidden
             if re.search(p, text) is not None])


def judge(name, profile, text, begun, checks, leg, record,
          starts=(), audio=None):
    if not begun:
        return dict(name=name, verdict='NOT RUN', detail=['no start recorded'])
    bad = trace_failures(name, profile, text)
    if not text:
        bad.append('debugcon missing or empty')
    if name == 'x30aud':
        if not audio or not audio.get('heard'):
            bad.append('matrix tone analysis: not heard or no capture')
    else:
        keys = [name + '-stick-write', name + '-stick-read']
        if name == 'x31ring':
            keys.append(name + '-big')
        for key in keys:
            if checks.get(key) != 'PASS':
                bad.append('matrix check ' + key + ': ' + checks.get(key, 'missing'))
        want = record.get('rand_sha256')
        got = record.get('stick_readback_sha256', {}).get('L%s.BIN' % leg.get('nn'))
        if not want or got != want:
            bad.append('matrix stick host readback missing or differs')
    if name == 'x12dead':
        auto = [s for s in starts if s.get('check') and s.get('mode') == 0 and
                s.get('status') == '00000000']
        if not any(s.get('grant') == 1 and s.get('delivery') == 1 for s in auto):
            message = next((s for s in auto if s.get('grant') == 2 and
                            s.get('delivery') in MESSAGE_DELIVERY), None)
            if message is None:
                bad.append('matrix start record: no valid successful auto line start')
            elif any(s.get('grant') == 1 or s.get('delivery') == 1 for s in starts):
                bad.append('matrix start record: line grant or line delivery '
                           'requires a valid successful auto line start')
            elif not bad:
                delivery = MESSAGE_DELIVERY[message['delivery']]
                detail = 'not applicable: %s start (grant message, delivery %s, reason %d)' % (
                    delivery, delivery, message['reason'])
                return dict(name=name, verdict='N/A', detail=[detail])
    return dict(name=name, verdict='FAIL' if bad else 'PASS', detail=bad)
