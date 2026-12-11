"""Windows 98 first edition guest start for the readings of design record
0226 (README.md): detect_9x.py's overlay, medium and dialog watcher, on the
first edition's base (4.10.1998), with the controllers and devices of the
reading named on the command line and no command typed into the Run box.

  python fe9x.py prep --base IMG --out PREP.img
  python fe9x.py new  --base PREP.img --pkg PKGDIR --work W [--name N]
                      [--extra DIR ...]
  python fe9x.py boot --dir W/N --tag T --port P --dev QEMU-DEVICE ...
                      [--drive QEMU-DRIVE ...] [--cd ISO] [--job FILE.BAT]
                      [--wait S] [--copy-dir D ...] [--question KEY]
                      [--limit S]
  python fe9x.py logs --dir W/N

prep copies the first edition's base (only read) to a raw image of this
reading's own and puts RDGO.BAT in its Start Menu Startup folder: at each
logon it says "RD BOOT" on COM1, runs WAIT.BAT (RDSLEEP.EXE for --wait
seconds: the time the host has to answer the hardware wizards) and then
JOB.BAT from the medium (D:), so no command is typed into the Run box,
which the first edition under -icount takes seconds to open. new makes a
qcow2 overlay of that image, the medium (the guest scripts and the package
as D:/PKG) and the stick images. boot is one start: the medium's JOB.BAT is
the given file; every --dev and --drive is given to QEMU as written, so one
reading names its controllers and devices itself; dialogs are answered by
rdcu-nt/screens.py's watcher until the job says "RD JOB ..." (the watcher
mistakes a console window for a file copy) and again between its lines
"RD WATCH on" and "RD WATCH off"; a job asks for a
device with a line "RD WANT plug NAME" or "RD WANT unplug NAME" (NAME in
DEVICES below) and the host adds or removes it; the start ends when QEMU
ends, or at --limit seconds, when the host ends it.
"""

import argparse
import json
import os
import random
import re
import shutil
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
G = os.path.join(HERE, '..')
sys.path.insert(0, os.path.join(G, 'detect'))
sys.path.insert(0, G)
sys.path.insert(0, os.path.join(G, 'rdcu-nt'))
import detect_9x as D      # noqa: E402
import qemuguest as q      # noqa: E402

# acpi=off: the first edition's Setup rejects QEMU's ACPI BIOS ("not compatible
# with Microsoft Windows", DETLOG.TXT) and with it finds no PCI bus, so no PCI
# device is ever enumerated; without ACPI tables it detects the PCI bus.
# -icount shift=1: without it the first edition's NDIS stops Windows with a
# protection error at some starts (docs/testing/ntwdm-win98-reference.md).
D.PROFILES['98fe'] = dict(name='Windows 98 first edition',
                          hw=['-machine', 'pc,acpi=off', '-cpu', 'pentium3', '-m', '256'] +
                             (['-icount', os.environ.get('RDFE_ICOUNT', 'shift=1')]
                              if os.environ.get('RDFE_ICOUNT') != 'off' else []))
# RDFE_ICOUNT: a diagnostic override of the -icount value ("off" drops it); the readings use shift=1.

GUEST_DIRS = [os.path.join(G, 'detect', 'guest'), os.path.join(G, 'rdcu-9x', 'guest'),
              os.path.join(G, 'installer', 'guest'), os.path.join(HERE, 'guest')]
SCRIPT_EXT = ('.BAT', '.REG', '.VBS', '.INF')

BS = chr(92)
CRLF = chr(13) + chr(10)


def e9ify(text):
    """The guest's COM1 reports "Write fault error writing device COM1" in
    the first edition from the second start on (it wrote at the first, and
    its COM1 device is started in the registry: docs/testing/w98fe-readings.md),
    so every line a script sends to COM1 is sent to QEMU's debug console, port
    0E9h, by RDE9.COM (guest/rde9.asm) instead: "echo TEXT >COM1" becomes
    "D:/RDE9.COM TEXT" and "type FILE >COM1" "D:/RDE9.COM -f FILE"."""
    out = []
    for line in text.replace(CRLF, chr(10)).split(chr(10)):
        m = re.match(r'^(.*?)type (\S+?)\s*>COM1\s*$', line, re.I)
        if m:
            line = m.group(1) + 'D:' + BS + 'RDE9.COM -f ' + m.group(2)
        else:
            m = re.match(r'^(.*?)echo(?:\.| (.*?))\s*>COM1\s*$', line, re.I)
            if m:
                line = m.group(1) + 'D:' + BS + 'RDE9.COM' + (' ' + m.group(2) if m.group(2) else '')
        out.append(line)
    return CRLF.join(out)


def job_text(text):
    """Mark a rebooting job before Windows can terminate its command shell."""
    text = re.sub(r'(?im)^(?=[ \t]*rundll32(?:\.exe)?[ \t]+'
                  r'shell32\.dll,SHExitWindowsEx[ \t]+2[ \t]*\r?$)',
                  'echo RD JOBEND>COM1' + CRLF, text)
    return e9ify(text)


RDGO = CRLF.join(['@echo off',
                  'echo RD BOOT>COM1',
                  'if exist D:' + BS + 'WAIT.BAT call D:' + BS + 'WAIT.BAT',
                  'if exist D:' + BS + 'JOB.BAT call D:' + BS + 'JOB.BAT',
                  'echo RD JOBEND>COM1', ''])
RDGO = e9ify(RDGO)
STARTUP = '/WINDOWS/Start Menu/Programs/StartUp'
PART_START = 63

# The devices a job may ask for: QMP device_add arguments by name. The
# sticks are the images made by new (stick.qcow2 for the first, sticks 2 and
# 3 beside it); the buses are the ids the reading's --dev lines gave
# ("xh" for qemu-xhci, "ich" for ich9-usb-ehci1).
DEVICES = {
    'kbd': dict(driver='usb-kbd', id='rdkbd', bus='xh.0', port='1', display='rdvga'),
    'mouse': dict(driver='usb-mouse', id='rdmouse', bus='xh.0', port='2'),
    'stick': dict(driver='usb-storage', id='rdstick', bus='xh.0', port='3', drive='rdstk',
                  removable=True, serial='RDSTICK0001', _img='stick.qcow2', _node='rdstk'),
    'stick-hs': dict(driver='usb-storage', id='rdstickhs', bus='ich.0', port='1', drive='rdstkhs',
                     removable=True, serial='RDSTICK0002', _img='stick2.qcow2', _node='rdstkhs'),
    'kbd-hs': dict(driver='usb-kbd', id='rdkbdhs', bus='ich.0', port='2'),
    'mouse-hs': dict(driver='usb-mouse', id='rdmousehs', bus='ich.0', port='3'),
    'uas': dict(driver='usb-uas', id='rduas', bus='ich.0', port='4'),
}


def prep(a):
    """A raw copy of the base with RDGO.BAT in the Startup folder."""
    from pyfatfs.PyFatFS import PyFatFS
    if os.path.exists(a.out):
        raise SystemExit('%s exists already' % a.out)
    shutil.copyfile(a.base, a.out)
    part = a.out + '.part'
    off = PART_START * 512
    with open(a.out, 'rb') as f, open(part, 'wb') as o:
        f.seek(off)
        shutil.copyfileobj(f, o, 1 << 20)
    fs = PyFatFS(part)
    if not fs.exists(STARTUP):
        raise SystemExit('no %s on the image' % STARTUP)
    with fs.open(STARTUP + '/RDGO.BAT', 'wb') as g:
        g.write(RDGO.encode('ascii'))
    fs.close()
    with open(part, 'rb') as s, open(a.out, 'r+b') as f:
        f.seek(off)
        shutil.copyfileobj(s, f, 1 << 20)
    os.remove(part)
    print('prep: %s written; base SHA-256 %s' % (a.out, q.sha256_file(a.base)))


def new(a):
    d = os.path.join(os.path.abspath(a.work), a.name or '98fe')
    if os.path.exists(d):
        raise SystemExit('%s exists already' % d)
    os.makedirs(os.path.join(d, 'screens'))
    qi = D.qimg(a.qemu)
    fmt = q.image_format(qi, a.base)
    q.new_overlay(qi, a.base, fmt, os.path.join(d, 'disk.qcow2'))
    m = os.path.join(d, 'medium')
    os.makedirs(m)
    for g in GUEST_DIRS:
        if not os.path.isdir(g):
            continue
        for f in os.listdir(g):
            if f.upper().endswith(SCRIPT_EXT) and os.path.isfile(os.path.join(g, f)):
                with open(os.path.join(g, f), 'rb') as src:
                    body = src.read().decode('latin1')
                if f.upper().endswith('.BAT'):
                    body = e9ify(body)
                with open(os.path.join(m, f.upper()), 'wb') as dst:
                    dst.write(body.encode('latin1'))
    shutil.copytree(a.pkg, os.path.join(m, 'PKG'))
    for x in a.extra or []:
        for f in os.listdir(x):
            if os.path.isfile(os.path.join(x, f)):
                shutil.copy(os.path.join(x, f), os.path.join(m, f.upper()))
    # RDDATA\RAND.BIN is what RDSTICK.BAT writes to a stick; TESTDATA.BIN is
    # on every stick and in RDDATA for the read check (1 MiB each).
    os.makedirs(os.path.join(m, 'RDDATA'))
    rnd = random.Random()
    test = bytes(rnd.getrandbits(8) for _ in range(1 << 20))
    for name, data in (('RAND.BIN', bytes(rnd.getrandbits(8) for _ in range(1 << 20))),
                       ('TESTDATA.BIN', test)):
        with open(os.path.join(m, 'RDDATA', name), 'wb') as f:
            f.write(data)
    # Every disk carries a marker file of its own (RDSTICK.BAT's fourth
    # argument), so that a check never passes against another disk.
    for name, tag in (('stick.qcow2', 'BOT.TAG'), ('stick2.qcow2', 'HS.TAG'), ('uas.qcow2', 'UAS.TAG')):
        src = os.path.join(d, 'stick-src-' + name)
        os.makedirs(src)
        with open(os.path.join(src, 'TESTDATA.BIN'), 'wb') as f:
            f.write(test)
        with open(os.path.join(src, tag), 'wb') as f:
            f.write(tag.encode('ascii'))
        q.make_fat_image(qi, src, os.path.join(d, name))
    rec = dict(guest='98fe', base=os.path.basename(a.base), qemu=q.qemu_version(a.qemu),
               package=q.sha256_file(os.path.join(m, 'PKG', 'SETUP.EXE')))
    with open(os.path.join(d, 'reading.json'), 'w') as f:
        json.dump(rec, f, indent=1)
    D.note(d, 'new: overlay over %s (%s); package SETUP.EXE %s' % (a.base, fmt, rec['package']))


_orig_args = D.args_for


def args_for(d, guest, tag, a):
    # detect_9x's machine with no controller set, then the reading's own.
    a.set = 'none'
    a.stick = False
    r = _orig_args(d, guest, tag, a)
    r += ['-chardev', 'file,id=dbg,path=' + os.path.join(d, 'debugcon-%s.log' % tag).replace(BS, '/'),
          '-device', 'isa-debugcon,iobase=0xe9,chardev=dbg']
    if getattr(a, 'no_ps2', False) and '-machine' in r:
        # No i8042 controller: no PS/2 keyboard or mouse, so a key typed
        # reaches the guest only through the USB keyboard.
        r[r.index('-machine') + 1] += ',i8042=off'
    for dv in a.dev or []:
        r += ['-device', dv]
    for dr in a.drive or []:
        r += ['-drive', dr.replace('@D@', d.replace(BS, '/'))]
    return r


D.args_for = args_for


HOSTFAIL = []


def want(d, port, line):
    """Carry out one 'RD WANT plug|unplug NAME' line."""
    parts = line.split()
    if len(parts) == 4 and parts[2] == 'key':
        # A key typed on the display's console (input-send-event, device
        # rdvga), to which only the USB keyboard is bound (display=rdvga): the
        # key reaches the guest only if the USB keyboard works. The PS/2
        # controller stays: the first edition does not boot without it
        # (i8042=off stops at the splash screen).
        evs = [{'type': 'key', 'data': {'down': dn, 'key': {'type': 'qcode', 'data': parts[3]}}}
               for dn in (True, False)]
        r = q.qmp(port, 'input-send-event', {'device': 'rdvga', 'head': 0, 'events': evs}, allow_error=True)
        D.note(d, 'key %s to the console bound to the USB keyboard: %s' % (parts[3], r))
        return
    if len(parts) == 4 and parts[2] == 'pskey':
        q.send_chord(port, parts[3])
        D.note(d, 'pskey %s' % parts[3])
        return
    if len(parts) == 4 and parts[2] == 'shot':
        q.shot(port, os.path.join(d, 'screens', 'want-%s.png' % parts[3]), os.path.join(d, 'g.ppm'))
        D.note(d, 'shot %s; info mice: %s' % (parts[3], q.hmp(port, 'info mice').replace(chr(10), ' | ')))
        return
    if len(parts) == 5 and parts[2] == 'click':
        # A click at a screen position of the 640 by 480 display: the PS/2
        # mouse is relative, so it is driven into the top left corner, then
        # moved in steps of 4 (small enough for the guest's pointer speed to
        # keep them 1 to 1) and clicked. An Enter key does not reach the RDC
        # USB Tree's boxes on the first edition.
        x, y = int(parts[3]), int(parts[4])
        for _ in range(8):
            q.hmp(port, 'mouse_move -400 -400')
        for _ in range(x // 4):
            q.hmp(port, 'mouse_move 4 0')
        for _ in range(y // 4):
            q.hmp(port, 'mouse_move 0 4')
        q.hmp(port, 'mouse_button 1')
        time.sleep(0.4)
        q.hmp(port, 'mouse_button 0')
        D.note(d, 'click %d %d' % (x, y))
        return
    if len(parts) == 5 and parts[2] == 'move':
        q.hmp(port, 'mouse_move %s %s' % (parts[3], parts[4]))
        D.note(d, 'mouse_move %s %s' % (parts[3], parts[4]))
        return
    if len(parts) < 4 or parts[2] not in ('plug', 'unplug') or parts[3] not in DEVICES:
        D.note(d, 'WANT not understood: %s' % line)
        return
    spec = dict(DEVICES[parts[3]])
    if parts[2] == 'plug':
        img = spec.pop('_img', None)
        node = spec.pop('_node', None)
        if img:
            r = q.qmp(port, 'blockdev-add', {'node-name': node, 'driver': 'qcow2',
                                             'file': {'driver': 'file',
                                                      'filename': os.path.join(d, img)}},
                      allow_error=True)
            D.note(d, 'blockdev-add %s: %s' % (node, r))
        if spec['driver'] == 'usb-uas':
            # A UAS bridge with one disk behind it (the third image).
            r = q.qmp(port, 'device_add', spec, allow_error=True)
            D.note(d, 'device_add %s: %s' % (spec['id'], r))
            r = q.qmp(port, 'blockdev-add', {'node-name': 'rduasd', 'driver': 'qcow2',
                                             'file': {'driver': 'file',
                                                      'filename': os.path.join(d, 'uas.qcow2')}},
                      allow_error=True)
            r = q.qmp(port, 'device_add', {'driver': 'scsi-hd', 'id': 'rduasdisk', 'bus': 'rduas.0',
                                           'drive': 'rduasd'}, allow_error=True)
            D.note(d, 'device_add rduasdisk: %s' % (r,))
            D.note(d, 'info usb: %s' % q.hmp(port, 'info usb').replace(chr(13), '').replace(chr(10), ' | '))
            return
        r = q.qmp(port, 'device_add', spec, allow_error=True)
        D.note(d, 'device_add %s: %s' % (spec['id'], r))
    else:
        r = q.qmp(port, 'device_del', {'id': spec['id']}, allow_error=True)
        D.note(d, 'device_del %s: %s' % (spec['id'], r))
        # The device must be gone from the bus before the job goes on.
        gone = False
        for _ in range(15):
            time.sleep(2)
            if 'ID: %s' % spec['id'] not in q.hmp(port, 'info usb'):
                gone = True
                break
        D.note(d, '%s %s' % (spec['id'], 'gone from the bus' if gone else 'STILL ON THE BUS'))
        if not gone:
            HOSTFAIL.append('%s still on the bus after device_del' % spec['id'])
        node = spec.get('_node')
        if node:
            time.sleep(3)
            q.qmp(port, 'blockdev-del', {'node-name': node}, allow_error=True)
    D.note(d, 'info usb: %s' % q.hmp(port, 'info usb').replace(chr(13), '').replace(chr(10), ' | '))


def rd_lines(d, tag):
    """The guest's RD lines of a start: the debug console's and COM1's."""
    r = []
    for fn in ('debugcon-%s.log', 'serial-%s.log'):
        p = os.path.join(d, fn % tag)
        if os.path.exists(p):
            r += [x.strip() for x in q.serial_lines(p, 'RD ')]
    return r


def logs_by_tag(a):
    """Each start's RD LOG-BEGIN blocks under logs/<tag>/<name>.txt, so a later
    start's inst-log cannot replace an earlier one's."""
    d = os.path.abspath(a.dir)
    for fn in sorted(os.listdir(d)):
        if not ((fn.startswith('serial-') or fn.startswith('debugcon-')) and fn.endswith('.log')):
            continue
        tag = fn[fn.index('-') + 1:-len('.log')]
        out = os.path.join(d, 'logs', tag)
        os.makedirs(out, exist_ok=True)
        with open(os.path.join(d, fn), 'rb') as f:
            text = f.read().decode('latin-1')
        cur, buf = None, []
        for raw in text.split(chr(10)):
            line = raw.rstrip(chr(13)).replace(chr(0), '')
            if line.startswith('RD LOG-BEGIN '):
                cur, buf = line.split(' ', 2)[2].strip(), []
            elif line.startswith('RD LOG-END ') and cur:
                with open(os.path.join(out, cur + '.txt'), 'w', encoding='latin-1', newline=chr(13) + chr(10)) as g:
                    g.write(chr(10).join(buf) + chr(10))
                cur = None
            elif cur is not None:
                buf.append(line)


def boot(a):
    import screens
    d = os.path.abspath(a.dir)
    guest = json.load(open(os.path.join(d, 'reading.json')))['guest']
    shots = os.path.join(d, 'screens')
    args = args_for(d, guest, a.tag, a)
    m = os.path.join(d, 'medium')
    if a.job:
        with open(a.job, 'rb') as src:
            body = job_text(src.read().decode('latin1'))
        # The job runs minimized (START /MIN /W), so that its console does not
        # sit over the hardware wizards the watcher answers and take their keys.
        with open(os.path.join(m, 'REAL.BAT'), 'wb') as dst:
            dst.write(body.encode('latin1'))
        with open(os.path.join(m, 'JOB.BAT'), 'wb') as dst:
            dst.write(CRLF.join(['@echo off', 'start /min /w D:' + BS + 'REAL.BAT', '']).encode('latin1'))
    elif os.path.exists(os.path.join(m, 'JOB.BAT')):
        os.remove(os.path.join(m, 'JOB.BAT'))
    with open(os.path.join(m, 'WAIT.BAT'), 'w', newline='') as f:
        f.write(CRLF.join(['@echo off', 'start /min /w D:' + BS + 'RDSLEEP.EXE %d' % a.wait, '']))
    with open(os.path.join(d, 'cmdline-%s.txt' % a.tag), 'w') as f:
        f.write(' '.join([a.qemu] + args) + '\n')
    for port in (a.port, a.port + 1):
        if not q.port_free(port):
            raise SystemExit('port %d is in use' % port)
    p = q.start_qemu(a.qemu, args, d, a.tag, a.port)
    with open(os.path.join(d, 'pids.txt'), 'a') as f:
        f.write('%d\n' % p.pid)
    D.note(d, 'boot %s pid %d job %s wait %d' % (a.tag, p.pid, a.job, a.wait))
    serial = os.path.join(d, 'serial-%s.log' % a.tag)
    skips = [0]

    def note(t):
        D.note(d, t)
        # The first edition's "System Settings Change" restart question is
        # taken by the watcher for a file copy (its box is a different size
        # from 98 SE's): two Skip Files in a row answer it with Enter (Yes).
        if 'copy-files: Skip File' in t:
            skips[0] += 1
            if skips[0] >= 2:
                skips[0] = 0
                q.send_chord(a.port, 'ret')
                D.note(d, 'restart question answered Yes by the rig')
        else:
            skips[0] = 0

    w = screens.Watcher(a.port, 'qwerty', '9x', shots, note)
    w.prefix = a.tag + '-'
    w.copy_dirs = list(a.copy_dir or [])
    w.question_key = a.question
    scratch = os.path.join(d, 'g.ppm')
    t0 = time.time()
    seen = False
    tend = 0
    limited = False
    done = set()
    try:
        while time.time() - t0 < a.limit:
            if p.poll() is not None:
                break
            lines = rd_lines(d, a.tag)
            active = True
            for x in lines:
                if x.startswith('RD JOB ') or x == 'RD WATCH off':
                    active = False
                elif x == 'RD WATCH on':
                    active = True
            if active and not a.nowatch:
                w.look()
            for x in lines:
                if x.startswith('RD WANT ') and x not in done:
                    done.add(x)
                    want(d, a.port, x)
            if not seen and any(x == 'RD JOBEND' for x in lines):
                seen = True
                D.note(d, 'job ended after %d s' % (time.time() - t0))
                tend = time.time()
                q.shot(a.port, os.path.join(shots, '%s-jobend.png' % a.tag), scratch)
            if seen and time.time() - tend > 150 and p.poll() is None:
                # Windows' shutdown is held by "This program is not
                # responding" for the start's own console (RDGO): Tab to
                # End Task, Enter.
                tend = time.time()
                q.send_chord(a.port, 'tab')
                q.send_chord(a.port, 'ret')
                D.note(d, 'shutdown held after the job: End Task chosen by the rig')
            time.sleep(6)
        if p.poll() is None:
            limited = True
            q.shot(a.port, os.path.join(shots, '%s-limit.png' % a.tag), scratch)
            D.note(d, 'limit %d s: QEMU ended by the host' % a.limit)
    finally:
        q.stop_qemu(p, a.port)
    D.note(d, 'boot %s ended, exit %s' % (a.tag, p.returncode))
    logs_by_tag(a)
    # The start passed its job only if the job said it was done and QEMU
    # ended by itself (Windows shut down), not by the host at the limit.
    lines = rd_lines(d, a.tag)
    failed = [x for x in lines if x.startswith('RD CHECK ') and ' FAIL' in x]
    for x in failed:
        D.note(d, 'failed check: %s' % x)
    jobs = [x[len('RD JOB '):] for x in lines if x.startswith('RD JOB ')]
    dones = [x[len('RD DONE '):] for x in lines if x.startswith('RD DONE ')]
    named = bool(jobs) and jobs[-1] in dones
    missing = [e for e in a.expect if e not in lines]
    for e in missing:
        D.note(d, 'expected line missing: %s' % e)
    for e in HOSTFAIL:
        D.note(d, 'host check failed: %s' % e)
    ok = (named and 'RD JOBEND' in lines and p.returncode == 0 and not limited and not failed
          and not missing and not HOSTFAIL)
    D.note(d, 'boot %s %s' % (a.tag, 'PASSED its job' if ok else 'did not finish its job'))
    return 0 if ok else 2


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    sp = ap.add_subparsers(dest='cmd', required=True)
    pp = sp.add_parser('prep')
    pp.add_argument('--base', required=True)
    pp.add_argument('--out', required=True)
    n = sp.add_parser('new')
    n.add_argument('--base', required=True)
    n.add_argument('--pkg', required=True)
    n.add_argument('--work', required=True)
    n.add_argument('--name')
    n.add_argument('--extra', action='append')
    b = sp.add_parser('boot')
    b.add_argument('--dir', required=True)
    b.add_argument('--tag', required=True)
    b.add_argument('--port', type=int, required=True)
    b.add_argument('--dev', action='append')
    b.add_argument('--drive', action='append')
    b.add_argument('--cd')
    b.add_argument('--copy-dir', action='append')
    b.add_argument('--question', default='ret')
    b.add_argument('--job')
    b.add_argument('--wait', type=int, default=240)
    b.add_argument('--limit', type=int, default=1800)
    b.add_argument('--expect', action='append', default=[], help='an RD line the job must have written, whole')
    b.add_argument('--no-ps2', action='store_true', help='machine option i8042=off (no PS/2 keyboard)')
    b.add_argument('--nowatch', action='store_true', help='answer no dialog (a start driven by hand)')
    lg = sp.add_parser('logs')
    lg.add_argument('--dir', required=True)
    a = ap.parse_args()
    if a.cmd == 'prep':
        return prep(a)
    if a.cmd == 'new':
        return new(a)
    if a.cmd == 'boot':
        return boot(a)
    return logs_by_tag(a)


if __name__ == '__main__':
    sys.exit(main() or 0)
