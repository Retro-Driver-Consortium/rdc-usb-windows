"""Host checks for the installer's EHCI box (records 0002 and 0015).
checks returns [name, True/False/None, detail]; unread is never passed.
CLI: python ehcibox_eval.py --reading <folder> [--family nt|9x]
Exit 0 pass, 2 failed or unread, 1 no END. No guest is started.
"""
import argparse
import json
import os
import re

# Exact console strings: src/installer/rdcu_inst_stk.c:928,935,953,956.
FREE = 'USB 2.0 controller (EHCI): this Windows has no EHCI driver'
WINDOWS_PLAN = "USB 2.0 controller (EHCI): Windows' own driver is installed"
NUSB_PLAN = "USB 2.0 controller (EHCI): NUSB's USB 2.0 driver is installed"
# src/installer/rdcu_inst_eng.c:36364-36365, inst_eng_stk_ehci_line.
ACT = 'Setup installs the RDC EHCI driver on them (/noehci leaves it out).'
# src/installer/rdcu_inst_stk.c:873-877, inst_stk_ehci_switch.
WINDOWS = "/ehci: Windows' own EHCI driver is installed; nothing is changed."
NUSB = "/ehci: NUSB's USB 2.0 driver is installed; nothing is changed."
# src/installer/rdcu_inst_eng.c:36247-36250, question 1720.
UNTICK = ('Cannot continue: /noehci over controllers the RDC EHCI driver runs. Setup gives '
          'them back by its uninstall: run INSTALL.BAT /uninstall. Nothing has been changed.')
# src/installer/rdcu_inst_eng.c:36245-36246, the untick's stop.
UNTICK_LOG = ("stack: EHCI give-back asked over 1 of this project's controllers: "
              'stopped (question 1720)')
# src/installer/rdcu_inst_stk.c:1067-1074, inst_stk_ehci_log.
OFFER = 'stack: EHCI rule: no EHCI driver, box offered, ticked;'
# src/installer/rdcu_inst_eng.c:36179-36180, companions named by the OS.
BESIDE = "stack: EHCI box acts beside Windows' own companions (%s, %s)."
# The source's ehci_install_one (36539) logs "ehci: %s from %s: %d":
# r=1 only on success (36526). ehci_run_9x (36681) logs
# "ehci: %s helper verdict %d, outcome %d"; outcomes 0 and 1 succeed
# (36682; rdcu_inst_core.h:2355-2356). Bindings are read independently.
INSTALL_NT = r'ehci: PCI\\[^\n]+ from [^\n]*rdcuehci\.inf: 1(?:\s|$)'
INSTALL_9X = r'ehci: PCI\\[^\n]+ helper verdict \d+, outcome [01](?:\s|$)'
CTRL = ('VEN_8086&DEV_293A', 'VEN_8086&DEV_24CD')
COMP = ('VEN_8086&DEV_2934', 'VEN_8086&DEV_2935', 'VEN_8086&DEV_2936')
STICK = r'USB\VID_46F4&PID_0001\RDCUEHCISTICK'
TREE = re.compile(r'^\s*(\d+) \| status=([0-9A-Fa-f]+) \| problem=(\d+) \| (.*?) \| (.*)$')


def flat(s):
    return ' '.join((s or '').split())


def reg(text):
    out, key = {}, None
    for line in (text or '').splitlines():
        if line.startswith('[') and line.endswith(']'):
            key = line[1:-1].upper()
            out[key] = {}
        m = re.fullmatch(r'"([^"]+)"="(.*)"', line)
        if m and key:
            out[key][m[1].lower()] = m[2].replace('\\\\', '\\')
    return out


def bindings(logs, tag, family):
    if family == 'nt':
        out = {}
        # rdcudev.c show/prop: all present PCI devices, with an empty
        # SPDRP_SERVICE printed as "  service = " (no quotes or dash).
        key = None
        for line in logs.get('ctrl-' + tag, '').splitlines():
            if line.startswith('device '):
                key = line[7:].upper()
            m = re.fullmatch(r'  service = (.*)', line)
            if m and key:
                out[key] = m[1].strip().lower()
                key = None
        return out
    enums = reg(logs.get('enum-' + tag))
    classes = reg(logs.get('class-' + tag))
    # E0CM walks the current CM tree; Enum also retains ghost instances.
    present = {n['id'] for n in tree(logs.get('tree-' + tag))}
    out = {}
    for key, vals in enums.items():
        instance = re.fullmatch(r'HKEY_LOCAL_MACHINE\\ENUM\\PCI\\([^\\]+)\\([^\\]+)', key)
        if not instance:
            continue
        did = 'PCI\\' + instance[1] + '\\' + instance[2]
        if did not in present:
            continue
        image = ''
        if vals.get('driver'):
            match = [v for k, v in classes.items() if k.endswith('\\CLASS\\' + vals['driver'].upper())]
            image = match[0].get('ntmpdriver', '?') if len(match) == 1 else '?'
        out['PCI\\' + instance[1] + '\\' + instance[2]] = image.lower().removesuffix('.sys')
    return out


def controller(did, ids):
    # Only the hardware-id component of a PCI instance can identify a host.
    parts = did.upper().split('\\')
    return len(parts) == 3 and parts[0] == 'PCI' and any(
        parts[1] == i or parts[1].startswith(i + '&') for i in ids)


def selected(b, ids):
    return {k: v for k, v in b.items() if controller(k, ids)}


def no_storage(logs, family):
    # Saved no-NUSB 98 SE: the USB device exists, but no class driver binds.
    return family == '9x' and 'rdcumsc.sys' not in logs.get('files-devices', '').lower() and any(
        n['id'] == STICK and n['problem'] == 28
        for n in tree(logs.get('tree-devices')))


def storage_checks(lines, readback=None, family='nt'):
    p = 'E0 ' if family == '9x' else 'R '
    out = []
    for name in ('stick-hs', 'stick-replug', 'stick-enabled'):
        for op in ('read', 'write'):
            key = name + '-' + op
            vals = [l.split()[3] for l in lines if l.startswith(p + 'CHECK ' + key + ' ')]
            out.append([key, all(v == 'PASS' for v in vals) if vals else None, ''])
    out += [['host-readback-' + n, (readback or {}).get(n), '']
            for n in ('RAND1.BIN', 'RAND2.BIN', 'RAND3.BIN')]
    return out


def tree(text):
    out, stack = [], []
    for line in (text or '').splitlines():
        m = TREE.fullmatch(line)
        if not m:
            continue
        depth, status, problem, did, name = int(m[1]), int(m[2], 16), int(m[3]), m[4].upper(), m[5]
        while stack and stack[-1]['depth'] >= depth:
            stack.pop()
        node = dict(depth=depth, status=status, problem=problem, id=did, name=name,
                    ancestors=[v['id'] for v in stack])
        out.append(node)
        stack.append(node)
    return out


def healthy(n):
    return n['problem'] == 0 and bool(n['status'] & 8)


def checks(lines, logs, family='nt', refuse=False, alone=False, readback=None):
    p = 'E0 ' if family == '9x' else 'R '
    result = []

    def add(name, ok, detail=''):
        result.append([name, ok, detail])

    def exits(name):
        return [l.split()[-1] for l in lines if l.startswith(p + 'EXIT ' + name + ' ')]

    def code(name, accepted):
        vals = exits(name)
        add('exit-' + name, all(v in accepted for v in vals) if vals else None, ','.join(vals))

    def log(name):
        text = logs.get(name)
        # Duplicate blocks denote a repeated phase: do not silently discard
        # an earlier contrary reading or a truncated block.
        complete = p + 'LOG-BEGIN ' + name in lines and p + 'LOG-END ' + name in lines
        add('log-' + name, bool(text) and complete and not any(k.startswith(name + '#') for k in logs))
        return text or ''

    def state(tag):
        code('tree-' + tag, ('0',))
        nodes = tree(log('tree-' + tag))
        if family == 'nt':
            code('ctrl-' + tag, ('0',))
            log('ctrl-' + tag)
            code('snap-' + tag, ('0',))
            snap = log('snap-' + tag)
            add('inventory-' + tag, all(x in snap for x in ('service |', 'driverfile |', 'oeminf |'))
                and 'not opened' not in snap)
        else:
            for kind in ('enum-', 'class-'):
                text = log(kind + tag)
                add('export-' + kind + tag, text.startswith('REGEDIT4') and bool(reg(text)))
            files = log('files-' + tag)
            add('inventory-' + tag, all(x in files for x in ('--- inf', '--- drivers', '--- install folder'))
                and '.inf' in files.lower() and '.sys' in files.lower())
        b = bindings(logs, tag, family)
        e = selected(b, CTRL)
        add('ehci-present-' + tag, len(e) == 1 and len([n for n in nodes if controller(n['id'], CTRL)]) == 1)
        c = selected(b, COMP)
        cn = [n for n in nodes if controller(n['id'], COMP)]
        add('companions-' + tag, (not c and not cn) if alone else
            len(c) == 3 and all(sum(controller(k, (i,)) for k in c) == 1 for i in COMP)
            and all(v in ('uhcd', 'usbuhci') for v in c.values())
            and len(cn) == 3 and all(healthy(n) for n in cn))
        return e, c, nodes

    def run(name, accepted):
        code(name, accepted)
        return flat(log('out-' + name)), log('log-' + name)

    add('end', p + 'END' in lines)
    missing_storage = no_storage(logs, family)
    unread_stick = 'stick not read: no storage driver'
    before, companions, _ = state('before')
    plan, planlog = run('list', ('0',))
    if refuse:
        add('base-other-stack', bool(before) and all(v not in ('rdcuehci', '?') for v in before.values()))
        expected = NUSB if family == '9x' else WINDOWS
        label = NUSB_PLAN if family == '9x' else WINDOWS_PLAN
        add('refusal-plan', label in plan)
        add('box-not-offered', 'box not offered;' in planlog and 'box offered, ticked;' not in planlog)
        out, refusedlog = run('refuse', ('1',))
        add('refusal-wording', expected in out)
        add('no-install-call', 'ehci: PCI' not in refusedlog)
        after, c, _ = state('refused')
        add('refusal-bindings', before == after and companions == c)
        kinds = ('snap-',) if family == 'nt' else ('enum-', 'class-', 'files-')
        for k in kinds:
            a, b = logs.get(k + 'before'), logs.get(k + 'refused')
            add('nothing-staged-' + k, a == b if a and b else None)
        return result
    add('offered-plan', FREE in plan and ACT in plan)
    add('box-offered-ticked', OFFER in planlog)
    add('base-unserved', bool(before) and all(v in ('', '-') for v in before.values()))
    out, instlog = run('install', ('0', '3'))
    add('install-per-controller', bool(re.search(INSTALL_9X if family == '9x' else INSTALL_NT, instlog, re.I)))
    if not alone:
        uhci = next(iter(companions.values()), '?')
        add('beside-companions', BESIDE % (uhci, 'usbohci' if uhci == 'usbuhci' else 'openhci') in instlog)
    first = exits('uninstall')
    retry = exits('uninstall-retry')
    retried = bool(retry) or p + 'NOTE uninstall-retry' in lines
    last = retry if retried else first
    accepted = last in (['0'], ['3']) and (not retried or first == ['4'])
    unread = 'uninstall did not finish with an accepted exit'
    for tag in ('boot', 'devices', 'unplugged', 'replugged', 'disabled', 'enabled', 'unticked', 'final'):
        start = len(result)
        e, c, nodes = state(tag)
        add('companions-unchanged-' + tag, c == companions)
        add('binding-' + tag, all(v not in ('rdcuehci', '?') for v in e.values()) if tag == 'final' else
            bool(e) and all(v == 'rdcuehci' for v in e.values()))
        en = [n for n in nodes if controller(n['id'], CTRL)]
        if tag not in ('disabled', 'final'):
            add('ehci-started-' + tag, len(en) == 1 and healthy(en[0]))
        if tag == 'disabled':
            add('ehci-disabled', len(en) == 1 and not (en[0]['status'] & 8) and en[0]['problem'] == 22)
        sticks = [n for n in nodes if n['id'] == STICK and
                  any(controller(a, CTRL) for a in n['ancestors'])]
        if tag in ('devices', 'replugged', 'enabled'):
            # Topology reads the USB device, independent of a storage front end.
            add('stick-on-ehci-' + tag, bool(sticks))
            if not alone:
                for hid in ('keyboard', 'mouse'):
                    h = [n for n in nodes if hid in n['name'].lower() and
                         any(controller(a, COMP) for a in n['ancestors'])]
                    add(hid + '-on-companion-' + tag, bool(h) and all(healthy(n) for n in h))
        if tag == 'unplugged':
            add('stick-gone', not any(n['id'] == STICK for n in nodes))
        if tag == 'final' and not accepted:
            result[start:] = [[name, None, unread] for name, _, _ in result[start:]]
    final = logs.get('snap-final' if family == 'nt' else 'files-final', '')
    remains = ('service | rdcuehci |', 'driverfile | rdcuehci.sys |') if family == 'nt' else ('rdcuehci',)
    add('uninstall-clean', bool(final) and not any(word in final.lower() for word in remains) if accepted else None,
        '' if accepted else unread)
    for name in ('disable', 'enable'):
        code(name, ('0', '3'))
        log('out-' + name)
    out, noehcilog = run('noehci', ('1',))
    add('untick-refused', UNTICK in out)
    add('untick-stop-logged', UNTICK_LOG in flat(noehcilog))
    if retried:
        add('exit-uninstall-first', first == ['4'] if first else None, ','.join(first))
        log('out-uninstall-retry')
        log('log-uninstall-retry')
    add('exit-uninstall', last in (['0'], ['3']) if last else None, ','.join(last))
    log('out-uninstall')
    log('log-uninstall')
    hs = storage_checks(lines, readback, family)[0]
    add('stick-hs-read', None if missing_storage else hs[1], unread_stick if missing_storage else '')
    if not alone:
        vals = [l for l in lines if l.startswith(p + 'CHECK kbd ')]
        add('keyboard-typed', all(l.startswith(p + 'CHECK kbd PASS ') for l in vals) if vals else None)
    return result


def verdict(cs):
    if not cs:
        return 'NOT READ', []
    bad = [c[0] for c in cs if c[1] is not True]
    return ('FAIL' if any(c[1] is False for c in cs) else 'NOT READ' if bad else 'PASS'), bad


def exit_status(cs):
    if not any(c[0] == 'end' and c[1] is True for c in cs):
        return 1
    return 0 if verdict(cs)[0] == 'PASS' else 2


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--reading', required=True)
    ap.add_argument('--family', choices=('nt', '9x'), default='nt')
    ap.add_argument('--ehci-refuse', action='store_true')
    ap.add_argument('--ehci-alone', action='store_true')
    a = ap.parse_args()
    path = os.path.join(a.reading, 'result.json')
    with open(path) as f:
        rec = json.load(f)
    # Use raw serial blocks, so a missing block cannot become an absence.
    lines, logs = [], {}
    prefix = 'E0 ' if a.family == '9x' else 'R '
    for tag in rec['boots']:
        with open(os.path.join(a.reading, 'serial-%s.log' % tag), encoding='latin-1') as f:
            cur, buf = None, []
            for raw in f:
                line = raw.rstrip('\r\n')
                if line.startswith(prefix):
                    lines.append(line)
                if line.startswith(prefix + 'LOG-BEGIN '):
                    cur, buf = line.split(' ', 2)[2], []
                elif line == prefix + 'LOG-END ' + str(cur):
                    name = cur
                    i = 2
                    while name in logs:
                        name = cur + '#' + str(i)
                        i += 1
                    logs[name], cur = '\n'.join(buf), None
                elif cur:
                    buf.append(line)
    want = rec.get('rand_sha256')
    back = {k: bool(want) and v == want for k, v in rec.get('stick_readback_sha256', {}).items()}
    cs = checks(lines, logs, a.family, a.ehci_refuse, a.ehci_alone, back)
    rec.update(ehcibox_checks=cs, ehcibox_verdict=verdict(cs)[0],
               storage_checks=storage_checks(lines, back, a.family))
    with open(path, 'w') as f:
        json.dump(rec, f, indent=1)
    for name, ok, detail in cs:
        print('%s %s %s' % ({True: 'PASS', False: 'FAIL', None: 'NOT READ'}[ok], name, detail))
    return exit_status(cs)


if __name__ == '__main__':
    raise SystemExit(main())
