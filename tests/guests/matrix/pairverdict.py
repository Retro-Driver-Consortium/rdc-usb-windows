"""The paired verdict of a control reading (README.md, "The control reading").

A pair is two readings of the same leg on the same system: this project's
driver (ours) and xHCI98's own (the control, run_matrix.py's --xhci98, or
run_rig98.py's --driver xhci98). Every driver-neutral check of the leg is
compared one against the same check of the other reading, then the checks are
gathered into groups (the stick written and compared, the keyboard's typed
token, the mouse's motion, the hub and what is behind it, the controller's
disable, enable, remove and rescan, and that the reading reached its end):

  both pass          every check passed on both
  ours only fails    a check failed on ours and passed on xHCI98: our defect
  both fail          a check failed on both: inherited from the emulator or
                     the system, or a fault of the rig; not ours alone
  xHCI98 only fails  a check failed on xHCI98 and passed on ours: noted
  not decided        a check was not read on one side while the other read it,
                     a mouse screen could not be taken, the intended driver
                     did not serve one of the readings (its driver file or
                     binding failed), or the two records are not of the same
                     leg, or one reading had only a fixture failure or
                     stopped at a legacy fixture abort: read again

The pair's verdict is the first that applies in that order of the list
"not decided, ours only fails, both fail, xHCI98 only fails, both pass"; the
detail lists every check that differs, so that a failure seen is never
dropped. A reading that did not reach its end has its unread checks left
out and a failed "end" check: a hang of ours against a control that ended
reads as "ours only fails". An older fixture abort leaves the end check
uncompared. Fixture diagnostics also appear alongside real failures.

The install, the driver's log and the report's notes differ by design and are
not compared; the driver file and the binding are not compared either, they
establish that each reading ran on the driver it was meant to (the driver
file is required of every matrix reading, a binding check only where the
reading recorded one). The audio device's tree row is read in the report's
summary and is not compared here; the cut copy's recovery is compared where a
reading recorded it.

  python pairverdict.py one --ours <folder or result.json> --control <...>
  python pairverdict.py table --pairs <pairs.json> --results <folder> [--results <folder> ...]

pairs.json: {"pairs": [{"id": ..., "ours": <job id>, "control": <job id>,
"note": ...}]}. A job's record is the folder, under a results folder, whose
name is the job id, ends with it after a "." or "-" (the queue's
<round>.final.<owner>.<leg>, the exit matrix's work-<job id>), and holds
result.json, or one folder beneath that does; the newest is taken when
several match. Python 3, standard library only; nothing is run in a guest.
"""

import json
import os
import re
import sys

PASS, FAIL, NOTREAD, NA = 'pass', 'fail', 'not read', 'n/a'
DROPPED = 'not reached'   # unread on a reading that did not end

BOTH_PASS = 'both pass'
OURS_ONLY = 'ours only fails'
BOTH_FAIL = 'both fail'
CONTROL_ONLY = 'xHCI98 only fails'
UNDECIDED = 'not decided'
NOTES = {
    BOTH_PASS: '',
    OURS_ONLY: 'our defect',
    BOTH_FAIL: 'inherited, the emulator or the rig',
    CONTROL_ONLY: 'note only',
    UNDECIDED: 'read again',
}
ORDER = (UNDECIDED, OURS_ONLY, BOTH_FAIL, CONTROL_ONLY, BOTH_PASS)

GROUPS = ('storage', 'keyboard', 'mouse', 'hub', 'reenable', 'enum', 'run')


def pair_state(a, b):
    """The verdict of one check from its state on ours (a) and the control (b)."""
    if a == NA and b == NA:
        return None
    if DROPPED in (a, b):
        return None
    if NOTREAD in (a, b) or NA in (a, b):
        return UNDECIDED
    if a == PASS and b == PASS:
        return BOTH_PASS
    if a == FAIL and b == PASS:
        return OURS_ONLY
    if a == FAIL and b == FAIL:
        return BOTH_FAIL
    return CONTROL_ONLY


def combine(verdicts):
    """The first verdict of ORDER found in verdicts (Nones left out)."""
    seen = [v for v in verdicts if v is not None]
    if not seen:
        return UNDECIDED
    for v in ORDER:
        if v in seen:
            return v
    return UNDECIDED


# ------------------------------------------------------------ the exit matrix's record

def _tree(logs, name):
    out = []
    for line in logs.get(name, '').splitlines():
        parts = [p.strip() for p in line.split('|')]
        if len(parts) >= 5:
            out.append(parts)
    return out


def _problem(t):
    m = re.search(r'problem=(\S+)', t[2])
    return m.group(1) if m else '?'


def _stick(checks, back, want, key, name, out, group):
    """key-write, key-read and the host's read-back of name, three checks."""
    for suffix in ('write', 'read'):
        v = checks.get('%s-%s' % (key, suffix))
        out[group]['%s-%s' % (key, suffix)] = NOTREAD if v is None else (PASS if v == 'PASS' else FAIL)
    h = back.get(name)
    out[group]['%s-host' % key] = NOTREAD if h is None else (PASS if h == want else FAIL)


def _kbd(checks, key, out, group, withheld=()):
    v = None if key in withheld else checks.get(key)
    out[group][key] = NOTREAD if v is None else (PASS if v == 'PASS' else FAIL)


def _mouse(mouse, key, out, group):
    m = (mouse or {}).get(key)
    if not m:
        out[group][key] = NOTREAD
        return
    px = m.get('pixels_changed')
    if px is None or px < 0:
        # run_e0 records -1 when a screen could not be taken: nothing was read
        out[group][key] = NOTREAD
        return
    out[group][key] = PASS if m.get('usb_mouse_active') and px > 0 else FAIL


def matrix_checks(rec, logs):
    """The checks of an exit-matrix record by group, the identity checks
    (that the intended driver served the reading), whether it ended,
    and its fixture diagnostic (reason, blocks the pair) if present."""
    lines = rec.get('lines', [])
    held = rec.get('kbd_withheld') or {}
    checks, exits = {}, {}
    legacy_fixture = None
    for l in lines:
        m = re.fullmatch(r'E0 CHECK (\S+) (PASS|FAIL)(?: (.*))?', l)
        if m:
            name, status, detail = m.groups()
            if name == 'fixture-pending-install' and status == 'FAIL':
                legacy_fixture = (detail or '').strip() or 'pending device setup'
            else:
                checks[name] = status
        m = re.match(r'E0 EXIT (\S+) (\S+)', l)
        if m:
            exits[m.group(1)] = m.group(2)
    back = rec.get('stick_readback_sha256') or {}
    want = rec.get('rand_sha256')
    mouse = rec.get('mouse') or {}
    g = dict((n, {}) for n in GROUPS)
    _stick(checks, back, want, 'stick', 'RAND1.BIN', g, 'storage')
    _stick(checks, back, want, 'stick-cold', 'RAND7.BIN', g, 'storage')
    if 'stick-cancel-write' in checks or 'stick-cancel-read' in checks or back.get('RAND2.BIN') is not None:
        # the cut copy's recovery runs on the legs that cut one; where a
        # reading has it and the other does not, the pair is not decided
        _stick(checks, back, want, 'stick-cancel', 'RAND2.BIN', g, 'storage')
    _kbd(checks, 'kbd', g, 'keyboard', held)
    _kbd(checks, 'ckbd', g, 'keyboard', held)
    _mouse(mouse, 'mouse', g, 'mouse')
    _mouse(mouse, 'cmouse', g, 'mouse')
    hub = [t for t in _tree(logs, 'tree-hub') if re.search(r'VID_0409&PID_55AA', t[3], re.I)]
    if 'tree-hub' not in logs:
        g['hub']['hub-entry'] = NOTREAD
    else:
        g['hub']['hub-entry'] = PASS if hub and all(_problem(t) == '0' for t in hub) else FAIL
    _kbd(checks, 'hkbd', g, 'hub', held)
    _mouse(mouse, 'hmouse', g, 'hub')
    _stick(checks, back, want, 'hstick', 'RAND5.BIN', g, 'hub')
    _stick(checks, back, want, 'stick-moved', 'RAND6.BIN', g, 'hub')
    for k in ('cm-disable', 'cm-enable', 'cm-remove', 'cm-rescan'):
        e = exits.get(k)
        g['reenable'][k] = NOTREAD if e is None else (PASS if e == '0' else FAIL)
    _kbd(checks, 'kbd-enable', g, 'reenable', held)
    _stick(checks, back, want, 'stick-enable', 'RAND3.BIN', g, 'reenable')
    _mouse(mouse, 'mouse-enable', g, 'reenable')
    _kbd(checks, 'kbd-rescan', g, 'reenable', held)
    _stick(checks, back, want, 'stick-rescan', 'RAND4.BIN', g, 'reenable')
    _mouse(mouse, 'mouse-rescan', g, 'reenable')
    ended = any(l.startswith('E0 END') for l in lines)
    fixture_abort = bool(legacy_fixture) and not ended
    g['run']['end'] = DROPPED if fixture_abort else (PASS if ended else FAIL)
    ident = {}
    for k in ('driver-file', 'bind-boot3', 'bind-cold', 'bind-reinstall'):
        if k in checks:
            ident[k] = PASS if checks[k] == 'PASS' else FAIL
    ident['driver'] = rec.get('driver')
    ident['need'] = ('driver-file',)
    reason = rec.get('fixture_failure') or legacy_fixture
    fixture = None
    if reason:
        failed = ('FAIL' in checks.values()
                  or (want and any(actual and actual != want for actual in back.values()))
                  or any(FAIL in group.values() for group in g.values()))
        fixture = (reason, fixture_abort or (ended and not failed))
    return g, ident, ended, fixture


def rig98_checks(rec):
    """The checks of a rig98 record (run_rig98.py): the keyboard, the stick
    where it is required, the stick's enumeration and that the controller
    started."""
    rows = dict((r['name'], r['status']) for r in rec.get('rows', []))

    def st(name):
        v = rows.get(name)
        if v is None:
            return NOTREAD
        if v == 'PASS':
            return PASS
        if v == 'FAIL':
            return FAIL
        if v == 'not applicable':
            return NA
        return NOTREAD
    g = dict((n, {}) for n in GROUPS)
    g['storage']['stick-rw'] = st('stick-rw')
    g['keyboard']['kbd'] = st('kbd')
    g['enum']['started'] = st('started')
    g['enum']['stick-enum'] = st('stick-enum')
    ended = rows.get('ended') == 'PASS'
    g['run']['end'] = PASS if ended else FAIL
    ident = {}
    for k in ('install', 'driver-file'):
        if k in rows:
            ident[k] = st(k)
    ident['driver'] = rec.get('driver')
    ident['need'] = ('install', 'driver-file')
    return g, ident, ended, None


def load(path):
    """(reading, setup) of one record; path is a
    folder or its result.json. setup is what the two records must share."""
    d = path if os.path.isdir(path) else os.path.dirname(path)
    rp = os.path.join(d, 'result.json')
    if not os.path.isfile(rp):
        subs = [os.path.join(d, x) for x in sorted(os.listdir(d)) if os.path.isfile(os.path.join(d, x, 'result.json'))]
        if len(subs) != 1:
            raise SystemExit('no result.json (or not exactly one beneath) in %s' % d)
        d = subs[0]
        rp = os.path.join(d, 'result.json')
    with open(rp) as f:
        rec = json.load(f)
    if 'rows' in rec and 'controller' in rec:
        return rig98_checks(rec), ('rig98', rec.get('guest'), rec.get('controller'), rec.get('flavour'), rec.get('base'), rec.get('cdrom'))
    logs = {}
    ld = os.path.join(d, 'logs')
    if os.path.isdir(ld):
        for fn in os.listdir(ld):
            with open(os.path.join(ld, fn), encoding='latin-1') as h:
                logs[fn[:-4]] = h.read()
    legs = tuple(sorted(l.get('name', '') for l in (rec.get('legs') or [])))
    return matrix_checks(rec, logs), ('matrix', rec.get('profile'), rec.get('base'), rec.get('cdrom'), legs)


# ------------------------------------------------------------ the pair

def judge(ours, control):
    """Compare two readings (checks, identity, ended, fixture). Return
    (verdict, rows, notes), with one row per check."""
    og, oi, oe, of = ours
    cg, ci, ce, cf = control
    notes = []
    if oi.get('driver') != 'rdcu' or ci.get('driver') != 'xhci98':
        notes.append('the records are not ours (this project\'s driver) and the control (xHCI98): %s and %s'
                     % (oi.get('driver'), ci.get('driver')))
    for ident, label in ((oi, 'ours'), (ci, 'xHCI98')):
        bad = [k for k, v in ident.items() if k not in ('driver', 'need') and v != PASS]
        bad += [k + ' (not recorded)' for k in ident.get('need', ()) if k not in ident]
        if bad:
            notes.append('%s: the intended driver did not serve the reading (%s)' % (label, ', '.join(sorted(bad))))
    rows = []
    for grp in GROUPS:
        for name in sorted(set(og.get(grp, {})) | set(cg.get(grp, {}))):
            a, b = og.get(grp, {}).get(name), cg.get(grp, {}).get(name)
            # a check a reading that did not end never reached is not a missing reading
            # (its failed "end" check says it); a check not applicable is left out
            if a is None:
                a = NOTREAD if oe else NA
            if b is None:
                b = NOTREAD if ce else NA
            if not oe and a == NOTREAD:
                a = DROPPED
            if not ce and b == NOTREAD:
                b = DROPPED
            rows.append((grp, name, a, b, pair_state(a, b)))
    verdicts = [r[4] for r in rows]
    verdict = combine(verdicts)
    if notes:
        verdict = UNDECIDED
    for fixture, label in ((of, 'ours'), (cf, 'xHCI98')):
        if fixture:
            reason, blocks_pair = fixture
            notes.append('%s: fixture failure: %s' % (label, reason))
            if blocks_pair:
                verdict = UNDECIDED
    return verdict, rows, notes


def describe(label, verdict, rows, notes, oe, ce):
    out = ['%s: %s%s' % (label, verdict, (' (' + NOTES[verdict] + ')') if NOTES[verdict] else '')]
    out.append('  reached its end: ours %s, xHCI98 %s' % ('yes' if oe else 'NO', 'yes' if ce else 'NO'))
    for n in notes:
        out.append('  NOTE ' + n)
    for grp, name, a, b, v in rows:
        if v == BOTH_PASS or (v is None and FAIL not in (a, b)):
            continue
        out.append('  %-9s %-14s ours %-8s xHCI98 %-8s %s' % (grp, name, a, b, v))
    return '\n'.join(out)


def one(ours_path, control_path, label='pair'):
    ours, ours_setup = load(ours_path)
    control, control_setup = load(control_path)
    if ours_setup != control_setup:
        raise SystemExit('the two readings are not of the same leg (%s against %s)' % (ours_setup, control_setup))
    verdict, rows, notes = judge(ours, control)
    return verdict, describe(label, verdict, rows, notes, ours[2], control[2])


def find_record(roots, job):
    """The newest folder under the results folders that is the job's record."""
    hits = []
    for r in roots:
        try:
            names = os.listdir(r)
        except OSError:
            continue
        for n in names:
            if not (n == job or n == 'work-' + job or n.endswith('.' + job) or n.endswith('-' + job)):
                continue
            p = os.path.join(r, n)
            if not os.path.isdir(p):
                continue
            try:
                has = os.path.isfile(os.path.join(p, 'result.json')) or any(
                    os.path.isfile(os.path.join(p, x, 'result.json')) for x in os.listdir(p))
            except OSError:
                has = False
            if has:
                hits.append((os.path.getmtime(p), p))
    return max(hits)[1] if hits else None


def table(pairs_path, roots):
    """(rows, text): one row per pair; a pair whose reading is not there is
    'not decided'."""
    with open(pairs_path) as f:
        spec = json.load(f)
    rows, blocks = [], []
    for p in spec['pairs']:
        o, c = find_record(roots, p['ours']), find_record(roots, p['control'])
        if o is None or c is None:
            miss = ', '.join(n for n, v in (('ours ' + p['ours'], o), ('control ' + p['control'], c)) if v is None)
            rows.append((p['id'], UNDECIDED))
            blocks.append('%s: %s (no record: %s)' % (p['id'], UNDECIDED, miss))
            continue
        v, text = one(o, c, p['id'])
        rows.append((p['id'], v))
        blocks.append(text)
    head = ['%-40s %s' % (i, v) for i, v in rows]
    count = dict((v, sum(1 for _, x in rows if x == v)) for v in ORDER)
    head.append('')
    head.append('; '.join('%s %d' % (v, count[v]) for v in ORDER))
    return rows, '\n'.join(head) + '\n\n' + '\n'.join(blocks)


def main(argv):
    import argparse
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    o = sub.add_parser('one')
    o.add_argument('--ours', required=True)
    o.add_argument('--control', required=True)
    t = sub.add_parser('table')
    t.add_argument('--pairs', required=True)
    t.add_argument('--results', action='append', required=True)
    a = ap.parse_args(argv)
    if a.cmd == 'one':
        v, text = one(a.ours, a.control)
        print(text)
        return 0 if v == BOTH_PASS else 2
    rows, text = table(a.pairs, a.results)
    print(text)
    return 0 if all(v == BOTH_PASS for _, v in rows) else 2


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
