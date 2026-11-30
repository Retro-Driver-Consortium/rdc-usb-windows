"""The session matrix: every cell (driver, controller, way out) run the
given number of times, several QEMU guests at once, each run in its own
folder and on its own ports, and a table of the results. See README.md.

  python matrix.py run --preps <folder> --work <folder> [--reps 3]
                       [--parallel 6] [--cells drv:ctrl:how,...]
  python matrix.py table --work <folder>

<preps> holds the prep folders named rdcu, xhci98 and ehci (run_stick.py
prep). A run folder already holding a result.json is not run again.
"""

import argparse
import json
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
HOWS = ('u0', 'u20', 'u120', 'flush', 'eject', 'shut')


def cells():
    out = []
    for d in ('rdcu', 'xhci98'):
        for c in ('hs', 'ss'):
            for h in HOWS:
                out.append((d, c, h))
    for h in HOWS:
        out.append(('ehci', 'ehci', h))
    return out


def run(a):
    todo = []
    chosen = cells()
    if a.cells:
        chosen = [tuple(x.split(':')) for x in a.cells.split(',')]
    for r in range(1, a.reps + 1):
        for d, c, h in chosen:
            name = '%s-%s-%s-%d' % (d, c, h, r)
            if os.path.exists(os.path.join(a.work, name, 'result.json')):
                continue
            if os.path.exists(os.path.join(a.work, name)):
                name += 'b'
                if os.path.exists(os.path.join(a.work, name)):
                    continue
            todo.append((d, c, h, name))
    os.makedirs(a.work, exist_ok=True)
    slots = {}
    free = [a.portbase + 3 * i for i in range(a.parallel)]
    while todo or slots:
        while todo and free:
            d, c, h, name = todo.pop(0)
            port = free.pop(0)
            log = open(os.path.join(a.work, name + '.out'), 'w')
            p = subprocess.Popen([sys.executable, os.path.join(HERE, 'run_stick.py'), 'session',
                                  '--prep', os.path.join(a.preps, d), '--ctrl', c, '--how', h,
                                  '--work', a.work, '--name', name, '--port', str(port)],
                                 stdout=log, stderr=subprocess.STDOUT)
            slots[p] = (port, name, log)
            print('started %s on %d (%d left)' % (name, port, len(todo)), flush=True)
            time.sleep(20)
        for p in list(slots):
            if p.poll() is not None:
                port, name, log = slots.pop(p)
                log.close()
                free.append(port)
                print('ended %s exit %s' % (name, p.returncode), flush=True)
        time.sleep(5)


def verdict(r):
    end = r.get('read_at_end') or {}
    rd = end.get('rands') or {}
    if not rd:
        return 'no image'
    if rd.get('entry'):
        return 'kept' if rd.get('sha256_equal') else 'entry, data differ'
    return 'lost'


def table(a):
    rows = {}
    for n in sorted(os.listdir(a.work)):
        p = os.path.join(a.work, n, 'result.json')
        if not os.path.exists(p):
            continue
        with open(p) as f:
            r = json.load(f)
        key = (r['driver'], r['ctrl'], r['how'])
        wrote = any(l.startswith('R CHECK write PASS') for l in r['lines'])
        cmds = r.get('commands') or []
        tc = r.get('t_copied') or 0
        tu = r.get('t_unplug') or 1e18
        late = [c for c in cmds if c.get('t', 0) > tc and c['name'] in ('WRITE(10)', 'SYNCHRONIZE CACHE')]
        root_w = [c for c in cmds if c.get('region') == 'root' and c['name'] == 'WRITE(10)']
        fat_w = [c for c in cmds if c.get('region') == 'fat' and c['name'] == 'WRITE(10)']
        sync = [c for c in cmds if c['name'] == 'SYNCHRONIZE CACHE']
        dw = [c['t'] for c in cmds if c.get('region') == 'data' and c['name'] == 'WRITE(10)' and c['t'] > (r.get('t_copy_start') or 0) - 5]
        bad = [c for c in cmds if c.get('csw') not in (0, None)]
        noc = [c for c in cmds if 'csw' not in c]
        rows.setdefault(key, []).append({
            'name': n, 'guest_write': wrote, 'verdict': verdict(r),
            'root_writes': len(root_w), 'root_writes_before_unplug': sum(1 for c in root_w if c['t'] < tu),
            'fat_writes': len(fat_w), 'sync': len(sync), 'writes_after_copy': len(late),
            'csw_fail': len(bad), 'no_csw': len(noc),
            'root_write_s': round(root_w[0]['t'] - (r.get('t_copy_start') or 0), 1) if root_w and r.get('t_copy_start') else None,
            'last_data_s': (round(max(dw) - r['t_copy_start'], 1) if dw and r.get('t_copy_start') else None),
            'exits': [l for l in r['lines'] if l.startswith('R EXIT')],
            'data_clusters_found': bool(((r.get('read_at_end') or {}).get('rand_first_cluster_at'))),
            'copied_to_unplug_s': round(tu - tc, 1) if r.get('t_unplug') and tc else None,
            'urb_not_success': len((r.get('debugcon') or {}).get('not_success') or []),
            'urb_never_out': len((r.get('debugcon') or {}).get('never_out') or [])})
    json.dump(dict(('%s %s %s' % k, v) for k, v in rows.items()),
              open(os.path.join(a.work, 'table.json'), 'w'), indent=1)
    for k in sorted(rows):
        v = rows[k]
        print('%-7s %-5s %-6s n=%d kept=%d lost=%d | %s' % (
            k[0], k[1], k[2], len(v), sum(1 for x in v if x['verdict'] == 'kept'),
            sum(1 for x in v if x['verdict'] == 'lost'),
            '; '.join('%s w%s root%d/%d@%s data@%s%s fat%d sync%d cswbad%d nocsw%d unplug@%s urbbad%d pend%d %s' % (
                x['verdict'], 'Y' if x['guest_write'] else 'N', x['root_writes_before_unplug'], x['root_writes'],
                x['root_write_s'], x['last_data_s'], '' if x['data_clusters_found'] else '(none on image)',
                x['fat_writes'], x['sync'], x['csw_fail'], x['no_csw'],
                x['copied_to_unplug_s'], x['urb_not_success'], x['urb_never_out'], ' '.join(x['exits'])) for x in v)))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    r = sub.add_parser('run')
    r.add_argument('--preps', required=True)
    r.add_argument('--work', required=True)
    r.add_argument('--reps', type=int, default=3)
    r.add_argument('--parallel', type=int, default=6)
    r.add_argument('--cells')
    r.add_argument('--portbase', type=int, default=47200)
    t = sub.add_parser('table')
    t.add_argument('--work', required=True)
    a = ap.parse_args()
    run(a) if a.cmd == 'run' else table(a)


if __name__ == '__main__':
    main()
