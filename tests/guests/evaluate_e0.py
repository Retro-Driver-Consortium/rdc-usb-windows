"""Reads what run_e0.py left in <work>/<guest> and says, for each item of
reading E0, what was seen: the controller's start, the keyboard, the
mouse, the stick, the composite audio device, and the controller's
disable, enable, remove and scan. Writes summary.txt beside result.json
and prints it.

  python evaluate_e0.py <work>/<guest> [<work>/<guest> ...]

Each item is 'read working', 'read failing' or 'not read', with the lines
it rests on. The verdict is the evidence's, nothing more: an item is
working only when every reading it names was seen.
"""

import json
import os
import sys

XHC = 'PCI\\VEN_1B36&DEV_000D'
HID = 'VID_0627&PID_0001'
STICK = 'VID_46F4&PID_0001'
AUDIO = 'VID_46F4&PID_0002'
DN_STARTED = 0x8


def load(d):
    with open(os.path.join(d, 'result.json')) as f:
        rec = json.load(f)
    logs = {}
    ld = os.path.join(d, 'logs')
    if os.path.isdir(ld):
        for n in os.listdir(ld):
            with open(os.path.join(ld, n), encoding='latin-1') as f:
                logs[n[:-4]] = f.read()
    return rec, logs


def tree(text):
    """E0CM tree lines: (depth, status, problem, id, name)."""
    out = []
    for l in (text or '').splitlines():
        p = [x.strip() for x in l.split('|')]
        if len(p) < 5 or not p[0].isdigit():
            continue
        st = pr = None
        if p[1].startswith('status='):
            st = int(p[1][7:], 16)
        if p[2].startswith('problem=') and p[2][8:].isdigit():
            pr = int(p[2][8:])
        out.append((int(p[0]), st, pr, p[3], '|'.join(p[4:])))
    return out


def subtree(t, match):
    """The first node whose id contains match, and the nodes under it."""
    for i, n in enumerate(t):
        if match.upper() in n[3].upper():
            sub = [n]
            for m in t[i + 1:]:
                if m[0] <= n[0]:
                    break
                sub.append(m)
            return sub
    return []


def fmt(n):
    st = '%08X' % n[1] if n[1] is not None else '-'
    return '%s"%s" %s status %s problem %s' % ('  ' * 0, n[4], n[3], st, n[2])


def checks(rec):
    c = {}
    for l in rec['lines']:
        if l.startswith('E0 CHECK '):
            p = l.split(' ', 3)
            c[p[2]] = p[3] if len(p) > 3 else ''
    return c


def exits(rec):
    e = {}
    for l in rec['lines']:
        if l.startswith('E0 EXIT '):
            p = l.split()
            if len(p) >= 4:
                e[p[2]] = p[3]
    return e


def started(n):
    return n is not None and n[2] == 0 and n[1] is not None and (n[1] & DN_STARTED) != 0


def item_controller(rec, logs, out):
    ev = []
    ok = None
    e = exits(rec)
    ev.append('install exit code %s' % e.get('install', 'not seen'))
    t = tree(logs.get('tree-start'))
    sub = subtree(t, XHC)
    if not t:
        return 'not read', ev + ['no device tree from phase 2']
    if not sub:
        return 'read failing', ev + ['no %s in the device tree' % XHC]
    for n in sub[:3]:
        ev.append(fmt(n))
    ok = started(sub[0]) and len(sub) > 1 and started(sub[1])
    tr = logs.get('xhcitr-start', '')
    ev.append('XHCITR /report: %d lines, exit %s' % (len(tr.splitlines()), e.get('xhcitr-start', '-')))
    for l in report_facts(tr):
        ev.append('report: ' + l)
    for l in report_facts(logs.get('xhcitr-devices', '')):
        if 'USB devices' in l:
            ev.append('report after the four devices: ' + l)
            break
    return ('read working' if ok else 'read failing'), ev


def report_facts(tr):
    """The lines of XHCITR's report that say which driver runs and how the
    controller stands: the tool's banner, the driver version line, the
    controller's status and problem code, the system line."""
    out = []
    want = ('RDC USB Tree', 'Driver version:', 'Status:', 'Problem code:', 'USB devices',
            'Build:', 'OS  ')
    for l in tr.splitlines():
        t = l.strip().lstrip('|').strip()
        if any(t.startswith(w) or (w == 'USB devices' and w in t and t[:1].isdigit()) for w in want):
            if t not in out:
                out.append(t)
    return out[:12]


def nodes_with(t, match):
    return [n for n in t if match.upper() in n[3].upper()]


def item_kbd(rec, logs, check='kbd', snap='tree-devices'):
    c = checks(rec)
    tok = rec.get('kbd_tokens', {}).get(check)
    ev = []
    if check not in c:
        return 'not read', ['no %s check reported' % check]
    held = (rec.get('kbd_withheld') or {}).get(check)
    if held:
        return 'not read', ['rig: input withheld, no key was sent (%s); no verdict on the keyboard' % held]
    seen = [l for l in rec['lines'] if l.startswith('E0 KBD ')]
    arrived = tok is not None and ('E0 KBD ' + tok) in seen
    ev.append('guest: %s %s; host token %s %s' % (check, c[check], tok, 'arrived on COM1' if arrived else 'not seen on COM1'))
    for n in nodes_with(tree(logs.get(snap)), HID):
        ev.append(fmt(n))
    return ('read working' if arrived and c[check].startswith('PASS') else 'read failing'), ev


def item_mouse(rec, logs, check='mouse', snap='tree-devices'):
    """QEMU's active mouse alone does not show the guest's driver at work
    (QEMU keeps a mouse active once it was polled), nor a changed screen
    alone (other windows change it): the HID mouse must also be in the
    device tree, started, at the snapshot that follows."""
    m = rec.get('mouse', {}).get(check)
    if not m:
        return 'not read', ['no mouse reading for %s' % check]
    ev = ['info mice: ' + m['info_mice'].replace('\r\n', ' / ').replace('\n', ' / '),
          'screen: %s pixels changed, box %s' % (m['pixels_changed'], m['box'])]
    mice = [n for n in nodes_with(tree(logs.get(snap)), HID) if 'mouse' in n[4].lower()]
    ev.append('in the tree (%s): %s' % (snap, '; '.join(fmt(n) for n in mice) if mice else 'no HID mouse'))
    ok = m['usb_mouse_active'] and m['pixels_changed'] and m['pixels_changed'] > 0 \
        and bool(mice) and all(started(n) for n in mice)
    return ('read working' if ok else 'read failing'), ev


def item_stick(rec, check='stick', name='RAND1.BIN'):
    c = checks(rec)
    w, r = c.get(check + '-write'), c.get(check + '-read')
    if w is None and r is None:
        return 'not read', ['no %s check reported' % check]
    back = rec.get('stick_readback_sha256', {}).get(name)
    same = back is not None and back == rec.get('rand_sha256')
    ev = ['guest: %s-write %s; %s-read %s' % (check, w, check, r),
          'host: %s on the stick image, SHA-256 %s, %s RAND.BIN %s' % (
              name, back or 'not found', 'equal to' if same else 'not equal to', rec.get('rand_sha256'))]
    ok = (w or '').startswith('PASS') and (r or '').startswith('PASS') and same
    return ('read working' if ok else 'read failing'), ev


def audio_driver(name):
    """Which driver a device name says is bound to an audio function: the
    test set's uac1 names its devices with "(RDC)" (its INF's "USB Audio 1.0
    for testing (RDC)", or the device's product string with " test (RDC)");
    Windows' own usbaudio.sys names it "USB Audio Device"."""
    n = (name or '').strip()
    if 'audio' not in n.lower():
        return None
    if '(RDC)' in n:
        return 'uac1'
    if n.lower() == 'usb audio device':
        return 'usbaudio'
    return 'other'


def audio_drivers(nodes):
    """The drivers the audio functions among nodes (tree tuples) are bound
    to, by name, as a sorted list with no repeat."""
    return sorted(set(d for d in (audio_driver(n[4]) for n in nodes) if d))


def audio_driver_text(drivers):
    names = {'uac1': "the test set's uac1 (rdcuuac1.sys)", 'usbaudio': "Windows' own usbaudio.sys",
             'other': 'a driver not named'}
    return ' and '.join(names[d] for d in drivers) if drivers else 'no audio function named'


def audio_evidence(rec, drivers):
    """The lines about which audio driver bound and what the sound did:
    the driver the names say, the guest's check of the uac1 image in
    SYSTEM32\\DRIVERS, and each start's capture of what reached the device."""
    ev = ['audio driver bound: ' + audio_driver_text(drivers)]
    c = checks(rec)
    if 'audio-uac1-file' in c:
        ev.append('guest: audio-uac1-file %s' % c['audio-uac1-file'])
    for tag, s in sorted((rec.get('audio_capture') or {}).items()):
        ev.append('audio capture %s: %d bytes, %d samples not 0' % (tag, s.get('bytes', 0), s.get('nonzero_samples', 0)))
    return ev


def audio_tree_name(rec, logs):
    """The snapshot the audio device is read from: the one after the plug,
    or, when the test uac1 was staged for it, the one after the enable, since
    the host answers the copy prompt after the plug snapshot (riguac1-98se-1:
    problem 1 then, problem 0 and the uac1's name later)."""
    if rec.get('audio_driver') == 'uac1' and logs.get('tree-enabled'):
        return 'tree-enabled'
    return 'tree-devices'


def item_audio(rec, logs):
    if 'audio' in (rec.get('not_plugged') or []):
        return 'not read', ['not plugged on %s (docs/issues/0019)' % rec.get('system')]
    t = tree(logs.get(audio_tree_name(rec, logs)))
    if not t:
        return 'not read', ['no device tree after the plug']
    ns = nodes_with(t, AUDIO)
    if not ns:
        return 'read failing', ['no device with %s in the tree' % AUDIO]
    ev = [fmt(n) for n in ns]
    # The functions Windows makes of it hang under it: the nodes below
    # the first node with the audio device's ids.
    sub = subtree(t, AUDIO)
    for n in sub[1:]:
        if n not in ns:
            ev.append('under it: ' + fmt(n))
    drivers = audio_drivers(ns + [n for n in sub if n not in ns])
    ev += audio_evidence(rec, drivers)
    ok = all(started(n) for n in ns) and len(ns) + len(sub) > 2
    # A reading that staged the test set's uac1 for the device asked for
    # it: the device bound to Windows' own usbaudio.sys instead (the
    # staging did not outrank it) is not that reading, and that driver
    # stops Windows at the device's first sound (docs/issues/0019).
    if rec.get('audio_driver') == 'uac1' and drivers != ['uac1']:
        ok = False
        ev.append('the test uac1 was staged and not every audio function bound to it '
                  '(docs/issues/0019: usbaudio.sys stops Windows here)')
    return ('read working' if ok else 'read failing'), ev


def item_devseq(rec, logs):
    e = exits(rec)
    c = checks(rec)
    ev = []
    notes = [l for l in rec['lines'] if l.startswith('E0 NOTE stick-')]
    if 'cm-disable' not in e:
        return 'not read', ['the sequence did not run']
    td = subtree(tree(logs.get('tree-disabled')), XHC)
    ev.append('disable: E0CM exit %s: %s' % (e.get('cm-disable'), explain(' '.join(logs.get('cm-disable', '').split()))))
    for k, what in (('cm-disable-nostick', 'disable again, the stick unplugged'),
                    ('cm-disable-nohid', 'disable a third time, the keyboard and mouse unplugged too')):
        if k in e:
            ev.append('%s: E0CM exit %s: %s' % (what, e.get(k), explain(' '.join(logs.get(k, '').split()))))
    ev.append('controller after the disable: %s' % (fmt(td[0]) if td else 'not in the tree'))
    ev += [n for n in notes if 'disabled' in n]
    te = subtree(tree(logs.get('tree-enabled')), XHC)
    ev.append('enable: E0CM exit %s; controller then %s' % (e.get('cm-enable'), fmt(te[0]) if te else 'not in the tree'))
    trt = tree(logs.get('tree-removed'))
    tr = subtree(trt, XHC)
    ev.append('remove: E0CM exit %s; controller then %s' % (
        e.get('cm-remove'), fmt(tr[0]) if tr else ('not in the tree' if trt else 'no tree snapshot')))
    ev += [n for n in notes if 'removed' in n]
    ts = subtree(tree(logs.get('tree-rescanned')), XHC)
    ev.append('scan: E0CM exit %s; controller then %s' % (e.get('cm-rescan'), fmt(ts[0]) if ts else 'not in the tree'))
    res = {}
    for k, fn in (('stick-enable', lambda: item_stick(rec, 'stick-enable', 'RAND2.BIN')),
                  ('kbd-enable', lambda: item_kbd(rec, logs, 'kbd-enable', 'tree-enabled')),
                  ('mouse-enable', lambda: item_mouse(rec, logs, 'mouse-enable', 'tree-enabled')),
                  ('stick-rescan', lambda: item_stick(rec, 'stick-rescan', 'RAND3.BIN')),
                  ('kbd-rescan', lambda: item_kbd(rec, logs, 'kbd-rescan', 'tree-rescanned')),
                  ('mouse-rescan', lambda: item_mouse(rec, logs, 'mouse-rescan', 'tree-rescanned'))):
        v, sub = fn()
        res[k] = v
        ev.append('%s: %s; %s' % (k, v, '; '.join(sub)))
    a_after = nodes_with(tree(logs.get('tree-rescanned')), AUDIO)
    # A device the reading never plugged is not asked for after the scan.
    a_skipped = 'audio' in (rec.get('not_plugged') or [])
    ev.append('audio after the scan: ' + ('; '.join(fmt(n) for n in a_after) if a_after
                                          else 'not plugged' if a_skipped else 'not in the tree'))
    # The disable counts only when it was taken with the four devices
    # plugged; one taken only after unplugging some is reported above.
    disabled = bool(td) and td[0][2] == 22 and e.get('cm-disable') == '0'
    # Removed: a tree was read and the controller is gone from it, or (2000
    # and later re-report the device the bus still holds at once) present
    # again with no driver, not started. A missing or empty tree snapshot
    # is no evidence that the controller disappeared.
    removed = bool(trt) and (not tr or (tr[0][1] is not None and not (tr[0][1] & DN_STARTED) and not tr[0][4].strip()))
    back = bool(te) and started(te[0]) and bool(ts) and started(ts[0])
    ok = disabled and removed and back and all(v == 'read working' for v in res.values()) \
        and all(started(n) for n in a_after) and (bool(a_after) or a_skipped)
    return ('read working' if ok else 'read failing'), ev


SETUPAPI_ERRORS = {'0xE0000231': 'ERROR_NOT_DISABLEABLE, the device cannot be disabled'}


def explain(text):
    for k, v in SETUPAPI_ERRORS.items():
        if str(int(k, 16)) in text:
            text += ' (%s: %s)' % (k, v)
    return text


def evaluate(d):
    rec, logs = load(d)
    lines = []
    lines.append('E0 reading: %s, base %s, %s' % (rec['system'], rec['base'], rec['qemu']))
    lines.append('starts: %s; %s s in all' % (', '.join(rec['boots']), rec['seconds']))
    keep = ('Caption=', 'Version=', 'CSDVersion=', 'OSLanguage=', '"Version"=', '"VersionNumber"=',
            '"SubVersionNumber"=', '"ProductName"=')
    osl = '; '.join(l.strip() for l in logs.get('os', '').splitlines() if l.strip().startswith(keep))
    ver = ' '.join(l.strip() for l in logs.get('ver', '').splitlines() if l.strip())
    if ver:
        osl = (osl + '; ver: ' + ver) if osl else 'ver: ' + ver
    lines.append('the system says: ' + (osl or 'not read'))
    lines.append('before the install (package list): ' +
                 '; '.join(l.strip() for l in logs.get('list-before', '').splitlines() if l.strip())[:600])
    items = [('controller starts', item_controller(rec, logs, None)),
             ('keyboard', item_kbd(rec, logs)),
             ('mouse', item_mouse(rec, logs)),
             ('stick', item_stick(rec)),
             ('composite audio device', item_audio(rec, logs)),
             ('disable, enable, remove, scan', item_devseq(rec, logs))]
    out = {}
    for name, (v, ev) in items:
        out[name] = v
        lines.append('')
        lines.append('%s: %s' % (name, v))
        for e in ev:
            lines.append('    ' + e)
    text = '\n'.join(lines) + '\n'
    with open(os.path.join(d, 'summary.txt'), 'w') as f:
        f.write(text)
    with open(os.path.join(d, 'summary.json'), 'w') as f:
        json.dump(out, f, indent=1)
    return text


def main():
    for d in sys.argv[1:]:
        print(evaluate(d))


if __name__ == '__main__':
    main()
