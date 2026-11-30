"""Host self-test of run_f6install.py (no QEMU, no guest): python selftest.py"""

import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_f6install as r   # noqa: E402

fails = []
n = [0]


def check(ok, what):
    n[0] += 1
    if not ok:
        fails.append(what)
        print('FAIL', what)


def screen(*lines):
    return list(lines) + [''] * 5


check(r.install_screen(screen('Windows XP Professional Setup', 'Setup is copying files...')) == 'copying', 'copying')
check(r.install_screen(screen('Setup is creating a list of files to be copied...')) == 'listing', 'listing')
check(r.install_screen(screen('Please wait while Setup formats the partition', 'C: Partition1')) == 'formatting',
      'formatting')
check(r.install_screen(screen('The partition you selected is not formatted.',
                              'Format the partition using the NTFS file system (Quick)',
                              'ENTER=Continue  ESC=Cancel')) == 'format', 'format question')
check(r.install_screen(screen('The following list shows the existing partitions and',
                              'unpartitioned space on this computer.')) == 'partitions', 'partitions')
check(r.install_screen(screen('This portion of Setup has completed successfully.',
                              'To restart your computer, press ENTER.')) == 'restart', 'restart')
check(r.install_screen(screen('Welcome to Setup')) is None, 'other screens: None')
check(r.usb_only_disks(['8189 MB Disk 0 at Id 0 on bus 0 on atapi [MBR]',
                        '4096 MB Disk 1 at Id 0 on bus 0 on rdcuxhci [MBR]']) == [
    '4096 MB Disk 1 at Id 0 on bus 0 on rdcuxhci [MBR]'], 'a disk not on atapi')


def flat(rgb, w=64, h=48, text=None):
    px = bytearray(bytes(rgb) * (w * h))
    if text:
        for i in range(0, len(px) // 10, 3):
            px[i:i + 3] = bytes(text)
    return r.q.Screen(w, h, bytes(px))


# XP's graphical STOP screen, white text on (0, 0, 128) (the colours of the
# smoke's stage2-001.png); graphical Setup's blue (78, 111, 214); black.
check(r.stop_blue(flat([0, 0, 128], text=[255, 255, 255])), 'graphical STOP screen: blue')
check(not r.stop_blue(flat([78, 111, 214])), 'graphical Setup blue: not a STOP screen')
check(not r.stop_blue(flat([0, 0, 0])), 'black: not a STOP screen')
check(not r.stop_blue(None), 'no screen: not a STOP screen')
check(r.stage2_verdict(3, True, 0) == ('PASS', None), 'stage 2: changing screens and the trace pass')
check(r.stage2_verdict(3, True, 1)[0] == 'NOT READ', 'stage 2: a dump not taken or read never passes')
check(r.stage2_verdict(1, True, 0)[0] == 'FAIL', 'stage 2: one screen throughout fails')
check(r.stage2_verdict(3, False, 0)[0] == 'NOT READ', 'stage 2: no trace line is not read')


def kept(fail_png, fail_copy):
    """keep_dump in a folder of its own, with the PNG writer and the copy
    made to fail as asked: the name it returns and whether that file holds
    the judged pixels."""
    import shutil
    import tempfile
    d = tempfile.mkdtemp(prefix='f6i-')
    scr = flat([0, 0, 128])
    ppm = os.path.join(d, 'stage2.ppm')
    with open(ppm, 'wb') as f:
        f.write(b'P6 %d %d 255\n' % (scr.w, scr.h) + scr.rgb)
    saved = r.q.write_png, r.shutil.copyfile

    def fail(*args):
        raise OSError('planted')
    try:
        if fail_png:
            r.q.write_png = fail
        if fail_copy:
            r.shutil.copyfile = fail
        name = r.keep_dump(d, 7, ppm, scr)
    finally:
        r.q.write_png, r.shutil.copyfile = saved
    path = os.path.join(d, name)
    same = os.path.exists(path) and (name.endswith('.png') or r.q.read_ppm(path).rgb == scr.rgb)
    shutil.rmtree(d)
    return name, same


check(kept(False, False) == ('stage2-007.png', True), 'dump kept as its PNG')
check(kept(True, False) == ('stage2-007.ppm', True), 'PNG not written: the PPM copy holds the judged pixels')
check(kept(True, True) == ('stage2.ppm', True), 'neither written: the judged PPM itself is named')


class A(object):
    pass


a = A()
a.guest, a.mode, a.work, a.qemu, a.port = 'xp', 'install', os.path.join(HERE, 'w'), 'qemu-system-x86_64', 48780
a.cd, a.usb_mb = 'cd.iso', 4096
i = r.Install(a)
i.disk, i.floppy = 'usb.qcow2', 'f6.img'
s1, s2 = i.args(), i.args2()
check(not any('ide-hd' in x for x in s1 + s2) and not any('if=ide,index=0' in x for x in s1 + s2),
      'no IDE disk')
check(any('media=cdrom' in x for x in s1) and not any('media=cdrom' in x for x in s2), 'the CD in stage 1 only')
check(any('if=floppy' in x for x in s1) and not any('if=floppy' in x for x in s2), 'the floppy in stage 1 only')
check(any(x.startswith('usb-storage') and 'bootindex=1' in x for x in s2), 'stage 2 starts from the USB disk')
check(any(x.startswith('usb-storage') and 'port=4' in x for x in s1), 'the disk is on root port 4')

# ---------------------------------------------------------------- --stage3
import re               # noqa: E402
import shutil           # noqa: E402
import socket           # noqa: E402
import struct           # noqa: E402
import tempfile         # noqa: E402
import threading        # noqa: E402
import rfb              # noqa: E402
import ustor_check as u  # noqa: E402

# Stage 3's sessions' arguments.
a.stage3, a.leg = True, 'replug'
i.stick = 'stick.qcow2'
s2, s3, s4 = i.args_s(2), i.args_s(3), i.args_s(4)
check(all('-no-shutdown' in s and '-no-reboot' in s for s in (s2, s3, s4)), 'stage 2-4: the guest\'s end is held')
check(all(any(x.startswith('127.0.0.1:') for x in s) for s in (s2, s3, s4)), 'stage 2-4: a VNC server')
check(any('serial-stage3.log' in x for x in s3) and any('e9-stage4.log' in x for x in s4),
      'each stage its own serial and trace file')
check(any('media=cdrom' in x for x in s2) and not any('media=cdrom' in x for x in s3 + s4),
      'the CD in graphical Setup only')
check(not any('stk2' in x for x in s2 + s3 + s4), 'the replug stick not on a command line (a -drive goes with its device)')
check(not any('ide-hd' in x or 'if=ide,index=0' in x for x in s2 + s3 + s4), 'stage 2-4: no IDE disk')
a.leg = 'f6'


class FakeQmp(object):
    def __init__(self):
        self.calls = []

    def cmd(self, name, **kw):
        self.calls.append((name, kw))


i.g = FakeQmp()
i.result['steps'] = []
i.log = open(os.devnull, 'w')
saved_sleep = r.time.sleep
r.time.sleep = lambda s: None
try:
    i.replug()
finally:
    r.time.sleep = saved_sleep
    i.log.close()
calls = i.g.calls
check([c[0] for c in calls] == ['blockdev-add', 'device_add', 'device_del', 'device_add'] and
      calls[0][1].get('node-name') == 'stk2' and calls[1][1] == calls[3][1] and calls[1][1].get('drive') == 'stk2'
      and calls[0][1]['file'].get('filename') == 'stick.qcow2',
      'replug: one block node, plugged, unplugged and plugged again on it')

# The trace judges' strings are the driver's own (never invented): each is
# a string literal "ustor: <name>" of rdcu_hcd_ustor.c or rdcu_hcd_pdo.c.
src = ''
for fn in ('rdcu_hcd_ustor.c', 'rdcu_hcd_pdo.c'):
    with open(os.path.join(HERE, '..', '..', '..', 'src', 'wdm', fn), 'r') as f:
        src += f.read()
for name in (u.LOOK_START, u.LOOK_SHUTDOWN, u.RUN_ENDS, u.ROUTINES, u.REGISTERED, u.REL_STATUS, u.REL_COUNT,
             u.REL_KEPT, u.DROPPED, u.MATCHES, u.USBSTOR, u.BUS, u.START, u.ADMITTED, u.VERDICT, u.SET,
             u.FLUSHED):
    check('"ustor: %s"' % name in src, 'the driver traces "ustor: %s"' % name)
with open(os.path.join(HERE, '..', '..', '..', 'src', 'wdm', 'rdcu_ustor.h'), 'r') as f:
    hdr = f.read()
for what, val in (('RDCU_USTOR_WRITE', u.WRITE), ('RDCU_USTOR_NOT_USB', u.NOT_USB),
                  ('RDCU_USTOR_VALUE_ZERO', u.VALUE_ZERO), ('RDCU_USTOR_BUS_USB', u.BUS_USB)):
    m = re.search(r'#define %s\s+(\d+)UL' % what, hdr)
    check(m is not None and int(m.group(1)) == val, '%s is %d in rdcu_ustor.h' % (what, val))


def L(name, v):
    """One line as rdc-usb-core's XhciDbgValue writes it."""
    return 'rdcuxhci: ustor: %s=%08X' % (name, v)


def T(*parts):
    return '\r\n'.join(parts) + '\r\n'


REL = [L('BusRelations at a device PDO, status', 0), L('its count (kept when the list is)', 2), L('list kept', 1)]
REL_BAD = [L('BusRelations at a device PDO, status', 0xC0000001), L('its count (kept when the list is)', 2),
           L('list kept', 1)]
DROP = [L('list dropped, count', 2)]
OTHER = 'rdcuxhci: hcd: device PDO PnP minor=00000007'
START0 = [L('look at start', 0), L('Start', 0), L('matches', 1), L('verdict', 13)]
WROTE = [L('look at shutdown', 0), L('matches', 1), L("the PDO is usbstor's", 1), L('Start', 3),
         L('admitted', 1), L('verdict', 0), L('Start set to 0, status', 0), L('key flushed, status', 0)]
HEAD = [L('routines found', 1), L('shutdown registered, status', 0)]


def shut(**kw):
    """WROTE with lines changed (None: left out)."""
    names = {'matches': 'matches', 'usbstor': "the PDO is usbstor's", 'start': 'Start', 'admitted': 'admitted',
             'verdict': 'verdict', 'set': 'Start set to 0, status', 'flushed': 'key flushed, status'}
    vals = dict(matches=1, usbstor=1, start=3, admitted=1, verdict=0, set=0, flushed=0)
    vals.update(kw)
    out = [L('look at shutdown', 0)]
    for k in ('matches', 'usbstor', 'start', 'admitted', 'verdict', 'set', 'flushed'):
        if vals[k] is not None:
            out.append(L(names[k], vals[k]))
    return out


UCASES = [
    ('rel', T(*(REL + [L('look at start', 0), L('bus type', 3), L('verdict', 7)])), 'PASS', 'rel: kept, IDE'),
    ('rel', T(*([L('BusRelations at a device PDO, status', 0), L('its count (kept when the list is)', 2),
                 L('list kept', 0), L('look at start', 0), L('bus type', 3), L('verdict', 7)])), 'FAIL',
     'rel: no list kept'),
    ('rel', T(*(REL + [L('look at start', 0), L('bus type', 3), L('verdict', 7),
                       L('Start set to 0, status', 0)])), 'FAIL', 'rel: a write'),
    ('rel', T(*(REL + [L('look at start', 0), L('verdict', 4)])), 'FAIL', 'rel: the link not followed'),
    ('rel', T(*(REL + [L('look at start', 0), L('bus type', 3), L('verdict', 9)])), 'FAIL',
     'rel: not the bus verdict'),
    ('rel', T(*REL), 'NOT READ', 'rel: no look'),
    ('rel', T(*(REL + [L('look at start', 0), L('bus type', 3), L('verdict', 7), L('look at shutdown', 0),
                       L('verdict', 0)])), 'FAIL', 'rel: a look admitted a write'),
    ('rel', T(*(REL_BAD + [L('look at start', 0), L('bus type', 3), L('verdict', 7)])), 'FAIL',
     'rel: a failed relations request'),
    ('setup', T(*(HEAD + START0 + WROTE)), 'PASS', 'setup: written and flushed'),
    ('setup', T(*(HEAD + START0 + [OTHER] + REL + shut(flushed=None))), 'FAIL', 'setup: no flush'),
    ('setup', T(*(HEAD + shut(matches=2, usbstor=None, start=None, admitted=None, verdict=10, set=None,
                              flushed=None))), 'FAIL', 'setup: two matches'),
    ('setup', T(*(HEAD + shut(matches=2))), 'FAIL', 'setup: two matches, though written'),
    ('setup', T(*(HEAD + shut(start=0, admitted=None, verdict=13, set=None, flushed=None))), 'NOT READ',
     'setup: already 0'),
    ('setup', T(*([L('shutdown registered, status', 0)] + WROTE)), 'FAIL', 'setup: routines not found'),
    ('setup', T(*([L('routines found', 1)] + WROTE)), 'FAIL', 'setup: not registered'),
    ('setup', T(*(HEAD + shut(admitted=0))), 'FAIL', 'setup: not admitted'),
    ('setup', T(*(HEAD + [L('look at start', 0), L('matches', 1), L("the PDO is usbstor's", 1), L('Start', 3),
                          L('admitted', 1), L('verdict', 0), L('Start set to 0, status', 0),
                          L('key flushed, status', 0)])), 'FAIL', 'setup: the write at start is not the shutdown\'s'),
    ('setup', T(*(HEAD + shut(usbstor=0))), 'FAIL', 'setup: not usbstor\'s'),
    ('setup', T(*(HEAD + shut(set=0xC0000022, flushed=None))), 'FAIL', 'setup: the write failed'),
    ('setup', T(*(HEAD + START0 + [OTHER] + WROTE[:3] + REL + [OTHER] + WROTE[3:])), 'PASS',
     'setup: other lines among the look\'s'),
    ('next', T(*START0), 'PASS', 'next: 0 read at start'),
    ('next', T(*[L('look at start', 0), L('Start', 3), L('verdict', 0)]), 'FAIL', 'next: 3 at start'),
    ('next', T(*[L('look at start', 0), L('Start', 3), L('verdict', 13)]), 'FAIL', 'next: not 0'),
    ('next', T(*HEAD), 'NOT READ', 'next: no look'),
    ('next', T(*([L('look at start', 0), L('verdict', 4), L('thread run ends, tries', 1)] + START0)), 'PASS',
     'next: a try ended at the link, then 0 read'),
    ('next', T(*[L('look at start', 0), L('verdict', 4)]), 'NOT READ', 'next: no look read the value'),
    ('setup', T(*(HEAD + WROTE[:2] + [L('thread run ends, tries', 1), L('thread run ends, last verdict', 13)] +
                  WROTE[2:])), 'PASS', 'setup: the thread\'s run end inside the shutdown look'),
    ('replug', T(*(START0 + REL + DROP + WROTE + REL)), 'FAIL', 'replug: kept again only after the look'),
    ('persist', T(*(START0 + WROTE)), 'PASS', 'persist: written over 3'),
    ('persist', T(*(START0 + shut(start=0))), 'FAIL', 'persist: not the 3 set by hand'),
    ('persist', T(*(START0 + shut(flushed=0xC0000001))), 'FAIL', 'persist: flush failed'),
    ('replug', T(*(START0 + REL + DROP + REL + WROTE)), 'PASS', 'replug: dropped, kept again, written'),
    ('replug', T(*(START0 + REL + REL + WROTE)), 'FAIL', 'replug: no drop'),
    ('replug', T(*(START0 + REL + WROTE + DROP + REL)), 'FAIL', 'replug: the unplug after the look'),
    ('replug', T(*(START0 + REL + DROP + WROTE)), 'FAIL', 'replug: not kept again'),
    ('replug', T(*(START0 + REL + [L('list dropped, count', 0)] + REL + WROTE)), 'FAIL', 'replug: nothing dropped'),
]


def ustor_cases(m):
    """The cases' names whose verdict m's judges get wrong."""
    bad = []
    for judge, text, want, what in UCASES:
        try:
            got = m.JUDGES[judge](text)[0]
        except Exception as e:  # noqa: BLE001 - an altered copy may raise
            got = 'raised %s' % e
        if got != want:
            bad.append('%s (got %s, want %s)' % (what, got, want))
    return bad


for what in ustor_cases(u):
    check(False, 'ustor_check: ' + what)
check(u.events('rdcuxhci: ustor: verdict=0000000D\r\nrdcuxhci: other=00000001\r\n') == [('verdict', 13)],
      'events: hex value, other lines left out')


def flop():
    """A floppy of tests/guests/nt/floppy.py with two files, its path and
    folder."""
    d = tempfile.mkdtemp(prefix='f6s-')
    for name, size in (('TXTSETUP.OEM', 700), ('RDCUXHCI.SYS', 1300)):
        with open(os.path.join(d, name), 'wb') as f:
            f.write(bytes((k * 7 + len(name)) & 0xFF for k in range(size)))
    img = os.path.join(d, 'f.img')
    r.floppy.make(img, [os.path.join(d, 'TXTSETUP.OEM'), os.path.join(d, 'RDCUXHCI.SYS')], label='RDCU_F6')
    return img, d


def rig_cases(m):
    """The rig's verdict logic and its answer file and floppy, checked on
    module m: the names of the checks that fail."""
    bad = []

    def ok(c, what):
        if not c:
            bad.append(what)
    ok(m.setup_verdict(True, 'guest-reset', 0, True) == ('PASS', None), 'setup verdict: restart passes')
    ok(m.setup_verdict(False, 'guest-shutdown', 0, True)[0] == 'FAIL', 'setup verdict: a power-off fails')
    ok(m.setup_verdict(False, None, 0, True)[0] == 'FAIL', 'setup verdict: time out fails')
    ok(m.setup_verdict(True, 'guest-reset', 2, True)[0] == 'NOT READ', 'setup verdict: unread screens')
    ok(m.setup_verdict(True, 'guest-reset', 0, False)[0] == 'NOT READ', 'setup verdict: no trace')
    ok(m.desktop_verdict(True, 'guest-shutdown', 0) == ('PASS', None), 'desktop verdict: passes')
    ok(m.desktop_verdict(True, 'guest-reset', 0) == ('PASS', None), 'desktop verdict: a restart passes')
    ok(m.desktop_verdict(False, 'guest-shutdown', 0)[0] == 'FAIL', 'desktop verdict: no logon line fails')
    ok(m.desktop_verdict(True, 'gone', 0)[0] == 'FAIL', 'desktop verdict: QEMU gone fails')
    ok(m.desktop_verdict(True, None, 0)[0] == 'FAIL', 'desktop verdict: time out fails')
    ok(m.desktop_verdict(True, 'guest-shutdown', 1)[0] == 'NOT READ', 'desktop verdict: unread screen')
    ok(m.overall(['PASS', 'PASS'], ['PASS']) == 'PASS', 'overall: all pass')
    ok(m.overall(['PASS', 'NOT READ'], ['FAIL']) == 'FAIL', 'overall: a failed judge fails')
    ok(m.overall(['PASS', 'NOT READ'], ['PASS']) == 'NOT READ', 'overall: a stage not read')
    ok(m.overall(['PASS'], ['NOT READ']) == 'NOT READ', 'overall: a judge not read')
    ok(m.leg_judges('f6') == [('e9-stage2.log', 'setup'), ('e9-stage3.log', 'next')], 'judges: f6')
    for leg in ('persist', 'replug'):
        ok(m.leg_judges(leg) == [('e9-stage2.log', 'setup'), ('e9-stage3.log', 'next'), ('e9-stage3.log', leg),
                                 ('e9-stage4.log', 'next')], 'judges: ' + leg)
    ok(m.leg_judges('none') == [], 'judges: none')
    base = flat([212, 208, 200], w=40, h=30)
    caret = bytearray(base.rgb)
    for y in range(5, 18):
        o = (y * 40 + 10) * 3
        caret[o:o + 3] = b'\0\0\0'
    caret = r.q.Screen(40, 30, bytes(caret))
    wide = bytearray(base.rgb)
    for y in range(5, 18):
        for x in range(10, 16):
            o = (y * 40 + x) * 3
            wide[o:o + 3] = b'\0\0\0'
    wide = r.q.Screen(40, 30, bytes(wide))
    ok(m.caret_only(base, base) and m.caret_only(base, caret), 'still: the same screen, or a caret of 13 pixels')
    ok(not m.caret_only(base, wide), 'still: a change 6 pixels wide is not a caret')
    ok(not m.caret_only(base, flat([212, 208, 200], w=40, h=31)), 'still: another size is a change')
    tall = flat([212, 208, 200], w=40, h=80)

    def patch(pw, ph):
        px = bytearray(tall.rgb)
        for y in range(ph):
            for x in range(pw):
                o = (y * 40 + x) * 3
                px[o:o + 3] = b'\0\0\0'
        return r.q.Screen(40, 80, bytes(px))
    ok(m.caret_only(tall, patch(1, 1)) and m.caret_only(tall, patch(4, 16)),
       'still: one pixel, and 4 wide by 16 high (64 pixels), are a caret')
    ok(not m.caret_only(tall, patch(5, 1)), 'still: 5 wide, one pixel high, is not a caret (the width limit alone)')
    ok(not m.caret_only(tall, patch(1, 65)), 'still: 1 wide, 65 high, is not a caret (the count limit alone)')
    ok(m.key_presses(0, list('AB12')) == ['ret', 'a', 'b', '1', '2', 'ret'], 'key: first try')
    ok(m.key_presses(1, list('A'))[:5] == ['tab'] * 4 + ['end'] and m.key_presses(1, list('A'))[-2:] == ['a', 'ret'],
       'key: second try empties the boxes first')
    ok(m.key_presses(2, list('A'))[0] == 'ret' and len(m.KEY_TRIES) == 3, 'key: three tries')
    for guest, leg in (('xp', 'f6'), ('xp', 'persist'), ('xp', 'replug'), ('2000', 'f6')):
        t = m.answer_file(guest, leg)
        s = t.decode('ascii')
        ok(b'\r\n' in t and b'\n' not in t.replace(b'\r\n', b''), 'sif %s %s: CRLF' % (guest, leg))
        ok('productkey' not in s.lower() and 'productid' not in s.lower(), 'sif %s %s: no key' % (guest, leg))
        ok('"cmd /c ver > COM1"' in s, 'sif %s %s: the logon line' % (guest, leg))
        ok('DriverSigningPolicy=Ignore' in s and 'AutoPartition=0' in s and 'FileSystem=LeaveAlone' in s,
           'sif %s %s: unsigned drivers, the partition and format asked' % (guest, leg))
        two = leg in ('persist', 'replug')
        ok(('AutoLogonCount=2' in s) == two and ('AutoLogonCount=1' in s) != two,
           'sif %s %s: logons' % (guest, leg))
        ok(('/d 3 /f' in s) == two, 'sif %s %s: Start 3 only for persist and replug' % (guest, leg))
        if guest == '2000':
            ok('reg ' not in s and 'shutdown' not in s, 'sif 2000: no reg or shutdown')
        elif two:
            ok(s.index('/d 3 /f') < s.index('shutdown -r'), 'sif %s: Start 3 before the restart' % leg)
            ok(('shutdown -r -t 150' in s) == (leg == 'replug'), 'sif %s: time for the replug' % leg)
        else:
            ok('shutdown -s -t 20' in s and 'shutdown -r' not in s, 'sif xp f6: shuts down')
    img, d = flop()
    try:
        before = open(img, 'rb').read()
        files = m.packaged_files(img)
        data = bytes(range(256)) * 3
        m.add_root_file(img, 'WINNT.SIF', data)
        after = open(img, 'rb').read()
        ok(m.packaged_files(img) == dict(files, **{'WINNT.SIF': data}), 'floppy: the file added, the rest kept')
        S = m.floppy.SECTOR
        fat1 = after[S * m.floppy.RESERVED:S * (m.floppy.RESERVED + m.floppy.FAT_SECTORS)]
        fat2 = after[S * (m.floppy.RESERVED + m.floppy.FAT_SECTORS):S * (m.floppy.RESERVED + 2 * m.floppy.FAT_SECTORS)]
        ok(fat1 == fat2, 'floppy: both FATs alike')
        ok(after[:S] == before[:S], 'floppy: boot sector unchanged')
        changed = [k for k in range(0, len(after), S) if after[k:k + S] != before[k:k + S]]
        ok(len(changed) == 2 + 1 + 2, 'floppy: only two FAT sectors, the root and two data sectors change')
        try:
            m.add_root_file(img, 'WINNT.SIF', data)
            ok(False, 'floppy: a second WINNT.SIF refused')
        except ValueError:
            pass
    finally:
        shutil.rmtree(d)
    return bad


for what in rig_cases(r):
    check(False, 'rig: ' + what)

ev = r.EvQmp.__new__(r.EvQmp)
ev.events = [{'event': 'STOP'}, {'event': 'SHUTDOWN', 'data': {'guest': True, 'reason': 'guest-reset'}}]
check(ev.shutdown_reason() == 'guest-reset', 'the SHUTDOWN event\'s reason')
ev.events = []
check(ev.shutdown_reason() is None, 'no SHUTDOWN event: none')


def fake_vnc(srv, w, h, pix):
    """One RFB 3.8 session: a bell, then the screen as two raw rectangles
    in BGRX."""
    c, _ = srv.accept()
    try:
        c.sendall(b'RFB 003.008\n')
        c.recv(12)
        c.sendall(b'\x01\x01')
        c.recv(1)
        c.sendall(b'\x00\x00\x00\x00')
        c.recv(1)
        c.sendall(struct.pack('>HH', w, h) + b'\0' * 16 + struct.pack('>I', 4) + b'test')
        got = b''
        while len(got) < 20 + 8 + 10:
            got += c.recv(64)
        top = h // 2
        msg = struct.pack('>BxH', 0, 2)
        for y0, rh in ((0, top), (top, h - top)):
            msg += struct.pack('>HHHHi', 0, y0, w, rh, 0)
            for y in range(y0, y0 + rh):
                for x in range(w):
                    rr, gg, bb = pix(x, y)
                    msg += bytes((bb, gg, rr, 0))
        c.sendall(b'\x02' + msg)
    finally:
        c.close()


srv = socket.socket()
srv.bind(('127.0.0.1', 0))
srv.listen(1)
port = srv.getsockname()[1]
th = threading.Thread(target=fake_vnc, args=(srv, 5, 3, lambda x, y: (x * 40, y * 80, 200)))
th.start()
try:
    w, h, rgb = rfb.grab(port, timeout=10)
    want = bytes(v for y in range(3) for x in range(5) for v in (x * 40, y * 80, 200))
    check((w, h, rgb) == (5, 3, want), 'VNC: the screen read into memory, a bell skipped, two rectangles')
except Exception as e:  # noqa: BLE001
    check(False, 'VNC: %s' % e)
th.join(10)
srv.close()


def altered(path, changes, cases):
    """Each change applied alone to a copy of the file at path, loaded
    under the file's own name and folder, must fail at least one case."""
    with open(path, 'r') as f:
        text = f.read()
    for tag, what, old, new in changes:
        if text.count(old) != 1:
            check(False, 'altered %s: its text is not found once in %s' % (tag, os.path.basename(path)))
            continue
        mod = type(sys)('alt_' + tag)
        mod.__file__ = path
        try:
            exec(compile(text.replace(old, new), path, 'exec'), mod.__dict__)
            failed = cases(mod)
        except Exception as e:  # noqa: BLE001
            failed = ['raised %s' % e]
        check(bool(failed), 'altered %s (%s) is caught' % (tag, what))


altered(os.path.join(HERE, 'ustor_check.py'), [
    ('u1', 'the value read as decimal', 'int(m.group(2), 16)', 'int(m.group(2), 10) if m.group(2).isdigit() else 0'),
    ('u2', 'a write on a non-USB disk not failed',
     "    if value_of(ev, SET):\n        bad.append('a write of Start on a system whose disk is not USB')\n", ''),
    ('u3', 'any verdict taken for the bus', 'x[VERDICT] == NOT_USB and ', ''),
    ('u4', 'a failed relations request kept', "r.get('status') == 0 and ", ''),
    ('u5', 'the flush not required', ' and look.get(FLUSHED) == 0', ''),
    ('u6', 'the admission not required at setup',
     "    if last.get(ADMITTED) != 1:\n        bad.append('the write was not admitted')\n    if not wrote(last):\n"
     "        bad.append('Start was not set to 0 and flushed (verdict %s, set",
     "    if not wrote(last):\n        bad.append('Start was not set to 0 and flushed (verdict %s, set"),
    ('u7', 'every look taken for the shutdown\'s', "cur = {'when': 'start' if name == LOOK_START else 'shutdown'}",
     "cur = {'when': 'shutdown'}"),
    ('u8', 'persist: the 3 set by hand not required',
     "    if last.get(START) != 3:\n        bad.append('the shutdown look read Start %s, not the 3 set by hand'",
     "    if False:\n        bad.append('the shutdown look read Start %s, not the 3 set by hand'"),
    ('u9', 'next: the 0 at start not required', '    if first.get(START) != 0:', '    if False:'),
    ('u10', 'replug: a list kept after the shutdown look counted', 'between = relations(ev[drops[-1]:end])',
     'between = relations(ev[drops[-1]:])'),
    ('u11', 'replug: an empty drop counted', 'if n == DROPPED and v >= 1', 'if n == DROPPED'),
    ('u12', 'replug: a list kept before the drop counted', 'between = relations(ev[drops[-1]:end])',
     'between = relations(ev[:end])'),
    ('u16', 'the thread\'s run end closes a look at shutdown too',
     "            if cur is not None and cur['when'] == 'start':\n                cur = None",
     "            if True:\n                cur = None"),
    ('u17', 'next: a retried look before the value taken', " and VERDICT in x and START in x]", " and VERDICT in x]"),
    ('u13', 'rel: no look made a failure, not unread', "return result(bad, ['no look", "return result(bad + ['no look"),
    ('u14', 'setup: a value already 0 not marked unread',
     '    if last.get(START) == 0 and last.get(VERDICT) == VALUE_ZERO:', '    if False:'),
    ('u15', 'setup: the match count not required',
     "    if last.get(MATCHES) != 1:\n        bad.append('the shutdown look matched %s PDOs, not 1' % "
     "last.get(MATCHES))\n    elif",
     "    if False:\n        pass\n    elif"),
], ustor_cases)

altered(os.path.join(HERE, 'run_f6install.py'), [
    ('r1', 'Setup\'s power-off taken for its restart',
     "    if not reset:\n        return 'FAIL', 'Setup ended with %s, not a restart' % reason\n", ''),
    ('r2', 'unread screens of Setup ignored',
     "    if unread:\n        return 'NOT READ', '%d screen(s) could not be read: a STOP",
     "    if False:\n        return 'NOT READ', '%d screen(s) could not be read: a STOP"),
    ('r3', 'the desktop not required', '    if not desktop:\n', '    if False:\n'),
    ('r4', 'any end taken as the guest\'s', "    if reason not in ('guest-shutdown', 'guest-reset'):", '    if False:'),
    ('r5', 'a failure not kept', "return 'FAIL' if 'FAIL' in vs else 'NOT READ'", "return 'NOT READ'"),
    ('r6', 'stage 4 not judged', "('e9-stage3.log', leg),\n                ('e9-stage4.log', 'next')]",
     "('e9-stage3.log', leg)]"),
    ('r7', 'one FAT written', 'for k in range(floppy.FATS):', 'for k in range(1):'),
    ('r8', 'the key typed as given', 'out += [c.lower() for c in chars]', 'out += list(chars)'),
    ('r9', 'the new file\'s first cluster not recorded', 'free[0] if free else 0, len(data)', '0, len(data)'),
    ('r11', 'any change taken for a caret', '    return n <= 64 and box[2] - box[0] < 4', '    return True'),
    ('r12', 'a caret taken for a change', '    return n <= 64 and box[2] - box[0] < 4', '    return False'),
    ('r13', 'the width of a caret not limited', '    return n <= 64 and box[2] - box[0] < 4', '    return n <= 64'),
    ('r14', 'the pixels of a caret not limited', '    return n <= 64 and box[2] - box[0] < 4',
     '    return box[2] - box[0] < 4'),
    ('r10', 'Start 3 set in the f6 leg too', "        if leg in ('persist', 'replug'):\n            runs += [",
     "        if True:\n            runs += ["),
], rig_cases)

print('%d checks, %d failed' % (n[0], len(fails)))
sys.exit(1 if fails else 0)
