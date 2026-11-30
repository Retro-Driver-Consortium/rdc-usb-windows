"""Host self-test of the install log's leg (README.md): il_check.py's
readers fed logs and texts in the forms the installer writes them
(src/installer/rdcu_inst_eng.c log_open, inst_eng_begin, inst_eng_end;
rdcu_inst_core.c inst_log_fail_text), its verdicts on a whole made-up run
of each family and on runs with a file, an exit code or a place wrong;
run_instlog.py's check on a made-up work folder; and guest\\LLEG.CMD's
and LLEG.BAT's labels, the files they write, the exit codes the check
reads and the medium files they name. No QEMU, no guest. Python 3,
standard library only.

  python selftest.py

Exit 0 when every check passes, 1 otherwise; each check is printed.
"""

import json
import os
import re
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import il_check as c       # noqa: E402

RESULTS = []
TEMP9X = 'C:\\WINDOWS\\TEMP\\RDCUINST.LOG'


def check(name, got, want):
    ok = got == want
    RESULTS.append(ok)
    print('%s %s%s' % ('PASS' if ok else 'FAIL', name, '' if ok else ': got %r, want %r' % (got, want)))


def run(tag, code, body=(), minute=0):
    """One run as log_open and inst_eng_end write it, text mode (CR LF), each
    line after log_put's time."""
    lines = ['', '==== %s 0.1.0.0, 0000-00-00 00:%02d:00 ====' % (tag, minute)] + list(body) + \
            ['argv[0] = x', 'exit %s' % code]
    return ''.join('[10:%02d:00.000] %s\r\n' % (minute, l) for l in lines).encode('latin-1')


def printed(log, extra=()):
    """What a run printed: inst_eng_begin's "Log:" line, inst_eng_end's."""
    return ('\r\n'.join(list(extra) + ['rdcuscr 0.1.0.0 - install, update or uninstall the RDC USB package',
                                       'Log: %s' % (log or 'none'), '', 'Exit code 0. The log is %s.' % (log or '(none)')])
            + '\r\n').encode('latin-1')


def whole(family):
    """A made-up run of the whole leg as the source says it goes."""
    f = {}
    lines = ['E0 EXIT install 3', 'E0 EXIT s-upd 0', 'E0 EXIT w-una 0', 'E0 EXIT s-given 0', 'E0 EXIT s-ro 0',
             'E0 EXIT s-back 0', 'E0 EXIT s-bad 0']
    l1 = run('rdcuinst', 3, ['Plan: install'], 1)
    l2 = l1 + run('rdcuscr', 0, [], 2)
    l3 = l2 + run('rdcuwiz /unattended', 0, [], 3)
    f['I1.TXT'] = printed(c.ROOT).replace(b'Exit code 0', b'Exit code 3')
    f['S2.TXT'] = printed(c.ROOT)
    f['S4.TXT'] = printed(c.GIVEN)
    f['GIVEN.LOG'] = run('rdcuscr', 0, [], 4)
    f['L1.LOG'], f['L2.LOG'], f['L3.LOG'], f['L4.LOG'], f['L5.LOG'] = l1, l2, l3, l3, l3
    if family == 'nt':
        f['S5.TXT'] = printed(None, ['Cannot write the log to C:\\RDCUINST.LOG. Continuing without a log.', ''])
        l6 = l3 + run('rdcuscr', 0, [], 6)
    else:
        f['S5.TXT'] = printed(TEMP9X, ['Cannot write the log to C:\\RDCUINST.LOG. Using', '  %s.' % TEMP9X, ''])
        t5 = run('rdcuscr', 0, ['Cannot write the log to C:\\RDCUINST.LOG (open: errno 13, error 5). '
                                'Another log may be there.'], 5)
        for n in ('T5.LOG', 'T6.LOG', 'T7.LOG'):
            f[n] = t5
        l6 = l3 + run('rdcuscr', 0, ['Another log may be at %s.' % TEMP9X], 6)
    f['S6.TXT'] = printed(c.ROOT)
    f['L6.LOG'] = f['L7.LOG'] = l6
    f['S7.TXT'] = printed(None, ['Cannot write the log to C:\\E0NODIR\\X.LOG. Continuing without a log.', ''])
    return f, lines


def verdict_map(items):
    return dict((k, v) for k, _, v, _ in items)


def readers():
    r = c.runs_of(run('rdcuwiz /unattended', 2).decode() + run('rdcuscr', 0).decode())
    check('runs_of: two heads, a tag with a space kept', [x[0] for x in r], ['rdcuwiz /unattended', 'rdcuscr'])
    check('runs_of: version and time', (r[0][1], r[0][2]), ('0.1.0.0', '0000-00-00 00:00:00'))
    check('one_run: right', c.one_run(run('rdcuscr', 0).decode(), 'rdcuscr', '0'), '')
    check('one_run: wrong exit', c.one_run(run('rdcuscr', 0).decode(), 'rdcuscr', '1') != '', True)
    check('one_run: wrong tag', c.one_run(run('rdcuinst', 0).decode(), 'rdcuscr', '0') != '', True)
    check('one_run: two runs', c.one_run((run('rdcuscr', 0) * 2).decode(), 'rdcuscr', '0') != '', True)
    check('one_run: none', c.one_run('', 'rdcuscr', '0') != '', True)
    check('appended: prefix', c.appended('ab', 'abc'), 'c')
    check('appended: not a prefix', c.appended('ab', 'xbc'), None)
    check('temp_named: wrapped', c.temp_named('Cannot write the log to C:\\RDCUINST.LOG. Using\r\n  %s.' % TEMP9X),
          TEMP9X)
    check('temp_named: none', c.temp_named('Cannot write the log to C:\\RDCUINST.LOG. Continuing without a log.'),
          None)
    check('exits: last kept', c.exits(['E0 EXIT a 1', 'E0 EXIT a 2 ', 'x']), {'a': '2'})


def verdicts():
    keys = [k for k, _, _ in c.RUNS]
    for fam in ('nt', '9x'):
        f, lines = whole(fam)
        v = verdict_map(c.verdicts(f, lines, fam))
        check('%s: whole run all PASS' % fam, v, dict((k, 'PASS') for k in keys))
        check('%s: 7 items' % fam, len(v), 7)

        g = dict(f)
        del g['L4.LOG']
        v = verdict_map(c.verdicts(g, lines, fam))
        check('%s: L4 missing -> s-given and s-ro NOT READ' % fam, (v['s-given'], v['s-ro']), ('NOT READ', 'NOT READ'))

        v = verdict_map(c.verdicts(f, [l for l in lines if 'w-una' not in l], fam))
        check('%s: exit code missing -> NOT READ' % fam, v['w-una'], 'NOT READ')

        g = dict(f)
        g['L4.LOG'] = f['L3.LOG'] + run('rdcuscr', 0)
        v = verdict_map(c.verdicts(g, lines, fam))
        check('%s: root written by /log run -> FAIL' % fam, v['s-given'], 'FAIL')

        g = dict(f)
        g['L2.LOG'] = run('rdcuscr', 0)
        v = verdict_map(c.verdicts(g, lines, fam))
        check('%s: root not appended -> FAIL' % fam, v['s-upd'], 'FAIL')

        g = dict(f)
        g['L3.LOG'] = f['L2.LOG'] + run('rdcuwiz', 0)
        v = verdict_map(c.verdicts(g, lines, fam))
        check('%s: window head without /unattended -> FAIL' % fam, v['w-una'], 'FAIL')

        g = dict(f)
        g['L1.LOG'] = run('rdcuinst', 2)
        v = verdict_map(c.verdicts(g, lines, fam))
        check('%s: log exit line not the exit code -> FAIL' % fam, v['install'], 'FAIL')

        g = dict(f)
        g['L7.LOG'] = f['L6.LOG'] + run('rdcuscr', 0)
        v = verdict_map(c.verdicts(g, lines, fam))
        check('%s: bad /log fell back to the root -> FAIL' % fam, v['s-bad'], 'FAIL')

        g = dict(f)
        g['T4.LOG'] = run('rdcuscr', 0)
        v = verdict_map(c.verdicts(g, lines, fam))
        check('%s: /log run made a temp folder file -> FAIL' % fam, v['s-given'], 'FAIL')

        v = verdict_map(c.verdicts(f, lines + ['E0 NOTE C:\\E0NODIR\\X.LOG exists'], fam))
        check('%s: bad /log file made -> FAIL' % fam, v['s-bad'], 'FAIL')

    # Each family's verdicts on the other's run.
    f, lines = whole('9x')
    v = verdict_map(c.verdicts(f, lines, 'nt'))
    check('nt verdicts on a 9x run: s-ro FAIL', v['s-ro'], 'FAIL')
    f, lines = whole('nt')
    v = verdict_map(c.verdicts(f, lines, '9x'))
    check('9x verdicts on an nt run: s-ro NOT READ (no T5)', v['s-ro'], 'NOT READ')
    g = dict(f)
    g['T5.LOG'] = run('rdcuscr', 0)
    check('nt: a temp folder file -> s-ro FAIL', verdict_map(c.verdicts(g, lines, 'nt'))['s-ro'], 'FAIL')

    f, lines = whole('9x')
    g = dict(f)
    g['L6.LOG'] = f['L5.LOG'] + run('rdcuscr', 0)
    check('9x: root not naming the temp file -> s-back FAIL', verdict_map(c.verdicts(g, lines, '9x'))['s-back'],
          'FAIL')
    g = dict(f)
    g['T5.LOG'] = run('rdcuscr', 0)
    check('9x: temp file without the root\'s failure -> s-ro FAIL', verdict_map(c.verdicts(g, lines, '9x'))['s-ro'],
          'FAIL')
    g = dict(f)
    g['T7.LOG'] = f['T6.LOG'] + run('rdcuscr', 0)
    check('9x: bad /log fell back to temp -> s-bad FAIL', verdict_map(c.verdicts(g, lines, '9x'))['s-bad'], 'FAIL')


def folder():
    import run_instlog as r
    d = tempfile.mkdtemp()
    try:
        f, lines = whole('9x')
        os.makedirs(os.path.join(d, 'files'))
        for n, b in f.items():
            with open(os.path.join(d, 'files', n), 'wb') as h:
                h.write(b)
        with open(os.path.join(d, 'result.json'), 'w') as h:
            json.dump({'guest': '98se', 'lines': lines}, h)

        class A:
            pass
        a = A()
        a.dir, a.qemu, a.guest = d, '', None
        check('check: made-up 98 SE folder exits 0', r.check(a), 0)
        got = json.load(open(os.path.join(d, 'check.json')))
        check('check.json: 7 items, family 9x', (len(got['items']), got['family']), (7, '9x'))
        os.remove(os.path.join(d, 'files', 'S7.TXT'))
        check('check: a file missing exits 1', r.check(a), 1)
    finally:
        shutil.rmtree(d, ignore_errors=True)


def guest():
    medium = set(n.upper() for n in os.listdir(os.path.join(HERE, 'guest')))
    for sub in ('../guest', '../matrix/guest', '../tree/guest'):
        medium |= set(n.upper() for n in os.listdir(os.path.join(HERE, sub)))
    want_steps = sorted(k for k, _, _ in c.RUNS)
    want_files = sorted(set(c.TEXTS) | set(n + '.LOG' for _, n, _ in c.RUNS))
    for name in ('LLEG.CMD', 'LLEG.BAT'):
        t = open(os.path.join(HERE, 'guest', name), encoding='latin-1').read()
        b = open(os.path.join(HERE, 'guest', name), 'rb').read()
        check('%s: ASCII, CR LF' % name, (all(x < 0x80 for x in b), b.count(b'\n') == b.count(b'\r\n')), (True, True))
        used = set(x.lower() for x in re.findall(r'\bgoto\s+:?(\w+)', t, re.I) + re.findall(r'\bcall\s+:(\w+)', t, re.I))
        defined = set(x.lower() for x in re.findall(r'^:(\w+)', t, re.M)) | {'eof'}
        check('%s: labels used are defined' % name, sorted(used - defined), [])
        if name.endswith('.CMD'):
            steps = re.findall(r'E0 EXIT (\S+) %ERRORLEVEL%', t)
            keeps = ['%s.LOG' % k for k in re.findall(r'call :keep (L\d)', t)]
            named = set(x.upper() for x in re.findall(r'%XC%:\\([\w.]+)', t))
        else:
            steps = re.findall(r'E0EXIT\.BAT (\S+)', t)
            keeps = ['%s.LOG' % k for k in re.findall(r'LKEEP\.BAT (L\d) \d', t)]
            check('LLEG.BAT: LKEEP numbers match', re.findall(r'LKEEP\.BAT L(\d) (\d)', t),
                  [(x, x) for x in '1234567'])
            named = set(x.upper() for x in re.findall(r'%XC%:\\([\w.]+)', t))
        check('%s: every exit code the check reads' % name, sorted(steps), want_steps)
        written = sorted(set(x.upper() for x in re.findall(r'(\w+\.(?:TXT|LOG))', t)) & set(want_files)
                         | set(keeps))
        check('%s: writes every file the check reads' % name, written, want_files)
        runs = [l for l in t.splitlines() if not re.match(r'\s*rem\b', l, re.I)]
        check('%s: no /log but GIVEN and E0NODIR' % name,
              sorted(set(m for l in runs for m in re.findall(r'/log ([^\s>]+)', l, re.I))),
              sorted(['C:\\E0NODIR\\X.LOG', '%XW%\\GIVEN.LOG' if name.endswith('.CMD') else 'C:\\E0\\W\\GIVEN.LOG']))
        check('%s: names medium files that exist' % name, sorted(n for n in named - {'PKG'} if n not in medium), [])


def main():
    readers()
    verdicts()
    folder()
    guest()
    bad = RESULTS.count(False)
    print('%d checks, %d failed' % (len(RESULTS), bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
