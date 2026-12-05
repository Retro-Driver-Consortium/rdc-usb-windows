"""leg.py LEG: one leg of the first edition's readings, for a guest queue wrapper.

Legs (each makes its own run folder under --work, on overlays only):
  install    the base, then jobs/install.bat
  use        on the installed system: the USB keyboard alone (a key sent to its
             device id; a first edition guest does not boot without the PS/2
             controller), mouse, Bulk-Only stick, the stick unplugged, a UAS disk
  kbd        on the installed system: the USB keyboard alone, one key to the
             display console, nothing typed by hand
  uas        on the installed system: a UAS disk alone (on the EHCI controller)
  usehs      on the installed system: a high-speed stick on the EHCI controller
  tree       on the installed system: RDCUTR32 /devices, then the stick stopped
             with RDCUTR32 /eject, the host taking screens of each box
  uninstall  on the installed system: jobs/uninstall.bat, then jobs/list.bat

A start that does not finish its job (exit 2 of fe9x.py boot) is repeated, up
to --tries times, on the same disk. Exit 0 only when every start of the leg
passed; the leg's own lines go to --work/NAME/leg.log.
"""
import argparse
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
FE9X = os.path.join(HERE, 'fe9x.py')
DEVS = [
    'piix3-usb-uhci,id=uhci,addr=0x5',
    'ich9-usb-ehci1,id=ich,addr=0x9.7,multifunction=on',
    'ich9-usb-uhci1,masterbus=ich.0,firstport=0,addr=0x9.0,multifunction=on',
    'ich9-usb-uhci2,masterbus=ich.0,firstport=2,addr=0x9.1',
    'ich9-usb-uhci3,masterbus=ich.0,firstport=4,addr=0x9.2',
    'qemu-xhci,id=xh,p2=4,p3=4,addr=0xa',
]
LOG = [None]


def note(text):
    line = '%s  %s' % (time.strftime('%H:%M:%S'), text)
    print(line, flush=True)
    if LOG[0]:
        with open(LOG[0], 'a') as f:
            f.write(line + '\n')


def fe9x(args, qemu):
    cmd = [sys.executable, '-I', FE9X, '--qemu', qemu] + args
    return subprocess.call(cmd)


def make(a, name, base):
    d = os.path.join(a.work, name)
    if os.path.exists(d):
        raise SystemExit('%s exists already' % d)
    r = fe9x(['new', '--base', base, '--pkg', a.pkg, '--work', a.work, '--name', name,
              '--extra', a.tools], a.qemu)
    if r:
        raise SystemExit('new failed (%d)' % r)
    LOG[0] = os.path.join(d, 'leg.log')
    return d


def start(a, d, tag, job, wait, limit, no_ps2=False, port_off=0, expect=(), extra_drive=(), extra_dev=()):
    """One start, repeated while it does not finish its job."""
    for n in range(1, a.tries + 1):
        t = '%s%d' % (tag, n)
        args = ['boot', '--dir', d, '--tag', t, '--port', str(a.port + port_off),
                '--cd', a.iso, '--copy-dir', a.copy_dir, '--job', job,
                '--wait', str(wait), '--limit', str(limit)]
        for dv in DEVS + list(extra_dev):
            args += ['--dev', dv]
        for dr in extra_drive:
            args += ['--drive', dr]
        if no_ps2:
            args.append('--no-ps2')
        for e in expect:
            args += ['--expect', e]
        note('start %s: %s' % (t, os.path.basename(job)))
        r = fe9x(args, a.qemu)
        note('start %s exit %d' % (t, r))
        if r == 0:
            return t
    raise SystemExit('no start of %s passed its job' % os.path.basename(job))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('leg', choices=['install', 'use', 'usehs', 'tree', 'uninstall', 'kbd', 'uas', 'botcold'])
    ap.add_argument('--work', required=True)
    ap.add_argument('--base', required=True, help='the base image (install) ')
    ap.add_argument('--installed', help='the install leg run folder (every other leg)')
    ap.add_argument('--pkg', required=True)
    ap.add_argument('--tools', required=True, help='folder holding RDSLEEP.EXE and RDE9.COM')
    ap.add_argument('--iso', required=True)
    ap.add_argument('--copy-dir', required=True)
    ap.add_argument('--qemu', required=True)
    ap.add_argument('--port', type=int, required=True)
    ap.add_argument('--tries', type=int, default=3)
    ap.add_argument('--icount', help='diagnostic: -icount value for the guest, or off (the readings use shift=1)')
    ap.add_argument('--name')
    a = ap.parse_args()
    if a.icount:
        os.environ['RDFE_ICOUNT'] = a.icount
    a.work = os.path.abspath(a.work)
    jobs = os.path.join(HERE, 'jobs')
    name = a.name or a.leg
    if a.leg == 'install':
        d = make(a, name, a.base)
        t = start(a, d, 'i', os.path.join(jobs, 'install.bat'), 120, 3000,
                  expect=['RD EXIT 3'])
        # Unattended: the install must not have raised a file copy dialog
        # (Insert Disk, which the watcher notes as copy-files).
        with open(os.path.join(d, 'host.log'), 'r', errors='replace') as f:
            asked = [x.strip() for x in f if 'copy-files' in x]
        for x in asked:
            note('file copy dialog: %s' % x)
        if asked:
            raise SystemExit('the install showed a file copy dialog')
        note('install leg passed: no file copy dialog (%s)' % t)
        return 0
    if not a.installed:
        raise SystemExit('--installed is needed')
    d = make(a, name, os.path.join(a.installed, 'disk.qcow2'))
    if a.leg == 'use':
        start(a, d, 'u', os.path.join(jobs, 'use.bat'), 240, 4800,
              expect=['RD CHECK kbd PASS a key typed to the guest reached the console',
                      'RD CHECK stick-write PASS F:' + chr(92) + 'RAND1.BIN', 'RD CHECK stick-read PASS',
                      'RD CHECK uas-write PASS F:' + chr(92) + 'RAND2.BIN', 'RD CHECK uas-read PASS'])
    elif a.leg == 'kbd':
        start(a, d, 'k', os.path.join(jobs, 'kbd.bat'), 240, 3600,
              expect=['RD CHECK kbd PASS a key typed to the guest reached the console'])
    elif a.leg == 'uas':
        # The UAS bridge is present from the start (the hot-plugged one came up at 12 Mb/s
        # and never enumerated): one disk behind it, on the EHCI controller.
        uasimg = os.path.join(d, 'uas.qcow2').replace(chr(92), '/')
        start(a, d, 'a', os.path.join(jobs, 'uas.bat'), 240, 3600,
              extra_drive=['if=none,id=rduasd,format=qcow2,file=' + uasimg],
              extra_dev=['usb-uas,id=rduas,bus=ich.0,port=4,serial=RDUAS0001',
                         'scsi-hd,bus=rduas.0,scsi-id=0,lun=0,drive=rduasd'],
              expect=['RD CHECK uas-write PASS F:' + chr(92) + 'RAND2.BIN', 'RD CHECK uas-read PASS'])
    elif a.leg == 'botcold':
        # Control for the uas leg: a Bulk-Only stick on the same EHCI port, present from the start.
        stkimg = os.path.join(d, 'stick.qcow2').replace(chr(92), '/')
        start(a, d, 'b', os.path.join(jobs, 'botcold.bat'), 240, 3600,
              expect=['RD CHECK botcold-write PASS F:' + chr(92) + 'RAND1.BIN', 'RD CHECK botcold-read PASS'],
              extra_drive=['if=none,id=rdstkc,format=qcow2,file=' + stkimg],
              extra_dev=['usb-storage,id=rdstickc,bus=ich.0,port=4,drive=rdstkc,removable=on,serial=RDSTICKC01'])
    elif a.leg == 'usehs':
        start(a, d, 'h', os.path.join(jobs, 'usehs.bat'), 240, 3600,
              expect=['RD CHECK stickhs-write PASS F:' + chr(92) + 'RAND3.BIN', 'RD CHECK stickhs-read PASS'])
    elif a.leg == 'tree':
        start(a, d, 't', os.path.join(jobs, 'tree.bat'), 240, 4200)
    elif a.leg == 'uninstall':
        start(a, d, 'n', os.path.join(jobs, 'uninstall.bat'), 120, 3000,
              expect=['RD EXIT 3'])
        start(a, d, 'l', os.path.join(jobs, 'list.bat'), 120, 3000)
    note('%s leg passed' % a.leg)
    return 0


if __name__ == '__main__':
    sys.exit(main())
