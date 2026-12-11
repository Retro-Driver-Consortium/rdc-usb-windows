"""Host self-test of run_byhand9x.py (no QEMU, no guest): python selftest.py"""

import os
import re
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_byhand9x as r   # noqa: E402

fails = []
n = [0]


def check(ok, what):
    n[0] += 1
    if not ok:
        fails.append(what)
        print('FAIL', what)


# The date bump: one day on, nothing else changed.
d = tempfile.mkdtemp()
p = os.path.join(d, 'x.inf')
with open(p, 'wb') as f:
    f.write(b'[Version]\r\nSignature="$Windows 95$"\r\nDriverVer=12/31/2030,0.1.0.0\r\n[Other]\r\n')
check(r.bump_date(p) == '01/01/2031', 'the date goes over the year')
check(open(p, 'rb').read() == b'[Version]\r\nSignature="$Windows 95$"\r\nDriverVer=01/01/2031,0.1.0.0\r\n[Other]\r\n',
      'only the date changed')
os.remove(p)
os.rmdir(d)

with tempfile.TemporaryDirectory() as d:
    p = os.path.join(d, 'sample.inf')
    sample = b'[Xhci.AddReg]\r\nHKR,,Other,0,"keep"\r\n'
    with open(p, 'wb') as f:
        f.write(sample)
    r.stamp_binding(p, 'baseline')
    with open(p, 'rb') as f:
        check(f.read() == sample.replace(b'[Xhci.AddReg]\r\n', b'[Xhci.AddReg]\r\n'
                                        b'HKR,,RdcUsbFixtureBinding,0,"baseline"\r\n'),
              'binding stamp belongs to Xhci.AddReg and preserves the remaining bytes')
    with open(p, 'wb') as f:
        f.write(b'[Other]\r\n')
    try:
        r.stamp_binding(p, 'update')
    except ValueError:
        check(True, 'binding stamp refuses a missing section')
    else:
        check(False, 'binding stamp refuses a missing section')

# Rows: every key is one the guest says (the helpers' names are filled in
# by the calling file's argument).
text = ''
for f in ('BLEG9.BAT', 'BREAD.BAT'):
    text += open(os.path.join(HERE, 'guest', f), 'rb').read().decode('ascii')
for _, key in r.ROWS + r.ROLLBACK_ROWS:
    if key is None:
        continue
    if key.startswith(('driver-file-', 'class-key-')):
        arg = key.rsplit('-', 1)[1]
        check('BREAD.BAT %s' % arg in text, 'BLEG9.BAT reads "%s"' % arg)
    elif key in ('kbd', 'kbd2', 'kbd3'):
        check('E0WKBD.BAT %s' % key in text, 'the keyboard check %s' % key)
    elif key.startswith('stick'):
        base = key.rsplit('-', 1)[0]
        check('E0STICK.BAT %s ' % base in text, 'the stick check %s' % base)
    else:
        check('E0 CHECK %s ' % key in text, 'the guest says %s' % key)
check('driver-file-%1 PASS' in text and 'class-key-%1 PASS' in text, 'BREAD.BAT says both by its argument')

hostk = [name for name, k in r.ROWS if k is None]
check(hostk == ['update-wizard-opened', 'update-inf-changed'], "the host's rows")
check('E0 CHECK inf-other-changed' not in text, 'the guest no longer decides inf-other-changed')
check('BDVER.BAT C:\\E0\\DV1.TXT' in text and 'BDVER.BAT C:\\E0\\DV2.TXT' in text and
      'inf-driverver-before C:\\E0\\DV1.TXT' in text and 'inf-driverver-after C:\\E0\\DV2.TXT' in text,
      'the DriverVer lines are sent before and after')
lines = ['E0 CHECK %s PASS x' % k for _, k in r.ROWS if k] + ['E0 END']
allhost = dict((k, 'PASS') for k in hostk)
rows, verdict = r.evaluate(lines, allhost)
check(verdict == 'PASS', 'every row read: PASS')
rows, verdict = r.evaluate(lines)
check(verdict == 'INCOMPLETE' and dict(rows)['update-wizard-opened'] == 'NOT READ', "no host rows: INCOMPLETE")
rows, verdict = r.evaluate(lines[:-1], allhost)
check(verdict == 'INCOMPLETE', 'no END: INCOMPLETE')
rows, verdict = r.evaluate(lines + ['E0 CHECK kbd FAIL x'], allhost)
check(verdict == 'FAIL', 'a failure: FAIL')
rows, verdict = r.evaluate(lines, dict(allhost, **{'update-wizard-opened': 'FAIL'}))
check(verdict == 'FAIL', 'the wizard not opened: FAIL')

# update-inf-changed from the DriverVer lines (the guest's FIND output).
before = '\r\n---------- C:\\E0\\DVALL.TXT\r\nDriverVer=11/25/2026,0.1.0.0\r\n'
after = '\r\n---------- C:\\E0\\DVALL.TXT\r\nDriverVer = 11/26/2026, 0.1.0.1\r\n'
check(r.driver_vers(after) == [('11/26/2026', '0.1.0.1')], 'DriverVer read with spaces')
check(r.inf_changed(before, after, '11/26/2026', '0.1.0.1') == 'PASS', 'the update INF arrived: PASS')
check(r.inf_changed(before, before, '11/26/2026', '0.1.0.1') == 'FAIL', 'the INF as it was: FAIL')
# the first ME smoke: the listings differed only in the free space
check(r.inf_changed(before, before + ' 2 dir(s) 3,633,623,040 bytes free\r\n', '11/26/2026', '0.1.0.1') == 'FAIL',
      'a change of free space alone: FAIL')
check(r.inf_changed(None, after, '11/26/2026', '0.1.0.1') == 'NOT READ', 'no listing: NOT READ')
check(r.inf_changed(after, after, '11/26/2026', '0.1.0.1') == 'FAIL', 'there before already: FAIL')

pci = ('[HKEY_LOCAL_MACHINE\\Enum\\PCI\\VEN_1B36&DEV_000D&SUBSYS_00000000\\0]\r\n'
       '"Driver"="USB\\\\0002"\r\n')
usb = ('[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\USB\\0002]\r\n'
       '"NTMPDriver"="rdcuxhci.sys"\r\n"InfPath"="RDCUXHCI.INF"\r\n'
       '"RdcUsbFixtureBinding"="baseline"\r\n')
check(r.binding(pci, usb, 'baseline') == 'PASS', 'active baseline through linked class key')
check(r.binding(pci, usb, 'update') == 'FAIL', 'baseline cannot prove update')
check(r.binding(pci, usb.replace('USB\\0002', 'USB\\0003'), 'baseline') == 'FAIL',
      'marker on inactive class key cannot prove rollback')
check(r.binding(None, usb, 'baseline') == 'NOT READ', 'missing registry export')
rows, verdict = r.evaluate(lines, allhost, rollback=True)
check(verdict == 'INCOMPLETE' and dict(rows)['active-rollback'] == 'NOT READ',
      'ordinary install and update cannot pass rollback')

rollback_lines = lines[:-1] + [
    'E0 CHECK %s PASS x' % key for _, key in r.ROLLBACK_ROWS if key
] + ['E0 END']
rollback_host = dict(allhost, **{name: 'PASS' for name, key in r.ROLLBACK_ROWS if key is None})
rows, verdict = r.evaluate(rollback_lines, rollback_host, rollback=True)
check(verdict == 'PASS' and dict(rows)['kbd-rollback'] == 'PASS', 'complete rollback passes')
rows, verdict = r.evaluate(rollback_lines + ['E0 CHECK kbd3 FAIL x'], rollback_host, rollback=True)
check(verdict == 'FAIL' and dict(rows)['kbd-rollback'] == 'FAIL', 'failed rollback keyboard fails')

# The update's way to the wizard: Properties last in DEVMGR, no Ctrl+PgDn or
# key of a page before the wizard is looked for; the first try is Alt+U on
# the General page.
check(r.DEVMGR[-1][1] == 'alt-r' and all(s[1] not in ('ctrl-pgdn', 'alt-p') for s in r.DEVMGR),
      'DEVMGR ends at the Properties')
check(r.OPEN_UPDATE[0] == [('alt-u', 8)] and all(t[-1][0] == 'alt-u' for t in r.OPEN_UPDATE),
      'every try ends with Alt+U')


class FakeHand(r.Hand):
    """open_update and walk against a list of (title bar, dialog) fronts,
    the keys recorded."""
    def __init__(self, fronts):
        self.fronts = list(fronts)
        self.keys = []
        self.walks = {}
        self.layout = 'qwerty'
        self.notes = []

    def front(self):
        return self.fronts.pop(0) if len(self.fronts) > 1 else self.fronts[0]

    def shot(self, name):
        pass

    def note(self, m):
        self.notes.append(m)


sent = []
r.q.send_chord = lambda port, key, layout=None: sent.append(key)
r.q.send_text = lambda port, text, layout=None: sent.append('t ' + text)
r.time.sleep = lambda s: None
SHEET, DM, WIZ = (30, 75, 435), (5, 48, 452), (110, 110, 548)
h = FakeHand([(SHEET, 'copy-files'), (SHEET, 'copy-files'), (WIZ, 'wizard')])
h.qmp = 0
ok, sheet = h.open_update()
check(ok and sheet == SHEET and sent == ['alt-u', 'ctrl-pgdn', 'alt-u'], 'the wizard opened at the second try')
sent[:] = []
h = FakeHand([(SHEET, 'copy-files')])
h.qmp = 0
ok, sheet = h.open_update()
check(not ok and sent.count('alt-u') == len(r.OPEN_UPDATE) and h.walks['update-open']['opened'] is False,
      'no wizard: every try made, none of the wizard keys')
sent[:] = []
h = FakeHand([(SHEET, 'copy-files'), ((200, 200, 400), 'box')])
h.qmp = 0
ok, sheet = h.open_update()
check(not ok and sent == ['alt-u'], 'another window in front ends the tries')


class FakeWatch(object):
    def __init__(self):
        self.looks = 0

    def check_fatal_exception(self, screen):
        assert screen is None

    def look(self):
        self.looks += 1


sent[:] = []
h = FakeHand([(WIZ, 'wizard'), (SHEET, 'copy-files')])
h.qmp = 0
h.dir = tempfile.gettempdir()
r.q.grab = lambda port, path: None
w = FakeWatch()
h.walk(w, [('k', 'alt-s', 1), ('k', 'ret', 1), ('t', r.UPDATE, 1), ('k', 'ret', 1)], 'update', stop_at=[SHEET, DM])
check(sent == ['alt-s'] and h.walks['update']['gone_before_step'] == 2 and w.looks == 0,
      'the sheet in front again: no further key, nothing typed into it')

# The keys.
for g, steps in r.STEPS.items():
    check(steps and all(len(s) == 3 and s[0] in 'kt' for s in steps), '%s: steps well formed' % g)
    check(any(s[0] == 't' and s[1] == r.FAMILY for s in steps), '%s: the family folder is typed' % g)
check(r.FAMILY == 'D:\\PKG' and r.UPDATE == 'D:\\PKG2', 'the folders')

# The update's keys are its own: the list through Have Disk, the update
# folder typed over the box's text, none of the install's location keys.
check(set(r.UPDATE_STEPS) == set(r.STEPS), 'update keys for every system')
for g, steps in r.UPDATE_STEPS.items():
    check(steps and all(len(s) == 3 and s[0] in 'kt' for s in steps), '%s: update steps well formed' % g)
    vals = [s[1] for s in steps]
    check([v for k, v, _ in steps if k == 't'] == [r.UPDATE], '%s: only the update folder is typed' % g)
    check(not set(vals) & {'alt-l', 'alt-t', 'alt-m', 'tab'}, "%s: none of the install's location keys" % g)
    i = vals.index(r.UPDATE)
    check(vals[i - 3:i] == ['alt-h', 'home', 'shift-end'] and vals.index('alt-d') < vals.index('alt-h'),
          '%s: Display a list, Have Disk, the box cleared, then the folder' % g)
    check(vals[i + 1:] == ['ret', 'ret'], '%s: OK, then Next' % g)
check(r.UPDATE_STEPS['me'][:2] == [('k', 'alt-s', 2), ('k', 'ret', 5)], 'ME: specify the location, Next')
check(r.UPDATE_STEPS['98se'][0][1] == 'ret' and r.UPDATE_STEPS['98se'][1][1] == 'alt-d', '98 SE: Next, Display a list')


# The update folder is the watcher's next copy folder, the others kept in order.
class PlainWatch(object):
    copy_dirs = None
    copy_typed = 0


pw = PlainWatch()
pw.copy_dirs = ['A', 'B', 'C']
pw.copy_typed = 1
r.offer_next(pw, r.UPDATE)
check(pw.copy_dirs == ['A', r.UPDATE, 'B', 'C'], 'offered next, after the folders already typed')
pw = PlainWatch()
r.offer_next(pw, r.UPDATE)
check(pw.copy_dirs == [r.UPDATE], 'no folders yet: the update folder alone')
mw = object.__new__(r.HandWatch)
saved_dirs = r.rm.Watch.dirs
r.rm.Watch.dirs = ['E:\\WIN98', 'C:\\RDCUSB']
mw.copy_dirs = None
mw.copy_typed = 2
r.offer_next(mw, r.UPDATE)
check(mw.copy_dirs == ['E:\\WIN98', 'C:\\RDCUSB', r.UPDATE] and r.rm.Watch.dirs == ['E:\\WIN98', 'C:\\RDCUSB'],
      "matrix's watcher: offered next, its class list untouched")
r.rm.Watch.dirs = saved_dirs

# The guest files: labels, 8.3, ASCII, and every file they call is on the
# medium.
medium = set(os.listdir(os.path.join(HERE, 'guest'))) | set(os.listdir(r.rm.M_GUEST)) | \
    set(os.listdir(r.RDCU9X_GUEST)) | set(os.listdir(r.rm.E0_GUEST))
for f in sorted(os.listdir(os.path.join(HERE, 'guest'))):
    b = open(os.path.join(HERE, 'guest', f), 'rb').read()
    check(all(c < 128 for c in b), '%s is ASCII' % f)
    check(len(f.split('.')[0]) <= 8, '%s is 8.3' % f)
    t = b.decode('ascii')
    labels = set(re.findall(r'^:(\w+)', t, re.M))
    for g in re.findall(r'goto (\w+)', t):
        check(g in labels, '%s: goto %s has a label' % (f, g))
    check('call :' not in t, '%s: no call to a label (COMMAND.COM has none)' % f)
    for c in re.findall(r'call %XC%:[\\](\w+\.BAT)', t):
        check(c in medium, '%s calls %s, on the medium' % (f, c))


# No screen read before a step: no key at all (three reads, then the walk ends).
sent[:] = []
h = FakeHand([(WIZ, 'wizard'), (None, 'unknown')])
h.qmp = 0
h.dir = tempfile.gettempdir()
w = FakeWatch()
h.walk(w, [('k', 'alt-s', 1), ('t', r.UPDATE, 1)], 'update', stop_at=[SHEET, DM])
check(sent == ['alt-s'] and h.walks['update']['unread_before_step'] == 2 and w.looks == 0,
      'no screen read before a step: nothing typed')
# No screen read, or Device Manager in front, when the wizard is to be opened: no key.
sent[:] = []
h = FakeHand([(None, 'unknown')])
h.qmp = 0
ok, sheet = h.open_update(DM)
check(not ok and sent == [], 'no screen read: no key to open the wizard')
h = FakeHand([(DM, 'copy-files')])
h.qmp = 0
ok, sheet = h.open_update(DM)
check(not ok and sent == [], 'Device Manager in front, not the sheet: no key')

# The watcher answers no screen whose front window is the sheet or Device
# Manager (the screen it acts on is the one it checks).
saved_tb = r.screens.titlebar
r.screens.titlebar = lambda s: s
calls = []
orig = r.rm.Watch.look9x
r.rm.Watch.look9x = lambda self, s: calls.append(s)
hw = object.__new__(r.HandWatch)
r.HandWatch.stop_bars = (SHEET, DM)
hw.look9x(SHEET)
hw.look9x(DM)
hw.look9x((200, 200, 400))
check(calls == [(200, 200, 400)], 'the watcher leaves the sheet and Device Manager alone')
r.HandWatch.stop_bars = ()
hw.look9x(SHEET)
check(calls[-1] == SHEET, 'with no update open the watcher answers as before')
r.rm.Watch.look9x = orig
r.screens.titlebar = saved_tb

print('%d checks, %d failed' % (n[0], len(fails)))
sys.exit(1 if fails else 0)
