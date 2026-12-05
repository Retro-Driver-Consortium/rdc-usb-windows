"""Re-judge a kept run from its kept raw captures (python -I -B rejudge.py <result folder> [--verify]):
the folder the wrapper kept (debugcon-b2.log, logs\\*.txt, result.json). Prints each row and the verdict;
exit 0 PASS, 2 otherwise. The judge is kept_eval.py's, so a changed judge can be put to the old captures."""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import kept_eval as K          # noqa: E402


def main(argv):
    if not argv:
        print(__doc__)
        return 3
    d = argv[0]
    rec = json.load(open(os.path.join(d, 'result.json')))
    verify = '--verify' in argv or bool(rec.get('verify'))
    # the start that took the cycles: saved by newer runs, else the last start
    tag = rec.get('cycle_tag') or (rec.get('boots') or ['b2'])[-1]
    ring = open(os.path.join(d, 'debugcon-%s.log' % (tag or 'b2')), 'rb').read().decode('latin-1')
    logs = {}
    ld = os.path.join(d, 'logs')
    for f in os.listdir(ld):
        logs[os.path.splitext(f)[0]] = open(os.path.join(ld, f), encoding='latin-1').read()
    lines = rec['lines']
    ended = any(l.startswith('R END') and not l.startswith('R END already') for l in lines)
    host = {'cycles': rec['cycles'], 'want_cycles': rec['want_cycles'], 'scenario_error': rec.get('scenario_error'),
            'ended': ended, 'bugcheck': False, 'scenario_alive': False,
            'image_sha': (rec.get('package_files') or {}).get('rdcucm.sys'),
            'force_queued': bool(rec.get('force_queued')), 'fail_alloc': int(rec.get('fail_alloc') or 0)}
    cs = K.checks(ring, lines, logs, host, verify)
    v, bad = K.verdict(cs)
    for c in cs:
        print('%-20s %s %s' % (c[0], {True: 'PASS', False: 'FAIL', None: 'NOT READ'}[c[1]], c[2]))
    print('verdict %s%s' % (v, (': ' + ', '.join(bad)) if bad else ''))
    return 0 if v == 'PASS' else 2


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
