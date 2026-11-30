"""Detection readings on Windows 98 SE and ME guests (README.md), one
start at a time: the host starts the guest with a set of USB host
controllers, answers the Add New Hardware wizards and file copies until
the screen has been quiet for a while, types the commands it is given into
Start, Run, waits for each to say it is done on COM1, and shuts Windows
down. The reports come back on COM1 between RD LOG-BEGIN and RD LOG-END.

  python detect_9x.py new  --guest 98se|me --base IMG --bin BIN --work W
                           [--name N] [--extra DIR ...]
  python detect_9x.py boot --dir W/N --tag T --set all|less|none --port P
                           [--stick] [--cd ISO] [--copy-dir D ...]
                           [--quiet S] [--run CMD ...] [--wait-run S]
                           [--keep]
  python detect_9x.py logs --dir W/N

new makes the overlay (the image is only read), the medium (guest\\*.BAT,
RDDET.EXE and E0CM.EXE from --bin\\x86, each --extra folder's files under
its own name) and a stick image. boot is one start: --set names the
controllers (detect_nt.py's ALL; less is ALL without the standalone EHCI,
the second OHCI and the NEC xHCI); --stick puts the stick on the PIIX3
UHCI's port 1 from the start; --cd attaches a CD read-only; each --run
line is typed into Start, Run after the quiet, and the host waits for
"RD DONE" (or --wait-run seconds for a line that says nothing). --keep
leaves Windows running (for a step by hand) instead of shutting it down.
"""

import argparse
import json
import os
import random
import shutil
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..', 'rdcu-nt'))
import qemuguest as q     # noqa: E402
import screens            # noqa: E402
from detect_nt import ALL, GONE  # noqa: E402

GUEST = os.path.join(HERE, 'guest')

PROFILES = {
    '98se': dict(name='Windows 98 SE', hw=['-machine', 'pc', '-cpu', 'pentium3', '-m', '256']),
    'me': dict(name='Windows ME', hw=['-machine', 'pc', '-cpu', 'pentium3', '-m', '256']),
}


def note(d, text):
    line = '%s  %s' % (time.strftime('%H:%M:%S'), text)
    print(line, flush=True)
    with open(os.path.join(d, 'host.log'), 'a') as f:
        f.write(line + '\n')


def qimg(qemu):
    p = os.path.join(os.path.dirname(qemu), 'qemu-img.exe')
    return p if os.path.exists(p) else 'qemu-img'


def new(a):
    d = os.path.join(os.path.abspath(a.work), a.name or a.guest)
    if os.path.exists(d):
        raise SystemExit('%s exists already' % d)
    os.makedirs(os.path.join(d, 'screens'))
    qi = qimg(a.qemu)
    fmt = q.image_format(qi, a.base)
    q.new_overlay(qi, a.base, fmt, os.path.join(d, 'disk.qcow2'))
    m = os.path.join(d, 'medium')
    os.makedirs(m)
    for f in os.listdir(GUEST):
        if f.upper().endswith(('.BAT', '.REG')):
            shutil.copy(os.path.join(GUEST, f), m)
    for f in ('RDDET.EXE', 'E0CM.EXE'):
        shutil.copy(os.path.join(a.bin, 'x86', f), os.path.join(m, f))
    for x in a.extra or []:
        for f in os.listdir(x):
            if os.path.isfile(os.path.join(x, f)):
                shutil.copy(os.path.join(x, f), os.path.join(m, f.upper()))
    src = os.path.join(d, 'stick-src')
    os.makedirs(src)
    with open(os.path.join(src, 'TESTDATA.BIN'), 'wb') as f:
        f.write(bytes(random.Random().getrandbits(8) for _ in range(1 << 16)))
    q.make_fat_image(qi, src, os.path.join(d, 'stick.qcow2'))
    hashes = dict((f, q.sha256_file(os.path.join(m, f))) for f in sorted(os.listdir(m)))
    rec = dict(guest=a.guest, base=os.path.basename(a.base), medium=hashes, qemu=q.qemu_version(a.qemu))
    with open(os.path.join(d, 'reading.json'), 'w') as f:
        json.dump(rec, f, indent=1)
    note(d, 'new: overlay over %s (%s); medium %s' % (a.base, fmt, hashes))


def args_for(d, guest, tag, a):
    p = PROFILES[guest]
    vnc = a.port + 1 - 5900
    r = list(p['hw'])
    r += ['-name', 'rddet9x-' + os.path.basename(d), '-nic', 'none',
          '-vga', 'none', '-device', 'VGA,id=rdvga,addr=0x2',
          '-display', 'none', '-vnc', '127.0.0.1:%d' % vnc,
          '-qmp', 'tcp:127.0.0.1:%d,server=on,wait=off' % a.port,
          '-monitor', 'none', '-parallel', 'none',
          '-serial', 'file:' + os.path.join(d, 'serial-%s.log' % tag),
          '-action', 'reboot=shutdown',
          '-drive', 'if=none,id=hd0,format=qcow2,file=' + os.path.join(d, 'disk.qcow2'),
          '-device', 'ide-hd,drive=hd0,bus=ide.0,unit=0',
          '-drive', 'if=none,id=md0,format=raw,snapshot=on,file=fat:16:' + os.path.join(d, 'medium'),
          '-device', 'ide-hd,drive=md0,bus=ide.0,unit=1', '-boot', 'order=c']
    if a.cd:
        r += ['-drive', 'if=none,id=cd0,media=cdrom,readonly=on,file=' + a.cd,
              '-device', 'ide-cd,drive=cd0,bus=ide.1,unit=0']
    if a.set == 'all':
        devs = [x for _, x in ALL]
    elif a.set == 'less':
        devs = [x for n, x in ALL if n not in GONE]
    else:
        devs = []
    for x in devs:
        r += ['-device', x]
    if a.stick and devs:
        r += ['-drive', 'if=none,id=stk,format=qcow2,file=' + os.path.join(d, 'stick.qcow2'),
              '-device', 'usb-storage,bus=uhci.0,port=1,drive=stk,removable=on,serial=RDDETSTICK01']
    return r


def run_box(port, text):
    q.send_chord(port, 'esc')
    time.sleep(2)
    # Start, Run from the Start menu: the Windows key alone did not always
    # open the Run box on ME.
    q.send_chord(port, 'ctrl-esc')
    time.sleep(3)
    q.send_chord(port, 'r')
    time.sleep(6)
    # Slowly: the Run box of 98 SE (Internet Explorer's autocomplete) lost
    # and reordered keys typed at the default pace.
    q.send_text(port, text, gap=0.3)
    time.sleep(1)
    q.send_chord(port, 'ret')


def boot(a):
    d = os.path.abspath(a.dir)
    guest = json.load(open(os.path.join(d, 'reading.json')))['guest']
    shots = os.path.join(d, 'screens')
    args = args_for(d, guest, a.tag, a)
    with open(os.path.join(d, 'cmdline-%s.txt' % a.tag), 'w') as f:
        f.write(' '.join([a.qemu] + args) + '\n')
    for port in (a.port, a.port + 1):
        if not q.port_free(port):
            raise SystemExit('port %d is in use' % port)
    p = q.start_qemu(a.qemu, args, d, a.tag, a.port)
    with open(os.path.join(d, 'pids.txt'), 'a') as f:
        f.write('%d\n' % p.pid)
    note(d, 'boot %s pid %d set %s stick %s cd %s' % (a.tag, p.pid, a.set, a.stick, bool(a.cd)))
    serial = os.path.join(d, 'serial-%s.log' % a.tag)
    w = screens.Watcher(a.port, 'qwerty', '9x', shots, lambda t: note(d, t))
    w.prefix = a.tag + '-'
    w.copy_dirs = list(a.copy_dir or [])
    w.question_key = a.question
    scratch = os.path.join(d, 'g.ppm')
    try:
        # The quiet: no dialog of the kinds the watcher answers for a.quiet
        # seconds running, after at least 120 s.
        t0 = time.time()
        last_act = time.time()
        while time.time() - t0 < 3600:
            if p.poll() is not None:
                note(d, 'QEMU ended before the quiet')
                return 1
            n = w.n
            w.look()
            if w.n != n:
                last_act = time.time()
            if time.time() - t0 > 120 and time.time() - last_act > a.quiet:
                break
            time.sleep(6)
        q.shot(a.port, os.path.join(shots, '%s-quiet.png' % a.tag), scratch)
        note(d, 'quiet after %d s' % (time.time() - t0))
        # The first Run box after a start loses its first keys: one is
        # opened and closed before the lines are typed.
        q.send_chord(a.port, 'ctrl-esc')
        time.sleep(3)
        q.send_chord(a.port, 'r')
        time.sleep(10)
        q.send_chord(a.port, 'esc')
        time.sleep(3)
        for i, line in enumerate(a.run or []):
            want = None
            parts = line.split()
            if parts and parts[0].upper().endswith(('RDRUN9.BAT', 'RDDO.BAT', 'XRUN9.BAT', 'MV9.BAT')) and len(parts) > 2:
                want = 'RD DONE ' + ('ls-' if parts[0].upper().endswith('MV9.BAT') else '') + parts[2]
            # No dialog is answered while a line runs: the Run box itself
            # has the white field the watcher takes for a file copy. A line
            # that says nothing in 120 s is typed once more.
            run_box(a.port, line)
            note(d, 'run: %s' % line)
            t = time.time()
            limit = a.wait_run if not want else 900
            again = bool(want) and not parts[0].upper().endswith(('XRUN9.BAT', 'MV9.BAT'))
            while time.time() - t < limit:
                if want and any(l.strip() == want for l in q.serial_lines(serial, 'RD ')):
                    break
                if again and time.time() - t > 120:
                    again = False
                    q.shot(a.port, os.path.join(shots, '%s-run%d-retry.png' % (a.tag, i)), scratch)
                    run_box(a.port, line)
                    note(d, 'run typed again: %s' % line)
                time.sleep(4)
            q.shot(a.port, os.path.join(shots, '%s-run%d.png' % (a.tag, i)), scratch)
            note(d, 'run %d %s after %d s' % (i, 'done' if want and time.time() - t < limit else 'waited', time.time() - t))
        if a.keep:
            note(d, 'left running, QMP %d, VNC %d' % (a.port, a.port + 1))
            return 0
        run_box(a.port, 'rundll32.exe shell32.dll,SHExitWindowsEx 1')
        t = time.time()
        while p.poll() is None and time.time() - t < 400:
            time.sleep(5)
            if time.time() - t > 60:
                w.look()
        if p.poll() is None:
            q.shot(a.port, os.path.join(shots, '%s-noshutdown.png' % a.tag), scratch)
            note(d, 'did not switch off in 400 s; QEMU ended by the host')
    finally:
        if not a.keep:
            q.stop_qemu(p, a.port)
    note(d, 'boot %s ended, exit %s' % (a.tag, p.returncode))
    logs(a)
    return 0


def logs(a):
    d = os.path.abspath(a.dir)
    out = os.path.join(d, 'logs')
    os.makedirs(out, exist_ok=True)
    for fn in sorted(os.listdir(d)):
        if not (fn.startswith('serial-') and fn.endswith('.log')):
            continue
        with open(os.path.join(d, fn), 'rb') as f:
            text = f.read().decode('latin-1')
        cur, buf = None, []
        for raw in text.split('\n'):
            line = raw.rstrip('\r').replace('\x00', '')
            if line.startswith('RD LOG-BEGIN '):
                cur, buf = line.split(' ', 2)[2].strip(), []
            elif line.startswith('RD LOG-END ') and cur:
                with open(os.path.join(out, cur + '.txt'), 'w', encoding='latin-1', newline='\r\n') as g:
                    g.write('\n'.join(buf) + '\n')
                cur = None
            elif cur is not None:
                buf.append(line)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    sp = ap.add_subparsers(dest='cmd', required=True)
    n = sp.add_parser('new')
    n.add_argument('--guest', required=True, choices=sorted(PROFILES))
    n.add_argument('--base', required=True)
    n.add_argument('--bin', required=True)
    n.add_argument('--work', required=True)
    n.add_argument('--name')
    n.add_argument('--extra', action='append')
    b = sp.add_parser('boot')
    b.add_argument('--dir', required=True)
    b.add_argument('--tag', required=True)
    b.add_argument('--set', required=True, choices=['all', 'less', 'none'])
    b.add_argument('--port', type=int, required=True)
    b.add_argument('--stick', action='store_true')
    b.add_argument('--cd')
    b.add_argument('--copy-dir', action='append')
    b.add_argument('--question', default='ret', help="the key a question box gets (default Enter)")
    b.add_argument('--quiet', type=int, default=150)
    b.add_argument('--run', action='append')
    b.add_argument('--wait-run', type=int, default=90)
    b.add_argument('--keep', action='store_true')
    lg = sp.add_parser('logs')
    lg.add_argument('--dir', required=True)
    a = ap.parse_args()
    if a.cmd == 'new':
        return new(a)
    if a.cmd == 'boot':
        return boot(a)
    return logs(a)


if __name__ == '__main__':
    sys.exit(main() or 0)
