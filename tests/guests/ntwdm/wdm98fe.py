"""The reference readings of the WDM shim's test driver on Windows 98 first
edition (docs/design/0013-nt-wdm-shim-below.md, section 13; roadmap task
15.3; docs/testing/ntwdm-win98-reference.md).

  python wdm98fe.py reading --base IMG --dir DIR --tests FOLDER --extra FOLDER
                            --port N [--qemu EXE] [--boot-wait S] [--icount N]
  python wdm98fe.py more    --dir DIR --extra FOLDER --port N [--first 4|5|6] [...]

--icount N adds QEMU's -icount shift=N to every start, the guest clock
slowed as win98fe.py installs it: the first edition's image needs shift=1
(win98fe.py's -icount, for NDIS's start).

`reading` is wdm98.py's reading, unchanged but for longer waits (install_fe
and run_fe below: the wizard's Install From Disk box and the Run box)
(the install from the INF with
the Add New Hardware wizard, the start, an orderly removal, the device found
again, a refused query-remove, a removal with no query, a shutdown, a start
with the system, a restart: boots b1 to b3), then `more` on the same
overlay:

- boot b4, power requests and removals: the test driver asked for eight
  device power requests, held 300 ms each (wt98ctl poreq 8), and its log;
  50 cycles in which eight are asked and the device removed at once, the
  removals alternating orderly and without warning, the root enumerated
  again after each (wt98ctl stress 50 ID 8, as rdcuwctl stress 50 on NT);
  100 such cycles with no power request (as rdcuwctl cycles 100); the log;
  a shutdown.
- boot b5, the copies made wrong on purpose (wtbad.py): for each, the
  device removed, the copy put in place of the test driver's file, the
  root enumerated again, the log and the configuration manager's devnodes
  (WFBAD.BAT); then the good file put back the same way; a shutdown.
- boot b6, the log and a restart, the restart of boot b3 asked again
  (b3's command lost its first words to the Welcome window, welcome_off).

The first start of `reading` turns the Welcome window off first
(welcome_off, shot_fe). `more` on an overlay whose reading did not (the
readings in docs/testing/ntwdm-win98-reference.md) needs it turned off by
hand first, as that record says.

FOLDER (--tests) holds rdcuwtst.sys, rdcuwtst.inf and rdcuwctl.exe;
--extra holds wt98ctl.exe (build-wt98ctl.cmd) and the copies WTB*.SYS. A
step that does not end in its time stops the readings with a screendump,
the guest left as it is. wdm98.py is imported from this folder, and
vm9x.py through it from tests/guests/rdcu-9x. Python 3 standard library
only.
"""

import argparse
import os
import shutil
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import wdm98  # noqa: E402
import vm9x  # noqa: E402  (put on the path by wdm98)

BAD = ('WTBIMP.SYS', 'WTBMOD.SYS', 'WTBNRL.SYS', 'WTBNRD.SYS', 'WTBVIR.SYS', 'WTBRAW.SYS')

# The wizard's Install From Disk box, read by hand on the first edition's
# image under -icount shift=1, opened between 30 and 90 s after Have Disk
# (wdm98.py waits 5 s on 98 SE); every other page of the wizard was the
# one wdm98.py drives and came within its waits.
HAVE_DISK_WAIT = 180


def install_fe(a, tag):
    """wdm98.install's keys, with the wait for Install From Disk lengthened."""
    wdm98.run(a, 'rundll32.exe shell32.dll,Control_RunDLL sysdm.cpl @1', tag + '-02-wizard', 15)
    wdm98.keys(a, 'ret', 8)
    wdm98.keys(a, 'ret', 45)
    wdm98.shot(a, tag + '-03-list')
    wdm98.keys(a, 'alt-n', 2)
    wdm98.keys(a, 'ret', 10)
    wdm98.keys(a, 'alt-n', 2)
    wdm98.keys(a, 'ret', 12)
    wdm98.shot(a, tag + '-04-types')
    wdm98.type_text(a, 'O', 2)
    wdm98.keys(a, 'ret', 15)
    wdm98.keys(a, 'alt-h', HAVE_DISK_WAIT)
    wdm98.shot(a, tag + '-045-fromdisk')
    wdm98.type_text(a, 'D:' + chr(92), 1)
    wdm98.keys(a, 'ret', 10)
    wdm98.shot(a, tag + '-05-model')
    wdm98.keys(a, 'ret', 10)
    wdm98.shot(a, tag + '-06-finish')
    wdm98.keys(a, 'ret', 20)
    wdm98.shot(a, tag + '-07-done')


def run_fe(a, text, name, wait):
    """wdm98.run with longer waits. Under -icount shift=1 the Run box opened
    with its last command and took no key typed in the first 6 s, so that
    the last command ran again (the first edition's image, a first attempt
    of the reading); and typed at 0.12 s a key, the box was still taking
    keys seconds after the last was sent. So the box is given 15 s, each key
    is sent 0.5 s after the last and Enter 8 s after the last key; each
    command's typed text is kept in a screen of its own (NAME-typed)."""
    vm9x.send_codes(a.port, vm9x.chord_codes('meta_l-r'))
    time.sleep(RUN_WAIT)
    vm9x.send_codes(a.port, vm9x.chord_codes('ctrl-a'))
    time.sleep(1)
    for c in text:
        vm9x.send_codes(a.port, vm9x.char_codes(c))
        time.sleep(0.5)
    time.sleep(8)
    wdm98.shot(a, name + '-typed')
    vm9x.send_codes(a.port, vm9x.chord_codes('ret'))
    time.sleep(wait)
    wdm98.shot(a, name)


def welcome_off(a, tag):
    """The first edition's Welcome to Windows 98 window, open at every
    start and not in front, takes the focus from the Run box from time to
    time, so that keys typed there went to it (its Register Now opened the
    registration wizard; commands lost their first words: boots b2 and b3
    of the reading and two attempts of boot b4, the window left open from
    the second start on). At the first start it is brought in front
    (Alt+Tab), its "Show this screen each time Windows 98 starts" cleared
    (Alt+S) and closed (Alt+F4), so that it does not open again; each step's
    screen kept."""
    for n, chord in enumerate(('alt-tab', 'alt-s', 'alt-f4')):
        vm9x.send_codes(a.port, vm9x.chord_codes(chord))
        time.sleep(5)
        SHOT(a, '%s-00-welcome%d' % (tag, n + 1))


SHOT = wdm98.shot


def shot_fe(a, name):
    """wdm98.shot; the first screen of the first start (b1-00-desktop, taken
    by wdm98.reading right after the boot's wait) is taken once the Welcome
    window is turned off."""
    if name == 'b1-00-desktop':
        welcome_off(a, 'b1')
    SHOT(a, name)


RUN_WAIT = 15

wdm98.install = install_fe
wdm98.run = run_fe
wdm98.shot = shot_fe


def put_medium(a):
    m = os.path.join(a.dir, 'medium')
    for f in os.listdir(os.path.join(HERE, 'guest')):
        if f.upper().startswith('WF') and f.upper().endswith('.BAT'):
            shutil.copy(os.path.join(HERE, 'guest', f), m)
    for f in ('wt98ctl.exe',) + BAD:
        shutil.copy(os.path.join(a.extra, f), os.path.join(m, f.upper()))
    with open(os.path.join(a.dir, 'more-sha256.txt'), 'w') as f:
        for n in sorted(os.listdir(m)):
            f.write('%s %s\n' % (vm9x.sha256(os.path.join(m, n)), n))


BOX_WAIT = 30


def fstep(a, tag, args, n, limit):
    """One step of WFSTEP.BAT (wt98ctl.exe); False when it did not end."""
    wdm98.run(a, r'D:\WFSTEP.BAT ' + args, '%s-%02d-%s' % (tag, n, args.split()[0]), 4)
    ok = wdm98.wait_serial(a, tag, 'RD STEP-END ' + args.split()[0], limit)
    # 8 s left the box of a stress step still busy, so that Alt+F4 did not
    # close it and the next command's keys went to it in part (boot b4).
    time.sleep(BOX_WAIT)
    wdm98.shot(a, '%s-%02d-end' % (tag, n))
    wdm98.close_box(a)
    return ok


def ended(a, tag, count):
    p = os.path.join(a.dir, 'serial-%s.log' % tag)
    with open(p, 'rb') as f:
        return f.read().count(b'RD STEP-END bad') >= count


def bad_step(a, tag, name, dev, n, count):
    wdm98.run(a, r'D:\WFBAD.BAT %s %s' % (name, dev), '%s-%02d-%s' % (tag, n, name.split('.')[0]), 4)
    t = time.time()
    while time.time() - t < 180:
        if ended(a, tag, count):
            break
        time.sleep(2)
    else:
        wdm98.shot(a, '%s-%02d-stuck' % (tag, n))
        return False
    time.sleep(BOX_WAIT)
    wdm98.shot(a, '%s-%02d-end' % (tag, n))
    wdm98.close_box(a)
    time.sleep(2)
    wdm98.shot(a, '%s-%02d-after' % (tag, n))
    return True


def shutdown(a, p, tag, n):
    wdm98.run(a, 'rundll32.exe shell32.dll,SHExitWindowsEx 1', '%s-%02d-shutdown' % (tag, n), 3)
    if not wdm98.wait_end(p, 300):
        print('%s did not end; quitting it' % tag, flush=True)
        vm9x.qmp(a.port, 'quit', allow_error=True)
        wdm98.wait_end(p, 30)


def stop(a, p, why):
    print('stopped: ' + why, flush=True)
    raise SystemExit(why)


def more(a):
    a.dir = os.path.abspath(a.dir)
    put_medium(a)
    dev = wdm98.device_key(a, 'b1')
    print('device instance', dev, flush=True)

    if a.first <= 4:
        b4(a, dev)
    if a.first <= 5:
        b5(a, dev)
    if a.tag5 == 'b5':
        b6(a)
    print('more done', flush=True)


def b4(a, dev):
    p = wdm98.start(a, 'b4')
    time.sleep(a.boot_wait)
    wdm98.shot(a, 'b4-00-desktop')
    wdm98.step(a, 'b4', 'log', 1)
    if not fstep(a, 'b4', 'poreq 8', 2, 120):
        stop(a, p, 'poreq did not end')
    time.sleep(5)
    wdm98.step(a, 'b4', 'log', 3)
    if not fstep(a, 'b4', 'stress 50 %s 8' % dev, 4, 1800):
        stop(a, p, 'stress with power requests did not end')
    if not fstep(a, 'b4', 'stress 100 %s 0' % dev, 5, 3600):
        stop(a, p, 'stress without power requests did not end')
    wdm98.step(a, 'b4', 'log', 6)
    shutdown(a, p, 'b4', 7)


def b5(a, dev):
    t = a.tag5
    p = wdm98.start(a, t)
    time.sleep(a.boot_wait)
    wdm98.shot(a, t + '-00-desktop')
    wdm98.step(a, t, 'log', 1)
    n = 2
    for name in (a.bad.split(',') if a.bad else list(BAD)) + ['RDCUWTST.SYS']:
        if not bad_step(a, t, name, dev, n, n - 1):
            stop(a, p, name + ' did not end')
        n += 1
    shutdown(a, p, t, n)


def b6(a):
    p = wdm98.start(a, 'b6')
    time.sleep(a.boot_wait)
    wdm98.shot(a, 'b6-00-desktop')
    wdm98.step(a, 'b6', 'log', 1)
    wdm98.run(a, 'rundll32.exe shell32.dll,SHExitWindowsEx 2', 'b6-02-restart', 3)
    if not wdm98.wait_end(p, 300):
        print('b6 did not end; quitting it', flush=True)
        vm9x.qmp(a.port, 'quit', allow_error=True)
        wdm98.wait_end(p, 30)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--qemu', default=os.environ.get('RDCU_QEMU', 'qemu-system-x86_64'))
    sub = ap.add_subparsers(dest='cmd', required=True)
    for c in ('reading', 'more'):
        s = sub.add_parser(c)
        if c == 'reading':
            s.add_argument('--base', required=True)
            s.add_argument('--tests', required=True)
        s.add_argument('--dir', required=True)
        s.add_argument('--extra', required=True)
        s.add_argument('--port', type=int, required=True)
        s.add_argument('--boot-wait', type=int, default=120)
        s.add_argument('--icount', type=int, help='QEMU -icount shift=N on every start')
        s.add_argument('--first', type=int, choices=(4, 5, 6), default=4,
                       help="more: the boot it starts from (b4, b5 or b6)")
        s.add_argument('--bad', help='more: the copies of boot b5, comma separated (default all, in BAD order)')
        s.add_argument('--tag5', default='b5', help="more: boot b5's tag, for a boot of the copies read again (then no boot b6)")
    a = ap.parse_args()
    if a.icount is not None:
        # wdm98.start builds its command line from vm9x.MACHINE at each call.
        vm9x.MACHINE = list(vm9x.MACHINE) + ['-icount', 'shift=%d' % a.icount]
    if a.cmd == 'reading':
        wdm98.reading(a)
    more(a)


if __name__ == '__main__':
    sys.exit(main())
