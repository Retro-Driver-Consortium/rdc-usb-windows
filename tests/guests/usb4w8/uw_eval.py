"""Checks and verdict of the Windows 8.1 and 10 x64 Thunderbolt and USB4 reading.

Pure functions: they read the guest's COM1 lines and the logs it sent
(guest/UWLEG.CMD), the host's own events (the far end's cable steps and its
pings) and the package's hashes, and return (name, True|False|None, detail)
rows. None is "not read": nothing unread is taken as passed. The verdict is
PASS only when every row is True. Python 3, standard library only.
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'installer'))
import tb_eval as T  # noqa: E402

NHI_ID = 'PCI\\VEN_8086&DEV_15BF'
NOT_FOUND = re.compile(r'file not found|cannot find|the system cannot', re.I)
SNAP = re.compile(r'^R SNAP (\d+) ping=([01]) adapter=([01]) rdcucm=([01])\s*$')
UNPLUG_CYCLES = 2


def row(name, ok, detail=''):
    return (name, ok, detail)


def hash_of(text, name):
    """The SHA-256 certutil printed for one image in the guest's hashes log."""
    sec = T.section(text, name)
    for line in sec.splitlines():
        h = re.sub(r'\s+', '', line).lower()
        if re.fullmatch(r'[0-9a-f]{64}', h):
            return h
    return None


def nhi_block(tb_text):
    """(problem, started, service) of the NHI in a tb log, or None."""
    sec = T.section(tb_text, 'nhi')
    blocks = re.split(r'(?m)^(?=device )', sec)
    blocks = [b for b in blocks if b.upper().startswith('DEVICE ' + NHI_ID.upper())]
    if len(blocks) != 1:
        return None
    sec = blocks[0]
    m = re.search(r'status = [0-9A-Fa-f]+, problem = (\d+) \((started|not started)\)', sec)
    s = re.search(r'^[ \t]*service = "?([^"\r\n]*)"?[ \t]*$', sec, re.M | re.I)
    if not m:
        return None
    return int(m.group(1)), m.group(2) == 'started', (s.group(1).lower() if s else '')


def snaps(lines):
    out = []
    for line in lines:
        m = SNAP.match(line)
        if m:
            out.append(tuple(int(m.group(i)) for i in (1, 2, 3, 4)))
    return out


def episodes(series):
    """The runs of the ping series: [(value, first index, last index)]."""
    runs = []
    for i, v in enumerate(series):
        if runs and runs[-1][0] == v:
            runs[-1][2] = i
        else:
            runs.append([v, i, i])
    return [tuple(r) for r in runs]


def no_bugcheck(text):
    """None where the events log is missing; True where it shows no
    BugCheck event 1001, and no dump file."""
    if not text or not T.has_section(text, 'bugcheck 1001') or not T.has_section(text, 'dumps'):
        return None
    bug = T.section(text, 'bugcheck 1001')
    dumps = T.section(text, 'dumps')
    if re.search(r'Event ID:\s*1001', bug):
        return False
    if re.search(r'access is denied|error', bug, re.I):
        return None
    if any(l.strip() and not NOT_FOUND.search(l) for l in dumps.splitlines()):
        return False
    return True


def checks(lines, logs, host, verify):
    """host: {'pkg': {'rdcucm.sys': sha, 'rdcunet6.sys': sha, 'zip': sha},
    'cycles': [{'unplug': bool, 'replug': bool, 'far_ping': bool|None}],
    'baseline': {'far_ping': bool|None, 'login': bool|None},
    'far': {'netdev': bool|None}, 'bugcheck_host': bool}"""
    cs = []
    ver = logs.get('ver')
    si = T.system(ver)
    want = {'81': (6, 3), '10': (10, 0)}.get(host.get('guest'))
    cs.append(row('system', bool(want and si and si[0] == 'nt' and si[4] == 'amd64' and (si[1], si[2]) == want and si[3] < 22000),
                  'system=%r, wanted %r' % (si, want)))

    # (a) fresh install, the box ticked, the xHCI box left unticked
    ex = T.exit_code(lines, 'nt', 'install')
    cs.append(row('a-install-exit', ex in ('0', '3'), 'exit %s' % ex))
    lst = logs.get('out-list-whole', '')
    flat = T.flat(lst)
    cs.append(row('a-list-controller', ('Thunderbolt / USB4 controller found' in flat and
                                        'No Thunderbolt / USB4 controller' not in flat) if lst else None,
                  'the /list finds a Thunderbolt / USB4 controller and offers its INF'))
    boot = logs.get('tb-boot')
    nb = nhi_block(boot) if boot else None
    cs.append(row('a-nhi-bound', None if nb is None else (nb[0] == 0 and nb[1] and nb[2] == 'rdcucm'),
                  'problem/started/service %r' % (nb,)))
    s_cm = T.svc(T.section(boot, 'svc rdcucm')) if boot else None
    cs.append(row('a-rdcucm-running', None if s_cm is None else s_cm == 4, 'rdcucm service state %r' % (s_cm,)))
    s_x = T.svc(T.section(boot, 'svc rdcuxhci')) if boot else None
    cs.append(row('a-xhci-box-unticked', None if s_x is None else s_x == 'absent',
                  'rdcuxhci service %r (the xHCI box is left unticked)' % (s_x,)))
    hashes = logs.get('hashes')
    pkg = host.get('pkg', {})
    for name in ('rdcucm.sys', 'rdcunet6.sys'):
        got = hash_of(hashes, name) if hashes else None
        want = pkg.get(name)
        cs.append(row('a-image-hash-' + name, None if got is None or not want else got == want.lower(),
                      'installed %s, package %s' % (got, want)))
    before, after_boot = logs.get('tree-before'), logs.get('tree-boot')
    npb = T.new_problems(before, after_boot)
    cs.append(row('a-no-new-problems', None if npb is None else not npb, 'new problem codes: %r' % (npb,)))

    # (b) enumeration: the XDomain login, the network interface, a ping
    base = host.get('baseline', {})
    codes = [T.exit_code(lines, 'nt', n) for n in ('netup', 'netaddr', 'netfw')]
    cs.append(row('b-netup', all(c == '0' for c in codes), 'netup/netaddr/netfw exit %r' % (codes,)))
    cs.append(row('b-xdomain-login', base.get('login'), 'the model trace shows XDomain connected and the USB4NET Login Request of the driver'))
    cs.append(row('b-far-netdev', host.get('far', {}).get('netdev'), 'the far end has a thunderbolt-net interface'))
    sn = snaps(lines)
    pings = [s[1] for s in sn]
    cs.append(row('b-guest-ping', (1 in pings) if sn else None, 'the guest pinged 10.99.0.1: snaps %r' % (pings,)))
    cs.append(row('b-far-ping', base.get('far_ping'), 'the far end pinged 10.99.0.2'))

    # (c) unplug and replug twice
    cyc = host.get('cycles', [])
    cs.append(row('c-cycles', (len(cyc) == UNPLUG_CYCLES and all(c.get('unplug') and c.get('replug') for c in cyc))
                  if cyc else None, '%d cable cycles' % len(cyc)))
    runs = episodes(pings)
    downs = [r for r in runs if r[0] == 0]
    # A down run counts only between two up runs: the far end was pulled and put back.
    inner = [r for i, r in enumerate(runs) if r[0] == 0 and 0 < i < len(runs) - 1]
    ids = [s_[0] for s_ in sn]
    ordered = ids == list(range(1, len(ids) + 1)) if ids else False
    cs.append(row('c-down-up-twice', (len(inner) >= UNPLUG_CYCLES and ordered) if sn else None,
                  'ping series %s; interior down runs %d' % (''.join(map(str, pings)), len(inner))))
    cs.append(row('c-back-after', (pings[-1] == 1) if sn else None, 'the last snap pings the peer'))
    cs.append(row('c-far-ping-after', (len(cyc) == UNPLUG_CYCLES and all(c.get('far_ping') for c in cyc))
                  if cyc else None, 'the far end pinged after each replug'))
    cs.append(row('c-cm-running', (all(s[3] == 1 for s in sn)) if sn else None, 'rdcucm ran at every snap'))
    adapters = [s[2] for s in sn]
    cs.append(row('c-adapter-info', True if sn else None,
                  'adapter listed series %s (informational: removed and back is read from the ping series)'
                  % ''.join(map(str, adapters))))
    bug = [no_bugcheck(logs.get('events-phase2')), no_bugcheck(logs.get('events-phase3'))]
    cs.append(row('c-no-bugcheck', None if None in bug else all(bug),
                  'no BugCheck 1001 and no dump in the System log, phases 2 and 3: %r' % (bug,)))
    phase2 = any(l.startswith('R PHASE 2') for l in lines)
    cs.append(row('c-no-bugcheck-host', None if not phase2 else not host.get('bugcheck_host', False),
                  'phase 2 ran and QEMU left it by the guest restart, with no scenario error'))
    if verify:
        start, end = logs.get('verifier-query', ''), logs.get('verifier-query-end', '')
        on = T.exit_code(lines, 'nt', 'verifier-on')

        def flags_on(low):
            # Windows 10 prints "[X] 0x00000001 Special pool."; 8.1 prints "Flags: 0x000209BB".
            if '[x] 0x00000001 special pool' in low:
                return True
            m = re.search(r'(?m)^\s*flags:\s*0x([0-9a-f]+)', low)
            return bool(m and int(m.group(1), 16) & 1)

        def verified(text, *names):
            low = text.lower()
            return (flags_on(low) and 'no drivers are verified' not in low and
                    all(re.search(r'(?:module|name):\s*' + re.escape(n) + r'\b', low) for n in names))

        # Exit 2 of verifier.exe is "restart needed", which the run's next cold start takes. The first
        # query is read before the miniport has loaded: the connection manager alone is listed.
        ok = (verified(start, 'rdcucm.sys') and verified(end, 'rdcucm.sys', 'rdcunet6.sys')) if (start and end) else None
        cs.append(row('c-verifier', None if ok is None or on is None else (ok and on in ('0', '2')),
                      'Driver Verifier enabled (exit %s), special pool on, rdcucm.sys loaded under it at '
                      'the start and rdcunet6.sys too at the end of the cable cycles' % on))

    # (d) uninstall
    ux = T.exit_code(lines, 'nt', 'uninstall')
    cs.append(row('d-uninstall-exit', ux in ('0', '3'), 'exit %s' % ux))
    fin = logs.get('tb-afterrestart')
    if fin:
        sv = [T.svc(T.section(fin, 'svc ' + n)) for n in ('rdcucm', 'rdcunet', 'rdcuxhci')]
        cs.append(row('d-services-gone', all(s == 'absent' for s in sv), 'services %r' % (sv,)))
        drv = T.files(T.section(fin, 'drivers'))
        left = [f for f in drv if f.startswith(('rdcucm', 'rdcunet')) and not NOT_FOUND.search(f)]
        cs.append(row('d-drivers-gone', (not left) if T.has_section(fin, 'drivers') else None,
                      'left in drivers: %r' % (left,)))
        store = [T.section(fin, 'store rdcunet'), T.section(fin, 'store rdcucm')]
        have = T.has_section(fin, 'store rdcunet') and T.has_section(fin, 'store rdcucm')
        store_left = [l.strip() for x in store for l in x.splitlines()
                      if l.strip() and not NOT_FOUND.search(l)]
        cs.append(row('d-store-gone', (not store_left) if have else None,
                      'driver store packages left: %r' % (store_left,)))
        folder = T.section(fin, 'install folder exists').strip()
        cs.append(row('d-install-folder-gone', None if not folder else folder == 'ABSENT',
                      'C:\\RDCUSB after the uninstall: %r; listing %r' % (
                          folder, T.section(fin, 'install folder').strip()[:100])))
        nb2 = nhi_block(fin)
        cs.append(row('d-nhi-unbound', None if nb2 is None else nb2[2] != 'rdcucm',
                      'NHI after the uninstall: %r' % (nb2,)))
    else:
        cs.append(row('d-after-restart', None, 'phase 3 not read'))
    np2 = T.new_problems(before, logs.get('tree-afterrestart'))
    cs.append(row('d-no-new-problems', None if np2 is None else not np2,
                  'devices with a problem code the first tree did not show: %r' % (np2,)))
    cs.append(row('end', any(l.strip() == 'R END' for l in lines), 'the run reached R END'))
    return cs


def verdict(cs):
    bad = [c[0] for c in cs if c[1] is not True]
    if any(c[1] is False for c in cs):
        return 'FAIL', bad
    return ('PASS', []) if not bad else ('NOT READ', bad)


def rejudge(result_json):
    """The same checks over a finished run's result.json and its logs folder
    (the rows a newer judge gives an older run's evidence)."""
    import json
    with open(result_json, encoding='utf-8') as f:
        rec = json.load(f)
    folder = os.path.join(os.path.dirname(os.path.abspath(result_json)), 'logs')
    logs = {}
    for name in rec['logs']:
        path = os.path.join(folder, name.replace('#', '_') + '.txt')
        with open(path, encoding='latin-1') as f:
            logs[name] = f.read()
    host = {'pkg': rec['package_images'], 'cycles': rec['cycles'], 'baseline': rec['baseline'],
            'far': rec['far'], 'bugcheck_host': ('R RESTART' not in rec['lines']) and
            any(l.startswith('R PHASE 2') for l in rec['lines'])
            or bool(rec.get('scenario_error')), 'guest': rec.get('guest')}
    cs = checks(rec['lines'], logs, host, rec['verify'])
    return cs, verdict(cs)


if __name__ == '__main__':
    import sys as _sys
    rows_, (v_, bad_) = rejudge(_sys.argv[1])
    for r_ in rows_:
        print('%-30s %-8s %s' % (r_[0], {True: 'PASS', False: 'FAIL', None: 'NOT READ'}[r_[1]], r_[2]))
    print('verdict %s%s' % (v_, (': ' + ', '.join(bad_)) if bad_ else ''))
    _sys.exit(0 if v_ == 'PASS' else 2)
