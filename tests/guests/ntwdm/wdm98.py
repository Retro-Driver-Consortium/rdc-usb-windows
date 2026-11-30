"""The reference reading of the WDM shim's test driver on Windows 98 SE
(docs/design/0013-nt-wdm-shim-below.md, section 13; roadmap task 15.3):
rdcuwtst.sys installed from its INF for a root-enumerated test device with
the Add New Hardware wizard, its start, an orderly removal, the device found again, a refused query-remove, a
removal with no query, the device found again, and a shutdown. The test
driver writes every request it receives to port 0xE9, which QEMU's
isa-debugcon keeps in debugcon-<tag>.log; that log is the reference.

  python wdm98.py reading --base IMG --dir DIR --tests FOLDER --port N
                          [--qemu EXE] [--boot-wait S]

FOLDER holds rdcuwtst.sys, rdcuwtst.inf and rdcuwctl.exe (out\\ntwdm\\x86\\tests). The
base image is only read: the guest runs on a qcow2 overlay in DIR, which
should be outside any synchronised folder and is the caller's to delete.
The machine is tests/guests/rdcu-9x's (vm9x.py), with no USB controller,
so that no wizard opens. Every screen is kept in DIR\\screens. Python 3
standard library only; qemu-system-x86_64 on PATH, or --qemu.
"""

import argparse
import json
import os
import shutil
import socket
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'rdcu-9x'))
import vm9x  # noqa: E402



def start(a, tag):
    d = os.path.abspath(a.dir)
    vnc = a.port + 1 - 5900
    args = list(vm9x.MACHINE) + [
        '-name', 'rdcuwdm98-' + tag, '-nic', 'none',
        '-vga', 'none', '-device', 'VGA,id=rdvga,addr=0x2',
        '-display', 'none', '-vnc', '127.0.0.1:%d' % vnc,
        '-qmp', 'tcp:127.0.0.1:%d,server=on,wait=off' % a.port,
        '-monitor', 'none', '-parallel', 'none',
        '-serial', 'file:' + os.path.join(d, 'serial-%s.log' % tag),
        '-chardev', 'file,id=dbg,path=' + os.path.join(d, 'debugcon-%s.log' % tag),
        '-device', 'isa-debugcon,iobase=0xe9,chardev=dbg',
        '-action', 'reboot=shutdown',
        '-drive', 'if=none,id=hd0,format=qcow2,file=' + os.path.join(d, 'disk.qcow2'),
        '-device', 'ide-hd,drive=hd0,bus=ide.0,unit=0',
        '-drive', 'if=none,id=md0,format=raw,snapshot=on,file=fat:16:' + os.path.join(d, 'medium'),
        '-device', 'ide-hd,drive=md0,bus=ide.0,unit=1',
        '-boot', 'order=c']
    with open(os.path.join(d, 'cmdline-%s.txt' % tag), 'w') as f:
        f.write(subprocess.list2cmdline([a.qemu] + args) + '\n')
    out = open(os.path.join(d, 'qemu-%s.out' % tag), 'wb')
    flags = 0x00000008 | 0x00000200 if os.name == 'nt' else 0
    p = subprocess.Popen([a.qemu] + args, stdout=out, stderr=subprocess.STDOUT,
                         stdin=subprocess.DEVNULL, creationflags=flags)
    with open(os.path.join(d, 'qemu.pid'), 'a') as f:
        f.write('%s %d\n' % (tag, p.pid))
    t = time.time()
    while time.time() - t < 30:
        try:
            vm9x.qmp(a.port, 'query-status', timeout=5)
            break
        except Exception:
            if p.poll() is not None:
                raise SystemExit('QEMU ended at start; see qemu-%s.out' % tag)
            time.sleep(0.5)
    print('started %s pid %d' % (tag, p.pid), flush=True)
    return p


def shot(a, name):
    try:
        vm9x.shot(a.port, os.path.join(a.dir, 'screens', name + '.png'))
    except Exception as e:  # the guest may be gone
        print('shot %s: %s' % (name, e), flush=True)


def run(a, text, name, wait):
    vm9x.send_codes(a.port, vm9x.chord_codes('meta_l-r'))
    time.sleep(6)
    vm9x.send_codes(a.port, vm9x.chord_codes('ctrl-a'))
    for c in text:
        vm9x.send_codes(a.port, vm9x.char_codes(c))
        time.sleep(0.12)
    time.sleep(1)
    vm9x.send_codes(a.port, vm9x.chord_codes('ret'))
    time.sleep(wait)
    shot(a, name)


def serial_has(a, tag, text):
    p = os.path.join(a.dir, 'serial-%s.log' % tag)
    if not os.path.exists(p):
        return False
    with open(p, 'rb') as f:
        return text.encode('ascii') in f.read()


def wait_serial(a, tag, text, limit):
    t = time.time()
    while time.time() - t < limit:
        if serial_has(a, tag, text):
            return True
        time.sleep(2)
    print('no "%s" on COM1 of %s within %d s' % (text, tag, limit), flush=True)
    return False


def wait_end(p, limit):
    t = time.time()
    while time.time() - t < limit:
        if p.poll() is not None:
            return True
        time.sleep(2)
    return False


def step(a, tag, args, n):
    run(a, r'D:\WTSTEP.BAT ' + args, '%s-%02d-%s' % (tag, n, args.split()[0]), 4)
    wait_serial(a, tag, 'RD STEP-END ' + args.split()[0], 120)
    time.sleep(8)
    close_box(a)


def close_box(a):
    # The finished MS-DOS box keeps COM1 open, and the next step's writes
    # to COM1 then fail with a write fault: each box is closed when its
    # step has ended.
    vm9x.send_codes(a.port, vm9x.chord_codes('alt-f4'))
    time.sleep(3)


def reading(a):
    d = os.path.abspath(a.dir)
    if os.path.exists(d):
        raise SystemExit('%s exists already: a reading starts from a new folder' % d)
    os.makedirs(os.path.join(d, 'screens'))
    a.dir = d
    qi = vm9x.qemu_img(a.qemu)
    info = json.loads(subprocess.run([qi, 'info', '--force-share', '--output=json', a.base],
                                     capture_output=True, text=True, check=True).stdout)
    subprocess.run([qi, 'create', '-f', 'qcow2', '-b', os.path.abspath(a.base), '-F', info['format'],
                    os.path.join(d, 'disk.qcow2')], check=True, capture_output=True)
    m = os.path.join(d, 'medium')
    os.makedirs(m)
    for f in os.listdir(os.path.join(HERE, 'guest')):
        if f.upper().startswith('WT') and f.upper().endswith('.BAT'):
            shutil.copy(os.path.join(HERE, 'guest', f), m)
    for f in ('rdcuwtst.sys', 'rdcuwctl.exe', 'rdcuwtst.inf'):
        shutil.copy(os.path.join(a.tests, f), os.path.join(m, f.upper()))
    rec = {'base': os.path.abspath(a.base),
           'sha256': {f: vm9x.sha256(os.path.join(m, f)) for f in ('RDCUWTST.SYS', 'RDCUWCTL.EXE', 'RDCUWTST.INF')}}
    with open(os.path.join(d, 'reading.json'), 'w') as f:
        json.dump(rec, f, indent=1)

    # Boot 1: the test program copied, the test driver installed from its
    # INF with the Add New Hardware wizard (it starts at once), the steps
    # of the reading, and a shutdown with the device present.
    p = start(a, 'b1')
    time.sleep(a.boot_wait)
    shot(a, 'b1-00-desktop')
    run(a, r'D:\WTINST.BAT', 'b1-01-inst', 10)
    wait_serial(a, 'b1', 'RD WTINST done', 120)
    time.sleep(3)
    close_box(a)
    install(a, 'b1')
    if not wait_debugcon(a, 'b1', 'PNP-done START_DEVICE', 180):
        shot(a, 'b1-09-nostart')
        vm9x.qmp(a.port, 'quit', allow_error=True)
        raise SystemExit('the test driver did not start')
    time.sleep(10)
    run(a, r'D:\WTDIAG.BAT', 'b1-10-diag', 4)
    wait_serial(a, 'b1', 'RD LOG-END diag', 120)
    time.sleep(5)
    close_box(a)
    dev = device_key(a, 'b1')
    print('device instance', dev, flush=True)
    n = 11
    for s in ('log', 'cmq ' + dev, 'cmenum', 'refuse 1', 'cmq ' + dev, 'cmr ' + dev, 'cmenum', 'log'):
        step(a, 'b1', s, n)
        n += 1
    run(a, 'rundll32.exe shell32.dll,SHExitWindowsEx 1', 'b1-%02d-shutdown' % n, 3)
    if not wait_end(p, 300):
        print('b1 did not end; quitting it', flush=True)
        vm9x.qmp(a.port, 'quit', allow_error=True)
        wait_end(p, 30)

    # Boot 2: the device started with the system; a shutdown.
    p = start(a, 'b2')
    time.sleep(a.boot_wait)
    shot(a, 'b2-00-desktop')
    step(a, 'b2', 'log', 1)
    run(a, 'rundll32.exe shell32.dll,SHExitWindowsEx 1', 'b2-02-shutdown', 3)
    if not wait_end(p, 300):
        vm9x.qmp(a.port, 'quit', allow_error=True)
        wait_end(p, 30)

    # Boot 3: a restart rather than a shutdown, for what Windows 98 sends then.
    p = start(a, 'b3')
    time.sleep(a.boot_wait)
    shot(a, 'b3-00-desktop')
    step(a, 'b3', 'log', 1)
    run(a, 'rundll32.exe shell32.dll,SHExitWindowsEx 2', 'b3-02-restart', 3)
    if not wait_end(p, 300):
        vm9x.qmp(a.port, 'quit', allow_error=True)
        wait_end(p, 30)
    print('reading done', flush=True)


def keys(a, chord, wait):
    vm9x.send_codes(a.port, vm9x.chord_codes(chord))
    time.sleep(wait)


def type_text(a, text, wait):
    for c in text:
        vm9x.send_codes(a.port, vm9x.char_codes(c))
        time.sleep(0.12)
    time.sleep(wait)


def install(a, tag):
    """The Add New Hardware wizard, driven as it was read on the 98 SE image:
    Next; Next (it searches for Plug and Play devices); No, the device is not
    in the list; No, select from a list; Other devices; Have Disk, the
    medium's root; the
    one model; Next; Finish."""
    run(a, 'rundll32.exe shell32.dll,Control_RunDLL sysdm.cpl @1', tag + '-02-wizard', 15)
    keys(a, 'ret', 8)
    keys(a, 'ret', 45)
    shot(a, tag + '-03-list')
    keys(a, 'alt-n', 2)
    keys(a, 'ret', 10)
    keys(a, 'alt-n', 2)
    keys(a, 'ret', 12)
    shot(a, tag + '-04-types')
    type_text(a, 'O', 2)
    keys(a, 'ret', 15)
    keys(a, 'alt-h', 5)
    type_text(a, 'D:' + chr(92), 1)
    keys(a, 'ret', 10)
    shot(a, tag + '-05-model')
    keys(a, 'ret', 10)
    shot(a, tag + '-06-finish')
    keys(a, 'ret', 20)
    shot(a, tag + '-07-done')


def wait_debugcon(a, tag, text, limit):
    p = os.path.join(a.dir, 'debugcon-%s.log' % tag)
    t = time.time()
    while time.time() - t < limit:
        if os.path.exists(p):
            with open(p, 'rb') as f:
                if text.encode('ascii') in f.read():
                    return True
        time.sleep(2)
    print('no "%s" in debugcon of %s within %d s' % (text, tag, limit), flush=True)
    return False


def device_key(a, tag):
    """The test device's instance, as the configuration manager names it in
    WTDIAG's dump (its HardWareKey, written there with doubled backslashes)."""
    with open(os.path.join(a.dir, 'serial-%s.log' % tag), 'rb') as f:
        text = f.read().decode('latin-1')
    bs = chr(92)
    for line in text.splitlines():
        if line.startswith('"HardWareKey"=') and 'RDCU' in line.upper():
            return line.split('=', 1)[1].strip().strip('"').replace(bs + bs, bs)
    return bs.join(('ROOT', 'RDCUTEST', '0000'))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--qemu', default=os.environ.get('RDCU_QEMU', 'qemu-system-x86_64'))
    sub = ap.add_subparsers(dest='cmd', required=True)
    s = sub.add_parser('reading')
    s.add_argument('--base', required=True)
    s.add_argument('--dir', required=True)
    s.add_argument('--tests', required=True)
    s.add_argument('--port', type=int, required=True)
    s.add_argument('--boot-wait', type=int, default=120)
    a = ap.parse_args()
    if a.cmd == 'reading':
        reading(a)


if __name__ == '__main__':
    sys.exit(main())
