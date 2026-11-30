"""Host checks of the window rig. Python 3, standard library; no guest."""
import argparse
import contextlib
import io
import json
from pathlib import Path
import re
import sys
import shutil
import uuid
from unittest.mock import patch

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE.parents[1] / 'host'))
from check_icons import check_icons
import run_treewin as r

RESULTS = []


def check(name, got, want=True):
    ok = got == want
    RESULTS.append(ok)
    print('%s %s%s' % ('PASS' if ok else 'FAIL', name, '' if ok else ': %r != %r' % (got, want)))


def good_lines():
    return ['E0 CHECK %s PASS fixture' % n for n in r.REQUIRED] + [
        'E0 VALUE level2 RdcUsbLogVerbosity 2', 'E0 VALUE level1 RdcUsbLogVerbosity 1',
        'E0 END'] + ['E0 VALUE %s %s %s' % (n, setting, ('0' if n == 'cli-bad' else '1') if isinstance(vals, str) else vals[0])
                     for n, (setting, vals, code) in r.CLI.items()] + [
        'E0 EXIT %s %d' % (n, code) for n, (setting, vals, code) in r.CLI.items()] + ['E0 EXIT %s 0' % n for n in r.SCENARIOS]


def scripts():
    markers = {}
    for ext, parent in [('CMD', 'TLEG.CMD'), ('BAT', 'TLEG.BAT')]:
        s = (HERE / 'guest' / ('WLEG.' + ext)).read_text()
        old = (HERE.parent / 'tree' / 'guest' / parent).read_text()
        check(ext + ' installation and device phases unchanged', s.split(':ph3\n')[0], old.split(':ph3\n')[0])
        defined = set(x.lower() for x in re.findall(r'^:(\w+)', s, re.M))
        used = set(x.lower() for x in re.findall(r'\b(?:goto|call)\s+:?(\w+)', s, re.I)) - {'eof'}
        # External CALLs begin with %XC%, and do not match this label pattern.
        check(ext + ' labels defined', sorted(used - defined), [])
        wants = re.findall(r'E0 WANT win (\S+) (\d+)>COM1\n([^\n]+)', s)
        markers[ext] = {n: int(sec) for n, sec, wait in wants}
        check(ext + ' scenarios match host', sorted(markers[ext]), sorted(r.SCENARIOS))
        exits = set(re.findall(r'E0 EXIT (\S+) 0 >COM1', s))
        check(ext + ' exits for every scenario', sorted(set(r.SCENARIOS) - exits), [])
        for n, sec, wait in wants:
            if ext == 'CMD':
                check(ext + ' wait ' + n, 'ping -n %d ' % (int(sec) + 1) in wait)
            else:
                check(ext + ' wait ' + n, wait.count('x'), (int(sec) + 9) // 10)
        cli = re.findall(r'(?:call :tree|call %XC%:\\WTR9.BAT) (cli-\S+) box (.*)', s)
        check(ext + ' all cli commands use Tree helper', [n for n, args in cli], list(r.CLI))
        check(ext + ' cli before window', s.index('cli-lv2') < s.index('E0 WANT win tree'))
        expected_args = ['/setlevel rdcuxhci~2', '/setlevel rdcuxhci~1',
                         '/set RdcUsbLogDebugView~1 /yes', '/set RdcUsbLogDebugView~default /yes',
                         '/set RdcUsbLogDebugView~5 /yes', '/setlevel rdcuxhci~9']
        check(ext + ' cli arguments', [args for n, args in cli], expected_args)
        for n, args in cli:
            check(ext + ' cli readback ' + n, 'WCLI.VBS ' + n in s)
        check(ext + ' start wait at least 45 s', 'ping -n 51' in s if ext == 'CMD' else 'E0NAP.BAT xxxxx\n' in s)
        have = set(x.name for folder in [HERE / 'guest', HERE.parent / 'tree' / 'guest',
                                        HERE.parent / 'matrix' / 'guest', HERE.parent / 'cmdline' / 'guest', HERE.parent / 'guest'] for x in folder.iterdir())
        named = set(re.findall(r'%XC%:\\(\w+\.(?:VBS|BAT|EXE))', s))
        check(ext + ' medium dependencies exist', sorted(named - have - {'E0CM.EXE'}), [])
    helper = (HERE / 'guest' / 'WTR9.BAT').read_text()
    inherited = (HERE.parent / 'tree' / 'guest' / 'TR9.BAT').read_text()
    helper = helper.replace('WTR9.BAT', 'TR9.BAT')
    helper = helper.replace('if exist C:\\E0\\CX.TXT del C:\\E0\\CX.TXT\n', '')
    helper = helper.replace('if exist C:\\E0\\X.TXT copy C:\\E0\\X.TXT C:\\E0\\CX.TXT>NUL\n', '')
    check('9x Tree helper launch protocol unchanged', helper, inherited)
    c = (HERE.parent / 'cmdline' / 'guest' / 'CLEG.CMD').read_text()
    n = (HERE / 'guest' / 'WLEG.CMD').read_text()
    check('NT disappearance poll reused', c[c.index('rem :gone'):c.index(':stick\n')] in n)
    for f in HERE.rglob('*'):
        if not f.is_file() or '__pycache__' in f.parts:
            continue
        b = f.read_bytes()
        check(f.name + ' ASCII and controls', all(x in (9, 10, 13) or 32 <= x < 127 for x in b))
        check(f.name + ' CRLF', b.endswith(b'\r\n') and b'\n' not in b.replace(b'\r\n', b'') and b'\r' not in b.replace(b'\r\n', b''))
        if f.parent.name == 'guest':
            check(f.name + ' 8.3', bool(re.fullmatch(r'[A-Z0-9]{1,8}\.[A-Z]{3}', f.name)))
    return markers


VALID = set('esc ret tab backspace delete home end up down left right spc ctrl alt shift meta_l menu'.split()) | {
    'f%d' % n for n in range(1, 13)} | set('abcdefghijklmnopqrstuvwxyz0123456789') | set(r.q.QCODE_OF.values())


def step_time(steps, guest, validate=False):
    total = 0
    for step in steps:
        kind = step[0]
        if kind == 'keys':
            for chord in step[1] if validate else []:
                for layout in ('qwerty', 'dvorak'):
                    codes = r.q.chord_qcodes(chord, layout)
                    check('key %s %s' % (chord, layout), all(k in VALID for k in codes))
            total += 1.5 * len(step[1])
        elif kind == 'text':
            for c in step[1].format(out='E'):
                for layout in ('qwerty', 'dvorak'):
                    r.q.char_qcodes(c, layout)
            total += .3 * len(step[1])
        elif kind == 'sleep':
            total += step[1]
        elif kind == 'focus':
            total += 4.5
        elif kind == 'tray-click':
            # Allow two positioning loops (overflow and icon), plus capture work.
            total += 80
        elif kind == 'folder':
            total += 1.5 * len(r.FOLDER_KEYS[guest]) + 3
        else:
            check('step operation ' + kind, kind in ('shot', 'alt-tab'))
    return total


def actions(icons):
    obj = object.__new__(r.Treewin)
    obj.qmp = 1
    obj.layout = 'dvorak'
    obj.out_letter = 'E'
    obj.a = argparse.Namespace(guest='xp')
    shots, keys, texts = [], [], []
    obj.shot = shots.append
    obj.keys = lambda n, seq: keys.extend(seq)
    obj.note = lambda s: None
    obj.focused = lambda n: False
    clicks = []
    obj.tray_click = lambda n, button: clicks.append((n, button))
    with patch.object(r.time, 'sleep'), patch.object(r.q, 'send_text', side_effect=lambda p, t, l: texts.append((t, l))):
        obj.steps('fixture', [('focus',), ('keys', ['ctrl-s']), ('text', '{out}:\\REPORT.TXT'),
                              ('sleep', 5), ('shot', 'dialog'), ('alt-tab',), ('tray-click', 'right'), ('folder',)])
    check('focus and explicit alt-tab', keys.count('alt-tab'), 2)
    check('typed out path with layout', texts[0], ('E:\\REPORT.TXT', 'dvorak'))
    check('screens labelled', 'win-fixture-dialog' in shots)
    check('tray click dispatched', clicks, [('win-fixture-tray-006', 'right')])
    check('no shell tab navigation', keys.count('tab'), 0)
    with patch.object(r.rt.Tree, 'on_line') as parent, patch.object(obj, 'steps') as steps:
        obj.on_line('E0 NOTE out disk E', None)
        check('out letter marker', obj.out_letter, 'E')
        original = r.rt.rm.Watch.look
        try:
            obj.on_line('E0 WANT win tree 1800', None)
            check('scenario marker dispatched', steps.call_args.args[0], 'tree')
            obj.on_line('E0 WANT tree cli-lv2 box', None)
            check('cli box marker delegated', parent.call_args.args[0], 'E0 WANT tree cli-lv2 box')
            check('wizard watcher disabled for cli boxes', r.rt.rm.Watch.look(None), None)
            obj.on_line('E0 WANT plug stick', None)
            check('other markers delegated', parent.call_args.args[0], 'E0 WANT plug stick')
            try:
                obj.on_line('E0 WANT win unknown 10', None)
            except ValueError:
                check('unknown marker rejected', True)
            else:
                check('unknown marker rejected', False)
        finally:
            r.rt.rm.Watch.look = original
    check('guest profiles', set(r.GUESTS).issubset(r.rt.run_e0.PROFILES))
    check('all icon scenarios use mouse', all(any(s[0] == 'tray-click' for s in r.SCENARIOS[n])
          for n in ('icon-open', 'icon', 'quick-icon')))
    # The adapter keeps evidence through the same q.grab path as real runs.
    del obj.tray_click
    obj.dir, obj.shots = 'fixture', 'fixture'
    for guest in r.GUESTS:
        obj.a.guest = guest
        screen = tray_image(icons, ('rdcutree.ico', 270, 214), other_green_left=290)
        with patch.object(r.q, 'grab', return_value=screen), patch.object(r.q, 'write_png') as png, patch.object(r.pointer, 'Pointer') as mouse, patch.object(r.time, 'sleep'):
            obj.tray_click('fixture', 'right')
            check(guest + ' tray click positions', mouse.return_value.to.call_args.args, ((278, 222),))
            check(guest + ' tray click button', mouse.return_value.click.call_args.args, ('right',))
            check(guest + ' retained click pair', [Path(c.args[0]).name for c in png.call_args_list][-2:], ['fixture-before.png', 'fixture-after.png'])
    obj.a.guest = '7'
    with patch.object(r.q, 'grab', return_value='screen'), patch.object(r.q, 'write_png'), patch.object(r.pointer, 'mark', side_effect=[None, (280, 160)]) as mark, patch.object(r.pointer, 'overflow_arrow', return_value=(100, 220)), patch.object(r.pointer, 'Pointer') as mouse, patch.object(r.time, 'sleep'):
        obj.tray_click('fixture', 'left')
        check('overflow then icon positions', [c.args[0] for c in mouse.return_value.to.call_args_list], [(100, 220), (280, 160)])
        check('expanded overflow mark search', mark.call_args.kwargs, {'overflow': True})
    obj.a.guest = '98se'
    with patch.object(r.q, 'grab', return_value='screen'), patch.object(r.q, 'write_png'), patch.object(r.pointer, 'mark', return_value=None), patch.object(r.pointer, 'Pointer') as mouse:
        try:
            obj.tray_click('fixture', 'left')
        except RuntimeError:
            check('missing mark prevents click', mouse.return_value.click.call_count, 0)
        else:
            check('missing mark prevents click', False)
    with patch.object(r.q, 'grab', return_value='screen'), patch.object(r.q, 'write_png'), patch.object(r.pointer, 'mark', return_value=(280, 220)), patch.object(r.pointer, 'Pointer') as mouse:
        mouse.return_value.to.side_effect = RuntimeError('cursor lost')
        try:
            obj.tray_click('fixture', 'left')
        except RuntimeError:
            check('failed convergence prevents click', mouse.return_value.click.call_count, 0)
        else:
            check('failed convergence prevents click', False)


@contextlib.contextmanager
def work_folder():
    # Use ordinary inherited permissions on restricted Windows accounts.
    path = HERE / ('selftest-' + uuid.uuid4().hex)
    path.mkdir()
    try:
        yield str(path)
    finally:
        shutil.rmtree(path)


def reports():
    lines = good_lines()
    check('complete fixture passes', all(x[1] == 'PASS' for x in r.verdicts(lines)))
    for missing in ('E0 CHECK eject-present ', 'E0 CHECK eject-gone ', 'E0 VALUE level2 ', 'E0 EXIT save ', 'E0 END'):
        got = r.verdicts([l for l in lines if not l.startswith(missing)])
        check('missing evidence fails: ' + missing, any(x[1] == 'FAIL' for x in got))
    got = r.verdicts(lines + ['E0 CHECK eject-gone FAIL still mounted'])
    check('conflicting eject fails', dict((n, s) for n, s, d in got)['eject-gone-verdict'], 'FAIL')
    got = r.verdicts([l.replace('level2 RdcUsbLogVerbosity 2', 'level2 RdcUsbLogVerbosity absent') for l in lines])
    check('absent level fails', dict((n, s) for n, s, d in got)['level2'], 'FAIL')
    for point in r.CLI:
        for prefix in ('E0 VALUE ' + point + ' ', 'E0 EXIT ' + point + ' ',
                       'E0 CHECK ' + point + '-value ', 'E0 CHECK ' + point + '-exit '):
            check('missing cli evidence fails: ' + prefix,
                  any(x[1] == 'FAIL' for x in r.verdicts([l for l in lines if not l.startswith(prefix)])))
    for point in ('cli-bad', 'cli-lv9'):
        bad = [l.rsplit(' ', 1)[0] + ' 5' if l.startswith('E0 VALUE ' + point + ' ') else l for l in lines]
        check('changed refused value fails ' + point,
              dict((n, status) for n, status, detail in r.verdicts(bad))[point + '-readback'], 'FAIL')
    absent = [l.replace('RdcUsbLogDebugView 0', 'RdcUsbLogDebugView absent') for l in lines]
    check('absent restored default accepted', all(x[1] == 'PASS' for x in r.verdicts(absent)))
    bad = [l.replace('E0 EXIT cli-bad 1', 'E0 EXIT cli-bad 2') for l in lines]
    check('failed exit cannot count as refusal',
          dict((n, status) for n, status, detail in r.verdicts(bad))['cli-bad-code'], 'FAIL')
    got = r.verdicts(lines + ['E0 CHECK unexpected FAIL detail'])
    check('all guest checks retained', ('unexpected', 'FAIL', 'detail') in got)
    with work_folder() as tmp:
        d = Path(tmp)
        (d / 'files').mkdir()
        (d / 'screens').mkdir()
        for name in ('TREE.TXT', 'REP1.TXT', 'REPORT.TXT'):
            (d / 'files' / name).write_bytes(b'evidence\r\n')
        # File presence is all check examines; these are deliberately no pixels.
        for name in r.CLI:
            (d / 'screens' / ('tree-%s-1.png' % name)).write_bytes(b'')
        for name in r.SCENARIOS:
            (d / 'screens' / ('win-%s-fixture.png' % name)).write_bytes(b'')
        (d / 'result.json').write_text(json.dumps({'lines': lines}))
        a = argparse.Namespace(dir=tmp, qemu='')
        with contextlib.redirect_stdout(io.StringIO()):
            rc = r.check(a)
        check('check command passes fixture', rc, 0)
        text = (d / 'check.txt').read_text()
        check('check lists screens', 'screens/win-tree-fixture.png' in text)
        (d / 'screens' / 'tree-cli-on-1.png').unlink()
        with contextlib.redirect_stdout(io.StringIO()):
            rc = r.check(a)
        check('missing cli screen fails check', rc, 1)
        (d / 'screens' / 'tree-cli-on-1.png').write_bytes(b'')
        (d / 'files' / 'REPORT.TXT').unlink()
        with contextlib.redirect_stdout(io.StringIO()):
            rc = r.check(a)
        check('missing report fails check', rc, 1)
        (d / 'out.qcow2').write_bytes(b'fixture')
        with patch.object(r.rt, 'fat_root', return_value={'REPORT.TXT': b'new report'}) as fat:
            with contextlib.redirect_stdout(io.StringIO()):
                r.check(a)
            check('out disk reader used', fat.call_count, 1)
            check('out disk extracted', (d / 'files' / 'REPORT.TXT').read_bytes(), b'new report')
            result = json.loads((d / 'check.json').read_text())
            check('stale extracted tree cannot pass', dict((n, status) for n, status, detail in result['items'])['TREE.TXT'], 'FAIL')
        with patch.object(r.rt, 'fat_root', side_effect=ValueError('unreadable')):
            with contextlib.redirect_stdout(io.StringIO()):
                rc = r.check(a)
            check('out disk failure fails check', rc, 1)


def image(w=320, h=240, cursor=None, noise=False):
    rgb = bytearray([100, 110, 120] * (w * h))
    def put(x, y, c):
        if 0 <= x < w and 0 <= y < h:
            i = (y * w + x) * 3
            rgb[i:i + 3] = bytes(c)
    if cursor is not None:
        x, y = cursor
        for dy in range(14):
            for dx in range(min(dy // 2 + 1, 7)):
                put(x + dx, y + dy, (0, 0, 0) if dx == 0 or dx == dy // 2 else (255, 255, 255))
    if noise:
        for x in range(290, 305):
            for y in range(220, 230):
                put(x, y, (255, 255, 255))
    return r.q.Screen(w, h, bytes(rgb))


def tray_image(icons, *placements, other_green_left=None, reduced_mark_at=None):
    s = image()
    rgb = bytearray(s.rgb)

    def put(x, y, colour):
        i = (y * s.w + x) * 3
        rgb[i:i + 3] = bytes(colour)

    for name, left, top in placements:
        reduce_mark = (left, top) == reduced_mark_at
        for y, row in enumerate(icons[name][(16, 32)]):
            for x, (red, green, blue, alpha) in enumerate(row):
                if alpha:
                    colour = (red, green, blue)
                    if reduce_mark and colour == (0, 255, 0):
                        colour = (0, 130, 0)
                    put(left + x, top + y, colour)
    if other_green_left is not None:
        for y in range(218, 226):
            for x in range(other_green_left, other_green_left + 6):
                put(x, y, (0, 255, 0))
    return r.q.Screen(s.w, s.h, bytes(rgb))


def pointer_checks(icons):
    p = r.pointer
    a, b = image(cursor=(0, 0)), image(cursor=(50, 60))
    shape = p.pointer_shape(a, b, (0, 0))
    check('learned cursor offsets keep hotspot', min(x for x, y, c in shape), 0)
    check('pointer found with unrelated clock noise',
          p.find_pointer(a, image(cursor=(50, 60), noise=True), shape, (40, 40)), (50, 60))
    check('overlapping pointer drawings',
          p.find_pointer(b, image(cursor=(52, 61)), shape, (52, 61)), (52, 61))
    check('pointer at screen edge',
          p.find_pointer(b, image(cursor=(317, 220)), shape, (317, 220)), (317, 220))
    for label, f in [
            ('missing pointer fails', lambda: p.find_pointer(a, a, shape, (50, 60))),
            ('missing pinned shape fails', lambda: p.pointer_shape(a, a, (0, 0)))]:
        try:
            f()
        except RuntimeError:
            check(label, True)
        else:
            check(label, False)
    check('correction tolerance', p.correction((10, 10), (13, 7), (1, 1)), (0, 0))
    check('correction direction and bounds', p.correction((200, 10), (0, 200), (2, 2)), (-80, 80))
    check('correction leaves aligned axis', p.correction((10, 10), (10, 30), (1, 1))[0], 0)

    green, red = 'rdcutree.ico', 'rdcutree-f.ico'
    for name in (green, red):
        check('generated tray icon ' + name,
              p.mark(tray_image(icons, (name, 270, 214))), (278, 222))
        check('generated icon beside another green icon ' + name,
              p.mark(tray_image(icons, (name, 270, 214), other_green_left=290)), (278, 222))
    # The other icon ends at column 268, two columns from the mark.
    check('generated mark two columns from another green icon',
          p.mark(tray_image(icons, (green, 270, 214), other_green_left=263)), (278, 222))
    check('unrelated green icon alone', p.mark(tray_image(icons, other_green_left=290)), None)
    check('generated mark in a reduced palette shade',
          p.mark(tray_image(icons, (green, 270, 214), reduced_mark_at=(270, 214))), (278, 222))
    check('exact mark preferred to a reduced palette mark',
          p.mark(tray_image(icons, (green, 270, 214), (green, 290, 214),
                            reduced_mark_at=(270, 214))), (298, 222))
    check('no mark', p.mark(image()), None)
    overflow = tray_image(icons, (green, 270, 160))
    check('overflow outside tray strip', p.mark(overflow), None)
    check('overflow expanded search', p.mark(overflow, True), (278, 168))
    try:
        p.mark(tray_image(icons, (green, 270, 214), (green, 290, 214)))
    except RuntimeError:
        check('ambiguous mark fails', True)
    else:
        check('ambiguous mark fails', False)
    s = image()
    rgb = bytearray(s.rgb)
    for y in range(4):
        for x in range(-y, y + 1):
            i = ((220 + y) * s.w + 100 + x) * 3
            rgb[i:i + 3] = bytes((20, 20, 20))
    check('overflow triangle first column', p.overflow_arrow(r.q.Screen(s.w, s.h, bytes(rgb))), (100, 221))

    # QMP delivery is mocked; the virtual relative pointer has a 2x gain.
    pos, kept, events = [150, 100], [], []
    def qmp(port, command, args):
        events.append(args['events'])
        for e in args['events']:
            d = e['data']
            if e['type'] == 'rel':
                axis = 0 if d['axis'] == 'x' else 1
                pos[axis] = max(0, min((319, 239)[axis], pos[axis] + d['value'] * 2))
    def capture(label):
        kept.append(label)
        return image(cursor=tuple(pos))
    with patch.object(p.time, 'sleep') as sleep, patch.object(r.q, 'qmp', side_effect=qmp):
        mouse = p.Pointer(r.q, 1, capture, lambda s: None)
        mouse.to((260, 200))
        check('feedback converges', max(abs(x - y) for x, y in zip(pos, (260, 200))) <= 3)
        check('feedback at most 25 moves', len(kept) <= 26)
        check('first motion pins top-left', events[0][0]['data']['value'], -32767)
        for button, count in [('left', 2), ('right', 2), ('double', 4)]:
            events.clear()
            mouse.click(button)
            check(button + ' down/up count', len(events), count)
            check(button + ' down/up order', [e[0]['data']['down'] for e in events], [True, False] * (count // 2))
        check('button spacing 80 ms', any(c.args == (.08,) for c in sleep.call_args_list))
    with patch.object(p.time, 'sleep'), patch.object(r.q, 'qmp'), patch.object(p, 'correction', return_value=(1, 1)), patch.object(p, 'find_pointer', return_value=(40, 40)):
        kept.clear()
        # A valid learned shape; a stationary result must exhaust the bound.
        mouse.capture = lambda label: (kept.append(label) or (a if label == 'pin' else b))
        try:
            mouse.to((260, 200))
        except RuntimeError:
            check('nonconvergence fails at move limit', len(kept), 26)
        else:
            check('nonconvergence fails at move limit', False)


def main():
    argparse.ArgumentParser(description=__doc__).parse_args()
    markers = scripts()
    # Validate unique chords once, then compute each profile's wait budget.
    unique = sorted({c for steps in r.SCENARIOS.values() for step in steps if step[0] == 'keys' for c in step[1]})
    step_time([('keys', unique)], 'xp', validate=True)
    for guest in r.GUESTS:
        for name, steps in r.SCENARIOS.items():
            # Avoid repeating key diagnostics for identical actions.
            with contextlib.redirect_stdout(io.StringIO()):
                seconds = step_time(steps, guest)
            wait = markers['BAT' if guest in ('98se', 'me') else 'CMD'][name]
            check('%s %s wait margin' % (guest, name), seconds + 30 < wait)
    icons = check_icons(HERE.parents[2])
    actions(icons)
    pointer_checks(icons)
    reports()
    bad = RESULTS.count(False)
    print('%d checks, %d failed' % (len(RESULTS), bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
