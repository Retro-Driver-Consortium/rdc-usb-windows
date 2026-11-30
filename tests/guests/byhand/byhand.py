"""The host's pure half of the reading of task 8.2 (README.md): the update
folder made from a family folder, and the reading's checks over the
guest's COM1 lines and logs. Standard library only; selftest.py checks
it on the host with no guest.
"""

import os
import re
import shutil

INF = 'rdcuxhci.inf'
DRIVERVER = re.compile(r'^(DriverVer\s*=\s*)([^,\r\n]*),([0-9]+(?:\.[0-9]+){3})([ \t]*)$')


def raise_driverver(text, version):
    """The INF's text with its one DriverVer line's version replaced by
    version, every other byte kept (line ends included). Returns (text,
    old version). Raises ValueError unless exactly one DriverVer line is
    found or the new version is not above the old one."""
    lines = text.split('\n')
    hits = []
    for i, raw in enumerate(lines):
        body = raw[:-1] if raw.endswith('\r') else raw
        m = DRIVERVER.match(body)
        if m:
            hits.append((i, m, raw.endswith('\r')))
    if len(hits) != 1:
        raise ValueError('%d DriverVer lines, want 1' % len(hits))
    i, m, cr = hits[0]
    old = m.group(3)
    if version_key(version) <= version_key(old):
        raise ValueError('version %s is not above %s' % (version, old))
    lines[i] = m.group(1) + m.group(2) + ',' + version + m.group(4) + ('\r' if cr else '')
    return '\n'.join(lines), old


def version_key(v):
    parts = v.split('.')
    if len(parts) != 4 or not all(p.isdigit() for p in parts):
        raise ValueError('not a four-part version: %r' % v)
    return tuple(int(p) for p in parts)


def make_update(src, dst, version):
    """dst made as a copy of the family folder src, every file as it is
    but rdcuxhci.inf, whose DriverVer names version. dst must not exist.
    Returns {'old': old version, 'new': version, 'files': sorted names}."""
    if os.path.exists(dst):
        raise ValueError('%s exists already' % dst)
    if not os.path.isfile(os.path.join(src, INF)):
        raise ValueError('%s holds no %s' % (src, INF))
    shutil.copytree(src, dst)
    p = os.path.join(dst, INF)
    with open(p, 'rb') as f:
        text = f.read().decode('latin-1')
    new, old = raise_driverver(text, version)
    with open(p, 'wb') as f:
        f.write(new.encode('latin-1'))
    return {'old': old, 'new': version, 'files': sorted(os.listdir(dst))}


def driver_values(text):
    """From an RDCUDEV show of one device: {'status', 'problem',
    'started', 'service', 'DriverVersion', 'InfPath', 'ProviderName'};
    a value not shown is absent."""
    out = {}
    for raw in text.splitlines():
        line = raw.strip()
        m = re.match(r'status = ([0-9A-Fa-f]+), problem = (\d+) \((started|not started)\)$', line)
        if m:
            out['status'] = m.group(1)
            out['problem'] = int(m.group(2))
            out['started'] = m.group(3) == 'started'
            continue
        m = re.match(r'service = (\S*)$', line)
        if m:
            out['service'] = m.group(1)
            continue
        m = re.match(r'(DriverVersion|InfPath|ProviderName) = "(.*)"$', line)
        if m:
            out[m.group(1)] = m.group(2)
    return out


def exit_code(lines, name):
    """The last R EXIT <name>-update or -havedisk line's way and code:
    ('havedisk', 0); None when there is none."""
    found = None
    for l in lines:
        m = re.match(r'R EXIT %s-(update|havedisk) (-?\d+)$' % re.escape(name), l.strip())
        if m:
            found = (m.group(1), int(m.group(2)))
    return found


def check_line(lines, name):
    """'PASS', 'FAIL' or None for the guest's R CHECK <name> line."""
    for l in lines:
        parts = l.strip().split()
        if len(parts) >= 4 and parts[:3] == ['R', 'CHECK', name]:
            return parts[3]
    return None


def _state(logs, when, version):
    """The controller and root hub at a state reading: one result row."""
    ctrl = logs.get('ctrl-' + when)
    hub = logs.get('roothub-' + when)
    if ctrl is None or hub is None:
        return ('NOT READ', 'no ctrl-%s or roothub-%s log' % (when, when))
    v = driver_values(ctrl)
    h = driver_values(hub)
    why = []
    if v.get('service', '').lower() != 'rdcuxhci':
        why.append('controller service %r' % v.get('service'))
    if not (v.get('started') and v.get('problem') == 0):
        why.append('controller problem %r started %r' % (v.get('problem'), v.get('started')))
    if v.get('DriverVersion') != version:
        why.append('DriverVersion %r, want %r' % (v.get('DriverVersion'), version))
    if not (h.get('started') and h.get('problem') == 0):
        why.append('root hub problem %r started %r' % (h.get('problem'), h.get('started')))
    detail = 'DriverVersion %s, InfPath %s' % (v.get('DriverVersion'), v.get('InfPath'))
    return ('FAIL', '; '.join(why) + ' (' + detail + ')') if why else ('PASS', detail)


def evaluate(lines, logs, first, update):
    """The reading's rows, in order: (name, 'PASS'|'FAIL'|'NOT READ',
    detail). first and update are the two folders' DriverVer versions."""
    rows = []

    def ran(name):
        e = exit_code(lines, name)
        if e is None:
            return ('NOT READ', 'no R EXIT %s line' % name)
        way, code = e
        ok = code in (0, 3)
        return ('PASS' if ok else 'FAIL', '%s exit %d' % (way, code))

    rows.append(('install-by-hand',) + ran('install'))
    rows.append(('state-after-install-cold-start',) + _state(logs, 'boot', first))
    for c in ('kbd-first', 'stick-ss-write', 'stick-ss-read'):
        r = check_line(lines, c)
        rows.append((c, r or 'NOT READ', 'R CHECK line' if r else 'no R CHECK line'))
    rows.append(('update-by-hand',) + ran('update'))
    rows.append(('state-after-update',) + _state(logs, 'updated', update))
    rows.append(('state-after-update-restart',) + _state(logs, 'afterupdate', update))
    for c in ('kbd-updated', 'stick-hs-write', 'stick-hs-read'):
        r = check_line(lines, c)
        rows.append((c, r or 'NOT READ', 'R CHECK line' if r else 'no R CHECK line'))
    end = any(l.strip() == 'R END' for l in lines)
    rows.append(('end', 'PASS' if end else 'NOT READ', 'R END seen' if end else 'no R END line'))
    return rows


def verdict(rows):
    """'PASS' when every row passed, else 'FAIL' when any failed, else
    'INCOMPLETE'."""
    states = [r[1] for r in rows]
    if all(s == 'PASS' for s in states):
        return 'PASS'
    if any(s == 'FAIL' for s in states):
        return 'FAIL'
    return 'INCOMPLETE'
