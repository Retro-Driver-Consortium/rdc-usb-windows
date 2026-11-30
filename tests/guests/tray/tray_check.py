"""What the tray leg's run shows (README.md), from the guest's COM1 lines
and the host's readings of the notification area, held against what the
installer's and the Tree's source say. Pure: no QEMU, no guest; the
host self-test (selftest.py) drives it with made-up inputs.

The readings of the screen are counts of pixels, by colour, in two parts
of the screen:

  tray     the right end of the taskbar: the last 240 columns of the
           bottom 36 rows, where the notification area is on every
           system here (the Start button, whose XP drawing is green, is
           at the left end)
  balloon  the part above it where a balloon opens: the last 560 columns
           of the 300 rows above the taskbar

  red      the red icon's mark, read as R 180 or more and G and B 16 or less
  green    the usual icon's mark, read as G 120 or more, R 20 or less,
           B 100 or less and G at least 50 above B. Other icons have greens
           too (the Safely Remove Hardware icon, beside the Tree's while
           the stick is plugged, on XP and 2000), so the green items count
           only the columns where the red mark was read (mark_box): the
           Tree's icon is in the same place in the red and the green
           reading, the mark the same shape in both
  info     a balloon's ground, the shell's tooltip colour 255,255,225,
           read as R and G 245 or more, B 200 to 240
"""

# What the installer writes (src/installer/rdcu_inst_core.c,
# inst_tray_run_data: the Tree's path in quotes, then " /tray"), and the
# folder TRUN.VBS and the other legs run the Tree from.
RUN_DATA = '"C:\\RDCUSB\\RDCUTR32.EXE" /tray'

# The least of each colour a reading counts as shown. The mark of a
# 16-pixel icon is 18 pixels; a balloon's ground is thousands.
MARK_MIN = 8
INFO_MIN = 3000

TRAY_W, TRAY_H = 240, 36
BALLOON_W, BALLOON_H = 560, 300


def is_red(c):
    return c[0] >= 180 and c[1] <= 16 and c[2] <= 16


def is_green(c):
    # Earlier readings include 0,130,0 on 2000 and 0,168,87 on 98 SE and ME.
    return c[1] >= 120 and c[0] <= 20 and c[2] <= 100 and c[1] >= c[2] + 50


def is_info(c):
    return c[0] >= 245 and c[1] >= 245 and 200 <= c[2] <= 240


def counts(s):
    """One screen's counts: red, green and info in their parts. s has w, h
    and px(x, y) -> (r, g, b), as qemuguest.Screen."""
    out = {'w': s.w, 'h': s.h, 'red': 0, 'green': 0, 'info': 0, 'rx': None, 'gx': []}
    gx = {}
    for y in range(max(0, s.h - TRAY_H), s.h):
        for x in range(max(0, s.w - TRAY_W), s.w):
            c = s.px(x, y)
            if is_red(c):
                out['red'] += 1
                r = out['rx']
                out['rx'] = [x, x] if r is None else [min(r[0], x), max(r[1], x)]
            elif is_green(c):
                out['green'] += 1
                gx[x] = gx.get(x, 0) + 1
    out['gx'] = sorted([x, n] for x, n in gx.items())
    for y in range(max(0, s.h - TRAY_H - BALLOON_H), max(0, s.h - TRAY_H)):
        for x in range(max(0, s.w - BALLOON_W), s.w):
            if is_info(s.px(x, y)):
                out['info'] += 1
    return out


def mark_box(readings):
    """The columns of the red mark in every reading that has one, joined:
    [x0, x1], or None where no reading has red (or none has its place)."""
    box = None
    for rs in readings.values():
        for c in rs:
            r = c.get('rx')
            if r:
                box = list(r) if box is None else [min(box[0], r[0]), max(box[1], r[1])]
    return box


def green_at(c, box):
    """The green of one reading in the mark's columns; all its green where
    the place is not known (no box, or a reading without columns)."""
    if box is None or 'gx' not in c:
        return c['green']
    return sum(n for x, n in c['gx'] if box[0] <= x <= box[1])


def read_png(path):
    """A kept screen (qemuguest.write_png: 8-bit RGB) as an object with w,
    h and px(x, y), for counts."""
    import struct
    import zlib
    b = open(path, 'rb').read()
    i, idat, w, h = 8, b'', 0, 0
    while i < len(b):
        n, t = struct.unpack('>I4s', b[i:i + 8])
        d = b[i + 8:i + 8 + n]
        i += 12 + n
        if t == b'IHDR':
            w, h, depth, kind = struct.unpack('>IIBB', d[:10])
            if depth != 8 or kind != 2:
                raise ValueError('not 8-bit RGB: ' + path)
        elif t == b'IDAT':
            idat += d
    raw = zlib.decompress(idat)
    row = w * 3
    rgb = bytearray()
    prev = bytearray(row)
    k = 0
    for _ in range(h):
        f = raw[k]
        line = bytearray(raw[k + 1:k + 1 + row])
        k += 1 + row
        for x in range(row):
            a = line[x - 3] if x >= 3 else 0
            up = prev[x]
            ul = prev[x - 3] if x >= 3 else 0
            if f == 1:
                line[x] = (line[x] + a) & 255
            elif f == 2:
                line[x] = (line[x] + up) & 255
            elif f == 3:
                line[x] = (line[x] + (a + up) // 2) & 255
            elif f == 4:
                p = a + up - ul
                pa, pb, pc = abs(p - a), abs(p - up), abs(p - ul)
                line[x] = (line[x] + (a if pa <= pb and pa <= pc else (up if pb <= pc else ul))) & 255
        rgb += line
        prev = line

    class S(object):
        pass
    s = S()
    s.w, s.h = w, h

    def px(x, y):
        j = (y * w + x) * 3
        return rgb[j], rgb[j + 1], rgb[j + 2]
    s.px = px
    return s


def values(lines):
    """'E0 VALUE point what data' lines: {(point, what): data}."""
    out = {}
    for l in lines:
        if l.startswith('E0 VALUE '):
            p = l.split(' ', 4)
            if len(p) == 5:
                out[(p[2], p[3])] = p[4].strip()
            elif len(p) == 4:
                out[(p[2], p[3])] = ''
    return out


def exits(lines):
    out = {}
    for l in lines:
        if l.startswith('E0 EXIT '):
            p = l.split()
            if len(p) >= 4:
                out[p[2]] = p[3]
    return out


def checks(lines):
    out = {}
    for l in lines:
        if l.startswith('E0 CHECK '):
            p = l.split()
            if len(p) >= 4:
                out[p[2]] = p[3]
    return out


def same(a, b):
    return a is not None and a.lower() == b.lower()


def verdicts(lines, readings, family):
    """[(key, title, verdict, detail)]. readings: {name: [counts, ...]} in
    the order taken. family: 'nt' or '9x'. A verdict is PASS, FAIL, or NOT
    READ where its input is missing; SEE SCREENS where only the kept
    screens can tell (98 SE's and ME's pop-up)."""
    v = values(lines)
    ex = exits(lines)
    ck = checks(lines)
    items = []

    def add(key, title, ok, detail, missing=False):
        items.append((key, title, 'NOT READ' if missing else ('PASS' if ok else 'FAIL'), detail))

    def val(point, what):
        return v.get((point, what))

    def read(name):
        return readings.get(name) or []

    o0, r0 = val('y0', 'old'), val('y0', 'run')
    add('planted', 'before the install: the value under xHCI98\'s name starts this install\'s Tree, '
        'none under "RDC USB Tree"', same(o0, RUN_DATA) and r0 == 'absent',
        'old %r, run %r' % (o0, r0), o0 is None or r0 is None)
    add('install', 'RDCUINST.EXE /yes without /notray: done (0) or done with a restart (3)',
        ex.get('install') in ('0', '3'), 'exit %s' % ex.get('install'), 'install' not in ex)
    r1, o1 = val('y1', 'run'), val('y1', 'old')
    add('run-set', 'after the install: "RDC USB Tree" is %s' % RUN_DATA, same(r1, RUN_DATA),
        'run %r' % r1, r1 is None)
    add('old-gone', 'after the install: the value under xHCI98\'s name is removed', o1 == 'absent',
        'old %r' % o1, o1 is None)
    n1 = val('ps1', 'tree')
    if family == 'nt':
        ok = n1 is not None and n1.isdigit() and int(n1) >= 1
        add('login', 'at logon the Tree runs, started by its Run value (its processes)', ok,
            'RDCUTR32.EXE processes: %s' % n1, n1 is None or n1 == 'unknown')
    box = mark_box(readings)
    where = 'in columns %d to %d' % tuple(box) if box else 'anywhere (no red mark read to place the icon)'
    st = read('start')
    add('green', 'stick on a root port: the usual icon, its mark green, none red', bool(st) and
        all(c['red'] == 0 for c in st) and max(green_at(c, box) for c in st) >= MARK_MIN,
        'red %s, green %s %s' % ([c['red'] for c in st], [green_at(c, box) for c in st], where), not st)
    add('stick-hub', 'the stick behind the full-speed hub written and read',
        ck.get('stick-hub-write') == 'PASS' and ck.get('stick-hub-read') == 'PASS',
        'write %s, read %s' % (ck.get('stick-hub-write'), ck.get('stick-hub-read')),
        'stick-hub-write' not in ck or 'stick-hub-read' not in ck)
    hub = read('hub') + read('hubafter')
    add('red', 'stick behind the full-speed hub: the icon turns red', bool(hub) and
        max(c['red'] for c in hub) >= MARK_MIN, 'red %s' % [c['red'] for c in hub], not hub)
    if family == 'nt':
        add('balloon', 'stick behind the full-speed hub: a balloon opens above the icon',
            bool(hub) and max(c['info'] for c in hub) >= INFO_MIN,
            'balloon ground %s' % [c['info'] for c in hub], not hub)
    else:
        items.append(('popup', 'stick behind the full-speed hub: the pop-up in the balloon\'s place',
                      'SEE SCREENS', 'tray-hub-*.png'))
    bk = read('back')
    add('green-back', 'stick back on the root port: the icon green again, none red', bool(bk) and
        bk[-1]['red'] == 0 and green_at(bk[-1], box) >= MARK_MIN,
        'red %s, green %s %s' % ([c['red'] for c in bk], [green_at(c, box) for c in bk], where), not bk)
    r2 = val('y2', 'run')
    add('notray', 'RDCUINST.EXE /notray: "RDC USB Tree" removed', r2 == 'absent',
        'exit %s, run %r' % (ex.get('notray'), r2), r2 is None)
    r3 = val('y3', 'run')
    add('again', 'a run without /notray: "RDC USB Tree" set again', same(r3, RUN_DATA),
        'exit %s, run %r' % (ex.get('again'), r3), r3 is None)
    r4 = val('y4', 'run')
    add('uninstall', 'RDCUINST.EXE /uninstall: "RDC USB Tree" removed', r4 == 'absent',
        'exit %s, run %r' % (ex.get('uninstall'), r4), r4 is None)
    olds = [val(p, 'old') for p in ('y2', 'y3', 'y4')]
    add('old-stays-gone', 'no value under xHCI98\'s name after /notray, the run again and the uninstall',
        all(o == 'absent' for o in olds), 'old %s' % olds, any(o is None for o in olds))
    return items


def report(items):
    out = []
    for key, title, verdict, detail in items:
        out.append('%-9s %-15s %s' % (verdict, key, title))
        out.append('          %s' % detail)
    n = dict((k, sum(1 for x in items if x[2] == k)) for k in ('PASS', 'FAIL', 'NOT READ', 'SEE SCREENS'))
    out.append('%d items: %d PASS, %d FAIL, %d NOT READ, %d SEE SCREENS' % (
        len(items), n['PASS'], n['FAIL'], n['NOT READ'], n['SEE SCREENS']))
    return '\n'.join(out) + '\n'
