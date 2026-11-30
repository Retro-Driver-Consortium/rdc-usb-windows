"""Read the USB Tree window by guest markers, keys and retained screens.

Run one --help or check --help. Screens require a person's reading;
only guest file, registry and device checks receive automatic verdicts.
"""
import argparse
import json
import os
import re
import shutil
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..'))
sys.path.insert(0, os.path.join(HERE, '..', 'matrix'))
sys.path.insert(0, os.path.join(HERE, '..', 'tree'))
import run_tree as rt
import pointer

q = rt.q
GUESTS = ['98se', 'me', '2000', 'xp', 'vista', '7']
W_GUEST = os.path.join(HERE, 'guest')
FOLDER_KEYS = dict((g, ['home', 'down', 'down', 'right']) for g in GUESTS)
# Default View flags; QEMU's hub has eight ports. Check these against TREE.TXT.
ROWS = dict(controller=4, log=5, pci=6, root=7, keyboard=8, hub=9, mouse=10, stick=18)


def select(row):
    return [('keys', ['home'] + ['down'] * row), ('sleep', 6)]


def expand():
    # First builds expand all nodes. Right while walking also opens a node
    # that was collapsed; Home restores a known starting selection.
    return [('focus',), ('keys', ['esc', 'esc', 'home'])] + [
        ('keys', ['right', 'down']) for i in range(40)] + [('keys', ['home'])]


def level(value):
    # IDD_LEVEL: Alt+0 selects the xHCI group's level 0; arrows select 1/2.
    # Enter invokes Set. The restart offer is explicitly declined by Alt+N.
    return [('focus',), ('keys', ['alt-v', 'v']), ('sleep', 10), ('shot', 'groups'),
            ('keys', ['alt-0'] + ['down'] * value), ('shot', 'chosen'),
            ('keys', ['ret']), ('sleep', 20), ('shot', 'answer'),
            ('keys', ['alt-n']), ('sleep', 10), ('shot', 'declined'),
            ('keys', ['esc', 'esc'])]


SCENARIOS = {}
SCENARIOS['tree'] = expand() + [('shot', 'whole')]
for name, row in ROWS.items():
    SCENARIOS['tree'] += select(row) + [('shot', name)]
# Retain all rows too, so changed enumeration cannot hide an item.
SCENARIOS['tree'] += [('keys', ['home'])]
for i in range(40):
    SCENARIOS['tree'] += [('shot', 'row-%02d' % i), ('keys', ['down'])]
SCENARIOS['tree'] += [('keys', ['alt-v']), ('shot', 'view-ticks'),
                      ('keys', ['esc', 'alt-v', 'd'])] + select(ROWS['keyboard']) + [
                      ('shot', 'descriptors'), ('keys', ['alt-v', 'd', 'esc'])]
for name, action in [('eject', ['delete']), ('eject-menu', ['alt-a', 's'])]:
    SCENARIOS[name] = expand() + select(ROWS['stick']) + [('shot', 'stick'),
        ('keys', action), ('sleep', 15), ('shot', 'confirmation'),
        ('keys', ['ret']), ('sleep', 30), ('shot', 'answer'),
        ('keys', ['esc', 'esc'])]
SCENARIOS['settings'] = expand() + [('keys', ['alt-v', 'n']), ('sleep', 15),
    ('shot', 'first'), ('keys', ['alt-n']), ('text', 'RdcUsbLogDebugView'),
    ('sleep', 10), ('shot', 'find-heading'), ('keys', ['alt-n', 'ctrl-a', 'backspace', 'alt-a']),
    ('shot', 'advanced'), ('keys', ['ctrl-tab']), ('shot', 'tree-tab'), ('keys', ['esc'])]
SCENARIOS['level2'] = level(2)
SCENARIOS['level1'] = level(1)
SCENARIOS['save'] = expand() + [('keys', ['ctrl-s']), ('sleep', 15), ('shot', 'report-dialog'),
    ('keys', ['alt-n', 'ctrl-a']), ('text', '{out}:\\REPORT.TXT'), ('keys', ['ret']),
    ('sleep', 30), ('shot', 'report-answer'), ('keys', ['esc'])]
for menu, label in [('n', 'snapshot'), ('f', 'firmware')]:
    SCENARIOS['save'] += [('keys', ['alt-f', menu]), ('sleep', 15), ('shot', label + '-dialog'),
        ('folder',), ('shot', label + '-folder'), ('keys', ['ret']), ('sleep', 45),
        ('shot', label + '-answer'), ('keys', ['esc', 'esc'])]
SCENARIOS['quick-key'] = [('focus',), ('keys', ['ctrl-alt-f11']), ('sleep', 120), ('shot', 'saved')]
# /tray starts hidden. Open it first to exercise closing its window while
# the icon remains. TRUN /keep is stopped before returning to the taskbar.
# trs_tray_item: &Open, Setti&ngs, &About, separator, &Quick save.
SCENARIOS['icon-open'] = [('tray-click', 'right'), ('shot', 'right-menu'),
                          ('keys', ['o']), ('sleep', 15), ('shot', 'window')]
# tray_unit_menu: grey headings and unavailable devices are skipped by Down.
# The fixed topology has one stoppable device; warning entries need a reading.
SCENARIOS['icon'] = [('focus',), ('keys', ['alt-f4']), ('sleep', 10),
    ('tray-click', 'right'), ('shot', 'right-menu'), ('keys', ['esc']),
    ('tray-click', 'left'), ('shot', 'left-list'), ('keys', ['down', 'ret']),
    ('sleep', 15), ('shot', 'confirmation'), ('keys', ['ret']), ('sleep', 30),
    ('shot', 'answer'), ('keys', ['esc', 'esc'])]
SCENARIOS['quick-icon'] = [('tray-click', 'right'), ('shot', 'menu'),
    ('keys', ['q']), ('sleep', 120), ('shot', 'saved')]
SCENARIOS['close'] = [('focus',), ('keys', ['esc', 'esc', 'alt-f', 'x']), ('shot', 'closed')]

# run_setlevel/lv_set: DONE=0. run_set/set_apply/trs_sum_exit: restart=3.
# run_set/set_check/trs_parse and tr_parse_args reject bad values: REFUSED=1.
CLI = {
    'cli-lv2': ('RdcUsbLogVerbosity', ('2',), 0),
    'cli-lv1': ('RdcUsbLogVerbosity', ('1',), 0),
    'cli-on': ('RdcUsbLogDebugView', ('1',), 3),
    'cli-def': ('RdcUsbLogDebugView', ('0', 'absent'), 3),
    'cli-bad': ('RdcUsbLogDebugView', 'cli-def', 1),
    'cli-lv9': ('RdcUsbLogVerbosity', 'cli-lv1', 1),
}

EJECTS = ['eject-gone', 'eject-menu-gone', 'icon-gone']
REQUIRED = EJECTS + [x + '-present' for x in ('eject', 'eject-menu', 'icon')] + [x + '-' + d for x in ('eject', 'eject-menu', 'icon') for d in ('kbd', 'mouse')] + [
    'report', 'snapshot-d', 'snapshot-t', 'snapshot-p', 'tables', 'firmware-dat', 'quick-key-report', 'quick-icon-report', 'quick-key-fresh', 'quick-icon-fresh']


REQUIRED += [n + suffix for n in CLI for suffix in ('-value', '-exit')]


class Treewin(rt.Tree):
    def prepare(self):
        super().prepare()
        for f in os.listdir(W_GUEST):
            shutil.copy(os.path.join(W_GUEST, f), self.medium)
        for e in ('CMD', 'BAT'):
            os.replace(os.path.join(self.medium, 'WLEG.' + e), os.path.join(self.medium, 'E0LEG.' + e))
        shutil.copy(os.path.join(HERE, '..', 'cmdline', 'guest', 'CVAL.VBS'), self.medium)
        self.note('medium: WLEG.CMD and WLEG.BAT as E0LEG.CMD and E0LEG.BAT')

    def qemu_args(self, tag):
        a = super().qemu_args(tag)
        a[a.index('-name') + 1] = 'tw-' + self.a.guest
        return a

    def steps(self, name, steps):
        for i, step in enumerate(steps):
            kind = step[0]
            if kind == 'keys':
                # One retained screen per chord, including intermediate menus.
                for j, chord in enumerate(step[1]):
                    self.keys(name, [chord])
                    self.shot('win-%s-step-%03d-%02d' % (name, i, j))
            elif kind == 'text':
                q.send_text(self.qmp, step[1].format(out=getattr(self, 'out_letter', None) or 'E'), self.layout)
            elif kind == 'sleep':
                time.sleep(step[1])
            elif kind == 'shot':
                self.shot('win-%s-%s' % (name, step[1]))
            elif kind == 'alt-tab':
                self.keys(name, ['alt-tab'])
            elif kind == 'focus':
                if not self.focused(100):
                    self.keys(name, ['alt-tab'])
                time.sleep(3)
            elif kind == 'tray-click':
                self.tray_click('win-%s-tray-%03d' % (name, i), step[1])
            elif kind == 'folder':
                # The source uses BIF_RETURNONLYFSDIRS without BIF_EDITBOX.
                # Walk the shell tree by arrow keys; no edit box takes a path here, and the
                # first run's shots settle FOLDER_KEYS.
                self.steps(name + '-folder-%03d' % i, [('keys', FOLDER_KEYS[self.a.guest])])
            else:
                raise ValueError('unknown window step %r' % (step,))
            if kind not in ('keys', 'shot'):
                self.shot('win-%s-step-%03d' % (name, i))

    def tray_click(self, name, button):
        def capture(label):
            s = q.grab(self.qmp, os.path.join(self.dir, 'g.ppm'))
            q.write_png(os.path.join(self.shots, name + '-' + label + '.png'), s)
            return s

        mouse = pointer.Pointer(q, self.qmp, capture, self.note)
        # Park the pointer off the tray so it cannot obscure the 16-pixel mark.
        mouse.move(-32767, -32767)
        time.sleep(3)
        target = pointer.mark(capture('find'))
        if target is None and self.a.guest in ('vista', '7'):
            arrow = pointer.overflow_arrow(capture('overflow-find'))
            mouse.to(arrow)
            capture('overflow-before')
            mouse.click('left')
            time.sleep(1.5)
            target = pointer.mark(capture('overflow-after'), overflow=True)
        if target is None:
            raise RuntimeError('16-pixel Tree notification icon not found')
        self.note('notification icon centre at %s, %s click' % (target, button))
        # Different prefixes retain the overflow positioning as well.
        mouse.capture = lambda label: capture('icon-' + label)
        mouse.to(target)
        capture('before')
        mouse.click(button)
        time.sleep(1.5)
        capture('after')

    def on_line(self, l, w):
        if l.startswith('E0 NOTE out disk '):
            letter = l.split()[-1]
            if not re.fullmatch('[D-N]', letter):
                self.note('out disk not yet found')
            else:
                self.out_letter = letter
        if l.startswith('E0 WANT tree '):
            rt.rm.Watch.look = lambda w: None
        if l.startswith('E0 WANT win '):
            p = l.split()
            if len(p) != 5 or p[3] not in SCENARIOS or not p[4].isdigit():
                raise ValueError('bad window marker: ' + l)
            rt.rm.Watch.look = lambda w: None
            self.note('guest: ' + l)
            start = time.monotonic()
            self.steps(p[3], SCENARIOS[p[3]])
            elapsed = time.monotonic() - start
            self.note('%s: steps took %.1f s of guest wait %s s' % (p[3], elapsed, p[4]))
            if elapsed >= int(p[4]):
                raise RuntimeError('window actions exceeded guest wait')
        else:
            super().on_line(l, w)


def verdicts(lines):
    out = []
    found = {}
    for line in lines:
        m = re.fullmatch(r'E0 CHECK (\S+) (PASS|FAIL)(?: (.*))?', line)
        if m:
            name, status, detail = m.groups()
            out.append((name, status, detail or ''))
            found.setdefault(name, []).append(status)
    for name in REQUIRED:
        if name not in found:
            out.append((name, 'FAIL', 'guest check missing'))
    for name in EJECTS:
        out.append((name + '-verdict', 'PASS' if found.get(name) == ['PASS'] and found.get(name[:-5] + '-present') == ['PASS'] else 'FAIL',
                    'one successful drive disappearance check required'))
    for point, value in [('level2', '2'), ('level1', '1')]:
        vals = [l.split()[-1] for l in lines if l.startswith('E0 VALUE %s RdcUsbLogVerbosity ' % point)]
        out.append((point, 'PASS' if vals and all(v == value for v in vals) else 'FAIL',
                    'controller driver key: ' + ', '.join(vals)))
    for point, (setting, expected, code) in CLI.items():
        vals = [l.split()[-1] for l in lines if l.startswith('E0 VALUE %s %s ' % (point, setting))]
        if isinstance(expected, str):
            before = [l.split()[-1] for l in lines if l.startswith('E0 VALUE %s %s ' % (expected, setting))]
            ok = bool(before) and vals == before and 'unread' not in vals
        else:
            ok = bool(vals) and all(v in expected for v in vals)
        out.append((point + '-readback', 'PASS' if ok else 'FAIL', setting + ': ' + ', '.join(vals)))
        exits = [l for l in lines if l.startswith('E0 EXIT %s ' % point)]
        out.append((point + '-code', 'PASS' if exits == ['E0 EXIT %s %d' % (point, code)] else 'FAIL',
                    'source exit %d required' % code))
    for name in SCENARIOS:
        out.append((name + '-exit', 'PASS' if 'E0 EXIT %s 0' % name in lines else 'FAIL',
                    'guest wait completed; screen content requires a person'))
    out.append(('end', 'PASS' if 'E0 END' in lines else 'FAIL', 'guest end marker'))
    return out


def check(a):
    d = a.dir
    keep = os.path.join(d, 'files')
    disk_error = None
    disk_files = None
    if os.path.exists(os.path.join(d, 'out.qcow2')):
        qimg = os.path.join(os.path.dirname(getattr(a, 'qemu', '') or shutil.which('qemu-img') or ''), 'qemu-img.exe')
        if not os.path.exists(qimg):
            qimg = 'qemu-img'
        try:
            files = rt.fat_root(qimg, os.path.join(d, 'out.qcow2'), d)
            disk_files = files
            os.makedirs(keep, exist_ok=True)
            for n, b in files.items():
                with open(os.path.join(keep, n), 'wb') as f:
                    f.write(b)
        except Exception as e:
            disk_error = str(e)
    with open(os.path.join(d, 'result.json')) as f:
        rec = json.load(f)
    items = verdicts(rec.get('lines', []))
    if disk_error:
        items.append(('out-disk', 'FAIL', disk_error))
    for name in ('TREE.TXT', 'REP1.TXT', 'REPORT.TXT'):
        path = os.path.join(keep, name)
        present = bool(disk_files.get(name)) if disk_files is not None else os.path.isfile(path) and os.path.getsize(path) > 0
        items.append((name, 'PASS' if present else 'FAIL', 'out disk file'))
    screens = os.path.join(d, 'screens')
    shots = sorted(n for n in os.listdir(screens) if n.startswith(('win-', 'tree-cli-')) and n.endswith('.png')) if os.path.isdir(screens) else []
    for name in SCENARIOS:
        items.append((name + '-screens', 'PASS' if any(n.startswith('win-' + name + '-') for n in shots) else 'FAIL',
                      'screens retained; content requires a person'))
    for name in CLI:
        items.append((name + '-screens', 'PASS' if any(n.startswith('tree-' + name + '-') for n in shots) else 'FAIL',
                      'Tree command box retained; content requires a person'))
    text = ''.join('%s %s %s\n' % (status, name, detail) for name, status, detail in items)
    text += 'Screens for a person to read (no pixel verdicts):\n' + ''.join('screens/%s\n' % s for s in shots)
    if os.path.isdir(keep):
        text += 'Files retained:\n' + ''.join('%s %d bytes\n' % (n, os.path.getsize(os.path.join(keep, n)))
                                           for n in sorted(os.listdir(keep)))
    with open(os.path.join(d, 'check.txt'), 'w') as f:
        f.write(text)
    with open(os.path.join(d, 'check.json'), 'w') as f:
        json.dump({'items': items, 'screens': shots}, f, indent=1)
    print(text)
    return 0 if all(s == 'PASS' for n, s, detail in items) else 1


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    sub = ap.add_subparsers(dest='cmd', required=True)
    o = sub.add_parser('one')
    o.add_argument('--guest', required=True, choices=GUESTS)
    for n in ('--base', '--package', '--e0cm', '--work'):
        o.add_argument(n, required=True)
    o.add_argument('--port', type=int, required=True)
    o.add_argument('--cdrom')
    o.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    o.add_argument('--layout', choices=('qwerty', 'dvorak'))
    rt.rm.add_leg_args(o)
    c = sub.add_parser('check')
    c.add_argument('--dir', required=True)
    c.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or '')
    a = ap.parse_args()
    if a.cmd == 'check':
        return check(a)
    r = Treewin(a)
    r.prepare()
    ok = False
    try:
        r.setup_boot()
        ok = r.leg()
    except Exception as e:
        r.note('stopped: %s' % e)
    finally:
        r.finish()
    r.note('reading %s' % ('ended (E0 END seen)' if ok else 'did not reach its end'))
    a.dir = r.dir
    check_rc = 1
    try:
        check_rc = check(a)
    except Exception as e:
        r.note('check not run: %s' % e)
    return 0 if ok and check_rc == 0 else 1


if __name__ == '__main__':
    sys.exit(main())
