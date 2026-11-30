"""The upgrade reading's checks (README.md, "The upgrade"; design record
0002, section 6.9, items 1 and 2; design record 0056), read on the host
from what the guest sent: its COM1 lines and its logs by name. Used by
inst_run.py --upgrade (Windows 2000 to 10, guest/UPLEG.CMD, lines "R ...")
and upg_9x.py (Windows 98 SE and ME, guest/UPLEG9.BAT, lines "E0 ...").
Pure: no guest, no file. Python 3, standard library only.

  checks(lines, logs, how, family, expect, readback)

how is 'switch' (the upgrade), 'noswitch' (the script installer without
/upgrade) or 'ref' (xHCI98's own uninstall and this package's install, the
end state's reference); family 'nt' or '9x'; expect '1131' (a build of
task 11.31 alone: the finish checks and keeps the journal, removes
nothing, and after three charged attempts the take-up writes the spent
result and removes the trigger) or '1132' (with task 11.32: the finish
ends the journal and removes the trigger). readback maps a file the guest
wrote to the stick to True where the host read it back equal.

Returns a list of [name, ok, detail]; ok is True, False, or None where
the reading has nothing to judge (a phase not reached), which a verdict
counts as not passed.
"""

import re

CTRL = 'VEN_1B36&DEV_000D'


def _prefix(family):
    return 'E0 ' if family == '9x' else 'R '


def exit_code(lines, family, name):
    p = _prefix(family) + 'EXIT ' + name + ' '
    for l in lines:
        if l.startswith(p):
            return l[len(p):].split()[0] if l[len(p):].split() else ''
    return None


def check_line(lines, family, name):
    p = _prefix(family) + 'CHECK ' + name + ' '
    seen = None
    for l in lines:
        if l.startswith(p):
            seen = l[len(p):].startswith('PASS')
    return seen


def section(text, name):
    """The lines under '--- name' up to the next '--- ' line."""
    out = []
    on = False
    for l in (text or '').splitlines():
        if l.startswith('--- '):
            on = l[4:].strip() == name
            continue
        if on:
            out.append(l)
    return '\n'.join(out)


def head_state(text):
    """The journal's state from its Head value ('<state>;<attempts>;...'),
    as reg.exe prints it or as E0VAL.VBS writes it; None where absent."""
    for l in (text or '').splitlines():
        m = re.search(r'"Head"="([^;"]*);', l)
        if m:
            return m.group(1)
        m = re.match(r'\s*Head\s+REG_SZ\s+([^;]*);', l)
        if m:
            return m.group(1).strip()
    return None


def binding_nt(enum_text):
    """Each controller's Service value under Enum\\PCI (reg query /s /v
    Service): {instance key: service in lower case}."""
    out = {}
    key = None
    for l in (enum_text or '').splitlines():
        s = l.strip()
        if s.upper().startswith('HKEY_'):
            key = s
            continue
        m = re.match(r'Service\s+REG_\w+\s+(\S+)', s)
        if m and key and CTRL in key.upper():
            out[key] = m.group(1).lower()
    return out


def binding_ctrl(show_text):
    """The same from the controller's own reading (rdcudev show: a 'device
    <path>' line and its 'service = <name>' line), where XP's reg.exe
    gave no listing: {device path: service in lower case}."""
    out = {}
    key = None
    for l in (show_text or '').splitlines():
        s = l.strip()
        if s.startswith('device ') and CTRL in s.upper():
            key = s[7:]
            continue
        m = re.match(r'service\s*=\s*(\S+)', s)
        if m and key:
            out[key] = m.group(1).lower()
            key = None
    return out


def _reg_values(text):
    """A REGEDIT export as {key: {name: value}} (strings only)."""
    out = {}
    key = None
    for l in (text or '').splitlines():
        s = l.strip()
        if s.startswith('[') and s.endswith(']'):
            key = s[1:-1]
            out[key] = {}
            continue
        m = re.match(r'"([^"]*)"="(.*)"$', s)
        if m and key is not None:
            out[key][m.group(1).lower()] = m.group(2).replace('\\\\', '\\')
    return out


def binding_9x(enum_text, class_text):
    """Each controller's driver on 98 SE and ME: its Enum key's Driver
    value names a key of the USB class, whose NTMPDriver names the image;
    {instance key: image name without its extension, in lower case}."""
    enum = _reg_values(enum_text)
    cls = _reg_values(class_text)
    by_drv = {}
    for k, v in cls.items():
        m = re.search(r'\\Class\\(USB\\\d+)$', k, re.I)
        if m and 'ntmpdriver' in v:
            by_drv[m.group(1).upper()] = v['ntmpdriver'].split('.')[0].lower()
    out = {}
    for k, v in enum.items():
        if CTRL in k.upper() and 'driver' in v:
            out[k] = by_drv.get(v['driver'].upper(), '?' + v['driver'])
    return out


def binding(logs, tag, family):
    if family == '9x':
        return binding_9x(logs.get('enum-' + tag), logs.get('class-' + tag))
    b = binding_nt(logs.get('enum-' + tag))
    return b or binding_ctrl(logs.get('ctrl-' + tag))


def _all_on(b, name):
    if not b:
        return None, 'no controller read'
    return all(v == name for v in b.values()), ', '.join('%s=%s' % (k.split('\\')[-1], v) for k, v in sorted(b.items()))


# reg.exe's answer for a key or value that is not there (XP to 10, English).
NOT_FOUND = 'unable to find the specified registry key or value'


def has_section(text, name):
    return any(l.startswith('--- ') and l[4:].strip() == name for l in (text or '').splitlines())


def _absent_nt(text):
    """reg.exe's query: True where it said the key or value is not there,
    False where it printed one, None where it said something else."""
    if NOT_FOUND in (text or ''):
        return True
    if re.search(r'REG_\w+', text or ''):
        return False
    return None


def _trigger(family, up):
    """True: the trigger is there; False: read as gone; None: not read."""
    if not has_section(up, 'trigger'):
        return None
    t = section(up, 'trigger')
    if family == '9x':
        # E0VAL.VBS writes a value it read and leaves out one not there.
        return 'RDC USB Upgrade' in t
    a = _absent_nt(t.split('SERVICE_NAME')[0])
    return None if a is None else not a


def _start4(text):
    """A service's Start value read as 4 (True or False); 'absent' where
    reg.exe said the key is not there; None where it was not read."""
    if NOT_FOUND in text:
        return 'absent'
    m = re.search(r'Start\s+REG_DWORD\s+(0x[0-9a-fA-F]+)', text)
    if not m:
        return None
    return int(m.group(1), 16) == 4


def journal_gone(family, up):
    """True where the journal's key reads as not there, False where its
    head reads, None otherwise."""
    if not has_section(up, 'journal'):
        return None
    t = section(up, 'journal')
    if head_state(t) is not None:
        return False
    if family == '9x':
        return True
    return True if NOT_FOUND in t else None


def started(text):
    """RDCUDEV show's 'status = X, problem = N': every device it listed
    started with problem 0 (None where none was listed)."""
    m = re.findall(r'status = ([0-9A-Fa-f]+), problem = (\d+)', text or '')
    if not m:
        return None
    return all((int(s, 16) & 8) and p == '0' for s, p in m)


def started_9x(tree, pat):
    """E0CM tree's lines naming pat: each started (DN_STARTED, 0x8) with
    problem 0 (None where none was listed)."""
    rows = [l for l in (tree or '').splitlines() if pat in l.upper()]
    if not rows:
        return None, ''
    ok = True
    for l in rows:
        m = re.search(r'status=([0-9A-Fa-f]+) \| problem=(\d+)', l)
        ok = ok and bool(m) and bool(int(m.group(1), 16) & 8) and m.group(2) == '0'
    return ok, '; '.join(rows)[:200]


def fin_tags(lines, family, logs=None):
    """The starts after stage 1 read: by their phase lines and by the
    readings they sent (up-fin1 to up-fin5)."""
    p = _prefix(family) + 'PHASE '
    out = []
    for l in lines:
        m = re.match(re.escape(p) + r'(?:3|F) finish (\d)', l)
        if m and ('fin' + m.group(1)) not in out:
            out.append('fin' + m.group(1))
    for n in '12345':
        if ('up-fin' + n) in (logs or {}) and ('fin' + n) not in out:
            out.append('fin' + n)
    return sorted(out)


def checks(lines, logs, how, family, expect='1131', readback=None, tb=False, mark=False):
    out = base_checks(lines, logs, how, family, expect, readback)
    if tb:
        out += tb_checks(lines, logs, how, family, expect, mark)
    return out


# ---- xHCI98 with its Thunderbolt part (design record 0056, section 8) ----

# The names stage 1 takes out of every filter list (inst_upg_filter_name).
X98_FILTERS = ('xhcicm', 'xhcipfw', 'xhcipff')
# The services whose Start stage 1 sets to 4 where they are there and not 4
# already (inst_upg_mark_steps, inst_upg_tail_steps; UPG_R_SET leaves an
# absent value absent).
TB_STARTS = ('xhcimark', 'xhcipfw', 'xhcipff')
# The services stage 2 removes (design record 0051's plan, unchanged by
# record 0056, section 8).
TB_REMOVED = ('xhcicm', 'xhcimark', 'xhcipfw', 'xhcipff')
CDDB = 'SYSTEM\\CurrentControlSet\\Control\\CriticalDeviceDatabase'
XHCIPFW_9X = 'System\\CurrentControlSet\\Services\\VxD\\XHCIPFW|StaticVxD'
# The console's line where the run replaces xHCI98's Thunderbolt part
# (rdcu_inst_eng.c, tb_question; Q1300), whitespace closed up.
TB_FORCED = "The upgrade from xHCI98 puts it in place of xHCI98's: installed without asking."
# The marks the xp-tb-mark leg plants before the upgrade (guest/UPLEG.CMD).
PLANT_DEV = ('dev', 'PCI\\VEN_1B36&DEV_0001', 'L')
PLANT_CDDB = ('cddb', 'RDCUTEST#PLANT', 'L')


def filt_lists(text):
    """RDCUDEV filters' lines as ({(kind, id upper, 'U' or 'L'): [names]},
    read whole); (None, None) where there is no reading. A list of another
    type or one not read is kept as None."""
    if text is None:
        return None, None
    lists = {}
    whole = None
    for l in text.splitlines():
        p = [x.strip() for x in l.strip().split(' | ')]
        if len(p) < 2 or p[0] != 'filt':
            continue
        if p[1] == 'end':
            m = re.search(r'errors (\d+)', l)
            whole = bool(m) and m.group(1) == '0'
            continue
        if len(p) != 5 or p[1] not in ('dev', 'cddb') or p[3] not in ('U', 'L'):
            continue
        v = p[4]
        if v.startswith(('error ', 'type ')) or v == 'too long':
            lists[(p[1], p[2].upper(), p[3])] = None
        else:
            lists[(p[1], p[2].upper(), p[3])] = [n for n in v.split(',') if n]
    # A list not read, or not a REG_MULTI_SZ (stage 1 stops on one), is no
    # listing read whole, whatever the end line says.
    if any(v is None for v in lists.values()):
        whole = False
    return lists, (False if whole is None else whole)


def names_x98(names):
    return [n for n in (names or []) if n.lower() in X98_FILTERS]


def theirs_out(names):
    """A list as stage 1 leaves it: xHCI98's filters out, the other names
    in their order (inst_upg_filters_out)."""
    return [n for n in (names or []) if n.lower() not in X98_FILTERS]


def kept_in_order(got, want):
    """The list after the run holds want's names in their order, each one,
    with nothing between them but this project's names, which the install's
    own steps add later in the same run (Q1298, Q1343; this project's names
    carry the rdcu prefix, AGENTS.md). A name of this project's in want is
    one that was there before and must be kept too."""
    i = 0
    for n in got or []:
        if i < len(want) and n.lower() == want[i].lower():
            i += 1
        elif not n.lower().startswith('rdcu'):
            return False
    return i == len(want)


def list_target(key):
    """The journal's target of a list (rdcu_inst_eng.c, upg_filter_sweep)."""
    kind, ident, ul = key
    if kind == 'dev':
        return 'prop|%s|%s' % (ident, ul)
    return '%s\\%s|%s' % (CDDB, ident, 'UpperFilters' if ul == 'U' else 'LowerFilters')


def changed(log, target):
    """The run's log names the entry's change (rdcu_inst_jrn.c: 'upgrade:
    changed: <target>', or ', a restart owed: <target>')."""
    t = target.upper()
    for l in (log or '').splitlines():
        u = l.upper()
        for p in ('UPGRADE: CHANGED: ', 'UPGRADE: CHANGED, A RESTART OWED: '):
            i = u.find(p)
            if i >= 0 and u[i + len(p):].strip() == t:
                return True
    return False


def _flat(text):
    """Text with the log's time stamps taken off and the whitespace closed
    up, so that a console line wrapped anywhere reads whole."""
    return ' '.join(re.sub(r'^\[\d\d:\d\d:\d\d\.\d+\] ', '', l) for l in (text or '').splitlines()).split()


def said(text, line):
    return ' '.join(line.split()) in ' '.join(_flat(text))


def _start(up, svc):
    """A service's Start from a reading's 'start <svc>' section: an int,
    'absent', or None where it was not read."""
    if up is None or not has_section(up, 'start ' + svc):
        return None
    t = section(up, 'start ' + svc)
    if NOT_FOUND in t:
        return 'absent'
    m = re.search(r'Start\s+REG_DWORD\s+(0x[0-9a-fA-F]+)', t)
    return int(m.group(1), 16) if m else None


def _not_running(up, svc):
    if up is None or not has_section(up, 'running ' + svc):
        return None
    t = section(up, 'running ' + svc)
    # Stopped is state 1 (SERVICE_STOPPED), which the installer's stop and
    # the finish's check both ask for; a pending or paused state is not.
    m = re.search(r'STATE\s*:\s*(\d+)', t)
    if m:
        return m.group(1) == '1'
    # sc.exe: the service does not exist (1060).
    return True if '1060' in t else None


def _key(up, svc):
    """A service's key read as 'present' or 'absent' (UPLEG.CMD's 'key
    <svc>' section: absent only where reg.exe said the key is not there),
    None where it was not read or read as 'unreadable'."""
    if up is None or not has_section(up, 'key ' + svc):
        return None
    t = section(up, 'key ' + svc).strip()
    return t if t in ('present', 'absent') else None


def _vxd_static(up):
    """98 SE and ME: XHCIPFW's StaticVxD value read (True), left out by
    E0VAL.VBS as not there (False), or None where it was not read: the
    section's last line 'pfw-read' (U9UP.BAT, which removes the earlier
    reading's file first) says this run's reader made its file; without it
    a failed reader's stale or missing output reads as no value."""
    if up is None or not has_section(up, 'pfw'):
        return None
    t = section(up, 'pfw')
    if not re.search(r'^pfw-read\s*$', t, re.M):
        return None
    return '"StaticVxD"=' in t


def tb_checks(lines, logs, how, family, expect='1131', mark=False):
    out = []

    def add(name, ok, detail=''):
        out.append([name, ok, detail])

    run = (logs.get('out-run') or '') + '\n' + (logs.get('log-run') or '')
    log = logs.get('log-run')
    x98 = logs.get('up-x98')
    if how != 'switch':
        return out
    # Q1300: an xHCI98 with its Thunderbolt part found, the support
    # answered in and said; it also shows the rig installed that part.
    add('tb-forced-said', None if not logs.get('out-run') and log is None else said(run, TB_FORCED))

    if family == '9x':
        s = _vxd_static(x98)
        add('x98-xhcipfw-static', s, 'StaticVxD before the upgrade')
        add('stage1-xhcipfw-static-logged', None if log is None else changed(log, XHCIPFW_9X))
        a = _vxd_static(logs.get('up-after-run'))
        add('stage1-xhcipfw-static-gone', None if a is None else not a)
        tags = fin_tags(lines, family, logs)
        for t in tags:
            a = _vxd_static(logs.get('up-' + t))
            add('%s-xhcipfw-static-gone' % t, None if a is None else not a)
        return out

    after = logs.get('up-after-run')
    # Steps 4 and 8: each service there before set to 4, its entry logged;
    # one not there left so.
    for svc in TB_STARTS:
        b = _start(x98, svc)
        a = _start(after, svc)
        if b is None or a is None:
            add('stage1-%s-start' % svc, None, 'before %s, after %s' % (b, a))
        elif b == 'absent':
            add('stage1-%s-start' % svc, a == 'absent', 'not there before; after %s' % a)
        elif b == 4:
            add('stage1-%s-start' % svc, a == 4, 'already 4; after %s' % a)
        else:
            tgt = 'SYSTEM\\CurrentControlSet\\Services\\%s|Start' % svc
            add('stage1-%s-start' % svc, a == 4 and changed(log, tgt), 'before %s, after %s' % (b, a))
    add('stage1-mark-stop-logged', None if log is None else
        'upgrade: the mark service stopped, or not there' in log)
    add('stage1-xhcimark-not-running', _not_running(after, 'xhcimark'))

    # Steps 5 and 6: every list naming one of xHCI98's filters before is
    # logged, and after it holds the other names in their order (this
    # project's own, added later in the run, left aside); none names one.
    bl, bw = filt_lists(logs.get('filt-x98'))
    al, aw = filt_lists(logs.get('filt-after-run'))
    add('x98-filters-read-whole', bw)
    add('stage1-filters-read-whole', aw)
    named = dict((k, v) for k, v in (bl or {}).items() if v and names_x98(v))
    if mark:
        for p in (PLANT_DEV, PLANT_CDDB):
            hit = [k for k in named if k[0] == p[0] and k[2] == p[2] and k[1].startswith(p[1])]
            add('mark-planted-%s' % p[0], None if bl is None else bool(hit),
                ', '.join('%s %s' % (k[1], k[2]) for k in hit))
    if bl is not None and al is not None:
        for k in sorted(named):
            want = theirs_out(named[k])
            got = al.get(k, [])
            ok = got is not None and kept_in_order(got, want) and changed(log, list_target(k))
            add('stage1-list %s %s %s' % k, ok, 'before %s; after %s' % (','.join(named[k]),
                                                                       '-' if got is None else ','.join(got)))
        left = sorted(k for k, v in al.items() if v and names_x98(v))
        add('stage1-no-list-names-x98', not left, '; '.join('%s %s %s' % k for k in left))
        if mark:
            k = [x for x in named if x[0] == 'cddb' and x[1].startswith(PLANT_CDDB[1])]
            add('mark-other-name-kept', bool(k) and 'e0keep' in (al.get(k[0]) or []))
    else:
        add('stage1-no-list-names-x98', None, 'a filter reading missing')

    tags = fin_tags(lines, family, logs)
    if not tags:
        return out
    f1 = logs.get('up-fin1')
    fl, fw = filt_lists(logs.get('filt-fin1'))
    add('fin1-filters-read-whole', fw)
    add('fin1-no-list-names-x98', None if fl is None else
        not [k for k, v in fl.items() if v and names_x98(v)])
    add('fin1-check-passed', None if logs.get('finlog-1') is None else
        'upgrade: check passed' in logs.get('finlog-1'))
    add('fin1-xhcimark-not-running', _not_running(f1, 'xhcimark'))
    if expect == '1132':
        last = logs.get('up-' + tags[-1])
        # Stage 2 removes the services' keys: the key itself read, not its
        # Start value, which a key left behind may lack.
        for svc in TB_REMOVED:
            b = _key(x98, svc)
            a = _key(last, svc)
            if b == 'absent':
                continue
            add('stage2-%s-removed' % svc, None if a is None or b is None else a == 'absent',
                '%s: key before %s, now %s' % (tags[-1], b, a))
    return out


def base_checks(lines, logs, how, family, expect='1131', readback=None):
    readback = readback or {}
    out = []

    def add(name, ok, detail=''):
        out.append([name, ok, detail])

    def kbd_stick(tag, rand):
        add('kbd-' + tag, check_line(lines, family, 'kbd-' + tag))
        add('stick-%s-write' % tag, check_line(lines, family, 'stick-%s-write' % tag))
        add('stick-%s-read' % tag, check_line(lines, family, 'stick-%s-read' % tag))
        if rand:
            add('stick-%s-host-readback' % tag, readback.get(rand), rand)

    e = exit_code(lines, family, 'install-xhci98')
    add('x98-install-exit-0-or-3', None if e is None else e in ('0', '3'), 'exit %s' % e)
    ok, d = _all_on(binding(logs, 'x98', family), 'xhci98')
    add('x98-bound', ok, d)
    kbd_stick('x98', 'RAND1.BIN')

    if how == 'noswitch':
        e = exit_code(lines, family, 'noswitch')
        add('noswitch-exit-5', None if e is None else e == '5', 'exit %s' % e)
        up = logs.get('up-after-run')
        add('noswitch-no-journal', None if up is None else journal_gone(family, up))
        ok, d = _all_on(binding(logs, 'after-run', family), 'xhci98')
        add('noswitch-bound-xhci98', ok, d)
        if family == '9x':
            keys = ('up-%s', 'enum-%s', 'class-%s')
        else:
            keys = ('snap-%s', 'enum-%s', 'up-%s')
        for k in keys:
            a, b = logs.get(k % 'x98'), logs.get(k % 'after-run')
            same = None if a is None or b is None else (
                sorted(x.strip() for x in a.splitlines() if x.strip() and not x.startswith('see enum-')) ==
                sorted(x.strip() for x in b.splitlines() if x.strip() and not x.startswith('see enum-')))
            add('noswitch-unchanged-' + k.split('-')[0], same)
        return out

    if how == 'ref':
        e = exit_code(lines, family, 'uninstall-xhci98')
        add('ref-x98-uninstall-exit-0', None if e is None else e == '0', 'exit %s' % e)
        e = exit_code(lines, family, 'ref-install')
        add('ref-install-exit-0-or-3', None if e is None else e in ('0', '3'), 'exit %s' % e)
        ok, d = _all_on(binding(logs, 'end', family), 'rdcuxhci')
        add('ref-bound-rdcuxhci', ok, d)
        kbd_stick('end', 'RAND2.BIN')
        return out

    e = exit_code(lines, family, 'upgrade')
    add('upgrade-exit-3', None if e is None else e == '3', 'exit %s' % e)
    up = logs.get('up-after-run')
    if up is None:
        add('stage1-read', None, 'no reading after the run')
    else:
        st = head_state(section(up, 'journal'))
        add('stage1-journal-committed', st == 'committed', 'state %s' % st)
        add('stage1-marker-present', section(up, 'marker').strip() == 'present')
        add('stage1-trigger-present', _trigger(family, up))
        ok, d = _all_on(binding(logs, 'after-run', family), 'rdcuxhci')
        add('stage1-bound-rdcuxhci', ok, d)
        if family == 'nt':
            for svc in ('xhcihlpr', 'xhcimsi'):
                s = _start4(section(up, 'start ' + svc))
                add('stage1-%s-start-4' % svc, True if s == 'absent' else s, 'key absent' if s == 'absent' else '')
        add('stage1-tree-value-gone', None if not has_section(up, 'run') else
            'xHCI98 USB Tree' not in section(up, 'run'))
        u = section(up, 'uninstall')
        if family == '9x':
            add('stage1-uninstall-entry-gone', None if not has_section(up, 'uninstall') else 'DisplayName' not in u)
        else:
            add('stage1-uninstall-entry-gone', _absent_nt(u))

    tags = fin_tags(lines, family, logs)
    if not tags:
        add('finish-read', None, 'no start after stage 1 read')
        return out
    up = logs.get('up-fin1')
    if up is None:
        add('fin1-read', None)
    else:
        add('fin1-marker-gone', section(up, 'marker').strip() == 'absent')
        st = head_state(section(up, 'journal'))
        if expect == '1132':
            add('fin1-journal-ended', journal_gone(family, up), 'state %s' % st)
        else:
            add('fin1-journal-checked', st == 'checked', 'state %s' % st)
        ok, d = _all_on(binding(logs, 'fin1', family), 'rdcuxhci')
        add('fin1-bound-rdcuxhci', ok, d)
        if family == 'nt':
            add('fin1-controller-started', started(logs.get('ctrl-fin1')))
            add('fin1-roothub-started', started(logs.get('roothub-fin1')))
            r = section(up, 'running xhci98')
            # A STATE line says it; with the finish having deleted the
            # service's key, sc.exe answers OpenService 1060 or
            # QueryServiceStatus FAILED 2, and neither is running.
            if 'STATE' in r:
                nr = 'RUNNING' not in r
            elif '1060' in r or re.search(r'QueryServiceStatus\s+FAILED\s+2\b', r):
                nr = True
            else:
                nr = None
            add('fin1-xhci98-not-running', nr)
        else:
            ok, d = started_9x(logs.get('tree-fin1'), 'VEN_1B36&DEV_000D')
            add('fin1-controller-started', ok, d)
            ok, d = started_9x(logs.get('tree-fin1'), 'ROOT_HUB')
            add('fin1-roothub-started', ok, d)
        add('fin1-finish-logged', 'finish:' in (logs.get('finlog-1') or ''))
    kbd_stick('fin1', 'RAND2.BIN')
    last = 'up-' + tags[-1]
    up = logs.get(last)
    if expect == '1131':
        t = None if up is None else _trigger(family, up)
        add('spent-after-attempts', None if t is None else (not t) and 'stopped after' in section(up, 'result') and
            'rollback failed' not in section(up, 'result').lower(),
            '%s: %s' % (last, section(up or '', 'result').strip()[:160]))
    else:
        t = None if up is None else _trigger(family, up)
        add('trigger-removed', None if t is None else not t, last)
    kbd_stick('last', 'RAND3.BIN')
    return out


def verdict(cs):
    bad = [c[0] for c in cs if c[1] is not True]
    return ('PASS' if not bad else 'FAIL'), bad
