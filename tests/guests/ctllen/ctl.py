"""Guests for the control-transfer length readings: an overlay of an
installed image, a medium holding ctllen.sys (and a controller driver's
folder), the local QEMU with its usb-ctllen device, and the device plugged
on one controller after another. See README.md.

  python ctl.py --qemu EXE --firmware DIR new --base IMG --dir DIR --drv DIR
                [--extra DIR ...] [--tool RDCUDEV.EXE]
  python ctl.py --qemu EXE --firmware DIR --port N start --dir DIR --tag TAG
                --system 98|2000|xp --hc uhci,ohci,ehci,xhci [--cdrom ISO]
  python ctl.py --port N [--layout dvorak] shot|keys|type|run ...
  python ctl.py --port N plug HC [--full] [--hub]
  python ctl.py --port N unplug
  python ctl.py wait --dir DIR --tag TAG [--nth K] [--seconds S]
  python ctl.py --port N hmp LINE | quit

Everything written goes under DIR; the base image is only read. Python 3,
standard library only; imports ../qemuguest.py.
"""

import argparse
import json
import os
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(HERE))
import qemuguest as q          # noqa: E402

# The machines the images were made with (rdcu-9x, rdcu-nt, bases).
SYSTEMS = {
    '98': ['-machine', 'pc', '-cpu', 'pentium3', '-m', '256', '-vga', 'none', '-device', 'VGA,addr=0x2'],
    '2000': ['-machine', 'pc,acpi=off', '-cpu', 'pentium3,-apic', '-m', '512', '-rtc', 'base=localtime',
             '-vga', 'none', '-device', 'cirrus-vga,addr=0x2'],
    'xp': ['-machine', 'pc', '-cpu', 'pentium3', '-smp', '2', '-accel', 'tcg,thread=multi', '-m', '1024',
           '-rtc', 'base=localtime', '-vga', 'none', '-device', 'VGA,addr=0x2'],
}
HCS = {
    'uhci': 'piix3-usb-uhci,id=uhci,addr=0x5',
    'ohci': 'pci-ohci,id=ohci,addr=0x6,num-ports=3',
    'ehci': 'usb-ehci,id=ehci,addr=0x7',
    'xhci': 'qemu-xhci,id=xhci,addr=0x8,p2=4,p3=0',
}


def img(qemu):
    return os.path.join(os.path.dirname(qemu), 'qemu-img.exe')


def new(a):
    d = os.path.abspath(a.dir)
    if os.path.exists(d):
        raise SystemExit('%s exists already' % d)
    m = os.path.join(d, 'medium')
    os.makedirs(os.path.join(d, 'screens'))
    os.makedirs(os.path.join(m, 'CTL'))
    info = json.loads(subprocess.run([img(a.qemu), 'info', '--force-share', '--output=json', a.base],
                                     capture_output=True, text=True, check=True).stdout)
    subprocess.run([img(a.qemu), 'create', '-f', 'qcow2', '-b', os.path.abspath(a.base), '-F', info['format'],
                    os.path.join(d, 'disk.qcow2')], check=True, capture_output=True)
    rec = {'base': os.path.basename(a.base), 'base_sha256': q.sha256_file(a.base), 'files': {}}
    for src, dst in [(a.drv, 'CTL')] + [(e, 'DRV%d' % (i + 1)) for i, e in enumerate(a.extra)]:
        os.makedirs(os.path.join(m, dst), exist_ok=True)
        for f in sorted(os.listdir(src)):
            if f.lower().endswith(('.sys', '.inf')):
                p = os.path.join(m, dst, f.upper())
                shutil.copy(os.path.join(src, f), p)
                rec['files'][dst + '/' + f] = q.sha256_file(p)
    if a.tool:
        shutil.copy(a.tool, os.path.join(m, 'RDCUDEV.EXE'))
    with open(os.path.join(d, 'new.json'), 'w') as f:
        json.dump(rec, f, indent=1)
    print(json.dumps(rec, indent=1))


def start(a):
    d = os.path.abspath(a.dir)
    args = list(SYSTEMS[a.system]) + [
        '-L', a.firmware, '-name', 'ctllen-' + os.path.basename(d), '-nic', 'none', '-display', 'none',
        '-qmp', 'tcp:127.0.0.1:%d,server=on,wait=off' % a.port, '-monitor', 'none', '-parallel', 'none',
        '-serial', 'file:' + os.path.join(d, 'serial-%s.log' % a.tag),
        '-chardev', 'file,id=dbg,path=' + os.path.join(d, 'debugcon-%s.log' % a.tag),
        '-device', 'isa-debugcon,iobase=0xe9,chardev=dbg', '-action', 'reboot=' + ('reset' if a.system == '2000' else 'shutdown'),
        '-d', 'guest_errors',
        '-drive', 'if=none,id=hd0,format=qcow2,file=' + os.path.join(d, 'disk.qcow2'),
        '-device', 'ide-hd,drive=hd0,bus=ide.0,unit=0',
        '-drive', 'if=none,id=md0,format=raw,snapshot=on,file=fat:16:' + os.path.join(d, 'medium'),
        '-device', 'ide-hd,drive=md0,bus=ide.0,unit=1', '-boot', 'order=c']
    for h in a.hc.split(','):
        args += ['-device', HCS[h]]
    if a.cdrom:
        args += ['-drive', 'if=none,id=cd0,media=cdrom,readonly=on,file=' + a.cdrom,
                 '-device', 'ide-cd,drive=cd0,bus=ide.1,unit=0']
    args += a.qemu_arg
    if not q.port_free(a.port):
        raise SystemExit('port %d is in use' % a.port)
    with open(os.path.join(d, 'cmdline-%s.txt' % a.tag), 'w') as f:
        f.write(subprocess.list2cmdline([a.qemu] + args) + '\n')
    p = q.start_qemu(a.qemu, args, d, a.tag, a.port)
    print('started %s pid %d' % (a.tag, p.pid))


def plug(a):
    bus, port = a.hc + '.0', '1'
    if a.hub:
        print(q.qmp(a.port, 'device_add', {'driver': 'usb-hub', 'id': 'cthub', 'bus': bus, 'port': '2',
                                           'tt': 'multi'}, allow_error=True))
        port = '2.1'
        time.sleep(a.hubwait)
    print(q.qmp(a.port, 'device_add', {'driver': 'usb-ctllen', 'id': 'ctl', 'bus': bus, 'port': port,
                                       'high': not a.full, 'mask': int(a.mask, 0)}, allow_error=True))
    time.sleep(2)
    print(q.hmp(a.port, 'info usb'))


def unplug(a):
    for i in ('ctl', 'cthub'):
        print(q.qmp(a.port, 'device_del', {'id': i}, allow_error=True))
        time.sleep(3)


def wait(a):
    p = os.path.join(a.dir, 'debugcon-%s.log' % a.tag)
    t = time.time()
    while time.time() - t < a.seconds:
        with open(p, 'rb') as f:
            s = f.read().decode('latin-1')
        if s.count('CT END') + s.count('CT STUCK') >= a.nth:
            print('ended')
            return 0
        time.sleep(3)
    print('not ended; the last of it:\n' + s[-800:])
    return 1


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--qemu', default=os.environ.get('RDCU_QEMU'))
    ap.add_argument('--firmware', default=os.environ.get('RDCU_QEMU_FW'))
    ap.add_argument('--port', type=int)
    ap.add_argument('--layout', default='qwerty')
    sub = ap.add_subparsers(dest='cmd', required=True)
    s = sub.add_parser('new')
    s.add_argument('--base', required=True)
    s.add_argument('--dir', required=True)
    s.add_argument('--drv', required=True)
    s.add_argument('--extra', action='append', default=[])
    s.add_argument('--tool')
    s = sub.add_parser('start')
    s.add_argument('--dir', required=True)
    s.add_argument('--tag', required=True)
    s.add_argument('--system', required=True, choices=sorted(SYSTEMS))
    s.add_argument('--hc', required=True)
    s.add_argument('--cdrom')
    s.add_argument('--qemu-arg', action='append', default=[])
    s = sub.add_parser('shot')
    s.add_argument('file')
    s = sub.add_parser('keys')
    s.add_argument('chords', nargs='+')
    for n in ('type', 'run'):
        s = sub.add_parser(n)
        s.add_argument('text')
    s = sub.add_parser('plug')
    s.add_argument('hc', choices=sorted(HCS))
    s.add_argument('--full', action='store_true')
    s.add_argument('--mask', default='0xffffffff', help='the lengths to run, a bit each, the table of ctllen.c from bit 0')
    s.add_argument('--hub', action='store_true')
    s.add_argument('--hubwait', type=int, default=20)
    sub.add_parser('unplug')
    s = sub.add_parser('wait')
    s.add_argument('--dir', required=True)
    s.add_argument('--tag', required=True)
    s.add_argument('--nth', type=int, default=1)
    s.add_argument('--seconds', type=int, default=600)
    s = sub.add_parser('hmp')
    s.add_argument('line')
    sub.add_parser('quit')
    a = ap.parse_args()
    if a.cmd in ('new', 'start', 'plug', 'unplug', 'wait'):
        return globals()[a.cmd](a)
    if a.cmd == 'shot':
        q.shot(a.port, os.path.abspath(a.file), os.path.abspath(a.file) + '.ppm')
    elif a.cmd == 'keys':
        for c in a.chords:
            if c.startswith('sleep'):
                time.sleep(float(c[5:]))
                continue
            q.send_chord(a.port, c, a.layout)
            time.sleep(0.4)
    elif a.cmd == 'type':
        q.send_text(a.port, a.text, a.layout)
    elif a.cmd == 'run':
        q.send_chord(a.port, 'meta_l-r', a.layout)
        time.sleep(5)
        q.send_chord(a.port, 'ctrl-a', a.layout)
        q.send_text(a.port, a.text, a.layout)
        time.sleep(1)
        q.send_chord(a.port, 'ret', a.layout)
    elif a.cmd == 'hmp':
        print(q.hmp(a.port, a.line))
    elif a.cmd == 'quit':
        print(q.qmp(a.port, 'quit', allow_error=True))


if __name__ == '__main__':
    sys.exit(main())
