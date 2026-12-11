"""The install and the update by hand on Windows 98 SE and ME (README.md),
roadmap task 8.2's "98-me" family folder: rdcuxhci.sys put on the
controller through the system's own wizards, driven by keys from the host,
and then updated by hand from a second folder with a later DriverVer.

  python run_byhand9x.py --guest 98se|me --base <image> --family <98-me
         folder> --e0cm <exe> --work <folder> --port N [--cdrom iso]
         [--qemu <exe>] [--layout qwerty|dvorak]

The rig is the matrix rig's (tests/guests/matrix, imported, not edited) on
tests/guests/run_e0.py's machine for the system: the poller, the boots,
the host's answers to the dialogs and the record. What differs: the
medium's PKG folder is the family folder whole and PKG2 the update
folder; this folder's guest/BLEG9.BAT goes on the medium as E0LEG.BAT;
and the controller's Add New Hardware wizard, which E0 escapes at every
start, is walked here by the keys of the first reading of these systems
(tests/guests/rdcu-9x/README.md, "A reading", step 1), and the update by
Device Manager's property sheet and its Update Device Driver Wizard.
"""

import argparse
import datetime
import json
import os
import re
import shutil
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'matrix'))
sys.path.insert(0, os.path.join(HERE, '..', 'byhand'))
sys.path.insert(0, os.path.join(HERE, '..'))
import qemuguest as q     # noqa: E402
import screens            # noqa: E402
import run_e0             # noqa: E402
import run_matrix as rm   # noqa: E402
import byhand             # noqa: E402

GUEST = os.path.join(HERE, 'guest')
RDCU9X_GUEST = os.path.join(HERE, '..', 'rdcu-9x', 'guest')
DRIVE = 'D'                 # the medium, on the machine run_e0 gives these systems
FAMILY = DRIVE + ':' + chr(92) + 'PKG'
UPDATE = DRIVE + ':' + chr(92) + 'PKG2'

# The keys of rdcu-9x/README.md, step 1, one wizard from the first page.
# ('k', key) a chord, ('t', text) typed; the number is the seconds waited
# after it. A page is not read between keys: the screens are kept, and the
# guest's own checks say whether the driver arrived.
STEPS = {
    '98se': [('k', 'ret', 5), ('k', 'ret', 5), ('k', 'alt-l', 2), ('k', 'tab', 2), ('t', FAMILY, 2),
             ('k', 'ret', 8), ('k', 'alt-t', 2), ('k', 'ret', 8), ('k', 'ret', 15)],
    'me': [('k', 'alt-s', 2), ('k', 'ret', 5), ('k', 'alt-m', 2), ('k', 'alt-l', 2), ('k', 'tab', 2),
           ('t', FAMILY, 2), ('k', 'ret', 8), ('k', 'ret', 8), ('k', 'ret', 15)],
}
STEPS['98se-sl'] = STEPS['98se']

# The Update Device Driver Wizard's own keys, not the install's: the
# second ME smoke's update walked the install's keys, and the wizard's
# location page, which keeps "Specify a location" ticked from the install,
# was left with it unticked by Alt+L, so the folder typed went nowhere and
# the wizard offered its list of the drivers already there. Here the list
# is asked for and the folder given through Have Disk: ME Alt+S (specify
# the location), Next, Alt+D ("&Display a list", on the second ME smoke's
# screens), Next, Alt+H ("&Have Disk", on the same screens), the folder
# typed over what the box holds, OK, Next. 98 SE: Next on the first page,
# then the same; 98 SE's update pages have not been read, so its keys
# follow ME's from the second page on.
HAVE_DISK = [('k', 'alt-h', 5), ('k', 'home', 1), ('k', 'shift-end', 1), ('t', UPDATE, 2),
             ('k', 'ret', 10), ('k', 'ret', 8)]
UPDATE_STEPS = {
    '98se': [('k', 'ret', 5), ('k', 'alt-d', 2), ('k', 'ret', 8)] + HAVE_DISK,
    'me': [('k', 'alt-s', 2), ('k', 'ret', 5), ('k', 'alt-d', 2), ('k', 'ret', 8)] + HAVE_DISK,
}
UPDATE_STEPS['98se-sl'] = UPDATE_STEPS['98se']

# Device Manager (rdcu-9x/README.md, step 2): the System Properties sheet's
# Device Manager tab, End, Right, the controller's Properties (Alt+R,
# "P&roperties").
DEVMGR = [('k', 'tab', 2), ('k', 'end', 2), ('k', 'right', 2), ('k', 'down', 2), ('k', 'alt-r', 6)]

# Update Driver on the controller's sheet, tried in turn until the wizard is
# in front: Alt+U ("&Update Driver") on the General page, where ME shows the
# button (the first ME smoke's screens), then on each later page in turn
# (the Driver page). The ME sheet's pages are General, Advanced, Driver and
# Resources; one Ctrl+PgDn from General is Advanced, which has no Update
# Driver. No key of the wizard's is sent until the wizard is in front.
OPEN_UPDATE = [[('alt-u', 8)], [('ctrl-pgdn', 3), ('alt-u', 8)], [('ctrl-pgdn', 3), ('alt-u', 8)],
               [('ctrl-pgdn', 3), ('alt-u', 8)]]


def bump_date(path):
    """The INF's DriverVer date one day on, so that Windows 98 SE and ME,
    which rank drivers by date first, offer the update folder's driver
    as the updated one. Returns the new date as written."""
    with open(path, 'rb') as f:
        text = f.read().decode('latin-1')
    m = re.search(r'^(DriverVer\s*=\s*)(\d+)/(\d+)/(\d+)', text, re.M)
    if not m:
        raise ValueError('no DriverVer date in %s' % path)
    d = datetime.date(int(m.group(4)), int(m.group(2)), int(m.group(3))) + datetime.timedelta(days=1)
    new = '%s%02d/%02d/%04d' % (m.group(1), d.month, d.day, d.year)
    with open(path, 'wb') as f:
        f.write((text[:m.start()] + new + text[m.end():]).encode('latin-1'))
    return '%02d/%02d/%04d' % (d.month, d.day, d.year)


ROWS = [
    ('install-driver-file', 'driver-file-install'),
    ('install-class-key', 'class-key-install'),
    ('cold-driver-file', 'driver-file-first'),
    ('cold-class-key', 'class-key-first'),
    ('kbd-first', 'kbd'),
    ('stick-first-write', 'stick-write'),
    ('stick-first-read', 'stick-read'),
    ('update-wizard-opened', None),
    ('update-inf-changed', None),
    ('update-driver-file', 'driver-file-update'),
    ('update-class-key', 'class-key-update'),
    ('after-driver-file', 'driver-file-second'),
    ('after-class-key', 'class-key-second'),
    ('kbd-updated', 'kbd2'),
    ('stick-updated-write', 'stick2-write'),
    ('stick-updated-read', 'stick2-read'),
]


ROLLBACK_ROWS = [
    ('active-baseline', None),
    ('active-update', None),
    ('rollback-wizard-opened', None),
    ('active-rollback', None),
    ('rollback-driver-file', 'driver-file-rollback'),
    ('rollback-class-key', 'class-key-rollback'),
    ('kbd-rollback', 'kbd3'),
    ('stick-rollback-write', 'stick3-write'),
    ('stick-rollback-read', 'stick3-read'),
]


def stamp_binding(path, phase):
    """Stamp the controller's class key through the fixture INF."""
    with open(path, 'rb') as f:
        text = f.read()
    section = b'[Xhci.AddReg]\r\n'
    if text.count(section) != 1:
        raise ValueError('one Xhci.AddReg section is required')
    with open(path, 'wb') as f:
        f.write(text.replace(section, section + b'HKR,,RdcUsbFixtureBinding,0,"' +
                             phase.encode('ascii') + b'"\r\n'))


def registry_sections(text):
    return {section.lower(): dict((k.lower(), v) for k, v in
            re.findall(r'^"([^"]+)"="([^"]*)"', body, re.M))
            for section, body in re.findall(r'^\[([^\]]+)\]([^[]*)', text, re.M)}


def binding(pci, usb, expected):
    """Follow the emulated PCI controller's Driver pointer to its class key."""
    if pci is None or usb is None:
        return 'NOT READ'
    prefix = r'hkey_local_machine\enum\pci\ven_1b36&dev_000d'
    keys = [v['driver'] for k, v in registry_sections(pci).items()
            if k.startswith(prefix) and 'driver' in v]
    if len(keys) != 1 or not re.fullmatch(r'usb\\\\[0-9]{4}', keys[0], re.I):
        return 'FAIL'
    key = 'hkey_local_machine\\system\\currentcontrolset\\services\\class\\'
    key += keys[0].replace('\\\\', '\\').lower()
    values = registry_sections(usb).get(key, {})
    return 'PASS' if (values.get('rdcusbfixturebinding') == expected and
                      values.get('ntmpdriver', '').lower() == 'rdcuxhci.sys' and
                      values.get('infpath')) else 'FAIL'


def driver_vers(text):
    """The (date, version) pairs of the DriverVer lines in a text, as the
    guest's FIND prints them from the INF folder."""
    return [(m.group(1), m.group(2)) for m in
            re.finditer(r'DriverVer\s*=\s*([0-9/]+)\s*,\s*([0-9.]+)', text or '', re.I)]


def inf_changed(before, after, date, version):
    """update-inf-changed from the DriverVer lines of the INF folder before
    and after the update: PASS when the update folder's (date, version) is
    there after and was not before, FAIL when not, NOT READ when either
    listing is missing. The listing's free space and the INF's file date
    are not compared."""
    if before is None or after is None:
        return 'NOT READ'
    want = (date, version)
    return 'PASS' if want in driver_vers(after) and want not in driver_vers(before) else 'FAIL'


def evaluate(lines, host=None, rollback=False):
    """The reading's rows from the guest's COM1 lines: PASS or FAIL as the
    guest's "E0 CHECK name PASS|FAIL" says it (the last such line of the
    name), NOT READ where it said none; the host's own rows (key None) from
    host, NOT READ where it has none; END, and the verdict (PASS when every
    row passed, FAIL when any failed, else INCOMPLETE)."""
    got = {}
    host = host or {}
    for l in lines:
        m = re.match(r'E0 CHECK (\S+) (PASS|FAIL)\b', l)
        if m:
            got[m.group(1)] = m.group(2)
    rows = [(name, host.get(name, 'NOT READ') if key is None else got.get(key, 'NOT READ'))
            for name, key in ROWS + (ROLLBACK_ROWS if rollback else [])]
    rows.append(('end', 'PASS' if any(l.startswith('E0 END') and not l.startswith('E0 END already')
                                      for l in lines) else 'NOT READ'))
    vals = [v for _, v in rows]
    verdict = 'FAIL' if 'FAIL' in vals else ('PASS' if all(v == 'PASS' for v in vals) else 'INCOMPLETE')
    return rows, verdict


def offer_next(w, folder):
    """folder put next in the watcher's copy folders (the one its next
    copy prompt is offered); the folders after it keep their order."""
    if w.copy_dirs is None:
        w.copy_dirs = []
    w.copy_dirs.insert(w.copy_typed, folder)


class HandWatch(rm.Watch):
    """matrix's watcher, whose escape of the controller's wizard (run_e0's
    leg calls escape98 before the poller runs) is the host's wizard walk
    while the install has not been made. stop_bars: the title bars of the
    update's property sheet and of Device Manager; the watcher answers no
    screen whose front window is one of them (look9x acts on the screen it
    was given, so the guard reads the same screen)."""
    hand = None
    stop_bars = ()

    def look9x(self, s):
        if HandWatch.stop_bars and s is not None and screens.titlebar(s) in HandWatch.stop_bars:
            return
        return super().look9x(s)

    def escape98(self):
        h = HandWatch.hand
        if h is None or h.wizard_done:
            return super().escape98()
        try:
            s = q.grab(self.port, self.scratch)
        except Exception:
            return False
        self.check_fatal_exception(s)
        if screens.dialog98(s) != 'wizard':
            return False
        h.wizard_done = True
        h.walk(self, STEPS[h.a.guest], 'install')
        return True


class Hand(rm.Matrix):
    def __init__(self, a):
        a.package = a.family
        super().__init__(a)
        self.wizard_done = False
        self.walks = {}
        self.updates = set()

    def have(self):
        return set()

    def prepare(self):
        a = self.a
        if not os.path.isfile(os.path.join(a.family, 'rdcuxhci.inf')):
            raise SystemExit('%s holds no rdcuxhci.inf' % a.family)
        a.legs = None
        a.legs_only = False
        a.rdcudev = None
        run_e0.Reading.prepare(self)
        m = os.path.join(self.dir, 'medium')
        for f in ('M9SNAP.BAT', 'M9VER.VBS'):
            shutil.copy(os.path.join(rm.M_GUEST, f), m)
        for f in ('RDSNAP.BAT', 'RDSEND.BAT', 'RDVAL.VBS'):
            shutil.copy(os.path.join(RDCU9X_GUEST, f), m)
        for f in os.listdir(GUEST):
            shutil.copy(os.path.join(GUEST, f), m)
        os.replace(os.path.join(m, 'BLEG9.BAT'), os.path.join(m, 'E0LEG.BAT'))
        # Reading.prepare put the family folder in PKG; the update is a
        # copy of it with a later version and date.
        info = byhand.make_update(a.family, os.path.join(m, 'PKG2'), a.version)
        info['date'] = bump_date(os.path.join(m, 'PKG2', byhand.INF))
        if a.rollback:
            stamp_binding(os.path.join(m, 'PKG', byhand.INF), 'baseline')
            stamp_binding(os.path.join(m, 'PKG2', byhand.INF), 'update')
            with open(os.path.join(m, 'ROLLBACK.ON'), 'w'):
                pass
        self.update_info = info
        self.pkg = {}
        self.note('family folder %s (%d files); update folder PKG2: version %s -> %s, date bumped to %s'
                  % (a.family, len(os.listdir(a.family)), info['old'], info['new'], info['date']))

    def setup_boot(self):
        # run_e0's: the controller's wizard escaped, the poller put on the
        # disk (matrix's walks it to its end with the defaults, after which
        # it does not come back, and the hand install has no wizard left).
        return run_e0.Reading.setup_boot(self)

    def start(self, tag):
        # Every question after the wizard is "No": the guest switches
        # itself off. matrix's hub and leg starts are not wanted: run_e0's.
        rm.Watch.installed = True
        HandWatch.hand = self
        HandWatch.stop_bars = ()
        self.cold_hub = False
        self.cur_leg = None
        return run_e0.Reading.start(self, tag)

    def leg(self):
        orig = run_e0.screens.Watcher
        rm.Watch.dirs = self.copy_dirs()
        run_e0.screens.Watcher = HandWatch
        try:
            return run_e0.Reading.leg(self)
        finally:
            run_e0.screens.Watcher = orig

    # -- the keys
    def front(self):
        """The front window's title bar (y, x0, x1) and what dialog98 calls
        the screen; (None, 'unknown') when no screen was read."""
        try:
            s = q.grab(self.qmp, os.path.join(self.dir, 'g.ppm'))
        except Exception:
            return None, 'unknown'
        if s is None:
            return None, 'unknown'
        self.watcher.check_fatal_exception(s)
        return screens.titlebar(s), screens.dialog98(s)

    def walk(self, w, steps, what, stop_at=()):
        """The wizard's pages by keys, a screen kept after each; then the
        wizard's remaining pages and boxes answered (the watcher's own
        Enter, the folders it offers for a copy) until no dialog has been
        in front for six looks. stop_at: title bars of the windows the
        wizard was opened from (the update's property sheet and Device
        Manager); once one of them is in front again the wizard has gone,
        and no further key is sent: dialog98 takes such a window for a
        copy prompt, and a folder typed into it reaches its own buttons
        (the first ME smoke: E:\\WIN98 typed while Device Manager was in
        front was followed by its Confirm Device Removal box, answered by
        the next folder's Enter; Remove's key is E, R&emove, as its
        underline shows, so the link is inferred)."""
        self.note('%s: walking the wizard by keys' % what)
        s = q.grab(self.qmp, os.path.join(self.dir, 'g.ppm'))
        w.check_fatal_exception(s)
        self.walks[what] = {'dialog': screens.dialog98(s), 'steps': []}
        self.shot('hand-%s-0' % what)
        for i, (kind, val, wait) in enumerate(steps, 1):
            if stop_at:
                tb, d = self.front_read()
                if d == 'unknown':
                    self.note('%s: no screen read before step %d; no further key sent' % (what, i))
                    self.walks[what]['unread_before_step'] = i
                    break
                if tb in stop_at:
                    self.note('%s: the wizard is gone before step %d; no further key sent' % (what, i))
                    self.walks[what]['gone_before_step'] = i
                    break
            if kind == 'k':
                q.send_chord(self.qmp, val, self.layout)
            else:
                q.send_text(self.qmp, val, self.layout)
            time.sleep(wait)
            self.shot('hand-%s-%d' % (what, i))
            self.walks[what]['steps'].append('%s %s' % (kind, val))
        t = time.time()
        quiet = 0
        while time.time() - t < 900 and quiet < 6:
            time.sleep(10)
            tb, d = self.front()
            if stop_at and tb in stop_at:
                break
            if d in ('wizard', 'copy-files', 'box'):
                quiet = 0
                w.look()
            else:
                quiet += 1
        self.shot('hand-%s-end' % what)
        self.walks[what]['seconds'] = round(time.time() - t)
        self.note('%s: wizard walk ended' % what)

    def front_read(self, tries=3):
        """front(), read again up to tries times (5 s apart) while no
        screen is read; (None, 'unknown') when none was."""
        for n in range(tries):
            tb, d = self.front()
            if d != 'unknown':
                return tb, d
            if n + 1 < tries:
                time.sleep(5)
        return None, 'unknown'

    def close_windows(self, bars, what):
        """Escape while one of the given windows (the property sheet,
        Device Manager) is in front: Cancel, or Close after an update; at
        most four times. Any other window in front is left alone."""
        for _ in range(4):
            tb, d = self.front()
            if tb is None or tb not in bars:
                break
            q.send_chord(self.qmp, 'esc')
            time.sleep(4)
        self.shot('hand-%s-closed' % what)

    def open_update(self, dm=None, action='update'):
        """The Update Device Driver Wizard opened from the controller's
        sheet by OPEN_UPDATE's tries; True once dialog98 reads the wizard in
        front. A try that brings any other window forward ends the tries.
        No key is sent when no screen is read or when Device Manager (dm),
        not the sheet, is in front."""
        name = action + '-open'
        tried = []
        sheet = self.front_read()[0]
        if sheet is None or sheet == dm:
            self.walks[name] = {'tries': tried, 'opened': False,
                                         'why': 'no screen read' if sheet is None else 'no sheet in front'}
            return False, None
        for n, keys in enumerate(OPEN_UPDATE, 1):
            for val, wait in keys:
                q.send_chord(self.qmp, val, self.layout)
                time.sleep(wait)
            tried.append(' '.join(v for v, _ in keys))
            self.shot('hand-%s-open-%d' % (action, n))
            tb, d = self.front_read()
            if d == 'wizard':
                self.walks[name] = {'tries': tried, 'opened': True}
                return True, sheet
            if tb != sheet:
                break
        self.walks[name] = {'tries': tried, 'opened': False}
        return False, sheet

    def update_by_hand(self, action):
        w = self.watcher
        if action in self.updates:
            return
        self.updates.add(action)
        folder = FAMILY if action == 'rollback' else UPDATE
        self.note('update: Device Manager, the controller, Update Driver')
        self.run_box('control sysdm.cpl,,1')
        time.sleep(12)
        self.shot('hand-%s-devmgr' % action)
        dm = self.front_read()[0]
        for kind, val, wait in DEVMGR:
            q.send_chord(self.qmp, val, self.layout)
            time.sleep(wait)
            self.shot('hand-%s-%s' % (action, val.replace('-', '_')))
        opened, sheet = self.open_update(dm, action)
        tries = self.walks[action + '-open']['tries']
        bars = [b for b in (sheet, dm) if b is not None]
        HandWatch.stop_bars = tuple(bars)
        if not opened:
            self.note('%s: Update Device Driver Wizard did not open (%s)' % (action, ', '.join(tries)))
            self.close_windows(bars, action)
            return
        self.note('%s: the wizard is open (%s)' % (action, tries[-1]))
        offer_next(w, folder)
        steps = [(kind, folder if kind == 't' else val, wait)
                 for kind, val, wait in UPDATE_STEPS[self.a.guest]]
        self.walk(w, steps, action, stop_at=bars)
        self.close_windows(bars, action)

    def host_rows(self):
        """The host's rows: whether the update's wizard opened, and whether
        the INF folder holds the update folder's DriverVer after the update
        (logs/inf-driverver-before.txt and -after.txt, the guest's FIND of
        the DriverVer lines there)."""
        rows = {}
        o = self.walks.get('update-open')
        if o is not None:
            rows['update-wizard-opened'] = 'PASS' if o['opened'] else 'FAIL'

        def log(name):
            p = os.path.join(self.dir, 'logs', name + '.txt')
            if not os.path.isfile(p):
                return None
            with open(p, 'rb') as f:
                return f.read().decode('latin-1')
        info = getattr(self, 'update_info', None) or {}
        if info.get('date') and info.get('new'):
            rows['update-inf-changed'] = inf_changed(log('inf-driverver-before'), log('inf-driverver-after'),
                                                     info['date'], info['new'])
        if self.a.rollback:
            opened = self.walks.get('rollback-open')
            if opened is not None:
                rows['rollback-wizard-opened'] = 'PASS' if opened['opened'] else 'FAIL'
            for label, boot, marker in (('baseline', 'boot1', 'baseline'),
                                         ('update', 'boot2', 'update'),
                                         ('rollback', 'boot3', 'baseline')):
                rows['active-' + label] = binding(log(boot + '-enum-pci'),
                                                  log(boot + '-class-usb'), marker)
        return rows

    def on_line(self, l, w):
        if l in ('E0 WANT update', 'E0 WANT rollback'):
            self.note('guest: ' + l)
            action = l.split()[-1]
            try:
                self.update_by_hand(action)
            except run_e0.screens.GuestFault:
                raise
            except Exception as e:
                self.note('%s stopped: %s' % (action, e))
            return
        super().on_line(l, w)

    def finish(self):
        run_e0.Reading.finish(self)
        p = os.path.join(self.dir, 'result.json')
        with open(p) as f:
            rec = json.load(f)
        rows, verdict = evaluate(rec.get('lines', []), self.host_rows(), self.a.rollback)
        rec.update({'rows': rows, 'verdict': verdict, 'walks': self.walks,
                    'update_folder': getattr(self, 'update_info', None),
                    'family': os.path.abspath(self.a.family)})
        with open(p, 'w') as f:
            json.dump(rec, f, indent=1)
        with open(os.path.join(self.dir, 'summary.txt'), 'w') as f:
            for n, v in rows:
                f.write('%-24s %s\n' % (n, v))
            f.write('verdict %s\n' % verdict)
        self.note('verdict %s' % verdict)
        self.verdict = verdict


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--guest', required=True, choices=('98se', 'me'))
    ap.add_argument('--base', required=True)
    ap.add_argument('--family', required=True, help="the package's 98-me folder")
    ap.add_argument('--e0cm', required=True)
    ap.add_argument('--work', required=True)
    ap.add_argument('--port', type=int, required=True)
    ap.add_argument('--cdrom')
    ap.add_argument('--version', default='0.1.0.1', help="the update folder's DriverVer version")
    ap.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    ap.add_argument('--layout', choices=('qwerty', 'dvorak'))
    ap.add_argument('--rollback', action='store_true', help='apply PKG again through Have Disk')
    a = ap.parse_args()
    r = Hand(a)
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
    return 0 if ok and getattr(r, 'verdict', '') == 'PASS' else 1


if __name__ == '__main__':
    sys.exit(main())
