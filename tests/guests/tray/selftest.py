"""Host self-test of the tray leg (README.md): tray_check's pixel counts on
made-up screens and its verdicts on made-up runs, and the guest scripts
held to what the host side reads from them. No QEMU, no guest.

  python selftest.py
"""

import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import tray_check as tc    # noqa: E402

G = os.path.join(HERE, 'guest')
fails = []
n = [0]


def ok(cond, what):
    n[0] += 1
    if not cond:
        fails.append(what)
        print('FAIL ' + what)


class Scr(object):
    """A screen of one ground colour with rectangles painted on it."""
    def __init__(self, w, h, ground=(0, 84, 227)):
        self.w, self.h, self.ground, self.rects = w, h, ground, []

    def paint(self, x0, y0, x1, y1, c):
        self.rects.append((x0, y0, x1, y1, c))
        return self

    def px(self, x, y):
        for x0, y0, x1, y1, c in reversed(self.rects):
            if x0 <= x <= x1 and y0 <= y <= y1:
                return c
        return self.ground


RED, GREEN, INFO = (208, 0, 0), (0, 176, 0), (255, 255, 225)


def icon(s, colour):
    # A 5 by 5 mark at the right end of the taskbar.
    return s.paint(s.w - 60, s.h - 20, s.w - 56, s.h - 16, colour)


# ---- counts
c = tc.counts(Scr(800, 600))
ok(c['red'] == 0 and c['green'] == 0 and c['info'] == 0, 'plain screen counts nothing: %s' % c)
c = tc.counts(icon(Scr(800, 600), RED))
ok(c['red'] == 25 and c['green'] == 0, 'red mark counted: %s' % c)
c = tc.counts(icon(Scr(1024, 768), GREEN))
ok(c['green'] == 25 and c['red'] == 0, 'green mark counted at 1024x768: %s' % c)
c = tc.counts(Scr(800, 600).paint(0, 570, 60, 599, GREEN))
ok(c['green'] == 0, 'a green Start button at the left end is not the tray: %s' % c)
c = tc.counts(Scr(800, 600).paint(500, 400, 790, 480, INFO))
ok(c['info'] == 291 * 81, 'balloon ground counted: %s' % c)
c = tc.counts(Scr(800, 600).paint(0, 0, 300, 200, INFO))
ok(c['info'] == 0, 'a yellow box far from the tray is not a balloon: %s' % c)
c = tc.counts(Scr(800, 600).paint(700, 580, 799, 599, (206, 4, 0)))
ok(c['red'] == 100 * 20, 'red of a 16-bit display (206,4,0) counted: %s' % c)
ok(not tc.is_red((192, 192, 192)) and not tc.is_green((192, 192, 192)) and not tc.is_info((255, 255, 255)),
   'grey and white are none of the colours')
ok(not tc.is_info((255, 255, 255)) and tc.is_info((255, 255, 225)), 'white is not a balloon, 255,255,225 is')
ok(tc.is_green((0, 130, 0)) and tc.is_green((0, 176, 0)), 'the green mark as 2000 and XP show it (0,130,0 and 0,176,0)')
ok(not tc.is_green((44, 175, 23)) and not tc.is_red((128, 0, 0)), 'olive green and dark red are not the marks')
ok(tc.is_red((197, 0, 0)) and tc.is_red((206, 0, 0)), 'the red mark, edges included (197,0,0 and 206,0,0)')

# The green items count only the red mark's columns: another icon's green
# beside the Tree's (XP's and 2000's Safely Remove Hardware) is not its mark.
OTHER = (0, 130, 0)


def tray_scr(mark):
    s = Scr(800, 600).paint(780, 584, 790, 590, OTHER)
    return icon(s, mark) if mark else s


c = tc.counts(icon(Scr(800, 600), RED))
ok(c['rx'] == [740, 744] and c['gx'] == [], 'the red mark placed: %s' % c['rx'])
c = tc.counts(tray_scr(GREEN))
ok(c['rx'] is None and dict((x, k) for x, k in c['gx']).get(742) == 5, 'green placed by column: %s' % c['gx'])
hub_r = [tc.counts(tray_scr(RED))]
box = tc.mark_box({'hub': hub_r, 'start': [tc.counts(tray_scr(GREEN))]})
ok(box == [740, 744], 'the mark box from the red reading: %s' % box)
ok(tc.green_at(tc.counts(tray_scr(None)), box) == 0, 'the other icon green alone is not counted at the mark')
ok(tc.green_at(tc.counts(tray_scr(GREEN)), box) == 25, 'the green mark counted at its place')
ok(tc.green_at({'green': 7}, box) == 7 and tc.green_at({'green': 7, 'gx': []}, None) == 7,
   'no place known: all green counted')

# ---- verdicts
RUN = tc.RUN_DATA


def run_lines(**over):
    v = {
        'y0': ('absent', RUN), 'y1': (RUN, 'absent'), 'y2': ('absent', 'absent'),
        'y3': (RUN, 'absent'), 'y4': ('absent', 'absent'),
    }
    v.update(over.get('values', {}))
    lines = ['E0 PHASE 1 install']
    for p in ('y0', 'y1', 'y2', 'y3', 'y4'):
        lines += ['E0 VALUE %s run %s' % (p, v[p][0]), 'E0 VALUE %s old %s' % (p, v[p][1])]
    lines += ['E0 VALUE ps1 tree %s' % over.get('ps1', '1')]
    lines += ['E0 EXIT install %s' % over.get('install', '0'), 'E0 EXIT notray 0', 'E0 EXIT again 0',
              'E0 EXIT uninstall 3']
    lines += ['E0 CHECK stick-hub-write %s F:\\RAND4.BIN' % over.get('stick', 'PASS'),
              'E0 CHECK stick-hub-read %s' % over.get('stick', 'PASS')]
    return lines


def rd(red, green, info=0):
    return {'red': red, 'green': green, 'info': info, 'w': 800, 'h': 600, 't': 0}


GOOD = {'start': [rd(0, 20), rd(0, 20)], 'hub': [rd(0, 20), rd(20, 0, 9000), rd(20, 0)],
        'hubafter': [rd(20, 0)], 'back': [rd(20, 0), rd(0, 20)]}


def verdict(items, key):
    return dict((k, v) for k, _, v, _ in items).get(key)


it = tc.verdicts(run_lines(), GOOD, 'nt')
ok(all(x[2] == 'PASS' for x in it), 'a good NT run passes every item: %s' % [x for x in it if x[2] != 'PASS'])
ok(len(it) == 14, 'NT items: %d' % len(it))
it9 = tc.verdicts(run_lines(ps1='unknown'), GOOD, '9x')
ok(verdict(it9, 'popup') == 'SEE SCREENS' and verdict(it9, 'balloon') is None and verdict(it9, 'login') is None,
   '9x: the pop-up is read from the screens, no balloon or process item')
ok(all(x[2] in ('PASS', 'SEE SCREENS') for x in it9), 'a good 9x run passes')
ok(verdict(tc.verdicts(run_lines(values={'y1': (RUN, RUN)}), GOOD, 'nt'), 'old-gone') == 'FAIL',
   'the old value left after the install fails')
ok(verdict(tc.verdicts(run_lines(values={'y1': ('absent', 'absent')}), GOOD, 'nt'), 'run-set') == 'FAIL',
   'no Run value after the install fails')
ok(verdict(tc.verdicts(run_lines(values={'y1': ('"c:\\rdcusb\\rdcutr32.exe" /tray', 'absent')}), GOOD, 'nt'),
           'run-set') == 'PASS', 'the Run value is compared without case')
ok(verdict(tc.verdicts(run_lines(values={'y1': ('"C:\\RDCUSB\\RDCUTR32.EXE"', 'absent')}), GOOD, 'nt'),
           'run-set') == 'FAIL', 'a Run value without /tray fails')
ok(verdict(tc.verdicts(run_lines(values={'y2': (RUN, 'absent')}), GOOD, 'nt'), 'notray') == 'FAIL',
   'the Run value left by /notray fails')
ok(verdict(tc.verdicts(run_lines(values={'y4': (RUN, 'absent')}), GOOD, 'nt'), 'uninstall') == 'FAIL',
   'the Run value left by the uninstall fails')
ok(verdict(tc.verdicts(run_lines(values={'y3': (RUN, RUN)}), GOOD, 'nt'), 'old-stays-gone') == 'FAIL',
   'an old value come back fails')
ok(verdict(tc.verdicts(run_lines(ps1='0'), GOOD, 'nt'), 'login') == 'FAIL', 'no Tree at logon fails')
for w in ('write', 'read'):
    ls = [l for l in run_lines() if not l.startswith('E0 CHECK stick-hub-%s ' % w)]
    ok(verdict(tc.verdicts(ls, GOOD, 'nt'), 'stick-hub') == 'NOT READ',
       'the stick behind the hub with its %s missing: not read' % w)
for p in ('y2', 'y3', 'y4'):
    ls = [l for l in run_lines() if l != 'E0 VALUE %s old absent' % p]
    ok(verdict(tc.verdicts(ls, GOOD, 'nt'), 'old-stays-gone') == 'NOT READ',
       'the old value missing at %s alone: not read' % p)
ok(verdict(tc.verdicts(run_lines(ps1='unknown'), GOOD, 'nt'), 'login') == 'NOT READ', 'no process count: not read')
ok(verdict(tc.verdicts(run_lines(install='2'), GOOD, 'nt'), 'install') == 'FAIL', 'install exit 2 fails')
ok(verdict(tc.verdicts(run_lines(install='3'), GOOD, 'nt'), 'install') == 'PASS', 'install exit 3 passes')
ok(verdict(tc.verdicts(run_lines(stick='FAIL'), GOOD, 'nt'), 'stick-hub') == 'FAIL', 'the stick behind the hub failing fails')
bad = dict(GOOD, start=[rd(0, 20), rd(3, 20)])
ok(verdict(tc.verdicts(run_lines(), bad, 'nt'), 'green') == 'FAIL', 'red pixels at the start fail green')
bad = dict(GOOD, hub=[rd(0, 20)], hubafter=[rd(0, 20)])
it = tc.verdicts(run_lines(), bad, 'nt')
ok(verdict(it, 'red') == 'FAIL' and verdict(it, 'balloon') == 'FAIL', 'no red and no balloon fail')
bad = dict(GOOD, back=[rd(0, 20), rd(20, 0)])
ok(verdict(tc.verdicts(run_lines(), bad, 'nt'), 'green-back') == 'FAIL', 'red at the last back reading fails')
placed = dict(GOOD, hub=hub_r, hubafter=hub_r, start=[tc.counts(tray_scr(None))], back=[tc.counts(tray_scr(GREEN))])
it = tc.verdicts(run_lines(), placed, 'nt')
ok(verdict(it, 'green') == 'FAIL' and verdict(it, 'green-back') == 'PASS',
   'green of another icon alone at the start fails; the mark green at its place passes')

# A kept screen read back as written (qemuguest.write_png).
import tempfile  # noqa: E402
sys.path.insert(0, os.path.join(HERE, '..'))
import qemuguest  # noqa: E402
w, h = 300, 60
rgb = bytearray()
for y in range(h):
    for x in range(w):
        rgb += bytes(((x * 7 + y) & 255, (y * 3) & 255, x & 255)) if (x + y) % 5 else bytes(GREEN)
p = os.path.join(tempfile.mkdtemp(), 'k.png')
qemuguest.write_png(p, qemuguest.Screen(w, h, bytes(rgb)))
back = tc.read_png(p)
ok(back.w == w and back.h == h and all(back.px(x, y) == tuple(rgb[(y * w + x) * 3:(y * w + x) * 3 + 3])
                                       for y in range(h) for x in range(w)), 'read_png gives the pixels written')
os.remove(p)

it = tc.verdicts(['E0 PHASE 1 install'], {}, 'nt')
ok(all(x[2] == 'NOT READ' for x in it), 'nothing read: every item NOT READ: %s' % [x for x in it if x[2] != 'NOT READ'])
txt = tc.report(tc.verdicts(run_lines(), GOOD, 'nt'))
ok(txt.rstrip().endswith('14 items: 14 PASS, 0 FAIL, 0 NOT READ, 0 SEE SCREENS'), 'report total line')
ok(tc.values(['E0 VALUE y1 run "C:\\A B\\RDCUTR32.EXE" /tray'])[('y1', 'run')] == '"C:\\A B\\RDCUTR32.EXE" /tray',
   'a value with spaces read whole')

# ---- the guest scripts against the host side
cmd = open(os.path.join(G, 'YLEG.CMD'), 'rb').read()
bat = open(os.path.join(G, 'YLEG.BAT'), 'rb').read()
for name in sorted(os.listdir(G)):
    b = open(os.path.join(G, name), 'rb').read()
    ok(all(x < 128 for x in b), '%s is ASCII' % name)
    ok(b.count(b'\n') == b.count(b'\r\n') and b.endswith(b'\r\n'), '%s has CRLF line ends' % name)
ct, bt = cmd.decode('ascii', 'replace'), bat.decode('ascii', 'replace')
for t, name in ((ct, 'YLEG.CMD'), (bt, 'YLEG.BAT')):
    pts = set(re.findall(r'(?:call :val|YV9\.BAT) (y\d)\b', t))
    ok(pts == set(['y0', 'y1', 'y2', 'y3', 'y4']), '%s reads the values y0 to y4: %s' % (name, sorted(pts)))
    ok(re.search(r'(?:call :ps|YV9\.BAT) ps1\b', t) is not None, '%s reads ps1' % name)
    trays = re.findall(r'tray (start|hub|hubafter|back) (\d+)', t)
    ok([x[0] for x in trays] == ['start', 'hub', 'hubafter', 'back'], '%s asks for the four readings in order: %s'
       % (name, trays))
    ok('/notray' not in t.split('E0 RUN install')[1].split('\n')[1], '%s: the first install runs without /notray' % name)
    for w in ('E0 RUN notray', 'E0 RUN again', 'E0 RUN uninstall', 'E0 WANT plug hstick', 'E0 WANT unplug hstick',
              'YOLD.VBS', 'YSAVER.VBS', 'E0 END', 'stick-hub '):
        ok(w in t, '%s says %r' % (name, w))
# The BAT waits out each reading itself (the CMD's :tray adds 16 s).
for m in re.finditer(r'E0 WANT tray (\w+) (\d+)>COM1\r\ncall %XC%:\\E0NAP\.BAT (x+)', bt):
    ok(len(m.group(3)) * 10 >= int(m.group(2)) + 15, 'YLEG.BAT waits out the %s reading' % m.group(1))
ok(len(re.findall(r'E0 WANT tray (\w+) (\d+)>COM1\r\ncall %XC%:\\E0NAP\.BAT (x+)', bt)) == 4,
   'YLEG.BAT naps after each of the four readings')
ok('set /a XN=%2+16' in ct, 'YLEG.CMD waits out each reading')
yv = open(os.path.join(G, 'YVAL.VBS'), 'rb').read().decode('ascii')
ok('"RDC USB Tree"' in yv and '"xHCI98 USB Tree"' in yv, 'YVAL.VBS reads both names')
yo = open(os.path.join(G, 'YOLD.VBS'), 'rb').read().decode('ascii')
ok('""C:\\RDCUSB\\RDCUTR32.EXE"" /tray' in yo, 'YOLD.VBS writes the Run data the installer writes')

# ---- the installer's source: the name and the data
src = os.path.join(HERE, '..', '..', '..', 'src', 'installer')
h = open(os.path.join(src, 'rdcu_inst_core.h'), encoding='latin-1').read()
ok(re.search(r'#define\s+INST_TRAY_RUN_VALUE\s+"RDC USB Tree"', h) is not None, 'INST_TRAY_RUN_VALUE is "RDC USB Tree"')
ok(re.search(r'#define\s+INST_TRAY_RUN_KEY\s+"Software\\\\Microsoft\\\\Windows\\\\CurrentVersion\\\\Run"', h)
   is not None, 'INST_TRAY_RUN_KEY is the machine Run key YVAL.VBS reads')
cs = open(os.path.join(src, 'rdcu_inst_core.c'), encoding='latin-1').read()
m = re.search(r'int inst_tray_run_data\(.*?\n\}', cs, re.S)
ok(m is not None and 'strcpy(out, "\\"");' in m.group(0) and 'strcat(out, "\\" /tray");' in m.group(0),
   'inst_tray_run_data writes the path in quotes, then " /tray"')
# The generated artwork has a shared mark shape for both colours.
art = os.path.join(HERE, '..', '..', '..', 'scripts', 'icons', 'tree-icons.txt')
with open(art, encoding='ascii') as pixels:
    rows = [row.strip() for row in pixels if row.strip() and not row.startswith(';')]
mark = [(x, y) for y, row in enumerate(rows[:16]) for x, pixel in enumerate(row) if pixel == 'm']
ok(len(mark) >= tc.MARK_MIN and all(x < 8 for x, _ in mark),
   'the 16-pixel icon has enough mark pixels on the left for tray counts')
ok(tc.is_green((0, 255, 0)) and tc.is_red((255, 0, 0)),
   'tray counts accept the generated green and red mark colours')

print('%d checks, %d failed' % (n[0], len(fails)))
sys.exit(1 if fails else 0)
