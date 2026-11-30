"""The reading of the install log's leg (README.md): the root's
RDCUINST.LOG after each run, the temp folder's on 98 SE and ME, the /log
file and what each run printed, held against what the installer's source
says of the log's place (src/installer/rdcu_inst_eng.c log_open, log_try,
inst_eng_begin, inst_eng_end; src/installer/rdcu_inst_core.c
inst_log_pick, inst_log_fail_text, inst_log_temp_path; design record
0002, section 9.3, item 3).

Pure functions of text, so that selftest.py feeds them known input; no
QEMU, no guest. Python 3, standard library only. Imported by
run_instlog.py.
"""

import re

ROOT = 'C:\\RDCUINST.LOG'
GIVEN = 'C:\\E0\\W\\GIVEN.LOG'
BAD = 'C:\\E0NODIR\\X.LOG'

# The program names of the log's head (rdcu_inst_eng.c INST_TAG_NOW;
# INST_SCRIPT_TAG and INST_UNA_TAG of rdcu_inst_una.h).
TAG_CONSOLE = 'rdcuinst'
TAG_SCRIPT = 'rdcuscr'
TAG_UNA = 'rdcuwiz /unattended'

# The head log_open writes: "\n==== <tag> <version>, YYYY-MM-DD hh:mm:ss ====".
HEAD = re.compile(r'^==== (.+) (\S+), (\d{4}-\d\d-\d\d \d\d:\d\d:\d\d) ====$')

# The time log_put writes before every line of the file: "[hh:mm:ss.mmm] ".
STAMP = re.compile(r'^\[\d\d:\d\d:\d\d\.\d{3}\] ')

# The runs of the leg in order: the step whose exit code the guest gives,
# the root's file kept after it, the program whose head it adds.
RUNS = [('install', 'L1', TAG_CONSOLE), ('s-upd', 'L2', TAG_SCRIPT), ('w-una', 'L3', TAG_UNA),
        ('s-given', 'L4', TAG_SCRIPT), ('s-ro', 'L5', TAG_SCRIPT), ('s-back', 'L6', TAG_SCRIPT),
        ('s-bad', 'L7', TAG_SCRIPT)]

# What each run printed, and the /log file (the guest's names).
TEXTS = ['I1.TXT', 'S2.TXT', 'S4.TXT', 'S5.TXT', 'S6.TXT', 'S7.TXT', 'GIVEN.LOG']


def flat(text):
    """Text with every run of white space made one space: the console's
    wrap breaks a line at a space and indents the rest."""
    return ' '.join((text or '').split())


def has(text, phrase):
    return flat(phrase) in flat(text)


def txt(b):
    return None if b is None else b.decode('latin-1')


def exits(lines):
    """The exit code the guest gave for each step, "E0 EXIT <step> <code>"
    (the last one when a step was given twice)."""
    out = {}
    for l in lines:
        m = re.match(r'E0 EXIT (\S+) (\S+)', l)
        if m:
            out[m.group(1)] = m.group(2)
    return out


def runs_of(text):
    """The runs a log holds, in order: (tag, version, time, lines after the
    head), the lines without their ends and without log_put's time."""
    out = []
    for l in (text or '').replace('\r\n', '\n').split('\n'):
        l = STAMP.sub('', l, count=1)
        m = HEAD.match(l)
        if m:
            out.append((m.group(1), m.group(2), m.group(3), []))
        elif out:
            out[-1][3].append(l)
    return out


def last_line(lines):
    rest = [l for l in lines if l.strip()]
    return rest[-1].strip() if rest else None


def one_run(text, tag, code):
    """'' when text holds exactly one run, headed by tag, whose last line is
    "exit <code>" (inst_eng_end); else what is wrong."""
    r = runs_of(text)
    if len(r) != 1:
        return '%d runs (heads %s), not one' % (len(r), [x[0] for x in r])
    if r[0][0] != tag:
        return 'head names %r, not %r' % (r[0][0], tag)
    if code is not None and last_line(r[0][3]) != 'exit %s' % code:
        return 'last line %r, not "exit %s"' % (last_line(r[0][3]), code)
    return ''


def appended(before, after):
    """The part after adds to before: None when after does not begin with
    before."""
    if before is None or after is None or not after.startswith(before):
        return None
    return after[len(before):]


def temp_named(s5):
    """The temp folder's file the run said it used: "Cannot write the log
    to C:\\RDCUINST.LOG. Using <path>." (inst_log_fail_text)."""
    m = re.search(r'Cannot write the log to C:\\RDCUINST\.LOG\. Using (\S+\\RDCUINST\.LOG)\.', flat(s5 or ''))
    return m.group(1) if m else None


def verdicts(files, lines, family):
    """Each item as (key, title, verdict, detail): PASS, FAIL or NOT READ.
    files: name -> bytes as the out disk gave them; lines: COM1's; family:
    'nt' (2000, XP) or '9x' (98 SE, ME)."""
    ex = exits(lines)
    f = dict((k.upper(), v) for k, v in files.items())
    L = dict((n, txt(f.get(n + '.LOG'))) for _, n, _ in RUNS)
    T = dict((n, txt(f.get('T%s.LOG' % n[1:]))) for _, n, _ in RUNS)
    S = dict((n, txt(f.get(n))) for n in TEXTS)
    items = []

    def item(key, title, need, test):
        """need: (name, value) pairs; one missing makes the item NOT READ."""
        gone = [n for n, v in need if v is None]
        if gone:
            items.append((key, title, 'NOT READ', 'missing: ' + ', '.join(gone)))
            return
        why = '; '.join(x for x in test() if x)
        items.append((key, title, 'FAIL' if why else 'PASS', why or 'as the source says'))

    def need(step, *names):
        out = [('exit ' + step, ex.get(step))]
        for n in names:
            if n in L:
                out.append((n + '.LOG', L[n]))
            elif n[0] == 'T' and 'L' + n[1:] in T:
                out.append((n + '.LOG', T['L' + n[1:]]))
            else:
                out.append((n, S[n]))
        return out

    def says(name, phrase):
        return '' if has(S[name], phrase) else '%s does not say "%s"' % (name, phrase)

    def run_in(name, text, tag, step):
        o = one_run(text, tag, ex.get(step))
        return '%s: %s' % (name, o) if o else ''

    def added(prev, cur, tag, step):
        """The part cur added to prev, and what is wrong with it."""
        new = appended(L[prev], L[cur])
        if new is None:
            return None, '%s does not begin with %s: not appended' % (cur, prev)
        return new, run_in('the part %s added' % cur, new, tag, step)

    def same(a, b, what):
        return '' if a == b else what

    # The console's install, no /log: the root's file, one run in it.
    item('install', "the console's install, no /log: the root's file",
         need('install', 'I1.TXT', 'L1'),
         lambda: [says('I1.TXT', 'Log: %s' % ROOT), says('I1.TXT', 'The log is %s.' % ROOT),
                  run_in('L1', L['L1'], TAG_CONSOLE, 'install')])

    # Each later run with no /log: appended to the root's file.
    item('s-upd', "the script installer, no /log: appended to the root's file",
         need('s-upd', 'S2.TXT', 'L1', 'L2'),
         lambda: [added('L1', 'L2', TAG_SCRIPT, 's-upd')[1], says('S2.TXT', 'Log: %s' % ROOT)])
    item('w-una', "the window's unattended mode, no /log: appended to the root's file",
         need('w-una', 'L2', 'L3'),
         lambda: [added('L2', 'L3', TAG_UNA, 'w-una')[1]])

    # /log path: the run's log there alone.
    item('s-given', "/log path: the log there, the root's file untouched",
         need('s-given', 'S4.TXT', 'GIVEN.LOG', 'L3', 'L4'),
         lambda: [says('S4.TXT', 'Log: %s' % GIVEN), run_in('GIVEN.LOG', S['GIVEN.LOG'], TAG_SCRIPT, 's-given'),
                  same(L['L4'], L['L3'], "the root's file changed (L4 is not L3)"),
                  same(T['L4'], T['L3'], "the temp folder's file made or changed (T4 is not T3)")])

    # The root's file read-only.
    if family == 'nt':
        item('s-ro', "the root's file read-only, 2000 to 10: no log, the run goes on",
             need('s-ro', 'S5.TXT', 'L4', 'L5'),
             lambda: [says('S5.TXT', 'Cannot write the log to %s. Continuing without a log.' % ROOT),
                      says('S5.TXT', 'Log: none'), says('S5.TXT', 'The log is (none).'),
                      'S5.TXT names another place' if has(S['S5.TXT'], '. Using ') else '',
                      same(L['L5'], L['L4'], "the root's file changed (L5 is not L4)"),
                      "a temp folder's RDCUINST.LOG is there (T5.LOG)" if T['L5'] is not None else ''])
    else:
        def t_ro9():
            tp = temp_named(S['S5.TXT'])
            if tp is None:
                return ['S5.TXT does not say "Cannot write the log to %s. Using <temp folder>\\RDCUINST.LOG."'
                        % ROOT]
            return [says('S5.TXT', 'Log: %s' % tp), says('S5.TXT', 'The log is %s.' % tp),
                    run_in('T5', T['L5'], TAG_SCRIPT, 's-ro'),
                    '' if has(T['L5'], 'Cannot write the log to %s (open: ' % ROOT)
                    else 'T5 does not say "Cannot write the log to %s (open: ..."' % ROOT,
                    '' if has(T['L5'], 'Another log may be there.') else 'T5 does not say "Another log may be there."',
                    same(L['L5'], L['L4'], "the root's file changed (L5 is not L4)")]
        item('s-ro', "the root's file read-only, 98 SE and ME: the temp folder's file",
             need('s-ro', 'S5.TXT', 'L4', 'L5', 'T5'), t_ro9)

    # Writable again: appended; on 98 SE and ME naming the temp folder's.
    if family == 'nt':
        def t_back():
            new, why = added('L5', 'L6', TAG_SCRIPT, 's-back')
            return [why, says('S6.TXT', 'Log: %s' % ROOT),
                    "the root's file names another log" if new and 'Another log may be at' in new else '']
        item('s-back', "writable again: appended to the root's file", need('s-back', 'S6.TXT', 'L5', 'L6'), t_back)
    else:
        def t_back9():
            new, why = added('L5', 'L6', TAG_SCRIPT, 's-back')
            tp = temp_named(S['S5.TXT']) or '<temp folder>\\RDCUINST.LOG'
            return [why, says('S6.TXT', 'Log: %s' % ROOT),
                    '' if new is not None and has(new, 'Another log may be at %s.' % tp)
                    else 'the part L6 added does not say "Another log may be at %s."' % tp,
                    same(T['L6'], T['L5'], "the temp folder's file changed (T6 is not T5)")]
        item('s-back', "writable again: appended to the root's file, naming the temp folder's",
             need('s-back', 'S6.TXT', 'L5', 'L6', 'T5', 'T6'), t_back9)

    # A /log path that cannot be written: no log, no other place tried.
    def t_bad():
        return [says('S7.TXT', 'Cannot write the log to %s. Continuing without a log.' % BAD),
                says('S7.TXT', 'Log: none'),
                same(L['L7'], L['L6'], "the root's file changed (L7 is not L6)"),
                same(T['L7'], T['L6'], "the temp folder's file changed (T7 is not T6)"),
                ('%s was made' % BAD) if any(l.startswith('E0 NOTE ' + BAD) for l in lines) else '']
    item('s-bad', '/log path that cannot be written: no log, nothing else tried',
         need('s-bad', 'S7.TXT', 'L6', 'L7'), t_bad)
    return items


def report(items):
    out = ['%-8s %-8s %s: %s' % (v, k, title, d) for k, title, v, d in items]
    n = dict((v, sum(1 for x in items if x[2] == v)) for v in ('PASS', 'FAIL', 'NOT READ'))
    out.append('%d items: %d PASS, %d FAIL, %d NOT READ' % (len(items), n['PASS'], n['FAIL'], n['NOT READ']))
    return '\n'.join(out) + '\n'
