"""Made-up records for every x98sim leg's PASS, FAIL and RIG; no guest or
QEMU is started."""
# Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.

import argparse
import contextlib
import io
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
import wave
from unittest.mock import Mock, call, patch

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import x98sim_check as C   # noqa: E402
import x98sim_legs as XL   # noqa: E402
import run_x98sim as R     # noqa: E402
import x98sim_check_g2 as G2  # noqa: E402

RESULTS = []
XH = 'xh.'
HB = 'xhub3.'


def check(name, got, want=True):
    ok = got == want
    RESULTS.append(ok)
    if not ok:
        print('FAIL %s: got %r, want %r' % (name, got, want))


def ctx(name, lines=(), trace=(), ok=(), samples=(), events=(), ended=True, readback=True,
        regs=None, serial=()):
    checks = {}
    for key in ok:
        if key == 'kbd':
            checks[name + '-kbd'] = 'PASS'
        else:
            checks[name + '-' + key + '-write'] = checks[name + '-' + key + '-read'] = 'PASS'
    serial = (['E0 LEG %s begin xsim 01 -' % name] + list(serial) +
              (['E0 LEG %s end' % name] if ended else []))
    checks.update(R.start_checks(serial))
    xs = dict(samples=[dict(t=t, c=c) for t, c in samples],
              events=[dict(e[2] if len(e) > 2 else {}, t=e[0], what=e[1]) for e in events],
              regs=regs or [])
    return dict(begun=True, lines=list(lines) or [(1.0, 'boot')], trace=list(trace), xs=xs,
                checks=checks, serial=serial, readback=readback)


def verdict(name, c):
    try:
        return C.judge(name, c)['verdict']
    except (TypeError, ValueError) as exc:
        return type(exc).__name__



def xl12_fixture():
    name = 'xl12'
    arm = dict(prop='x-iso-stop-at', path=XL.XH, value='2', ok=True)
    trace = 'usb_xhci_iso_stop_interior slot 3 ep 2, stopped on TRB 0x100 (TRB 2 of the submission), code 26, 1 events before it'
    complete = 'E0 EXIT xl12-tone2 0'
    c = ctx(name, lines=[(101, 'URBs refused - malformed=00000000')],
            trace=[(103, trace)], samples=[(99, {'xh.iso-stop-interior': 0}),
                                          (104, {'xh.iso-stop-interior': 1})],
            events=[(100, 'arm', arm)], serial=[complete])
    c.update(tones=[True, True], serial_lines=[(106, 'E0 NOTE xl12-tone2 begin'), (110, complete)],
             report_before="The controller's log, oldest first:\n  xfer.unmatched=00030200\n",
             report="The controller's log, oldest first:\n  xfer.unmatched=00030200\n")
    return c


if 'xl12' not in XL.BY_NAME:
    check('XL.12 leg registration', False)
else:
    c = xl12_fixture()
    for label, fixture, want in [
        ('complete', c, 'PASS'),
        ('zero counter', dict(c, xs=dict(c['xs'], samples=[dict(t=104, c={'xh.iso-stop-interior': 0})])), 'RIG'),
        ('silent reply', dict(c, tones=[True, False]), 'FAIL'),
        ('tone 1 exits with error before arm', dict(c, xs=dict(c['xs'], events=[]),
         serial_lines=[(99, 'E0 EXIT xl12-tone1 2')]), 'FAIL'),
        ('stop before arm', dict(c, trace=[(90, c['trace'][0][1])]), 'RIG'),
        ('stop after second play starts', dict(c, trace=[(109, c['trace'][0][1])]), 'RIG'),
        ('counter already nonzero before arm', dict(c, xs=dict(c['xs'],
         samples=[dict(t=95, c={'xh.iso-stop-interior': 1})] + c['xs']['samples'])), 'RIG'),
        ('new same-slot event', dict(c, report=c['report'] + '  xfer.unmatched=00030400\n'), 'FAIL'),
        ('new other-slot event', dict(c, report=c['report'] + '  xfer.unmatched=00040400\n'), 'PASS'),
        ('ring lost', dict(c, report=c['report'] + '2 bytes overwritten by newer ones\n'), 'RIG'),
        ('STOP', dict(c, lines=c['lines'] + [(104, '*** STOP: 0x0000007E')]), 'FAIL'),
        ('timeout', dict(c, serial_lines=[], xs=dict(c['xs'], events=c['xs']['events'] +
                         [dict(what='audio-timeout', t=161)])), 'FAIL'),
        ('late reply', dict(c, serial_lines=[c['serial_lines'][0], (161, c['serial_lines'][1][1])]), 'FAIL'),
    ]:
        check('XL.12 ' + label, verdict('xl12', fixture), want)


with tempfile.TemporaryDirectory() as folder:
    wav = os.path.join(folder, 'tone.wav')
    pcm = []
    for hz in XL.XL12_TONES:
        R.legs.tone_wav(wav, seconds=3, hz=hz)
        for test_hz in XL.XL12_TONES:
            check('XL.12 distinguish %d Hz from %d Hz' % (hz, test_hz),
                  R.legs.analyse_wav(wav, hz=test_hz)['heard'], hz == test_hz)
        pcm.append(R.legs.read_wav(wav)[3])

    capture = os.path.join(folder, 'audio-b1.wav')
    cut = os.path.getsize(wav)
    arm_data = dict(c['xs']['events'][0], wav_bytes=cut)
    xs = dict(c['xs'], events=[arm_data, dict(what='tone1-end', t=104, wav_bytes=cut)],
              sizes=dict(serial=[[110, 4096]], dbg=[[101, 4096]], trace=[[103, 4096]]))
    serial = ('E0 LEG xl12 begin xsim 01 -\r\nE0 LOG-BEGIN xl12-before\r\n'
              + c['report_before'].replace('\n', '\r\n') + 'E0 LOG-END xl12-before\r\n'
              + 'E0 EXIT xl12-tone1 0\r\nE0 NOTE xl12-tone2 begin\r\nE0 EXIT xl12-tone2 0\r\n'
              + 'E0 LOG-BEGIN xl12-report\r\n'
              + c['report'].replace('\n', '\r\n') + 'E0 LOG-END xl12-report\r\nE0 LEG xl12 end\r\n')
    for kind, data in (('serial', serial), ('trace', c['trace'][0][1]),
                       ('debugcon', c['lines'][0][1])):
        with open(os.path.join(folder, '%s-b1.log' % kind), 'wb') as f:
            f.write(data.encode('ascii'))
    with open(os.path.join(folder, 'xsim-b1.json'), 'w') as f:
        json.dump(xs, f)
    for blocks, want in ((pcm, 'PASS'), (pcm[::-1], 'RIG'), ([pcm[0], pcm[0]], 'FAIL')):
        with wave.open(capture, 'wb') as f:
            f.setparams((2, 2, 48000, 0, 'NONE', 'not compressed'))
            f.writeframes(b''.join(blocks))
        fixture = R.context(folder, {}, 'xl12', {}, {'xl12': 'b1'})
        check('XL.12 capture through the real parser ' + want, verdict('xl12', fixture), want)
    check('XL.12 pre-stop report parsed', fixture['report_before'].splitlines(), c['report_before'].splitlines())
    runner = R.X98Sim.__new__(R.X98Sim)
    runner.dir, runner.qmp, runner.note = folder, 47400, Mock()
    runner.cur_leg = {'name': 'xl12'}
    runner.sampler = R.Sampler(runner, 'b1', XL.BY_NAME['xl12'], Mock())
    with patch.object(R.q, 'qmp', return_value={}) as qmp, patch.object(R.r98.X98Reg, 'on_line'):
        runner.on_line('E0 WANT xsim arm xl12', None)
        runner.on_line('E0 WANT xsim arm xl12', None)
        runner.on_line('E0 EXIT xl12-tone1 0', None)
        check('XL.12 one successful string-valued QMP arm', qmp.call_args_list, [
            call(47400, 'qom-set', {'path': XL.XH, 'property': 'x-iso-stop-at', 'value': '2'},
                 allow_error=True)])
    boundaries = [(e['what'], e['wav_bytes']) for e in runner.sampler.rec['events'] if 'wav_bytes' in e]
    check('XL.12 live callbacks sample the capture', boundaries,
          [('arm', os.path.getsize(capture)), ('tone1-end', os.path.getsize(capture))])
    os.remove(capture)
    check('XL.12 missing capture through real parser',
          verdict('xl12', R.context(folder, {}, 'xl12', {}, {'xl12': 'b1'})), 'RIG')
    with open(capture, 'wb') as f:
        f.write(b'RIFF' + bytes(4) + b'WAVEJUNK' + (2 * cut).to_bytes(4, 'little'))
        f.write(bytes(2 * cut) + b'fmt ' + (16).to_bytes(4, 'little'))
    check('XL.12 malformed capture through real parser',
          verdict('xl12', R.context(folder, {}, 'xl12', {}, {'xl12': 'b1'})), 'RIG')
    os.remove(capture)

    rig = Mock(dir=folder, qmp=47400)
    sampler = R.Sampler(rig, 'b1', XL.BY_NAME['xl12'], Mock())
    sampler.rec['events'] = [dict(what='arm', t=100)]
    with patch.object(R.q, 'qmp') as qmp:
        check('XL.12 deadline needs successful property arm', sampler.xl12_deadline(161), False)
        check('XL.12 failed arm did not quit QEMU', qmp.called, False)
    sampler.rec['events'] = [arm_data]
    with patch.object(R.q, 'qmp') as qmp, patch.object(R.q, 'serial_lines', return_value=[]):
        check('XL.12 expires without a tone result', sampler.xl12_deadline(161))
        check('XL.12 expiry quits its QEMU', qmp.call_args, call(47400, 'quit', timeout=3, allow_error=True))

    rig = R.X98Sim.__new__(R.X98Sim)
    rig.sampler, rig.xl12_timed_out, rig.cur_leg = None, True, None
    rig.p = {}
    with patch.object(R.r98.X98Reg, 'start', return_value='next process'):
        try:
            check('XL.12 next start after timeout', rig.start('b2'), 'next process')
        except RuntimeError as exc:
            check('XL.12 next start after timeout', str(exc), 'next process')


def series(t0, t1, **funcs):
    """One sample a second from t0 to t1; each keyword a function of t."""
    out = []
    t = t0
    while t <= t1:
        out.append((t, dict((k.replace('__', '.').replace('_', '-'), f(t))
                            for k, f in funcs.items())))
        t += 1.0
    return out


def step(at, before=0, after=1):
    return lambda t: after if t >= at else before


# ------------------------------------------------------------ x2 legs

L = C.P   # the label regexes double as made-up lines once unescaped


def line(key, value='00000001'):
    text = {'age_abort': 'check: command outstanding past every watchdog interval - aborting, TRB',
            'age_reset': 'check: aborted command outstanding past every watchdog interval - '
                         'requesting controller reset, TRB',
            'wd_abort': 'command: timed out, aborting TRB',
            'wd_stuck': 'command: abort did not complete, CRCR',
            'wd_reset': 'command: ring will not stop - requesting controller reset, CRCR',
            'reset_req': 'hcd: controller reset requested, calls',
            'invalidated': 'hcd: slots invalidated, dropping every device',
            'unpowered': 'teardown: ports unpowered',
            'reset3_fail': 'hcd: port reset, location/ok/speed',
            'sent_usb2': 'hcd: failing link sent to USB 2.0, port/PLS',
            'given_up': 'hcd: SuperSpeed link given up, port',
            'enum7': 'hcd: device enumerated at location',
            'unreadable': 'hcd: PORTSC unreadable, recovery, port',
            'hub_paired': 'hcd: hub halves look paired, SS slot/HS slot',
            'hub_disabled': 'hcd: hub port given up, disabled, hub/port',
            'hub_not_disabled': 'hcd: hub port not disabled, hub/port',
            'cycled': 'hcd: device cycled, location/reason'}[key]
    return text if key == 'invalidated' else '%s=%s' % (text, value)


def x2_samples(hold, ignored_at=None, reads_per_s=20):
    return series(95, 260, xh__stop_ep_held=step(hold),
                  xh__abort_ignored=step(ignored_at if ignored_at else 10 ** 9),
                  xh__mfindex_reads=lambda t: int((t - 90) * reads_per_s))


def detail(name, c):
    return ' '.join(C.judge(name, c)['detail'])


def outcome(label, name, c, want, why):
    result = C.judge(name, c)
    check(label, (result['verdict'], result['detail']), (want, [why]))


def without_counter(samples, key):
    return [(t, {k: v for k, v in c.items() if k != key}) for t, c in samples]


IO = ('before', 'after')
REL = 'usb_xhci_stop_ep_released abort 1'

# x2abort: the watchdog's abort at 60 s (hold 105, last sample without it
# 104: the abort no earlier than 162.5 and no later than 175), the release,
# the aborted Stop's one kept reset.
name = 'x2abort'
good = [(165.5, line('wd_abort')), (166.5, line('reset_req')), (167, line('invalidated'))]
base = dict(lines=good, trace=[(165.5, REL)], ok=IO, samples=x2_samples(105), events=[(100, 'arm')])
check('x2abort notes an absent fire line honestly', 'BULK_STOP not seen armed' in detail(name, ctx(name, **base)))
check('x2abort pass', verdict(name, ctx(name, **base)), 'PASS')
check('x2abort rig: hold already present in first sample', verdict(name, ctx(name, **dict(
    base, samples=x2_samples(105)[10:]))), 'RIG')
check('x2abort rig: unsampled watchdog abort', verdict(name, ctx(name, **dict(
    base, lines=[(None, good[0][1])]))), 'RIG')
check('x2abort rig: untimed release with a reset', verdict(name, ctx(name, **dict(
    base, trace=[(None, REL)]))), 'RIG')
check('x2abort pass: no reset request at all', verdict(name, ctx(name, **dict(base, lines=good[:1]))),
      'PASS')
check('x2abort pass: an age line is only noted', 'age-rung line' in detail(name, ctx(name, **dict(
    base, lines=[(120, line('age_abort'))] + good))), True)
check('x2abort rig: nothing held', verdict(name, ctx(name, **dict(base, samples=x2_samples(10 ** 9)))),
      'RIG')
check('x2abort rig: two held', verdict(name, ctx(name, **dict(
    base, samples=series(95, 260, xh__stop_ep_held=step(105, 0, 2))))), 'RIG')
check('x2abort rig: stick never worked', verdict(name, ctx(name, **dict(base, ok=('after',)))), 'RIG')
check('x2abort rig: abort ignored with no abort hold armed', verdict(name, ctx(name, **dict(
    base, samples=x2_samples(105, 166)))), 'RIG')
check('x2abort fail: watchdog early', verdict(name, ctx(name, **dict(
    base, lines=[(150, line('wd_abort'))] + good[1:], trace=[(150, REL)]))), 'FAIL')
check('x2abort pass: watchdog at the early edge', verdict(name, ctx(name, **dict(
    base, lines=[(162.5, line('wd_abort'))] + good[1:], trace=[(162.5, REL)]))), 'PASS')
check('x2abort fail: watchdog late', verdict(name, ctx(name, **dict(
    base, lines=[(176, line('wd_abort')), (177, line('reset_req'))], trace=[(176, REL)]))), 'FAIL')
check('x2abort fail: no abort', verdict(name, ctx(name, **dict(base, lines=good[2:]))), 'FAIL')
check('x2abort fail: reset before the abort', verdict(name, ctx(name, **dict(
    base, lines=[(120, line('reset_req'))] + good))), 'FAIL')
check('x2abort fail: a second reset request', verdict(name, ctx(name, **dict(
    base, lines=good + [(170, line('reset_req'))]))), 'FAIL')
check('x2abort fail: watchdog reset after an answered abort', verdict(name, ctx(name, **dict(
    base, lines=good + [(171, line('wd_stuck'))]))), 'FAIL')
check('x2abort fail: reset before the release', verdict(name, ctx(name, **dict(
    base, trace=[(167, REL)]))), 'FAIL')
check('x2abort fail: reset long after the release', verdict(name, ctx(name, **dict(
    base, lines=good[:1] + [(180, line('reset_req'))]))), 'FAIL')
check('x2abort fail: reset where the give-up can stand for it', verdict(name, ctx(name, **dict(
    base, lines=[(170, line('wd_abort')), (191, line('reset_req'))], trace=[(182, REL)]))), 'FAIL')
check('x2abort fail: abort never released', verdict(name, ctx(name, **dict(base, trace=[]))), 'FAIL')
check('x2abort fail: later I/O', verdict(name, ctx(name, **dict(base, ok=('before',)))), 'FAIL')
check('x2abort fail: no end', verdict(name, ctx(name, ended=False, **base)), 'FAIL')

# x2reset: the abort ignored; called stuck 5 s on (CRR still set), the
# watchdog's reset line, the controller reset.
name = 'x2reset'
good = [(165.5, line('wd_abort')), (170.5, line('wd_stuck')), (170.6, line('wd_reset')),
        (170.7, line('reset_req')), (171.5, line('invalidated'))]
base = dict(lines=good, ok=IO, samples=x2_samples(105, 166), events=[(100, 'arm')])
check('x2reset pass', verdict(name, ctx(name, **base)), 'PASS')
check('x2reset rig: abort-ignored unsampled', verdict(name, ctx(name, **dict(
    base, samples=without_counter(base['samples'], 'xh.abort-ignored')))), 'RIG')
check('x2reset pass: stopped ring, last wait', verdict(name, ctx(name, **dict(
    base, lines=[good[0]] + [(t + 10, l) for t, l in good[1:]]))), 'PASS')
check('x2reset pass: no invalidated line is noted', 'no slots-invalidated' in detail(name, ctx(name, **dict(
    base, lines=good[:4]))), True)
check('x2reset fail: stuck early', verdict(name, ctx(name, **dict(
    base, lines=[good[0]] + [(t - 4, l) for t, l in good[1:]]))), 'FAIL')
check('x2reset fail: stuck past the intervals', verdict(name, ctx(name, **dict(
    base, lines=[good[0]] + [(t + 14.5, l) for t, l in good[1:]]))), 'FAIL')
check('x2reset fail: never stuck', verdict(name, ctx(name, **dict(
    base, lines=[good[0]] + good[2:]))), 'FAIL')
check('x2reset fail: no watchdog reset line', verdict(name, ctx(name, **dict(
    base, lines=good[:2] + good[3:]))), 'FAIL')
check('x2reset fail: no reset request', verdict(name, ctx(name, **dict(
    base, lines=good[:3]))), 'FAIL')
check('x2reset fail: reset before stuck', verdict(name, ctx(name, **dict(
    base, lines=[good[0], (168, line('reset_req'))] + good[1:]))), 'FAIL')
check('x2reset fail: abort not written', verdict(name, ctx(name, **dict(
    base, samples=x2_samples(105)))), 'FAIL')
check('x2reset fail: watchdog early', verdict(name, ctx(name, **dict(
    base, lines=[(140, line('wd_abort'))] + good[1:]))), 'FAIL')
check('x2reset fail: no abort', verdict(name, ctx(name, **dict(base, lines=good[1:]))), 'FAIL')
check('x2reset rig: released with the hold', verdict(name, ctx(name, **dict(
    base, trace=[(165.5, REL)]))), 'RIG')
check('x2reset rig: nothing held', verdict(name, ctx(name, **dict(base, samples=x2_samples(10 ** 9)))),
      'RIG')
check('x2reset fail: later I/O', verdict(name, ctx(name, **dict(base, ok=('before',)))), 'FAIL')

# x2ageab and x2agers: 33d627008's age-ladder verdicts, RIG (NOT-REACHED)
# while the watchdog aborts first. At scale:8 the 87 s budget takes 10.9 s.
for name in ('x2ageab', 'x2agers'):
    check(name + ' expected RIG on this core', XL.BY_NAME[name].get('expected'), 'RIG')
name = 'x2ageab'
good = [(117, line('age_abort')), (118, line('reset_req')), (119, line('invalidated'))]
base = dict(lines=good, trace=[(117, REL)], ok=IO, samples=x2_samples(105), events=[(100, 'arm')])
check('x2ageab pass', verdict(name, ctx(name, **base)), 'PASS')
check('x2ageab rig: hold already present in first sample', verdict(name, ctx(name, **dict(
    base, samples=x2_samples(105)[10:]))), 'RIG')
check('x2ageab pass: an abort with no age line (a real-time rung)', verdict(name, ctx(name, **dict(
    base, lines=good[1:]))), 'PASS')
wd_now = dict(base, lines=[(165.5, line('wd_abort')), (166.5, line('reset_req'))], trace=[(165.5, REL)])
check('x2ageab rig: watchdog first (this core)', verdict(name, ctx(name, **wd_now)), 'RIG')
check('x2ageab rig says NOT-REACHED', 'NOT-REACHED' in detail(name, ctx(name, **wd_now)), True)
check('x2ageab fail: reset with no abort first', verdict(name, ctx(name, **dict(
    base, lines=[(150, line('reset_req'))], trace=[]))), 'FAIL')
check('x2ageab fail: early abort', verdict(name, ctx(name, **dict(
    base, lines=[(107, line('age_abort')), (108, line('reset_req'))], trace=[(107, REL)]))), 'FAIL')
check('x2ageab fail: reset before the abort', verdict(name, ctx(name, **dict(
    base, lines=[(110, line('reset_req'))] + good))), 'FAIL')
check('x2ageab fail: a second reset', verdict(name, ctx(name, **dict(
    base, lines=good + [(121, line('reset_req'))]))), 'FAIL')
check('x2ageab fail: age rung 2 after an answered abort', verdict(name, ctx(name, **dict(
    base, lines=good + [(130, line('age_reset'))]))), 'FAIL')
check('x2ageab fail: reset long after the release', verdict(name, ctx(name, **dict(
    base, lines=good[:1] + [(140, line('reset_req'))]))), 'FAIL')
check('x2ageab rig: abort ignored with no abort hold armed', verdict(name, ctx(name, **dict(
    base, samples=x2_samples(105, 117)))), 'RIG')
check('x2ageab fail: later I/O', verdict(name, ctx(name, **dict(base, ok=('before',)))), 'FAIL')

name = 'x2agers'
good = [(117, line('age_abort')), (129, line('age_reset')), (129.5, line('reset_req')),
        (130, line('invalidated'))]
base = dict(lines=good, ok=IO, samples=x2_samples(105, 117), events=[(100, 'arm')])
check('x2agers pass', verdict(name, ctx(name, **base)), 'PASS')
check('x2agers pass: no age lines (a real-time rung)', verdict(name, ctx(name, **dict(
    base, lines=good[2:]))), 'PASS')
wd_now = dict(base, samples=x2_samples(105, 166),
              lines=[(165.5, line('wd_abort')), (170.5, line('wd_stuck')), (170.6, line('wd_reset')),
                     (170.7, line('reset_req'))])
check('x2agers rig: watchdog first (this core)', verdict(name, ctx(name, **wd_now)), 'RIG')
check('x2agers rig says NOT-REACHED', 'NOT-REACHED' in detail(name, ctx(name, **wd_now)), True)
check('x2agers fail: reset at the first deadline', verdict(name, ctx(name, **dict(
    base, lines=good[:1] + [(119, line('reset_req'))]))), 'FAIL')
check('x2agers fail: no reset', verdict(name, ctx(name, **dict(base, lines=good[:2]))), 'FAIL')
check('x2agers fail: the reset was the watchdog ladder\'s', verdict(name, ctx(name, **dict(
    base, lines=good[:1] + [(165.5, line('wd_abort')), (170.5, line('wd_stuck')),
                            (170.7, line('reset_req'))]))), 'FAIL')
check('x2agers fail: early abort', verdict(name, ctx(name, **dict(
    base, samples=x2_samples(105, 107), lines=[(107, line('age_abort'))] + good[1:]))), 'FAIL')
check('x2agers rig: released with the hold', verdict(name, ctx(name, **dict(
    base, trace=[(117, REL)]))), 'RIG')
check('x2agers fail: later I/O', verdict(name, ctx(name, **dict(base, ok=('before',)))), 'FAIL')

name = 'x2pcfrz'
good = [(110.5, line('wd_abort')), (116, line('wd_stuck')), (116.2, line('reset_req')),
        (117, line('invalidated'))]
base = dict(lines=good, ok=IO, samples=x2_samples(105, 111), events=[(100, 'arm')])
check('x2pcfrz pass', verdict(name, ctx(name, **base)), 'PASS')
check('x2pcfrz rig: abort-ignored unsampled', verdict(name, ctx(name, **dict(
    base, samples=without_counter(base['samples'], 'xh.abort-ignored')))), 'RIG')
check('x2pcfrz fail: backstop with frozen clock', verdict(name, ctx(name, **dict(
    base, lines=[(108, line('age_abort'))] + good))), 'FAIL')
check('x2pcfrz fail: watchdog early', verdict(name, ctx(name, **dict(
    base, lines=[(106, line('wd_abort'))] + good[1:]))), 'FAIL')
check('x2pcfrz fail: no reset', verdict(name, ctx(name, **dict(base, lines=good[:1]))), 'FAIL')
check('x2pcfrz rig: not armed', verdict(name, ctx(name, **dict(base, events=[]))), 'RIG')

# ------------------------------------------------------------ port legs

name = 'x2ppcsc'
stop_trace = (119, 'usb_xhci_stop ')
latch_trace = (120, 'usb_xhci_pp_csc port 1, PP change latched CSC, portsc 0x20001')
reset_trace = (140, 'usb_xhci_reset === RESET ===')
base = dict(lines=[(120, line('unpowered'))], trace=[stop_trace, latch_trace, reset_trace],
            ok=IO, samples=series(95, 200, xh__pp_csc_latched=step(120), xh__csc_acked=step(10 ** 9)),
            events=[(100, 'arm')], serial=['E0 EXIT cm-fixture-disable 0', 'E0 EXIT cm-disable 0',
                                          'E0 EXIT cm-enable 0', 'E0 EXIT cm-fixture-enable 0'])
legacy = ['E0 EXIT cm-kbd-disable 0', 'E0 EXIT cm-disable 0']
check('x2ppcsc rig: legacy evidence lacks a controller stop and restoration', verdict(name, ctx(name, **dict(
    base, serial=legacy, trace=[latch_trace, reset_trace]))), 'RIG')
check('x2ppcsc rig: legacy evidence lacks controller restoration',
      verdict(name, ctx(name, **dict(base, serial=legacy))), 'RIG')
check('x2ppcsc rig: legacy evidence lacks keyboard restoration',
      verdict(name, ctx(name, **dict(base, serial=legacy + ['E0 EXIT cm-enable 0']))), 'RIG')
check('x2ppcsc pass: legacy fixture with stop and restoration evidence', verdict(name, ctx(name, **dict(
    base, serial=legacy + ['E0 EXIT cm-enable 0', 'E0 EXIT cm-kbd-enable 0']))), 'PASS')
check('x2ppcsc pass (reset ends the latch)', verdict(name, ctx(name, **base)), 'PASS')
check('x2ppcsc pass (acknowledged)', verdict(name, ctx(name, **dict(
    base, trace=base['trace'][:2], samples=series(95, 200, xh__pp_csc_latched=step(120),
                                   xh__csc_acked=step(121))))), 'PASS')
check('x2ppcsc fail: latch left', verdict(name, ctx(name, **dict(base, trace=base['trace'][:2]))), 'FAIL')
check('x2ppcsc fail: stick not back', verdict(name, ctx(name, **dict(base, ok=('before',)))), 'FAIL')
outcome('x2ppcsc rig: live disable refused', name, ctx(name, **dict(
    base, serial=['E0 EXIT cm-kbd-disable 0', 'E0 EXIT cm-disable 2', 'E0 EXIT cm-disable-nostick 0'])),
    'RIG', 'live controller disable did not succeed (exit 2)')
check('x2ppcsc rig: keyboard disable refused', verdict(name, ctx(name, **dict(
    base, serial=['E0 EXIT cm-kbd-disable 2', 'E0 EXIT cm-disable 0']))), 'RIG')
for action, why in (
        ('cm-fixture-disable', 'port 1 storage devnode disable did not succeed'),
        ('cm-disable', 'live controller disable did not succeed')):
    failure = ctx(name, **dict(base, serial=['E0 EXIT cm-fixture-disable ' + ('2' if action == 'cm-fixture-disable' else '0'),
                                            'E0 EXIT cm-disable 2']))
    failure['fixture_logs'] = {action: 'E0CM: DIF_PROPERTYCHANGE error 3758096945'}
    outcome('x2ppcsc reports the exact ' + action + ' error', name, failure, 'RIG',
            why + ' (exit 2): DIF_PROPERTYCHANGE error 3758096945 (0xE0000231 ERROR_NOT_DISABLEABLE)')
check('x2ppcsc storage fixture requires a traced controller stop', verdict(name, ctx(name, **dict(
    base, trace=[latch_trace, reset_trace]))), 'RIG')
check('x2ppcsc rig: untimed latch', verdict(name, ctx(name, **dict(
    base, trace=[stop_trace, (None, latch_trace[1]), reset_trace]))), 'RIG')
check('x2ppcsc rig: csc-acked unsampled', verdict(name, ctx(name, **dict(
    base, samples=without_counter(base['samples'], 'xh.csc-acked')))), 'RIG')
check('x2ppcsc rig: latch without an attached device', verdict(name, ctx(name, **dict(
    base, trace=[stop_trace, (120, latch_trace[1].replace('0x20001', '0x20000'))]))), 'RIG')
check('x2ppcsc rig: no latch', verdict(name, ctx(name, **dict(
    base, samples=series(95, 200, xh__pp_csc_latched=step(10 ** 9), xh__csc_acked=step(10 ** 9))))),
      'RIG')

for name, on in (('x2noprc', 'arm'), ('x2noprb', 'boot')):
    base = dict(lines=[(112.5, line('reset3_fail', '00030003')), (113.5, line('reset3_fail', '00030003'))],
                ok=('after', 'kbd'), samples=series(95, 200, xh__prc_suppressed=step(112)),
                events=[(100, on), (190, 'clear')])
    check(name + ' pass', verdict(name, ctx(name, **base)), 'PASS')
    check(name + ' rig: outcome unsampled', verdict(name, ctx(name, **dict(
        base, lines=[(None, line('reset3_fail', '00030003'))]))), 'RIG')
    check(name + ' pass: first outcome at zero, failure later', verdict(name, ctx(name, **dict(
        base, lines=[(0.0, line('reset3_fail', '00030103')), (9, line('reset3_fail', '00030003'))],
        samples=series(0, 20, xh__prc_suppressed=step(0)), events=[(0, on), (20, 'clear')]))), 'PASS')
    outcome(name + ' fails after the 5 s reading bound', name, ctx(name, **dict(
        base, lines=[(117.5, line('reset3_fail', '00030003'))])), 'FAIL',
        'the first reset outcome came 5.5 s after the reset ended, past the 5 s reading bound')
    check(name + ' pass at the 5 s reading bound', verdict(name, ctx(name, **dict(
        base, lines=[(117, line('reset3_fail', '00030003'))]))), 'PASS')
    check(name + ' fail: waits for PRC', verdict(name, ctx(name, **dict(base, lines=[(1, 'x')]))), 'FAIL')
    check(name + ' fail: outcome late', verdict(name, ctx(name, **dict(
        base, lines=[(130, line('reset3_fail', '00030003'))]))), 'FAIL')
    check(name + ' fail: keyboard not served', verdict(name, ctx(name, **dict(base, ok=('after',)))),
          'FAIL')
    check(name + ' fail: stick after the clear', verdict(name, ctx(name, **dict(base, ok=('kbd',)))),
          'FAIL')
    check(name + ' rig: nothing suppressed', verdict(name, ctx(name, **dict(
        base, samples=series(95, 200, xh__prc_suppressed=step(10 ** 9))))), 'RIG')
    check(name + ' rig: never cleared', verdict(name, ctx(name, **dict(base, events=[(100, on)]))),
          'RIG')

name = 'xl7keep'
keep = [(110, 'hcd: link keep, location/why=00050000'), (110.2, 'hcd: reset port, port/slot/link=00050101'),
        (111, 'hcd: reset port done, endpoint mask=0000003C')]
base = dict(lines=keep, trace=[(110.5, 'usb_xhci_slot_reset slotid 1'),
                               (110.6, 'usb_xhci_slot_address slotid 1, port 4.1')],
            events=[(80, 'attach-uas', {'ok': True}), (100, 'arm')], ok=('before', 'after'),
            serial=['E0 EXIT xl7keep-stage 0', 'E0 EXIT xl7keep-update 0', 'E0 CHECK xl7keep-started PASS'],
            samples=series(95, 200, xh__slot_strict_refused=lambda t: 0, xhub3__x_link_faults=step(101)))
check('xl7keep rig: update and I/O without staging',
      verdict(name, ctx(name, **dict(base, serial=base['serial'][1:], events=[(100, 'arm')]))), 'RIG')
check('xl7keep pass', verdict(name, ctx(name, **base)), 'PASS')
failed = ctx(name, **dict(base, serial=['E0 EXIT xl7keep-stage 0', 'E0 EXIT xl7keep-update 2']))
outcome('xl7keep rig: update refused', name, failed, 'RIG', 'the UAS driver update did not succeed (exit 2)')
failed['fixture_logs'] = {'xl7keep-update': 'RDCUDEV: update failed, error 3758096907 (0xE000020B)'}
outcome('xl7keep reports the exact update error', name, failed, 'RIG',
        'the UAS driver update did not succeed (exit 2): update failed, error 3758096907 (0xE000020B) ERROR_NO_SUCH_DEVINST')
failed['fixture_logs'] = {
    'xl7keep-update': 'RDCUDEV update did not complete in 120 s',
    'xl7keep-pnp': 'device USB\\VID_46F4&PID_0003\\SERIAL-4.1\n  status = 400, problem = 28\n  service = none',
}
outcome('xl7keep timeout preserves update output and PnP state', name, failed, 'RIG',
        'the UAS driver update did not succeed (exit 2): RDCUDEV update did not complete in 120 s; '
        '4.1 PnP: device USB\\VID_46F4&PID_0003\\SERIAL-4.1; status = 400, problem = 28; service = none')
check('xl7keep cannot pass with the staged driver unverified', verdict(name, ctx(name, **dict(
    base, serial=base['serial'][:2]))), 'RIG')
missing = ctx(name, **dict(base, events=[(80, 'attach-uas', {'ok': False, 'error': 'Port 4.1 is busy'})]))
outcome('xl7keep reports the QMP attach failure', name, missing, 'RIG',
        'the UAS fixture could not attach at 4.1: Port 4.1 is busy')
check('xl7keep rig: untimed kept line', verdict(name, ctx(name, **dict(
    base, lines=[(None, keep[0][1])]))), 'RIG')
check('xl7keep fail: Address Device used another slot', verdict(name, ctx(name, **dict(
    base, trace=base['trace'][:1] + [(110.6, 'usb_xhci_slot_address slotid 2, port 4.1')]))), 'FAIL')
check('xl7keep fail: drive I/O after', verdict(name, ctx(name, **dict(base, ok=('before',)))), 'FAIL')
check('xl7keep rig: drive I/O before', verdict(name, ctx(name, **dict(base, ok=('after',)))), 'RIG')
check('xl7keep fail: hub port changed meanwhile', verdict(name, ctx(name, **dict(
    base, lines=keep[:2] + [(110.4, 'hcd: reset port, hub port changed meanwhile=00000004')]))), 'FAIL')
check('xl7keep fail: SS link rank changed', verdict(name, ctx(name, **dict(
    base, lines=keep[:2] + [(110.4, 'hcd: reset port, SS link rank changed, was/now=00000403')],
    trace=[]))), 'FAIL')
check('xl7keep rig: drive never worked', verdict(name, ctx(name, **dict(
    base, ok=(), samples=series(95, 200, xh__slot_strict_refused=step(96),
                                xhub3__x_link_faults=step(101))))), 'RIG')
check('xl7keep fail: refused', verdict(name, ctx(name, **dict(
    base, samples=series(95, 200, xh__slot_strict_refused=step(110), xhub3__x_link_faults=step(101))))),
      'FAIL')
check('xl7keep fail: Reset Device refused', verdict(name, ctx(name, **dict(
    base, lines=keep[:2] + [(110.5, 'hcd: reset port, Reset Device code=00000013')]))), 'FAIL')
check('xl7keep fail: no Address Device', verdict(name, ctx(name, **dict(base, trace=base['trace'][:1]))),
      'FAIL')
check('xl7keep fail: restore not done', verdict(name, ctx(name, **dict(base, lines=keep[:2]))), 'FAIL')
check('xl7keep rig: no link keep', verdict(name, ctx(name, **dict(base, lines=[(1, 'x')]))), 'RIG')
check('xl7keep rig: keep refused', verdict(name, ctx(name, **dict(
    base, lines=[(110, 'hcd: link keep, location/why=00050007')]))), 'RIG')
check('xl7keep fail: kept, no restore', verdict(name, ctx(name, **dict(base, lines=keep[:1]))), 'FAIL')
check('xl7keep rig: no link fault', verdict(name, ctx(name, **dict(
    base, samples=series(95, 200, xh__slot_strict_refused=lambda t: 0,
                         xhub3__x_link_faults=lambda t: 0)))), 'RIG')


def root_trace(warm, disable=True, fallback=True, trained=False, t0=100):
    tr = [(t0 - 1, 'usb_xhci_port_link port 3, pls 0')] if trained else []
    for i in range(warm + 1):
        if i:
            tr.append((t0 + i, 'usb_xhci_port_reset port 3, warm 1'))
        tr.append((t0 + i, 'usb_xhci_link_fail port 3, x-link-fail mode 2, failure %d' % (i + 1)))
        tr.append((t0 + i, 'usb_xhci_port_link port 3, pls 6'))
    if disable:
        tr.append((t0 + warm, 'usb_xhci_link_disable port 3 disabled by the host (PED=1)'))
    if fallback:
        tr.append((t0 + warm + 1, 'usb_xhci_link_fallback port 3 device now on usb2 port 7'))
    return tr


def root_samples(trace):
    return [(200, {'xh.x-link-fails': len(C.trace_events(trace, 'usb_xhci_link_fail')),
                   'xh.x-link-disables': len(C.trace_events(trace, 'usb_xhci_link_disable')),
                   'xh.x-link-fallbacks': len(C.trace_events(trace, 'usb_xhci_link_fallback'))})]


for name in ('x29r1i', 'x29r1f', 'x29r0i', 'x29r0f'):
    fallback = name[4] == '1'
    trained = name.endswith('f')
    lines = ([(103, line('sent_usb2', '00000306')), (106, line('enum7', '00000007'))] if fallback
             else [(103, line('given_up', '00000003'))])
    trace = root_trace(3, fallback, fallback, trained)
    base = dict(lines=lines, trace=trace, ok=('stick',) if fallback else (), samples=root_samples(trace))
    check(name + ' pass', verdict(name, ctx(name, **base)), 'PASS')
    fourth = root_trace(4, fallback, fallback, trained)
    check(name + ' fail: fourth warm reset', verdict(name, ctx(name, **dict(
        base, trace=fourth, samples=root_samples(fourth)))), 'FAIL')
    check(name + ' rig: counters unavailable', verdict(name, ctx(name, **dict(base, samples=[]))), 'RIG')
    check(name + ' rig: trace missing', verdict(name, ctx(name, **dict(base, trace=[]))), 'RIG')
    if fallback:
        migration = root_trace(3, False, True, trained)
        outcome(name + ' fail: model-only migration without host disable', name, ctx(name, **dict(
            base, trace=migration, samples=root_samples(migration))), 'FAIL', 'root never entered fallback')
        missing = root_trace(3, False, False, trained)
        outcome(name + ' fail: no fallback despite the proven fault', name, ctx(name, **dict(
            base, trace=missing, samples=root_samples(missing))), 'FAIL', 'root never entered fallback')
        outcome(name + ' fail: no USB 2.0 I/O', name, ctx(name, **dict(base, ok=())),
                'FAIL', 'no USB 2.0 I/O after root fallback')
    else:
        disabled = root_trace(3, True, False, trained)
        check(name + ' fail: disabled with fallback off', verdict(name, ctx(name, **dict(
            base, trace=disabled, samples=root_samples(disabled)))), 'FAIL')
        check(name + ' fail: no give-up line', verdict(name, ctx(name, **dict(base, lines=[(1, 'x')]))), 'FAIL')
    if trained:
        with_suffix = [(t, l + ', sample' if 'pls 6' in l else l) for t, l in trace]
        check(name + ' accepts a PLS field before other trace text', verdict(name, ctx(name, **dict(
            base, trace=with_suffix))), 'PASS')
        disconnected = [(t, l.replace('pls 6', 'pls 5')) for t, l in trace]
        check(name + ' rig: RxDetect disconnect', verdict(name, ctx(name, **dict(base, trace=disconnected))), 'RIG')


def hub_trace(warm, asks, rejected):
    tr = [(100, 'usb_hub3_link_fault dev 2, port 1, link 0x6, config error 0')]
    for i in range(warm):
        tr += [(101 + i, 'usb_hub3_set_port_feature dev 2, port 1, feature bh-reset, argument 0x0'),
               (101 + i, 'usb_hub3_port_reset dev 2, port 1, warm 1 (asked warm 1), link was 0x6')]
    tr += [(t, 'usb_hub3_ss_disable dev 2, port 1, SS.Disabled request rejected %d' % (i < rejected))
           for i, t in enumerate(asks)]
    return tr


for name, rej, asks in (('x29hub', 0, [104]), ('x29hd1', 1, [104, 105]), ('x29hd3', 3, [104, 105, 106])):
    accepted = 0 if rej == 3 else 1
    hub = series(95, 200, xhub3__ss_flap_fails=step(101, 0, 3),
                 xhub3__ss_disable_rejected=lambda t, r=rej: r if t >= 104 else 0,
                 xhub3__ss_disable_accepted=lambda t, a=accepted: a if t >= 106 else 0)
    lines = [(90, line('hub_paired'))]
    lines += [(asks[i], line('hub_not_disabled', '00000101')) for i in range(rej)]
    if accepted:
        lines.append((asks[-1], line('hub_disabled', '00000101')))
    events = [(100, 'arm')] + ([(107, 'migrate')] if accepted else [])
    base = dict(lines=lines, trace=hub_trace(3, asks, rej), ok=('ss', 'usb2') if accepted else ('ss',),
                samples=hub, events=events)
    check(name + ' expected on the fixed core', XL.BY_NAME[name].get('expected'), 'PASS')
    check(name + ' pass', verdict(name, ctx(name, **base)), 'PASS')
    check(name + ' rig: BH requests without warm reset records', verdict(name, ctx(name, **dict(
        base, trace=[(t, l) for t, l in base['trace'] if 'usb_hub3_port_reset' not in l]))), 'RIG')
    tr = base['trace']
    for tied in (tr[1:7], tr[5:7]):
        tied_trace = [(asks[0] if (t, l) in tied else t, l) for t, l in tr]
        check(name + ' equal arrival for %d BH requests' % (len(tied) // 2),
              verdict(name, ctx(name, **dict(base, trace=tied_trace))), 'PASS')
    early = tr[:5] + tr[7:8] + [(asks[0], l) for _, l in tr[5:7]] + tr[8:]
    check(name + ' early disable at equal arrival', verdict(name, ctx(name, **dict(base, trace=early))), 'FAIL')
    late = tr + [(110, tr[1][1])]
    check(name + ' fourth request after disable', verdict(name, ctx(name, **dict(base, trace=late))), 'FAIL')
    foreign = [(100, tr[0][1].replace('port 1', 'port 2')),
               (102, tr[1][1].replace('dev 2', 'dev 3')),
               (102, tr[1][1].replace('port 1', 'port 2')),
               (102, tr[7][1].replace('dev 2', 'dev 3')),
               (102, tr[7][1].replace('port 1', 'port 2'))]
    check(name + ' ignores recovery of other hubs and ports', verdict(name, ctx(name, **dict(
        base, trace=tr[:3] + foreign + tr[3:]))), 'PASS')
    check(name + ' rejects a disable sequence out of order', verdict(name, ctx(name, **dict(
        base, trace=tr[:-1] + [(tr[-1][0], tr[-1][1][:-1] + str(int(not int(tr[-1][1][-1]))))]))), 'FAIL')
    for prop in ('ss-disable-accepted', 'ss-disable-rejected'):
        check(name + ' rig: unsampled ' + prop, verdict(name, ctx(name, **dict(
            base, samples=without_counter(hub, 'xhub3.' + prop)))), 'RIG')
    check(name + ' fail: fourth warm reset', verdict(name, ctx(name, **dict(
        base, trace=hub_trace(4, asks, rej)))), 'FAIL')
    check(name + ' fail: tight retry', verdict(name, ctx(name, **dict(
        base, trace=hub_trace(3, [104] * len(asks) + ([104.1] if rej == 0 else []), rej)))), 'FAIL')
    check(name + ' rig: halves not paired', verdict(name, ctx(name, **dict(base, lines=lines[1:]))), 'RIG')
    check(name + ' rig: first I/O', verdict(name, ctx(name, **dict(base, ok=()))), 'RIG')
    no_disable = ctx(name, **dict(base, trace=hub_trace(2, [], 0)))
    check(name + ' missing disable detail', detail(name, no_disable),
          'hub recovery gave only 2 warm resets and never reached SS.Disabled')
    check(name + ' missing disable verdict', verdict(name, no_disable), 'FAIL')
    if accepted:
        check(name + ' fail: no USB 2.0 I/O', verdict(name, ctx(name, **dict(base, ok=('ss',)))), 'FAIL')
    else:
        check(name + ' fail: a fourth send', verdict(name, ctx(name, **dict(
            base, trace=hub_trace(3, asks + [107], 4)))), 'FAIL')

name = 'x29ones'
def ones_samples(reads=60, writes=0):
    return series(95, 300, xh__portsc_ones_reads=step(205, 0, reads),
                  xh__portsc_ones_writes=step(206, 0, writes), xh__x_link_fails=step(100, 0, 4),
                  xh__x_link_disables=step(103), xh__x_link_fallbacks=step(104))


base = dict(lines=[(103, line('sent_usb2', '00000306')), (211, line('unreadable', '00000003'))],
            trace=root_trace(3), ok=('fb', 'back'), events=[(199, 'arm-request'), (200, 'arm')],
            samples=ones_samples())
check('x29ones pass', verdict(name, ctx(name, **base)), 'PASS')
check('x29ones fail: port written', verdict(name, ctx(name, **dict(
    base, samples=ones_samples(writes=1)))), 'FAIL')
check('x29ones fail: no recovery', verdict(name, ctx(name, **dict(base, lines=base['lines'][:1]))), 'FAIL')
check('x29ones fail: not back', verdict(name, ctx(name, **dict(base, ok=('fb',)))), 'FAIL')
missing = root_trace(3, False, False)
outcome('x29ones fail: no fallback first', name, ctx(name, **dict(
    base, trace=missing, samples=root_samples(missing), ok=('back',), events=[(199, 'arm-request')])),
    'FAIL', 'root never entered fallback')
outcome('x29ones fail: disable and move after request', name, ctx(name, **dict(
    base, events=[(102.5, 'arm-request'), (200, 'arm')])), 'FAIL', 'root never entered fallback')
outcome('x29ones fail: fallback without I/O', name, ctx(name, **dict(base, ok=('back',))),
        'FAIL', 'no USB 2.0 I/O after root fallback')
outcome('x29ones rig: fallback proved but arm missing', name, ctx(name, **dict(
    base, events=[(199, 'arm-request')])), 'RIG', 'the model was never armed')
check('x29ones rig: request at zero scopes the fallback evidence', verdict(name, ctx(name, **dict(
    base, events=[(0.0, 'arm-request'), (200, 'arm')]))), 'RIG')
check('x29ones rig: untimed recovery record', verdict(name, ctx(name, **dict(
    base, lines=base['lines'][:1] + [(None, base['lines'][1][1])]))), 'RIG')
check('x29ones rig: portsc-ones-writes unsampled', verdict(name, ctx(name, **dict(
    base, samples=without_counter(base['samples'], 'xh.portsc-ones-writes')))), 'RIG')
check('root movement recognized after an earlier autonomous move', C.root_moved(
    [(90, base['trace'][-1][1])] + base['trace']))
check('x29ones rig: never read', verdict(name, ctx(name, **dict(base, samples=ones_samples(reads=0)))), 'RIG')

# S98 must keep NT's product checks and distinguish missing 9x evidence.
for name in ('x29hub', 'x29hd1', 'x29hd3', 'x29ones', 'x29r1i', 'x29r0i'):
    check(name + ' selects 98 SE', '98se' in XL.BY_NAME[name]['systems'])

def s98_evidence(c):
    c.update(profile='98se', swap_queued=True, pci_match=True)
    c['checks'].update({'s98-test-image': 'PASS', 's98-test-bind': 'PASS'})


name = 'x29r1i'
trace = root_trace(3)
root9 = ctx(name, lines=[(103, line('sent_usb2', '00000306'))],
            trace=trace, ok=('stick',), samples=root_samples(trace))
s98_evidence(root9)
root9.update(serial_lines=[
    (110, 'E0 CHECK x29r1i-stick-write PASS'), (111, 'E0 CHECK x29r1i-stick-read PASS')])
check('98 SE missing driver enumeration is RIG', verdict(name, root9), 'RIG')
root9['lines'].append((106, line('enum7', '00000007')))
check('98 SE root trace, E9 and timed I/O pass', verdict(name, root9), 'PASS')
check('98 SE absent host readback is RIG',
      verdict(name, dict(root9, readback_present=False, readback=False)), 'RIG')
check('98 SE absent COM1 comparisons are RIG',
      verdict(name, dict(root9, checks={'s98-test-image': 'PASS', 's98-test-bind': 'PASS'})), 'RIG')
check('98 SE legacy file-only evidence is RIG',
      verdict(name, dict(root9, swap_queued=False, checks={name + '-driver': 'PASS'})), 'RIG')
check('98 SE current boot needs a prior cold swap handoff',
      verdict(name, dict(root9, swap_queued=False)), 'RIG')
check('98 SE swapped image on the wrong PCI controller is RIG',
      verdict(name, dict(root9, pci_match=False)), 'RIG')
for key in ('s98-test-image', 's98-test-bind'):
    for state in (None, 'FAIL'):
        check('98 SE swapped-image judge rejects %s %s' % (key, state),
              verdict(name, dict(root9, checks=dict(root9['checks'], **{key: state}))), 'RIG')
check('98 SE failed fixture before first leg is RIG',
      verdict(name, dict(profile='98se', begun=False)), 'RIG')
late_warm = trace[:]
warm = next(item for item in reversed(late_warm) if 'warm 1' in item[1])
late_warm.remove(warm)
disable = next(i for i, (_, record) in enumerate(late_warm) if 'link_disable' in record)
late_warm.insert(disable + 1, (late_warm[disable][0], warm[1]))
check('98 SE trace order rejects a warm after host disable in the same file sample',
      verdict(name, dict(root9, trace=late_warm)), 'FAIL')
root9['serial_lines'] = [(102, l) for _, l in root9['serial_lines']]
check('98 SE root rejects I/O before the move', verdict(name, root9), 'RIG')

name = 'x29r0i'
trace = root_trace(3, False, False)
control = ctx(name, lines=[(108, line('given_up', '00000003'))],
              trace=trace, samples=root_samples(trace))
s98_evidence(control)
check('98 SE root control passes without a drive letter', verdict(name, control), 'PASS')
check('98 SE root control needs the E9 give-up record',
      verdict(name, dict(control, lines=[(1, 'boot')])), 'RIG')

name = 'x29hd1'
hub9 = ctx(name, lines=[(90, line('hub_paired')), (106, line('hub_disabled', '00000101'))],
           trace=hub_trace(3, [104, 105], 1), ok=('ss', 'usb2'),
           samples=series(95, 140, xhub3__ss_flap_fails=step(101),
                          xhub3__ss_disable_rejected=step(104),
                          xhub3__ss_disable_accepted=step(105)))
s98_evidence(hub9)
hub9['xs']['events'] = [dict(t=100, what='arm', prop='x-link-fault', ok=True),
                        dict(t=108, what='migrate', port='8.1')]
hub9['serial_lines'] = [(95, 'E0 CHECK x29hd1-ss-write PASS'),
                        (96, 'E0 CHECK x29hd1-ss-read PASS'),
                        (120, 'E0 CHECK x29hd1-usb2-write PASS'),
                        (121, 'E0 CHECK x29hd1-usb2-read PASS')]
check('98 SE hub trace, retry and moved stick I/O pass', verdict(name, hub9), 'PASS')
check('98 SE unobserved migration I/O order is RIG',
      verdict(name, dict(hub9, serial_lines=hub9['serial_lines'][:2])), 'RIG')
check('98 SE hub migration must follow model acceptance', verdict(name, dict(hub9,
      xs=dict(hub9['xs'], events=[hub9['xs']['events'][0], dict(t=103, what='migrate', port='8.1')]))), 'RIG')
check('98 SE hub arm requires timed SS I/O', verdict(name, dict(hub9,
      serial_lines=[item for item in hub9['serial_lines'] if '-ss-' not in item[1]])), 'RIG')
name = 'x29hd3'
exhausted = ctx(name, lines=[(90, line('hub_paired'))] +
                [(t, line('hub_not_disabled', '00000101')) for t in (104, 105, 106)],
                trace=hub_trace(3, [104, 105, 106], 3), ok=('ss',),
                samples=series(95, 140, xhub3__ss_flap_fails=step(101),
                               xhub3__ss_disable_rejected=step(106, 0, 3),
                               xhub3__ss_disable_accepted=step(106, 0, 0)))
s98_evidence(exhausted)
exhausted['serial_lines'] = [(95, 'E0 CHECK x29hd3-ss-write PASS'),
                             (96, 'E0 CHECK x29hd3-ss-read PASS')]
exhausted['xs']['events'] = [dict(t=100, what='arm', prop='x-link-fault', ok=True),
                             dict(t=110, what='migrate', port='8.1')]
check('98 SE exhaustion rejects a host move', verdict(name, exhausted), 'RIG')
exhausted['xs']['events'].pop()
check('98 SE exhaustion with timed I/O and host readback passes', verdict(name, exhausted), 'PASS')
name = 'x29hd1'
check('98 SE retry ticks coalesced in a file sample are RIG',
      verdict(name, dict(hub9, trace=hub_trace(3, [104, 104], 1))), 'RIG')

name = 'x29ones'
ones9 = ctx(name, **base)
s98_evidence(ones9)
ones9['xs']['events'].extend([dict(t=200, what='arm', prop='x-portsc-ones', ok=True),
                             dict(t=250, what='plug-98se', ok=True)])
ones9['serial_lines'] = [(110, 'E0 CHECK x29ones-fb-write PASS'),
                         (111, 'E0 CHECK x29ones-fb-read PASS'),
                         (290, 'E0 CHECK x29ones-back-write PASS'),
                         (291, 'E0 CHECK x29ones-back-read PASS')]
check('98 SE all ones needs a confirmed removal before replug', verdict(name, ones9), 'RIG')
ones9['xs']['events'].insert(-1, dict(t=204, what='unplug-98se', ok=True))
check('98 SE all ones timelined recovery passes', verdict(name, ones9), 'PASS')
ones9['xs']['events'].pop()
check('98 SE all ones requires successful replug', verdict(name, ones9), 'RIG')

name = 's1stop'
s1 = [(100, 'SU PENDING stream=1 pipe=00000082'), (100.5, 'SU ARMSEEN value=011A0000 after-ms=0'),
      (116, 'SU ABORT sent stream=1')]
base = dict(lines=s1 + [(116.5, 'SU ABORT result abort-irp=C0000001 abort-usbd=80000800 abort-ms=12'),
                        (118, line('cycled', '00040003'))],
            ok=('stick',), events=[(101, 'react', dict(prop='x-stop-ep-fail', ok=True))],
            samples=series(95, 200, xh__stop_ep_failed=step(116, 0, 4)))
check('s1stop pass', verdict(name, ctx(name, **base)), 'PASS')
check('s1stop blocked', verdict(name, ctx(name, **dict(
    base, lines=s1 + [(156, 'SU ABORT STUCK waited-ms=40000')], ok=()))), 'FAIL-BLOCKED')
check('s1stop fail: abort succeeded', verdict(name, ctx(name, **dict(
    base, lines=s1 + [(116.5, 'SU ABORT result abort-irp=00000000 abort-usbd=00000000 abort-ms=3'),
                      (118, line('cycled'))]))), 'FAIL')
check('s1stop fail: slow abort', verdict(name, ctx(name, **dict(
    base, lines=s1 + [(130, 'SU ABORT result abort-irp=C0000001 abort-usbd=80000800 abort-ms=14000'),
                      (131, line('cycled'))]))), 'FAIL')
check('s1stop fail: no recovery', verdict(name, ctx(name, **dict(base, lines=base['lines'][:-1]))), 'FAIL')
check('s1stop fail: other device', verdict(name, ctx(name, **dict(base, ok=()))), 'FAIL')
check('s1stop rig: armed after the abort', verdict(name, ctx(name, **dict(
    base, events=[(120, 'react', dict(prop='x-stop-ep-fail', ok=True))]))), 'RIG')
check('s1stop rig: no stop failed', verdict(name, ctx(name, **dict(
    base, samples=series(95, 200, xh__stop_ep_failed=lambda t: 0)))), 'RIG')
check('s1stop rig: no IN parked', verdict(name, ctx(name, **dict(base, lines=s1[2:]))), 'RIG')
check('s1stop fail: a short transfer is not INTERNAL_HC_ERROR', verdict(name, ctx(name, **dict(
    base, lines=s1 + [(116.5, 'SU ABORT result abort-irp=C0000001 abort-usbd=80000900 abort-ms=12'),
                      (118, line('cycled'))]))), 'FAIL')
# The shakedown's line: rdcuxhci.sys's bytes inside s1uas.sys's line.
broken = ('rdcuxhci: hcd: cycSU ABORling port, lT result abocation=0000rt-irp=C00004'
          ' abort-usbd=800008001 abort-ms=93')
check('s1stop rig: result line broken by the other writer', verdict(name, ctx(name, **dict(
    base, lines=s1 + [(116.5, broken), (118, line('cycled'))]))), 'RIG')
check('s1stop rig: no result line but SU END after it', verdict(name, ctx(name, **dict(
    base, lines=s1 + [(117, 'rdcuxhci: transfers canSU ENcelled=00000001D'), (117.5, 'SU END'),
                      (118, line('cycled'))]))), 'RIG')
check('s1stop fail: no result and nothing after the abort', verdict(name, ctx(name, **dict(
    base, lines=s1 + [(118, line('cycled'))]))), 'FAIL')

# ------------------------------------------------------------ generic rules

registers = ('\nCPU#0\nEIP=F78D92AA CPL=0 HLT=0\nCS =0008\nCR0=80000011\n'
             '\nCPU#1\nRIP=FFFFF800018000FF CPL=0 HLT=0\nCS =0010\nCR0=80000011\n')
two_cpus = R.cpu_samples(registers, 2)
check('all processors summarized', two_cpus, {
    '0': 'CS=0008 EIP=F78D92AA CR0.PE=1 CPL=0 HLT=0',
    '1': 'CS=0010 RIP=FFFFF800018000FF CR0.PE=1 CPL=0 HLT=0'})
check('missing CPU invalidates a sample', R.cpu_samples(registers, 3), {})
frozen = [two_cpus] * 5
check('freeze counts', C.freeze(frozen), True)
check('halted CPU rules out freeze', C.freeze(frozen[:4] + [
    dict(two_cpus, **{'1': two_cpus['1'].replace('HLT=0', 'HLT=1')})]), False)
check('a moving CPU rules out freeze', C.freeze(frozen[:4] + [
    dict(two_cpus, **{'1': two_cpus['1'].replace('018000FF', '01900000')})]), False)
check('two samples are no freeze', C.freeze(frozen[:2]), False)
check('an unread CPU is no freeze', C.freeze(frozen[:4] + [{'0': two_cpus['0']}]), False)
check('register sampling exceeds scripted quiet windows', R.SILENT_S >= 420)
for name in ('x29hd1', 'x29hd3', 'x29ones', 'x29r0i', 'x29r1f', 'x29r1i', 'xl7keep'):
    unfinished = ctx(name, regs=frozen, ended=False)
    unfinished['xs']['regs_started'] = 450
    check(name + ' freeze without progress', 'FREEZE:' in detail(name, unfinished))
    for stream in ('serial_lines', 'lines'):
        progress = [(500, 'guest progressed')]
        check(name + ' freeze vetoed by later ' + stream, 'FREEZE:' in detail(name, dict(
            unfinished, **{stream: progress})), False)
    check(name + ' untimed debugcon does not prove progress', 'FREEZE:' in detail(name, dict(
        unfinished, lines=[(None, 'debugcon line with no sampled arrival')])))
    outcome(name + ' missing register-start timestamp is RIG', name, dict(
        unfinished, xs={'regs': frozen}), 'RIG', 'register sampling start not recorded')
    check(name + ' empty debugcon is RIG even with stable registers', verdict(name, dict(
        unfinished, lines=[])), 'RIG')
    check(name + ' end vetoes freeze', 'FREEZE:' in detail(name, dict(
        unfinished, serial=unfinished['serial'] + ['E0 LEG %s end' % name])), False)
check('not begun', C.judge('x2abort', dict(begun=False))['verdict'], 'NOT RUN')
check('no debugcon is RIG', verdict('xl7keep', dict(ctx('xl7keep'), lines=[])), 'RIG')
check('arrival times', C.arrivals('a\r\nbb\r\nc', [(1.0, 3), (2.0, 7), (3.0, 8)]),
      [(1.0, 'a'), (2.0, 'bb'), (3.0, 'c')])
check('arrival past the last sample', C.arrivals('a\nb\n', [(1.0, 2)]), [(1.0, 'a'), (None, 'b')])
check('trace with pid and time', C.trace_events([(1, '12@1700.5:usb_xhci_port_reset port 3, warm 1')],
                                                'usb_xhci_port_reset', r'warm 1'),
      [(1, 'port 3, warm 1')])

# ------------------------------------------------------------ G2 legs

def g2ctx(name, lines=(), report='', ok=('before', 'after'), samples=(), events=((100, 'arm'),),
          serial=(), serial_lines=(), trace=()):
    c = ctx(name, lines=lines, ok=ok, samples=samples, events=events, trace=trace, serial=serial)
    c['report'] = report
    c['serial_lines'] = list(serial_lines)
    return c


def rep(*notes, uas=None, fails=(), log_status=None, lost=0):
    """A made-up Tree report: driver log ring notes, the UAS counter line and
    failure records as src/tree/rdcu_tr_snap.c prints them."""
    t = ['RDC USB driver log', '  Level: 2 - notes', '', "  The controller's log, oldest first:"]
    if log_status:
        t.append('  ' + log_status)
    t += list(notes)
    if uas is not None:
        t.append('    sense 0, protocol 0, timeouts %d, aborts %d, LUN resets 0, port resets %d, busy 0' % uas)
    if fails:
        t.append('    failures: %d recorded, the last %d, oldest first' % (len(fails) + lost, len(fails)))
    elif uas is not None:
        t.append('    failures: none recorded')
    for event, cdb, sense in fails:
        for line in ('      at 12 s: %s, class driver, tag 3, CDB %s, 512 bytes, timeout 10 s' % (event, cdb),
                     '        SRB status 06h, SCSI status 02h, sense %s; slot state 0, transfers none' % sense):
            while len(line) > 79:
                comma = line.rfind(', ', 0, 79)
                if comma < 0:
                    break
                t.append(line[:comma + 1])
                line = ' ' * 10 + line[comma + 2:]
            t.append(line)
    return '\n'.join(t) + '\n'


def unified_report(log, tree=''):
    return ('RDC USB Tree 0.1.8.0 - report\r\nMade by: /report\r\n\r\n'
            'USB host controllers (1)\r\n========================\r\n'
            'Controller 1 of 1: QEMU xHCI\r\n' + log.replace('\n', '\r\n') +
            "Setup's log\r\n===========\r\nThe device tree\r\n===============\r\n"
            '      Driver log (rdcuxhci)\r\n'
            '          | The driver log is in the USB host controllers part above.\r\n' +
            tree.replace('\n', '\r\n') + 'End of the report.\r\n')


ctr = lambda **kw: series(95, 400, **kw)
for name, cc in (('g221ring', 0x03), ('g222hi', 0x03), ('g241s34', 0x22), ('g241s10', 0x0A)):
    good = dict(report=rep('tol.stream.halt=000103%02X' % cc), samples=ctr(xh__stream_orphan_events=step(110)))
    check(name + ' pass', verdict(name, g2ctx(name, **good)), 'PASS')
    nested = '      Driver log (rdcuxhci)\n' + ''.join(
        '          | ' + line + '\n' for line in good['report'].splitlines())
    check(name + ' legacy nested log', verdict(name, g2ctx(name, **dict(good, report=nested))), 'PASS')
    unified = unified_report(good['report'].replace('RDC USB driver log', 'rdcuxhci driver log'))
    check(name + ' unified log', verdict(name, g2ctx(name, **dict(good, report=unified))), 'PASS')
    check(name + ' incomplete unified report', verdict(name, g2ctx(name, **dict(
        good, report=unified.replace('End of the report.', 'End of the report. Incomplete: device tree.')))), 'RIG')
    check(name + ' tree text is not log evidence', verdict(name, g2ctx(name, **dict(
        good, report=unified_report(rep('xfer.error=00000003'), good['report'])))), 'FAIL')
    check(name + ' fail: cycled', verdict(name, g2ctx(name, lines=[(120, line('cycled', '00000401'))], **good)),
          'FAIL')
    check(name + ' fail: controller reset', verdict(name, g2ctx(name, lines=[(120, line('reset_req'))], **good)),
          'FAIL')
    check(name + ' fail: no drain note', verdict(name, g2ctx(name, **dict(good, report=rep('xfer.error=00000003')))),
          'FAIL')
    check(name + ' fail: I/O after', verdict(name, g2ctx(name, ok=('before',), **good)), 'FAIL')
    check(name + ' rig: no report', verdict(name, g2ctx(name, **dict(good, report=''))), 'RIG')
    check(name + ' rig: ring overwritten', verdict(name, g2ctx(name, **dict(
        good, report=rep('x=00000000', log_status='(older lines were given up to make room)')))),
          'RIG')
    check(name + ' rig: ring off', verdict(name, g2ctx(name, **dict(
        good, report=rep(log_status='(nothing is recorded at this level)')))), 'RIG')
    check(name + ' rig: recording on without readable log', verdict(name, g2ctx(name, **dict(
        good, report='  Recording:  on (RdcUsbLogVerbosity 4)\n'))), 'RIG')
    check(name + ' rig: log section absent', verdict(name, g2ctx(name, **dict(
        good, report='USB Tree report\n'))), 'RIG')
    check(name + ' rig: not fired', verdict(name, g2ctx(name, **dict(
        good, samples=ctr(xh__stream_orphan_events=lambda t: 0)))), 'RIG')
    check(name + ' rig: drive never worked', verdict(name, g2ctx(name, ok=('after',), **good)), 'RIG')

name = 'g241r10'
wrapped = '(older lines were given up to make room)'
correct_cycle = [(120, line('cycled', '00000401'))]
check('G2 fixture places exits before the end', g2ctx(name, serial=['E0 EXIT fixture 0'])['serial'][-2:],
      ['E0 EXIT fixture 0', 'E0 LEG g241r10 end'])
fired = ctr(xh__stream_orphan_events=step(110))
check('g241r10 known divergence', verdict(name, g2ctx(name, lines=[(120, line('cycled', '00000401'))],
                                                      report=rep('x=1'), samples=fired)), 'KNOWN-DIVERGENCE')
check('g241r10 fixed', verdict(name, g2ctx(name, report=rep('tol.stream.halt=0001070A'), samples=fired)), 'FIXED')
check('g241r10 fail: drained and cycled', verdict(name, g2ctx(
    name, lines=[(120, line('cycled', '00000401'))], report=rep('tol.stream.halt=0001070A'), samples=fired)), 'FAIL')
check('g241r10 fail: controller reset', verdict(name, g2ctx(
    name, lines=[(120, line('reset_req'))], report=rep('x=1'), samples=fired)), 'FAIL')
check('g241r10 rig: neither, no report', verdict(name, g2ctx(name, samples=fired)), 'RIG')
check('g241r10 rig: wrapped with a cycle', verdict(name, g2ctx(
    name, lines=correct_cycle, report=rep(log_status=wrapped), samples=fired)), 'RIG')
check('g241r10 rig: wrapped without a cycle', verdict(name, g2ctx(
    name, report=rep(log_status=wrapped), samples=fired)), 'RIG')
check('g241r10 rig: unreadable ring with a cycle', verdict(name, g2ctx(
    name, lines=correct_cycle, report='Recording:  off', samples=fired)), 'RIG')
check('g241r10 fail: wrong cycle reason', verdict(name, g2ctx(
    name, lines=[(120, line('cycled', '00000403'))], report=rep(), samples=fired)), 'FAIL')
check('g241r10 default expectation', XL.BY_NAME[name]['expected'], 'KNOWN-DIVERGENCE')

# G2 traces and report excerpts from the saved XP readings.
deq_hits = [(120 + i, 'usb_xhci_set_deq_failed slot 1 ep 3 stream %d, '
             'Context State Error, restarted 1, %d more' % (stream, 2 - i))
            for i, stream in enumerate((1, 1, 1))]
sib_hits = [
    (112, 'usb_uas_storejet_datahold dev 1, tag 0x14, data command 107 answered GOOD, data-in held'),
    (115, 'usb_xhci_stream_sibling_bad slot 1 ep 3 stream 1, dequeue 0x64ca4c0 moved to 0x64ca000, 0 more'),
]
name = 'g243deq'
deq = [(130, 'hcd: stream dequeue refused, cycling location=00000004')]
three = ctr(xh__set_deq_failed=step(120, 0, 3))
mixed = [(t, line.replace('stream 1,', 'stream 20,') if t > 120 else line)
         for t, line in deq_hits]
check('g243deq rig: the three refusals span two streams',
      verdict(name, g2ctx(name, lines=deq, samples=three, trace=mixed)), 'RIG')
check('g243deq pass', verdict(name, g2ctx(name, lines=deq, samples=three, trace=deq_hits)), 'PASS')
check('g243deq fail: no resend', verdict(name, g2ctx(
    name, lines=deq, samples=ctr(xh__set_deq_failed=step(120)), trace=deq_hits[:1])), 'FAIL')
for budget in ((0,), (2, 1, 0, 0)):
    hits = [(120 + i, 'usb_xhci_set_deq_failed slot 1 ep 3 stream 1, '
             'Context State Error, restarted 1, %d more' % left) for i, left in enumerate(budget)]
    check('g243deq fail: wrong refusal budget %r' % (budget,), verdict(name, g2ctx(
        name, lines=deq, samples=ctr(xh__set_deq_failed=step(120, 0, len(budget))), trace=hits)), 'FAIL')
check('g243deq fail: two cycles', verdict(name, g2ctx(
    name, lines=deq + [(140, deq[0][1])], samples=three, trace=deq_hits)), 'FAIL')
check('g243deq fail: controller reset', verdict(name, g2ctx(
    name, lines=deq + [(131, line('reset_req'))], samples=three, trace=deq_hits)), 'FAIL')
check('g243deq rig: no Set TR Dequeue',
      verdict(name, g2ctx(name, lines=deq, samples=ctr(xh__set_deq_failed=lambda t: 0))), 'RIG')
check('g243deq rig: aggregate counter without the target trace',
      verdict(name, g2ctx(name, lines=deq, samples=three)), 'RIG')

for name in ('g2612rp', 'g2612r0'):
    on = name == 'g2612rp'
    sib = ctr(xh__stream_sibling_bad=step(115), xsj__datahold_held=step(112))
    good = dict(lines=deq if on else [], samples=sib, trace=sib_hits,
                report=rep('cfg.deq.verify=00010315', 'cfg.deq.giveup=00010345') if on
                else rep('cfg.deq.verify=00010315'))
    wrong_target = dict(good, report=rep('cfg.deq.verify=00010725', 'cfg.deq.giveup=00010715') if on
                        else rep('cfg.deq.verify=00010725'))
    check(name + ' rig: the injection and the stopped check name different endpoints',
          verdict(name, g2ctx(name, **wrong_target)), 'RIG')
    resync = [(116, 'usb_xhci_ep_set_dequeue slotid 1, epid 3, streamid 1, ptr 0x64ca4c0')]
    check(name + ' rig: resync erased the legacy injection',
          verdict(name, g2ctx(name, **dict(good, trace=sib_hits + resync, report=rep()))), 'RIG')
    check(name + ' pass', verdict(name, g2ctx(name, **good)), 'PASS')
    check(name + ' rig: no sibling moved', verdict(name, g2ctx(name, **dict(
        good, samples=ctr(xh__stream_sibling_bad=lambda t: 0, xsj__datahold_held=step(112))))), 'RIG')
    check(name + ' rig: nothing held', verdict(name, g2ctx(name, **dict(
        good, samples=ctr(xh__stream_sibling_bad=step(115), xsj__datahold_held=lambda t: 0)))), 'RIG')
    check(name + ' rig: no report', verdict(name, g2ctx(name, **dict(good, report=''))), 'RIG')
    check(name + ' fail: controller reset', verdict(name, g2ctx(name, **dict(
        good, lines=list(good['lines']) + [(131, line('reset_req'))]))), 'FAIL')
    check(name + ' wrong dequeue reason', verdict(name, g2ctx(name, **dict(
        good, report=rep('cfg.deq.verify=00010313', 'cfg.deq.giveup=00010342') if on
        else rep('cfg.deq.verify=00010313')))), 'FAIL')
    if on:
        check(name + ' fail: no cycle', verdict(name, g2ctx(name, **dict(good, lines=[]))), 'FAIL')
        check(name + ' fail: no give-up note', verdict(name, g2ctx(name, **dict(
            good, report=rep('cfg.deq.verify=00010315')))), 'FAIL')
        check(name + ' fail: repeated generic cycles', verdict(name, g2ctx(name, **dict(
            good, lines=deq + correct_cycle * 2))), 'FAIL')
        check(name + ' fail: I/O after', verdict(name, g2ctx(name, ok=('before',), **good)), 'FAIL')
    else:
        check(name + ' fail: cycled with repair off', verdict(name, g2ctx(name, **dict(good, lines=deq))), 'FAIL')
        check(name + ' fail: given up with repair off', verdict(name, g2ctx(name, **dict(
            good, report=rep('cfg.deq.verify=00010315', 'cfg.deq.giveup=00010345')))), 'FAIL')
        check(name + ' fail: sibling not noted', verdict(name, g2ctx(name, **dict(good, report=rep('x=1')))),
              'FAIL')
        check(name + ' rig: verify survived a wrapped ring', verdict(name, g2ctx(name, **dict(
            good, report=rep('cfg.deq.verify=00010315', log_status=wrapped)))), 'RIG')
        check(name + ' fail: generic device cycle', verdict(name, g2ctx(name, **dict(
            good, lines=correct_cycle))), 'FAIL')
        check(name + ' pass without I/O after', verdict(name, g2ctx(name, ok=('before',), **good)), 'PASS')

for name, fast in (('g266abt', 1), ('g266can', 2)):
    ok_set = ['E0 EXIT %s-set 4' % name]
    held = ctr(xsj__datahold_held=step(120), xh__stop_ep_held=step(121))
    arm = [(90, 'replug', {'ok': True}), (100, 'arm')]
    if fast == 1:
        arm.append((101, 'arm', {'prop': 'inject-delay-at', 'ok': True}))
        failures = [('timed out', '28h', 'none')] * 2
        trace = [(120, 'usb_uas_tmf_abort_task dev 1, tag 0x9, task-tag 0x3'),
                 (120, 'usb_uas_response dev 1, tag 0x9, code 0x0')]
    else:
        failures = [('CHECK CONDITION', '28h', 'B/00/00')]
        trace = [(120, 'usb_uas_storejet_datahold dev 1, tag 0x3, data command 107 answered GOOD, data-in held'),
                 (121, 'usb_xhci_stop_ep_held slot 1 ep 3 trb 0x1110, 0 more to hold')]
    good = dict(report=rep(uas=(2, 1, 1), fails=failures + [
        ('device reset at once (RdcUsbUasFastReset)', '28h', 'none')]),
        serial=ok_set, samples=held, events=arm, trace=trace)
    fast_ctx = lambda **changes: g2ctx(name, **dict(dict(good, ok=('before', 'mid', 'after')), **changes))
    check(name + ' pass', verdict(name, fast_ctx()), 'PASS')
    check(name + ' rig: not set', verdict(name, fast_ctx(serial=['E0 EXIT %s-set 2' % name])), 'RIG')
    check(name + ' rig: replug failed', verdict(name, fast_ctx(events=[(90, 'replug', {'ok': False})])), 'RIG')
    check(name + ' rig: replug after arm', verdict(name, fast_ctx(
        events=[(100, 'arm'), (105, 'replug', {'ok': True})])), 'RIG')
    check(name + ' rig: not replugged', verdict(name, fast_ctx(events=[(100, 'arm')])), 'RIG')
    check(name + ' rig: a successful replug followed by another unplug', verdict(name, fast_ctx(
        events=[arm[0], (95, 'unplug', {'ok': True})] + arm[1:])), 'RIG')
    check(name + ' rig: no guest rebind', verdict(name, fast_ctx(ok=('before', 'after'))), 'RIG')
    check(name + ' rig: no report', verdict(name, fast_ctx(report='')), 'RIG')
    nofast = rep(uas=(2, 1, 1), fails=failures)
    check(name + ' missing FastReset record', verdict(name, fast_ctx(report=nofast)), 'RIG' if fast == 1 else 'FAIL')
    check(name + ' fail: I/O after', verdict(name, fast_ctx(ok=('before', 'mid'))), 'FAIL')
    check(name + ' rig: report with no UAS records section',
          verdict(name, fast_ctx(report=rep(log_status=wrapped))), 'RIG')
    check(name + ' rig: missing FastReset record in wrapped ring',
          verdict(name, fast_ctx(report=rep(uas=(2, 1, 1), fails=failures, lost=1))), 'RIG')
    if fast == 1:
        first, last = nofast.rsplit('at 12 s: timed out, class driver, tag 3', 1)
        window_report = first + 'at 22 s: timed out, class driver, tag 4' + last
        window = [(119, 'usb_xhci_xfer_start 0x123: slotid 1, epid 7, streamid 9')] + trace + [
            (121, 'usb_xhci_xfer_success 0x123: len 8'),
            (122, 'usb_uas_command dev 1, tag 0x4, lun 0, lun64 0x00000000-0x00000000'),
            (132, 'usb_uas_tmf_abort_task dev 1, tag 0x5, task-tag 0x4')]
        check(name + ' fails with the isolated second timeout proved',
              verdict(name, fast_ctx(report=window_report, trace=window)), 'FAIL')
        competing = [(123, 'usb_xhci_xfer_start 0x124: slotid 1, epid 7, streamid 6'),
                     (124, 'usb_xhci_xfer_success 0x124: len 16')]
        check(name + ' status traffic invalidates the window',
              verdict(name, fast_ctx(report=window_report, trace=window[:-1] + competing + window[-1:])), 'RIG')
        check(name + ' queued ABORT response does not prove delivery',
              verdict(name, fast_ctx(report=window_report, trace=window[:3] + window[4:])), 'RIG')
        check(name + ' rig: delay was never armed', verdict(name, fast_ctx(events=arm[:2])), 'RIG')
        check(name + ' rig: incidental timeout text', verdict(name, fast_ctx(
            report=rep('a timed out b timed out', uas=(2, 1, 1)))), 'RIG')
        check(name + ' rig: one timeout only', verdict(name, fast_ctx(
            report=rep(uas=(1, 1, 0), fails=[('timed out', '28h', 'none')]))), 'RIG')
        check(name + ' fail: unrelated TMF response', verdict(name, fast_ctx(
            trace=[trace[0], (120, trace[1][1].replace('0x9', '0xa'))])), 'FAIL')
        check(name + ' fail: delayed IUs time out but the guest never aborts', verdict(name, fast_ctx(
            report=rep(uas=(2, 0, 0), fails=failures), trace=[])), 'FAIL')
    else:
        check(name + ' rig: the legacy trace did not send CHECK CONDITION',
              verdict(name, fast_ctx(report=good['report'].replace('sense B/00/00', 'sense none'))), 'RIG')
        check(name + ' pass: explicit CHECK CONDITION in the trace', verdict(name, fast_ctx(
            trace=[(120, trace[0][1].replace('answered GOOD', 'answered CHECK CONDITION')), trace[1]],
            report=good['report'].replace('sense B/00/00', 'sense none'))), 'PASS')
        check(name + ' rig: Stop held on the wrong pipe', verdict(name, fast_ctx(
            trace=[trace[0], (121, trace[1][1].replace('ep 3', 'ep 4'))])), 'RIG')
        check(name + ' fail: only a pre-arm reset', verdict(name, fast_ctx(
            lines=[(99, line('reset_req'))], report=nofast)), 'FAIL')
        check(name + ' rig: the core recovered first', verdict(name, fast_ctx(
            lines=[(125, line('reset_req'))], report=nofast)), 'RIG')

g268gd_saved = "\n".join((
    '    in flight as one started: 1: 205 2: 11 3-4: 0 5-8: 0 9-16: 0 17+: 0',
    '    sense 2, protocol 0, timeouts 1, aborts 0, LUN resets 0, port resets 1,',
    '          busy 0',
    '    the size question since load: older bus 0, out of contract 0, failed 0',
    '    failures: 5 recorded, the last 5,',
    "              oldest first (at: the class driver's seconds):",
    '      at 141 s: device reset: the drive answered but its data never arrived,',
    '          class driver, tag 20, CDB 28h, 4096 bytes, timeout 10 s',
    '        SRB status 00h, SCSI status 00h, no sense; slot state 2,',
    '          transfers data final-IU-in data-posted',
))
g269st_saved = "\n".join((
    '    in flight as one started: 1: 169 2: 9 3-4: 0 5-8: 0 9-16: 0 17+: 0',
    '    sense 2, protocol 0, timeouts 4, aborts 0, LUN resets 0, port resets 3,',
    '          busy 0',
    '    the size question since load: older bus 0, out of contract 0, failed 0',
    '    failures: 14 recorded, the last 8,',
    "              oldest first (at: the class driver's seconds):",
    "      at 175 s: given up: the drive's data never arrived after 3 resets; until",
    '          it is replugged, class driver, tag 23, CDB 28h, 4096 bytes,',
    '          timeout 10 s',
    '        SRB status 00h, SCSI status 00h, no sense; slot state 2,',
))

name = 'g268gd'
final = rep(uas=(1, 0, 1), fails=[('device reset: the drive answered but its data never arrived', '28h', 'none')])
held = ctr(xsj__datahold_held=step(120))
check('g268gd pass: wrapped saved report', verdict(name, g2ctx(name, report=g268gd_saved, samples=held)), 'PASS')
check('g268gd pass', verdict(name, g2ctx(name, report=final, samples=held)), 'PASS')
check('g268gd rig: UAS records overwritten', verdict(name, g2ctx(name, report=rep(
    uas=(1, 0, 1), fails=[('timed out', '28h', 'none')], lost=1), samples=held)), 'RIG')
check('g268gd rig: controller log only', verdict(name, g2ctx(name, report=rep(log_status=wrapped),
                                                           samples=held)), 'RIG')
check('g268gd fail: no record', verdict(name, g2ctx(name, report=rep(uas=(1, 1, 1)), samples=held)), 'FAIL')
check('g268gd fail: given up', verdict(name, g2ctx(name, report=final + rep(fails=[(
    "given up: the drive's data never arrived after 3 resets; until it is replugged", '28h', 'none')]),
    samples=held)), 'FAIL')
check('g268gd rig: nothing held', verdict(name, g2ctx(name, report=final, samples=ctr(xsj__datahold_held=lambda t: 0))),
      'RIG')

for name in ('g269st', 'g269wr'):
    gone = rep(uas=(4, 0, 3), fails=[("given up: the drive's data never arrived after 3 resets; until it is "
                                      "replugged", '28h', 'none')])
    held4 = series(95, 400, xsj__datahold_held=lambda t: 0 if t < 120 else 1 if t < 160 else 2 if t < 200
                   else 3 if t < 240 else 4)
    writes = [(130 + 10 * i, 'E0 NOTE g269wr write ok %d' % i) for i in range(8)]
    holds = [(t, 'usb_uas_storejet_datahold dev 1, tag 0x3, data command %d answered GOOD, data-in held' % t)
             for t in (120, 160, 200, 240)]
    dataout = [(150, 'usb_xhci_xfer_start 0xbeef: slotid 1, epid 4, streamid 3'),
               (151, 'usb_xhci_xfer_success 0xbeef: len 512')]
    good = dict(report=gone, samples=held4, ok=('before',), serial=['E0 EXIT %s-read5 1' % name],
                serial_lines=writes, trace=sorted(holds + dataout))
    if name == 'g269st':
        check('g269st pass: wrapped saved report',
              verdict(name, g2ctx(name, **dict(good, report=g269st_saved))), 'PASS')
        check('g269st rig: wrapped saved report with no retained give-up',
              verdict(name, g2ctx(name, **dict(good, report=g269st_saved.replace('given up:', 'unknown:')))), 'RIG')
    check(name + ' pass', verdict(name, g2ctx(name, **good)), 'PASS')
    check(name + ' fail: no give-up', verdict(name, g2ctx(name, **dict(good, report=rep(uas=(4, 0, 3))))), 'FAIL')
    check(name + ' rig: UAS records overwritten', verdict(name, g2ctx(name, **dict(
        good, report=rep(uas=(4, 0, 3), fails=[('timed out', '28h', 'none')], lost=1)))), 'RIG')
    check(name + ' rig: copy never attempted', verdict(name, g2ctx(name, **dict(
        good, serial=['E0 EXIT %s-read5 nodrive' % name]))), 'RIG')
    check(name + ' fail: give-up after 2 resets', verdict(name, g2ctx(name, **dict(
        good, report=gone.replace('port resets 3', 'port resets 2')))), 'FAIL')
    check(name + ' fail: read after give-up', verdict(name, g2ctx(name, **dict(
        good, serial=['E0 EXIT %s-read5 0' % name]))), 'FAIL')
    check(name + ' rig: nothing held', verdict(name, g2ctx(name, **dict(
        good, samples=ctr(xsj__datahold_held=lambda t: 0)))), 'RIG')
    if name == 'g269wr':
        late = holds + [(t + 100, text) for t, text in dataout]
        check(name + ' deferred-write fixture is chronological', late, sorted(late))
        check(name + ' rig: only cached writes', verdict(name, g2ctx(name, **dict(good, trace=holds))), 'RIG')
        check(name + ' rig: no OUT bytes', verdict(name, g2ctx(name, **dict(
            good, trace=sorted(holds + [dataout[0], (151, dataout[1][1].replace('512', '0'))])))), 'RIG')
        check(name + ' rig: deferred write after fourth held read', verdict(name, g2ctx(name, **dict(
            good, trace=late))), 'RIG')

name = 'g2610at'
replay = rep(fails=[('answered here: the drive refused it before', '85h', '5/20/00')])
ata = ctr(xsj__ata_refused=step(110))
events = ((100, 'arm'), (130, 'mark'))
check('g2610at replay record is wrapped', '\n          ' in replay)
check('g2610at pass', verdict(name, g2ctx(name, report=replay, samples=ata, events=events)), 'PASS')
check('g2610at fail: repeat on the wire', verdict(name, g2ctx(name, report=replay, events=events, samples=ctr(
    xsj__ata_refused=lambda t: 0 if t < 110 else 1 if t < 140 else 2))), 'FAIL')
check('g2610at fail: replay not ATA', verdict(name, g2ctx(name, report=rep(fails=[(
    'answered here: the drive refused it before', '28h', '5/20/00')]), samples=ata, events=events)), 'FAIL')
check('g2610at rig: Windows sent none', verdict(name, g2ctx(name, report=replay, events=events, samples=ctr(
    xsj__ata_refused=lambda t: 0))), 'RIG')
check('g2610at rig: no repeat', verdict(name, g2ctx(name, report=rep(uas=(0, 0, 0)), samples=ata, events=events)),
      'RIG')
check('g2610at rig: first query unfinished', verdict(name, g2ctx(name, report=replay, samples=ata)), 'RIG')

# ------------------------------------------------------------ the table and the rig

check('names', len(XL.NAMES), 33)
for n in XL.NAMES:
    check('leg name ' + n, R.legs.NAME.fullmatch(n) is not None)
    check('registered ' + n, n in R.legs.LEGS and n in R.legs.ORDER)
    check('judge for ' + n, XL.BY_NAME[n]['steps'] in C.JUDGES)
check('brief names', sorted(XL.BRIEF), sorted([
    'x2-cmdage-abort', 'x2-cmdage-reset', 'x2-age-abort', 'x2-age-reset', 'x2-pollclock', 'x2-ppcsc', 'x2-noprc', 'xl7-strict',
    'x29-rootflap', 'x29-hubflap', 'x29-hubdisable', 'x29-ones', 's1-stopfail',
    'x22-orphan', 'x22-orphan-hi', 'x24-status', 'x24-status-ring', 'x24-setdeq', 'x26-sibling',
    'x26-fastreset', 'x26-final', 'x26-giveup', 'x26-ata', 'xsim-xl12']))
check('XL.12 queue alias', XL.names('xsim-xl12'), ['xl12'])
check('watchdog aliases select only the watchdog legs',
      XL.names('x2-cmdage-abort,x2-cmdage-reset'), ['x2abort', 'x2reset'])
check('age aliases select the experimental legs explicitly',
      XL.names('x2-age-abort,x2-age-reset'), ['x2ageab', 'x2agers'])
check('brief name expands', XL.names('x29-rootflap'), ['x29r1f', 'x29r0f', 'x29r1i', 'x29r0i'])
check('x98reg legs still registered', all(n in R.legs.LEGS for n in R.r98.xc.NAMES))
plan, skipped = R.legs.select(','.join(XL.NAMES), 'xp', {'qemu'})
check('s1stop needs s1uas', [n for n, _ in skipped], ['s1stop'])
plan, skipped = R.legs.select(','.join(XL.NAMES), 'xp', {'qemu', 's1uas'})
check('all on XP with s1uas', len(plan), 33)
plan, skipped = R.legs.select(','.join(XL.NAMES), '764', {'qemu', 's1uas'})
check('XP-only legs on 7 x64', [n for n, _ in skipped], ['s1stop', 'xl12'])
for n in XL.NAMES:
    for setting in XL.BY_NAME[n]['values']:
        check('reset deletes %s' % setting, '"%s"=-' % setting in R.legs.reset_reg())
check('s1 baseline written before its start', '"RdcUsbQemuInject"=dword:011a0000' in R.legs.leg_reg('s1stop', 'xp'))
check('fire value', XL.fire_value(XL.BY_NAME['x2abort']), 0x01150000)
check('fire file', 'dword:01150000' in XL.fire_reg(XL.BY_NAME['x2abort'], R.legs.KEY), True)
check('budget', XL.age_ms(60000), 87000)
check('ports', XL.xhci_device(XL.BY_NAME['x29r1i']), 'qemu-xhci,id=xh,p2=4,p3=4,x-link-fail=3:0:inactive')

# Every leg's controller, written out (not computed by the table's helper).
XHCI_WANT = {None: '%(p2)s',
             'x2abort': '%(p2)s', 'x2reset': '%(p2)s', 'x2ageab': '%(p2)s', 'x2agers': '%(p2)s',
             'x2pcfrz': '%(p2)s',
             'x2ppcsc': '%(p2)s', 'x2noprc': '%(p2)s', 'x2noprb': '%(p2)s',
             'xl7keep': 'qemu-xhci,id=xh,p2=4,p3=4,x-route-check=on,x-slot-strict=on,x-split-ports=on',
             'x29r1f': 'qemu-xhci,id=xh,p2=4,p3=4,x-link-fail=3:0:flap',
             'x29r0f': 'qemu-xhci,id=xh,p2=4,p3=4,x-link-fail=3:0:flap',
             'x29r1i': 'qemu-xhci,id=xh,p2=4,p3=4,x-link-fail=3:0:inactive',
             'x29r0i': 'qemu-xhci,id=xh,p2=4,p3=4,x-link-fail=3:0:inactive',
             'x29ones': 'qemu-xhci,id=xh,p2=4,p3=4,x-link-fail=3:0:inactive',
             'x29hub': '%(hub)s', 'x29hd1': '%(hub)s', 'x29hd3': '%(hub)s',
             's1stop': 'qemu-xhci,id=xh,p2=4,p3=4'}
for _n in XL.NAMES:
    if XL.BY_NAME[_n].get('g2'):
        XHCI_WANT[_n] = 'qemu-xhci,id=xh,p2=4,p3=4'
for _k in XHCI_WANT:
    XHCI_WANT[_k] = XHCI_WANT[_k] % dict(p2='qemu-xhci,id=xh,p2=4,p3=0', hub='qemu-xhci,id=xh,p2=4,p3=4,x-route-check=on,x-split-ports=on')
XHCI_WANT['xl12'] = 'qemu-xhci,id=xh,p2=4,p3=0'
check('xhci table covers every leg', sorted(k for k in XHCI_WANT if k), sorted(XL.NAMES))
rig = object.__new__(R.X98Sim)
rig.dir = os.path.join(tempfile.gettempdir(), 'x98sim-none')
rig.stick = os.path.join(rig.dir, 'stick.qcow2')
rig.p = {}
base_args = ['-device', 'qemu-xhci,id=xh,p2=4,p3=0', '-smp', '2', '-audiodev', 'none,id=e0snd']
for n in (None,) + XL.NAMES:
    rig.cur_leg = {'name': n, 'kind': 'xsim'} if n else None
    with patch.object(R.rm.Matrix, 'qemu_args', return_value=base_args[:-1] + [rig.audiodev('b9')]):
        got = rig.qemu_args('b9')
    leg = XL.BY_NAME.get(n)
    check('xhci string %s' % n, got[1], XHCI_WANT[n])
    expected_wav = ('wav,id=e0snd,path=%s,out.frequency=48000,out.channels=2,out.format=s16'
                    % os.path.join(rig.dir, 'audio-b9.wav'))
    check('WAV backend %s' % n, expected_wav in got, n == 'xl12')
    check('trace file %s' % n, ('-D' in got) == bool(leg))
    check('UAS present at boot only for S1 %s' % n, any(x.startswith('usb-uas,') for x in got), n == 's1stop')
    check('UAS backend for S1 and keep %s' % n, any(x.startswith('node-name=xsuas,') for x in got),
          n in ('s1stop', 'xl7keep'))
    check('hub only for hub legs %s' % n, any(x.startswith('usb-hub3') for x in got),
          n in ('x29hub', 'x29hd1', 'x29hd3', 'xl7keep'))
    check('stick at boot %s' % n, any(x.startswith('usb-storage') for x in got), n == 'x2noprb')
    check('one processor only for s1stop %s' % n, got[got.index('-smp') + 1], '1' if n == 's1stop' else '2')
    check('one -smp %s' % n, got.count('-smp'), 1)
for n in XL.NAMES:
    text = '\n'.join(XL.qmp_script(XL.BY_NAME[n]))
    for word in ('arm', 'clear', 'end'):
        for act in XL.BY_NAME[n].get(word, []):
            if act[0] == 'set_next':
                check('script %s %s next data command' % (n, word),
                      '%s <qom-get data-commands + 1>' % act[2] in text)
                continue
            check('script %s %s %s' % (n, word, act[2]),
                  ('on "E0 WANT xsim %s %s": qom-set %s %s' % (word, n, act[1], act[2])) in text)

with tempfile.TemporaryDirectory() as tmp:
    pkg = os.path.join(tmp, 'pkg')
    bins = os.path.join(tmp, 'bin')
    s1 = os.path.join(tmp, 's1')
    for d in (os.path.join(pkg, 'nt-x86'), os.path.join(bins, 'x86'), s1):
        os.makedirs(d)
    for path in (os.path.join(pkg, 'nt-x86', 'rdcuxhci.inf'), os.path.join(bins, 'x86', 'RDCUDEV.EXE'),
                 os.path.join(s1, 's1uas.sys'), os.path.join(s1, 's1uas.inf')):
        with open(path, 'wb') as f:
            f.write(b'fixture')
    a = argparse.Namespace(guest='xp', base='base', package=pkg, e0cm='e', work=os.path.join(tmp, 'w'),
                           port=48990, cdrom=None, qemu='qemu', layout=None, legs=','.join(XL.NAMES),
                           legs_only=True, flavour='qemu', rdcudev=bins, ftdi=None, dbgview=None,
                           ctllen=None, xhci98=None, s1uas=s1)
    rig = R.X98Sim(a)
    log = []
    rig.note = log.append
    medium = os.path.join(rig.dir, 'medium')
    os.makedirs(os.path.join(medium, 'E0DATA'))
    with open(os.path.join(medium, 'E0LEG.CMD'), 'wb') as f:
        f.write(b'@echo off\r\n')
    rig.prepare_install(medium)
    os.makedirs(os.path.join(rig.dir, 'stick-src'))
    with open(os.path.join(rig.dir, 'stick-src', 'TESTDATA.BIN'), 'wb') as f:
        f.write(b'fixture')
    fat = []

    def fake_image(qimg, src, path, disk_signature=None):
        with open(path, 'wb') as f:
            f.write(b'fixture')
        fat.append((path, disk_signature))

    tree_dir = os.path.join(medium, 'PKG', 'tools', 'rdcutree')
    os.makedirs(tree_dir)
    with open(os.path.join(tree_dir, 'RDCUTR64.EXE'), 'wb') as f:
        f.write(b'64-bit Tree fixture')
    with patch.object(R.q, 'make_fat_image', side_effect=fake_image):
        rig.prepare_legs(medium)
    check('G2 image hash logged', 'SHA-256 g2.qcow2: ' + R.q.sha256_file(rig.g2_image()) in log)
    check('G2 x64 Tree hash logged', 'SHA-256 RDCUTR64.EXE: ' +
          R.q.sha256_file(os.path.join(tree_dir, 'RDCUTR64.EXE')) in log)
    with tempfile.TemporaryDirectory() as second:
        other = os.path.join(second, 'medium')
        os.makedirs(os.path.join(other, 'E0DATA'))
        open(os.path.join(other, 'E0LEG.CMD'), 'wb').close()
        os.makedirs(os.path.join(second, 'stick-src'))
        shutil.copyfile(os.path.join(rig.dir, 'stick-src', 'TESTDATA.BIN'),
                        os.path.join(second, 'stick-src', 'TESTDATA.BIN'))
        try:
            with patch.object(R.r98.X98Reg, 'prepare_legs'), patch.object(R.q, 'make_fat_image', fake_image):
                no_tree = object.__new__(R.X98Sim)
                no_tree.__dict__.update(a=argparse.Namespace(guest='764'), dir=second,
                                        plan=[{'name': 'g266abt'}], qimg='qimg', note=log.append)
                no_tree.prepare_legs(other)
            missing_tree_ok = os.path.isfile(os.path.join(other, 'XATA.VBS'))
        except FileNotFoundError:
            missing_tree_ok = False
        check('G2 764 without optional x64 Tree still prepares', missing_tree_ok)
    check('FAT drive images made', [os.path.basename(x) for x, _ in fat[:2]], ['g2.qcow2', 'uas.qcow2'])
    check('each drive image has its own signature', [s for _, s in fat[:2]], [R.G2_SIGNATURE, R.UAS_SIGNATURE])
    g2src = os.listdir(os.path.join(rig.dir, 'g2-src'))
    check('G2 drive files', sorted(g2src), ['TESTDATA.BIN'] + ['XREAD%d.BIN' % i for i in range(1, R.G2_READS + 1)])
    for f in ('XATA.VBS', 'XSWR.CMD'):
        check('G2 guest file ' + f, os.path.isfile(os.path.join(medium, f)))
    with open(os.path.join(medium, 'E0LEG.CMD'), 'rb') as f:
        leg_cmd = f.read()
    check('guest steps appended', b':lk-xsim' in leg_cmd and b':xs-s1stop' in leg_cmd)
    guest = leg_cmd.decode('ascii').replace('\r\n', '\n')
    ppcsc = guest.split(':xs-x2ppcsc\n', 1)[1].split('rem x2noprc:', 1)[0]
    check('PP fixture uses root port 1', XL.stick_port(XL.BY_NAME['x2ppcsc']), '1')
    check('guest gates controller stop on a quiesced storage devnode',
          'problem = 22 (not started)' in ppcsc and 'goto xs-ppcsc-enable\ncall :xsw arm' in ppcsc)
    check('guest keeps storage attached and restores its devnode',
          'unplug' not in ppcsc and ':xs-ppcsc-enable\n"%XFIXTOOL%" enable' in ppcsc)
    check('failed controller stop is remembered through fixture cleanup',
          'set "XSTOP=%XCMEXIT%"\nif not "%XSTOP%"=="0" goto xs-ppcsc-enable' in ppcsc
          and 'if not "%XSTOP%"=="0" goto xs-ppcsc-report' in ppcsc.split(':xs-ppcsc-enable\n')[1]
          .split('call :stick %XLN%-after')[0])
    check('PP stop and restore use the x86 CM fallback when the native tool is missing',
          'set "XFIXTOOL=%XT%"\nif not exist "%XT%"' in ppcsc and 'set "XFIXTOOL=%XCM%"' in ppcsc
          and '"%XFIXTOOL%" disable' in ppcsc and '"%XFIXTOOL%" enable' in ppcsc
          and '"%XCM%" tree' in ppcsc and 'problem=22 |' in ppcsc)
    keep_cmd = guest.split(':xs-xl7keep\n', 1)[1].split('rem x29r:', 1)[0]
    check('guest stages the UAS INF before attachment',
          keep_cmd.index('XUAS.VBS" stage') < keep_cmd.index('call :xsw attach')
          < keep_cmd.index('XUAS.VBS" start'))
    check('guest checks driver and I/O before arming',
          keep_cmd.index('started PASS') < keep_cmd.index('call :stick %XLN%-before')
          < keep_cmd.index('call :xsw arm'))
    check('UAS fixture script is on the medium', os.path.isfile(os.path.join(medium, 'XUAS.VBS')))
    with open(os.path.join(medium, 'XUAS.VBS'), encoding='ascii') as f:
        uas = f.read()
    timeout = uas.split('If update.Status = 0 Then\n', 1)[1].split('End If', 1)[0]
    check('UAS update timeout reaches Fail directly after termination',
          'update.Terminate\n        Fail ' in timeout and 'ReadAll' not in timeout)
    check('keep always sends the host end', keep_cmd.count('goto xs-keep-end') == 2 and
          ':xs-keep-end\ncall :xsw end' in keep_cmd)
    ones_cmd = guest.split(':xs-x29ones\n', 1)[1].split('rem s1stop:', 1)[0]
    check('ones clears even if the first stick check finds no drive',
          'goto xs-ones-end' in ones_cmd and ':xs-ones-end\ncall :xsw end' in ones_cmd)
    check('G2 setup clears stale variables', ':g2up\nset "XS="\nset "XTREE="' in guest)
    check('every G2 caller gates on setup', guest.count('call :g2up\nif errorlevel 1 goto xs-g2-end') == 4)
    check('G2 FastReset verifies the Tree before setting', 'if not exist "%XTREE%" goto xs-g2-end\n"%XTREE%" /set'
          in guest)
    check('G2 early return shares the host end', ':xs-g2-end\ncall :xsw end' in guest)
    for n in XL.NAMES:
        check('guest label for ' + n, (':xs-%s\r\n' % n).encode('ascii') in leg_cmd)
    for n in ('x2abort', 'x2reset', 'x2ageab', 'x2agers', 'x2pcfrz'):
        check('fire file ' + n, os.path.isfile(os.path.join(medium, 'E0DATA', 'F-%s.REG' % n)))
    check('s1uas on the medium', os.path.isfile(os.path.join(medium, 'S1', 's1uas.sys')))
    check('uas image', os.path.getsize(rig.uas_image()), R.UAS_MIB << 20)
    check('every leg planned', [x['name'] for x in rig.plan], list(XL.NAMES))

    # The saved-reading path end to end on one made-up start.
    folder = os.path.join(tmp, 'reading')
    os.makedirs(folder)
    dbg = ('hcd: link keep, location/why=00050000\r\n'
           'hcd: reset port done, endpoint mask=0000003C\r\n').encode('ascii')
    with open(os.path.join(folder, 'debugcon-b3.log'), 'wb') as f:
        f.write(dbg)
    trace = b'usb_xhci_slot_reset slotid 1\nusb_xhci_slot_address slotid 1, port 4.1\n'
    with open(os.path.join(folder, 'trace-b3.log'), 'wb') as f:
        f.write(trace)
    with open(os.path.join(folder, 'serial-b3.log'), 'wb') as f:
        f.write(('\r\n'.join(['E0 LEG xl7keep begin xsim 01 -', 'E0 EXIT xl7keep-stage 0',
                              'E0 EXIT xl7keep-update 0', 'E0 CHECK xl7keep-started PASS'] +
                             ['E0 CHECK xl7keep-%s-%s PASS' % (k, d) for k in ('before', 'after')
                              for d in ('write', 'read')] + ['E0 LEG xl7keep end', '']).encode('ascii')))
    xs = dict(samples=[dict(t=5.0, c={'xh.slot-strict-refused': 0, 'xhub3.x-link-faults': 1})],
              events=[dict(t=0.25, what='attach-uas', ok=True), dict(t=0.5, what='arm')],
              sizes=dict(dbg=[[1.0, len(dbg)]], trace=[[1.5, len(trace)]]))
    with open(os.path.join(folder, 'xsim-b3.json'), 'w') as f:
        json.dump(xs, f)
    rec = dict(legs=[dict(name='xl7keep', kind='xsim', nn='01', arg='-')], leg_boots={'xl7keep': 'b3'})
    with open(os.path.join(folder, 'result.json'), 'w') as f:
        json.dump(rec, f)
    with contextlib.redirect_stdout(io.StringIO()):
        check('saved reading passes', R.check(folder), 0)
        for hub_name in ('x29hub', 'x29hd1', 'x29hd3'):
            with open(os.path.join(folder, 'result.json'), 'w') as f:
                json.dump(dict(legs=[dict(name=hub_name)], leg_boots={hub_name: 'b3'}), f)
            with patch.object(C, 'judge', return_value=dict(name=hub_name, brief='hub', verdict='FAIL', detail=[])):
                check(hub_name + ' unexpected FAIL exits two', R.check(folder), 2)
                check(hub_name + ' override to FAIL exits zero', R.check(folder, hub_name + '=FAIL'), 0)
            with patch.object(C, 'judge', return_value=dict(name=hub_name, brief='hub', verdict='PASS', detail=[])):
                check(hub_name + ' expected PASS exits zero', R.check(folder), 0)
            with patch.object(C, 'judge', return_value=dict(name=hub_name, brief='hub', verdict='RIG', detail=[])):
                check(hub_name + ' missing evidence exits four', R.check(folder), 4)
        with open(os.path.join(folder, 'result.json'), 'w') as f:
            json.dump(rec, f)
        xs['samples'][0]['c']['xh.slot-strict-refused'] = 1
        with open(os.path.join(folder, 'xsim-b3.json'), 'w') as f:
            json.dump(xs, f)
        check('saved reading: a refusal fails', R.check(folder), 2)
        rec['leg_boots'] = {}
        with open(os.path.join(folder, 'result.json'), 'w') as f:
            json.dump(rec, f)
        check('selected but not begun is not a pass', R.check(folder), 4)
        check('expected verdict', R.check(folder, 'xl7keep=NOT RUN'), 0)
    check('check.txt CRLF', b'\r\n' in open(os.path.join(folder, 'check.txt'), 'rb').read())

# The sampler's reactions, with QMP replaced.
calls = []


class Stub(object):
    qmp = 1
    dir = tempfile.gettempdir()
    leg_begun = leg_ended = False


with patch.object(R.q, 'qmp', side_effect=lambda port, cmd, args=None, **kw: calls.append((cmd, args)) or 0):
    s = R.Sampler(Stub(), 'b1', XL.BY_NAME['x29ones'], None)
    check('ones does not arm without fallback', s.can_arm(), False)
    s.checks.update({'x29ones-fb-write': 'PASS', 'x29ones-fb-read': 'PASS'})
    with patch.object(R, '_read', return_value='\n'.join(line for _, line in root_trace(3))):
        check('ones arms after disable, move and I/O', s.can_arm())
    with patch.object(R, '_read', return_value='\n'.join(line for _, line in root_trace(3, False, True))):
        check('ones does not arm for an autonomous move', s.can_arm(), False)
    s.react({})
    check('no reaction before the arm', calls, [])
    s.rec['events'].append(dict(t=time.time(), what='arm'))
    s.rec['dbg_at_arm'] = 0
    s.text = 'hcd: PORTSC unreadable, recovery, port=00000003\r\n'
    s.react({})
    check('debugcon reaction waits for its delay', calls, [])
    s.pending = [(0, acts) for _, acts in s.pending]
    s.react({})
    check('ones cleared on the recovery line', calls[-1], ('qom-set', {
        'path': XL.XH, 'property': 'x-portsc-ones', 'value': 0}))
    n = len(calls)
    s.react({})
    check('a reaction fires once', len(calls), n)
    s = R.Sampler(Stub(), 'b1', XL.BY_NAME['s1stop'], None)
    s.text = 'SU PENDING stream=1 pipe=00000082\r\n'
    s.react({})
    check('s1 armed on the parked IN', calls[-1][1]['value'], '4:streams')

plug = Mock(qmp=1, stick='stick.qcow2', plugged=set())
with patch.object(R.q, 'qmp', side_effect=[{}, {'error': 'add failed'}, {}, {}]), patch.object(R.time, 'sleep'):
    check('failed device_add is reported', R.X98Sim.plug_at(plug, 'stick', '4.1'), False)
    check('failed device_add leaves the port eligible for retry', plug.plugged, set())
    check('retried device_add succeeds', R.X98Sim.plug_at(plug, 'stick', '4.1'), True)
    check('only successful device_add is tracked', plug.plugged, {'stick'})
worker = Mock()
owner = Mock(sampler=worker)
R.X98Sim.stop_sampler(owner)
check('stop waits for sampler final save', worker.join.call_args.args, ())
check('stop signals sampler before joining', worker.mock_calls, [call.stop.set(), call.join()])
check('stop releases completed sampler', owner.sampler, None)

fast_sampler = R.Sampler(Mock(qmp=1), 'b1', XL.BY_NAME['g266abt'], None)
check('fast reset waits for verified replug and guest I/O', fast_sampler.can_arm(), False)
fast_sampler.rec['events'].append(dict(t=time.time(), what='replug', ok=True))
check('fast reset waits for guest I/O after replug', fast_sampler.can_arm(), False)
fast_sampler.checks.update({'g266abt-mid-write': 'PASS', 'g266abt-mid-read': 'PASS'})
check('fast reset can arm after the mid probe', fast_sampler.can_arm())
with patch.object(R, 'delete_qmp_device'):
    fast_sampler.act(fast_sampler.leg['unplug'], 'unplug')
check('fast reset does not arm from a stale replug', fast_sampler.can_arm(), False)
fast_sampler.rec['events'].append(dict(t=time.time(), what='replug', ok=True))
check('fast reset requires fresh mid I/O after a second replug', fast_sampler.can_arm(), False)
with patch.object(R, 'delete_qmp_device', side_effect=R.q.QmpError('missing current deletion')):
    fast_sampler.act(fast_sampler.leg['unplug'], 'unplug')
check('failed deletion cannot reuse an older deletion event', fast_sampler.storejet_deleted(), False)
check('fast reset delay has a runtime arm', bool(XL.BY_NAME['g266abt']['arm']))
with open(os.path.join(HERE, 'guest', 'XSIM.CMD'), encoding='ascii') as f:
    fast_steps = f.read().split(':xs-g266can\n', 1)[1].split('rem g2stick:', 1)[0]
check('guest reports a failed mid probe before leaving',
      'if not defined XS goto xs-g2-rebind-failed' in fast_steps.split('call :xsw arm', 1)[0]
      and ':xs-g2-rebind-failed\n>COM1 echo E0 RIG' in fast_steps)
with open(os.path.join(HERE, 'guest', 'XSIM.CMD'), encoding='ascii') as f:
    xsim_text = f.read()
check('report waits end on the end line, not on a readable file',
      all('findstr /b /c:"End of the report." %XL%\\' + n + '.TXT' in xsim_text for n in ('XSREP', 'G2REP'))
      and 'type %XL%\\XSREP.TXT' not in xsim_text and 'type %XL%\\G2REP.TXT' not in xsim_text)
check('guest observes disappearance before asking for replug',
      fast_steps.index('call :xsw unplug') < fast_steps.index('call :gone') < fast_steps.index('call :xsw replug'))
check('replug script waits for the removal event',
      'DEVICE_DELETED' in '\n'.join(XL.qmp_script(XL.BY_NAME['g266abt'])))

# A delete event can precede its command reply; unrelated deletions do not release xsj.
for replies in (
    [b'{"return":{}}', b'{"event":"DEVICE_DELETED","data":{"device":"other"}}',
     b'{"event":"DEVICE_DELETED","data":{"device":"xsj"}}'],
    [b'{"event":"DEVICE_DELETED","data":{"path":"/machine/peripheral/xsj"}}', b'{"return":{}}'],
):
    stream = Mock()
    stream.readline.side_effect = [b'{"QMP":{}}', b'{"return":{}}', *replies]
    sock = Mock()
    sock.__enter__ = Mock(return_value=sock)
    sock.__exit__ = Mock(return_value=False)
    sock.makefile.return_value = contextlib.nullcontext(stream)
    with patch.object(R.socket, 'create_connection', return_value=sock):
        R.delete_qmp_device(1, 'xsj')
    check('delete waits for the matching event and reply', stream.readline.call_count, 2 + len(replies))
    check('delete sent after QMP capabilities', [json.loads(c.args[0]) for c in stream.write.call_args_list],
          [{'execute': 'qmp_capabilities'}, {'execute': 'device_del', 'arguments': {'id': 'xsj'}}])

stream.readline.side_effect = [b'{"QMP":{}}', b'{"return":{}}', b'{"return":{}}', TimeoutError()]
with patch.object(R.socket, 'create_connection', return_value=sock):
    try:
        R.delete_qmp_device(1, 'xsj')
    except R.q.QmpError as exc:
        check('delete reports its missing event', 'waiting for xsj DEVICE_DELETED' in str(exc))
    else:
        check('delete reports its missing event', False)

fast_rig = Mock(qmp=1)
fast_rig.xleg.return_value = XL.BY_NAME['g266abt']
fast_rig.storejet_args.side_effect = lambda leg, props: R.X98Sim.storejet_args(fast_rig, leg, props)
fast_rig.replug_storejet.side_effect = lambda props: R.X98Sim.replug_storejet(fast_rig, props)
fast_sampler = R.Sampler(fast_rig, 'b1', XL.BY_NAME['g266abt'], None)
fast_sampler.act(fast_sampler.leg['replug'], 'replug')
check('replug without DEVICE_DELETED never adds a new device', fast_rig.replug_storejet.call_count, 0)
ops = []
with patch.object(R, 'delete_qmp_device', side_effect=lambda *_: ops.append('DEVICE_DELETED')), patch.object(
    R.q, 'qmp', side_effect=lambda _, op, args, **kw: ops.append((op, args)) or (True if len(ops) == 5 else False)
):
    fast_sampler.act(fast_sampler.leg['unplug'], 'unplug')
    fast_sampler.act(fast_sampler.leg['replug'], 'replug')
attach = {'path': XL.SJ, 'property': 'attached'}
check('replug waits and re-attaches the original StoreJet', ops, [
    'DEVICE_DELETED', ('device_add', {'id': 'xsj', 'bus': 'xh.0', 'port': '4', 'drive': 'xsjd',
                                     'serial': R.SJ_SERIAL, 'commandlog': True, 'driver': 'usb-uas-storejet',
                                     'inject-delay-count': 2, 'inject-delay-ms': 70000}),
    ('qom-get', attach), ('qom-set', dict(attach, value=True)), ('qom-get', attach),
])
with patch.object(R, 'delete_qmp_device'), patch.object(R.q, 'qmp', side_effect=[{}, False, {}, False]):
    fast_sampler.act(fast_sampler.leg['unplug'], 'unplug')
    fast_sampler.act(fast_sampler.leg['replug'], 'replug')
check('a detached StoreJet records a failed replug', fast_sampler.rec['events'][-1]['ok'], False)
# The guest WANT line records a bare request marker before each action (r7: the
# replug marker hid the completed unplug and the rig refused every replug).
marks = [dict(what='unplug', t=1), dict(what='unplug', ok=True, error=None, t=2), dict(what='replug', t=3)]
check('a bare replug request does not hide the completed unplug', C.storejet_last_action(marks), 'unplug')
check('a failed unplug is not a completed one',
      C.storejet_last_action(marks[:1] + [dict(what='unplug', ok=False, t=2), dict(what='replug', t=3)]), None)
check('a completed replug after its request marker', C.storejet_last_action(
      marks + [dict(what='replug', ok=True, t=4), dict(what='arm-request', t=5)]), 'replug')
check('a detached StoreJet emits RIG', fast_rig.note.call_args.args[0].startswith('RIG g266abt:'))
with patch.object(R.q, 'qmp', side_effect=[137, {}]) as qmp:
    fast_sampler.act(fast_sampler.leg['arm'], 'arm')
check('delay starts with the next data command after the mid probe', qmp.call_args.args[2],
      {'path': XL.SJ, 'property': 'inject-delay-at', 'value': 138})
check('successful delay arming is recorded', fast_sampler.rec['events'][-1]['ok'])

keep_rig = object.__new__(R.X98Sim)
keep_rig.qmp = 1234
keep_rig.note = Mock()
keep_rig.sampler = Mock()
with patch.object(R.q, 'qmp', side_effect=[{}, {}, False, {}, True]) as qmp:
    keep_rig.attach_uas(XL.BY_NAME['xl7keep'])
    check('UAS attaches only after its disk is installed', [call.args[1] for call in qmp.call_args_list],
          ['device_add', 'device_add', 'qom-get', 'qom-set', 'qom-get'])
    check('UAS hotplugs at 4.1', qmp.call_args_list[0].args[2]['port'], '4.1')
    check('UAS disk uses the prepared backend', qmp.call_args_list[1].args[2]['drive'], 'xsuas')
    check('UAS attaches with readback', keep_rig.sampler.event.call_args.kwargs, {'ok': True})
with patch.object(R.q, 'qmp', side_effect=R.q.QmpError('port unavailable')):
    keep_rig.attach_uas(XL.BY_NAME['xl7keep'])
    check('UAS reports an attach error', keep_rig.sampler.event.call_args.kwargs,
          {'ok': False, 'error': 'port unavailable'})

with patch.object(R.q, 'qmp', side_effect=ValueError('invalid JSON')):
    try:
        keep_rig.attach_uas(XL.BY_NAME['xl7keep'])
    except ValueError:
        check('UAS reports malformed QMP JSON', False)
    else:
        check('UAS reports malformed QMP JSON', keep_rig.sampler.event.call_args.kwargs,
              {'ok': False, 'error': 'invalid JSON'})
with patch.object(R.q, 'qmp', side_effect=[{}, R.q.QmpError('LUN add refused'), {}, {}, True]) as qmp, \
        patch.object(R, 'delete_qmp_device') as delete:
    keep_rig.attach_uas(XL.BY_NAME['xl7keep'])
    check('UAS waits for partial fixture deletion before retry', delete.call_args, call(1234, 'xsuas'))
    check('UAS retries the full attachment', [c.args[1] for c in qmp.call_args_list],
          ['device_add', 'device_add', 'device_add', 'device_add', 'qom-get'])
    check('UAS records success after cleanup and retry', keep_rig.sampler.event.call_args.kwargs, {'ok': True})

with patch.object(R.q, 'qmp', side_effect=[{}, R.q.QmpError('LUN add refused')]) as qmp, \
        patch.object(R, 'delete_qmp_device', side_effect=R.q.QmpError('device remained attached')):
    keep_rig.attach_uas(XL.BY_NAME['xl7keep'])
    check('UAS does not retry before confirmed removal', qmp.call_count, 2)
    check('UAS records the failure to remove the partial fixture', keep_rig.sampler.event.call_args.kwargs,
          {'ok': False, 'error': 'LUN add refused, partial fixture removal failed: device remained attached'})

keep_sampler = R.Sampler(Stub(), 'b1', XL.BY_NAME['xl7keep'], None)
keep_sampler.checks.update({'xl7keep-before-write': 'PASS', 'xl7keep-before-read': 'PASS'})
keep_sampler.exits['xl7keep-update'] = '2'
check('keep does not arm on a failed UAS update', keep_sampler.can_arm(), False)
keep_sampler.exits['xl7keep-update'] = '0'
check('keep requires a started rdcuas devnode', keep_sampler.can_arm(), False)
keep_sampler.checks['xl7keep-started'] = 'PASS'
check('keep does not arm without staging and attachment', keep_sampler.can_arm(), False)
keep_sampler.exits['xl7keep-stage'] = '0'
check('keep does not arm without successful attachment', keep_sampler.can_arm(), False)
keep_sampler.event('attach-uas', ok=True)
check('keep arms with verified fixture and I/O', keep_sampler.can_arm())
keep_sampler.checks['xl7keep-before-read'] = 'FAIL'
check('keep does not arm when I/O fails', keep_sampler.can_arm(), False)

root_sampler = R.Sampler(Stub(), 'b1', XL.BY_NAME['x29r0i'], None)
with patch.object(R.q, 'qmp', return_value=4) as get:
    counts = root_sampler.sample()
    check('root counters read on the xHCI child', [call.args[2]['path'] for call in get.call_args_list],
          [XL.XH_CORE] * 3)
    check('root counter keys keep the PCI name', counts['xh.x-link-fails'], 4)
with patch.object(R.q, 'qmp', side_effect=[{'error': 'missing'}, 4] * 3) as get:
    counts = root_sampler.sample()
    check('root counters fall back to the PCI aliases', [call.args[2]['path'] for call in get.call_args_list],
          [XL.XH_CORE, XL.XH] * 3)
    check('root counter value from the PCI alias', counts['xh.x-link-fails'], 4)

with tempfile.TemporaryDirectory() as work:
    a = argparse.Namespace(guest='98se', work=work, layout=None, port=47400, qemu='qemu',
                           package=os.path.join(work, 'qemu'), base='base.qcow2', cdrom='win98se.iso',
                           release_package=os.path.join(work, 'release'), storage_9x=os.path.join(work, 'bot'),
                           legs='x29ones,x29hd1,x29hd3')
    def package(folder, marker):
        for name in ('98-me', 'nt-x86', 'tools/rdcuinst'):
            os.makedirs(os.path.join(folder, name))
        for name in ('nt-x86/rdcuxhci.inf', 'nt-x86/rdcuxhci.sys', 'tools/rdcuinst/RDCUINST.EXE',
                     '98-me/rdcuxhci.inf', 'PACKAGE.TXT'):
            R.Path(folder, name).write_bytes(b'fixture')
        R.Path(folder, '98-me', 'rdcuxhci.sys').write_bytes(b'RDCUXHCI_FLAVOUR_' + marker + b'\x00')

    package(a.package, b'QEMU')
    package(a.release_package, b'RELEASE')
    R.check_98se_packages(a.package, a.release_package)
    for release, reason in ((a.package, 'RELEASE marker'), (a.release_package, 'INF identities differ')):
        inf = R.Path(a.release_package, '98-me', 'rdcuxhci.inf')
        inf.write_bytes(b'other INF')
        try:
            R.check_98se_packages(a.package, release)
        except ValueError as exc:
            check('98 SE rejects ' + reason, reason in str(exc))
        else:
            check('98 SE rejects ' + reason, False)
        inf.write_bytes(b'fixture')
    os.mkdir(a.storage_9x)
    for name in R.BOT_FILES:
        R.Path(a.storage_9x, name).write_bytes(b'BOT/IOS')
    rig = R.X98Sim(a)
    rig.note = lambda msg: None
    rig.disk = os.path.join(rig.dir, 'disk.qcow2')
    rig.medium = os.path.join(rig.dir, 'medium')
    os.makedirs(os.path.join(rig.medium, 'E0DATA'))
    check('98 SE matrix uses the release tree as PKG', rig.a.package, a.release_package)
    shutil.copytree(rig.a.package, os.path.join(rig.medium, 'PKG'))
    rig.prepare_install(rig.medium)
    candidate = R.Path(a.package, '98-me', 'rdcuxhci.sys').read_bytes()
    release = R.Path(a.release_package, '98-me', 'rdcuxhci.sys').read_bytes()
    check('98 SE leaves the QEMU image outside PKG', R.Path(rig.medium, 'XHQ.SYS').read_bytes(), candidate)
    check('98 SE leaves the release SYS in PKG', R.Path(rig.medium, 'PKG/98-me/rdcuxhci.sys').read_bytes(), release)
    for name in R.BOT_FILES:
        check('98 SE stages ' + name, R.Path(rig.medium, 'PKG/98-me', name).read_bytes(), b'BOT/IOS')
    check('98 SE keeps the release input untouched', not R.Path(a.release_package, '98-me/rdcumsc.sys').exists())
    rig.prepare_98se_legs(rig.medium)
    guest = R._read(os.path.join(rig.medium, 'E0LEG.BAT'))
    check('98 SE stages the six X29 variants and the UAS stream leg', len(R.select_98se('all')), 7)
    check('98 SE retains the matrix installer and cold-boot arm',
          all(x in guest for x in ('RDCUINST.EXE /yes', 'P2.ON goto xrelease',
                                   'L%XLI%.REG', 'LA%XLI%.ON', 'LD%XLI%.ON', 'SHExitWindowsEx 5')))
    check('98 SE queues WININIT before arming',
          all(x in guest for x in ('P2.ON goto xrelease', 'WININIT.INI', 'XHQ.SYS',
                                   'E0 CHECK s98-swap-queued PASS', 'E0 CHECK s98-test-bind PASS')))
    check('98 SE verifies image and binding before the arm and run dispatch',
          guest.index('E0 CHECK s98-test-image PASS') < guest.index('E0 CHECK s98-test-bind PASS')
          < guest.index('goto ph5') < guest.index(':ph5'))
    binding = ('E0 LOG-BEGIN xhci-binding\n'
               r'PCI\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01\BUS_00&DEV_03&FUNC_00'
               '\nE0 LOG-END xhci-binding\n')
    queue = ('E0 CHECK s98-release-image PASS\n' + binding + 'E0 CHECK s98-release-bind PASS\n'
             'E0 CHECK s98-swap-queued PASS\nE0 POWEROFF\n')
    result = dict(boots=['setup', 'b1', 'b2', 'b3'])
    device = dict(qdev_id='xh', bus=0, slot=3, function=0, id=dict(vendor=0x1b36, device=0xd))
    R.Path(work, 'pci-b2.json').write_text(json.dumps([dict(devices=[device])]))
    check('98 SE matches Win98 and QMP PCI IDs and locations', R.same_98se_controller(work, 'b2', binding))
    check('98 SE PCI identity rejects a different slot',
          R.same_98se_controller(work, 'b2', binding.replace('DEV_03', 'DEV_04')), False)
    check('98 SE PCI identity rejects a different device',
          R.same_98se_controller(work, 'b2', binding.replace('DEV_000D', 'DEV_000C')), False)
    R.Path(work, 'serial-b2.log').write_text(queue)
    check('98 SE accepts the queue record on a prior boot', R.swap_before(work, result, 'b3'))
    check('98 SE rejects the same boot as its queue record', R.swap_before(work, result, 'b2'), False)
    check('98 SE rejects a tag absent from the run', R.swap_before(work, result, 'b4'), False)
    R.Path(work, 'serial-b2.log').write_text(queue.replace('E0 POWEROFF', ''))
    check('98 SE requires poweroff after queuing the image', R.swap_before(work, result, 'b3'), False)
    check('98 SE skips matrix workloads and the Tree',
          not any(x in guest for x in ('M9REP.BAT', 'goto ph2', 'goto ph3', 'goto ph4')))
    check('98 SE exhaustion writes the marker the host reads',
          'x29hd3" goto hubcontrol' in guest and '%XLN%-ss ' in guest.split(':hubcontrol')[1]
          and 'L%XLI%.BIN' in guest.split(':hubcontrol')[1])
    check('98 SE round carries the UAS stream code-10 leg', 'g241r10' in R.select_98se('all'))
    check('98 SE writes 8.3 batches and registry keys',
          sorted(os.listdir(os.path.join(rig.medium, 'E0DATA'))),
          ['L01.BAT', 'L01.REG', 'L02.BAT', 'L02.REG', 'L03.BAT', 'L03.REG', 'LRESET.REG'])
    for n in ('x29hd1', 'x29r1i'):
        rig.cur_leg = {'name': n, 'kind': 'xsim'}
        argv = rig.qemu_args('b3')
        check('98 SE ' + n + ' boots TCG with the system CD',
              argv[argv.index('-accel') + 1] == 'tcg' and 'ide-cd,drive=cd0,bus=ide.1,unit=0' in argv)
        check('98 SE ' + n + ' delays the fixture until COM1 request',
              not any(x.startswith(('usb-hub3,', 'usb-uas-storejet,')) for x in argv))

# The 98 SE UAS stream leg (g241r10): StoreJet hot-added, UAS files and reads on the medium.
with tempfile.TemporaryDirectory() as work:
    pkg = os.path.join(work, 'qemu')
    uas = os.path.join(pkg, '98-me')
    os.makedirs(uas)
    os.makedirs(os.path.join(pkg, 'tools', 'rdcutree'))
    for name in R.UAS_9X_FILES:
        R.Path(uas, name).write_bytes(b'UAS ' + name.encode())
    R.Path(pkg, 'tools', 'rdcutree', 'RDCUTR32.EXE').write_bytes(b'TREE')
    a2 = argparse.Namespace(guest='98se', work=work, layout=None, port=47420, qemu='qemu', package=pkg,
                            base='base.qcow2', cdrom='win98se.iso', release_package=pkg,
                            storage_9x=os.path.join(work, 'bot'), legs='g241r10')
    rig2 = R.X98Sim(a2)
    rig2.note = lambda msg: None
    rig2.disk = os.path.join(rig2.dir, 'disk.qcow2')
    rig2.medium = os.path.join(rig2.dir, 'medium')
    medium = os.path.join(work, 'medium')
    os.makedirs(os.path.join(medium, 'E0DATA'))
    rig2.stage_uas_98se(medium)
    check('98 SE stages the UAS parent and child files and the Tree', sorted(os.listdir(os.path.join(medium, 'UAS98'))),
          sorted(list(R.UAS_9X_FILES) + ['RDCUTR32.EXE']))
    rig2.cur_leg = {'name': 'g241r10', 'kind': 'xsim'}
    argv = rig2.qemu_args('b3')
    check('98 SE g241r10 defines the StoreJet backend', any('node-name=xsjd' in x for x in argv))
    check('98 SE g241r10 delays the StoreJet until the COM1 attach request',
          not any(x.startswith('usb-uas-storejet,') for x in argv))
    check('98 SE g241r10 is judged as the stream divergence leg', XL.BY_NAME['g241r10']['steps'], 'g2div')
    check('98 SE g241r10 arms the status-stream ring pointer',
          XL.BY_NAME['g241r10']['arm'], [('set', XL.XH, 'x-stream-orphan-event', '10:status:1:ring')])
    src = os.path.join(work, 'g2src')
    os.makedirs(src)
    for i in range(1, R.G2_READS + 1):
        R.Path(src, 'XREAD%d.BIN' % i).write_bytes(bytes([i]) * 16)
    rig2.stage_reads_98se(medium, src)
    check('98 SE stages each fresh read beside the leg data',
          [R.Path(medium, 'E0DATA', 'XREAD%d.BIN' % i).read_bytes() for i in range(1, R.G2_READS + 1)],
          [bytes([i]) * 16 for i in range(1, R.G2_READS + 1)])
    # The COM1 attach request reaches replug_storejet, and only for the leg's own request.
    rig2.cur_leg = XL.BY_NAME['g241r10']
    rig2.sampler = R.Sampler(rig2, 'b4', XL.BY_NAME['g241r10'], None)
    with patch.object(rig2, 'replug_storejet') as hot:
        rig2.on_line('E0 WANT xsim attach g241r10', '')
        check('98 SE COM1 attach request hot-adds the StoreJet', hot.call_count, 1)
        rig2.on_line('E0 WANT xsim attach x29hub', '')
        check('98 SE attach request for another leg adds nothing', hot.call_count, 1)

    def verdict(checks, counts, attached=True):
        xs = dict(events=[dict(what='attach-98se', ok=attached, t=1.0), dict(what='arm', t=10.0)],
                  samples=[dict(t=t, c={'xsj.data-commands': n}) for t, n in counts])
        try:
            G2.require_fresh_reads(dict(checks=checks, xs=xs), XL.BY_NAME['g241r10'])
        except G2.Verdict as v:
            return v.verdict
        return 'ok'
    reads = {'g241r10-xread1': 'PASS', 'g241r10-xread2': 'PASS'}
    check('98 SE accepts fresh reads and commands served after the arm', verdict(reads, [(5, 3), (20, 9)]), 'ok')
    check('98 SE reads a failed StoreJet attach as a rig problem',
          verdict(reads, [(5, 3), (20, 9)], attached=False), 'RIG')
    check('98 SE refuses a failed fresh read',
          verdict(dict(reads, **{'g241r10-xread2': 'FAIL'}), [(5, 3), (20, 9)]), 'FAIL')
    check('98 SE refuses a missing fresh read', verdict({'g241r10-xread1': 'PASS'}, [(5, 3), (20, 9)]), 'FAIL')
    check('98 SE refuses no command served after the arm', verdict(reads, [(5, 3), (20, 3)]), 'FAIL')
    check('98 SE reads no command samples as a rig problem', verdict(reads, []), 'RIG')
guest9 = open(os.path.join(HERE, 'guest', 'XSIM9.BAT')).read().replace('\r\n', '\n')
g2d9 = open(os.path.join(HERE, 'guest', 'XG2D9.BAT')).read().replace('\r\n', '\n')
check('98 SE batch dispatches g2div to XG2D9.BAT',
      'if "%XLA%"=="g2div" goto g2div' in guest9 and 'call %XC%:\\XG2D9.BAT' in guest9)
check('98 SE g2div attaches, arms, reads, writes and brings back the Tree report',
      all(x in g2d9 for x in ('E0 WANT xsim attach %XLN%', 'E0 WANT xsim arm %XLN%', '%XLN%-before',
                              '%XLN%-after', 'E0 CHECK %XLN%-xread%XRN% PASS', '/report', '%XLN%-report')))
check('98 SE g2div attaches before the first drive check and arms after it',
      g2d9.index('xsim attach') < g2d9.index('-before') < g2d9.index('xsim arm') < g2d9.index('-after'))

for name in ('run_x98sim.py', 'x98sim_check.py', 'x98sim_check_g2.py', 'x98sim_legs.py', 'selftest.py',
             'README.md', os.path.join('guest', 'XSIM9.BAT'), os.path.join('guest', 'XSIM.CMD'), os.path.join('guest', 'XSWR.CMD'),
             os.path.join('guest', 'XATA.VBS'), os.path.join('guest', 'XUAS.VBS'),
             os.path.join('guest', 'XG2D9.BAT')):
    with open(os.path.join(HERE, name), 'rb') as f:
        raw = f.read()
    check(name + ' ASCII and controls', all(b in (9, 10, 13) or 32 <= b < 127 for b in raw))
    check(name + ' CRLF', raw.count(b'\n') == raw.count(b'\r\n') and raw.count(b'\r') == raw.count(b'\r\n'))

check('x98reg selftest', subprocess.run([sys.executable, '-I', os.path.join(HERE, '..', 'x98reg', 'selftest.py')],
                                        check=False, stdout=subprocess.DEVNULL).returncode, 0)

print('%d checks, %d failed' % (len(RESULTS), RESULTS.count(False)))
sys.exit(0 if all(RESULTS) else 1)
