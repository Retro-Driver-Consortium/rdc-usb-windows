"""Probe: does a Windows 8.1 or 10 x64 i440FX base boot on the usb4-emu q35 machine?

Starts one guest from a qcow2 overlay of the base on q35 with the disk on ICH9
AHCI and the Alpine Ridge topology of tests/guests/xdpair/near_leg.py, takes a
screen dump every --shot-every seconds and ends with a clean QMP quit. It
writes probe.json. It looks only at the screen and the debug console, and it
never writes the base (the disk is an overlay in --out).
"""
import argparse
import json
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..'))
import qemuguest as q  # noqa: E402

NHI_UUID = '5a5a5a5a-1111-4222-8333-444455556666'


def machine_args(a, out, disk):
    args = ['-machine', 'q35', '-accel', 'whpx', '-cpu', 'qemu64', '-smp', '2', '-m', '4096',
            '-rtc', 'base=localtime', '-display', 'none', '-vga', 'std', '-nic', 'none',
            '-L', a.bios, '-boot', 'strict=on',
            '-qmp', 'tcp:127.0.0.1:%d,server=on,wait=off' % a.port,
            '-global', 'ICH9-LPC.acpi-pci-hotplug-with-bridge-support=off',
            '-drive', 'if=none,id=os,format=qcow2,file=' + disk.replace(',', ',,'),
            '-device', 'ich9-ahci,id=ahci',
            '-device', 'ide-hd,drive=os,bus=ahci.0,bootindex=0',
            '-serial', 'file:' + os.path.join(out, 'serial.log'),
            '-debugcon', 'file:' + os.path.join(out, 'debugcon.log'),
            '-global', 'isa-debugcon.iobase=0xe9',
            '-device', 'qemu-xhci,id=kbdxhci,bus=pcie.0,addr=0x7',
            '-device', 'usb-kbd,bus=kbdxhci.0']
    if a.nhi:
        host = ('usb4-host,id=u4,bus=tbd0,addr=0.0,tunnel-port=tp0,profile=tb3-alpine-ridge,'
                'xhci=tbxhci,uuid=' + NHI_UUID)
        for dev in ('usb4-tunnel-port,id=tbrp,bus=pcie.0,addr=0x8.0,chassis=1,slot=1,usb4-dvsec=off',
                    'usb4-tb3-usp,id=tbusp,bus=tbrp',
                    'usb4-tb3-dsp,id=tbd0,bus=tbusp,addr=0.0,chassis=2,slot=0',
                    'usb4-tb3-tunnel-dsp,id=tp0,bus=tbusp,addr=1.0,chassis=3,slot=1',
                    'usb4-tb3-dsp,id=tbd2,bus=tbusp,addr=2.0,chassis=4,slot=2',
                    'usb4-tb3-xhci,id=tbxhci,bus=tbd2,addr=0.0', host):
            args += ['-device', dev]
    return args


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--qemu', required=True)
    ap.add_argument('--bios', required=True)
    ap.add_argument('--base', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--port', type=int, required=True)
    ap.add_argument('--minutes', type=float, default=8)
    ap.add_argument('--shot-every', type=float, default=30)
    ap.add_argument('--nhi', action='store_true')
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    img = os.path.join(os.path.dirname(a.qemu), 'qemu-img.exe')
    disk = os.path.join(a.out, 'disk.qcow2')
    subprocess.run([img, 'create', '-q', '-f', 'qcow2', '-F', 'qcow2', '-b', a.base, disk], check=True)
    cmd = [a.qemu] + machine_args(a, a.out, disk)
    with open(os.path.join(a.out, 'cmdline.txt'), 'w') as f:
        f.write(subprocess.list2cmdline(cmd) + '\n')
    env = dict(os.environ)
    env['PATH'] = os.path.dirname(a.qemu) + os.pathsep + env.get('PATH', '')
    with open(os.path.join(a.out, 'qemu.out'), 'wb') as o:
        p = subprocess.Popen(cmd, stdout=o, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, env=env)
    res = {'base': a.base, 'qemu': a.qemu, 'shots': []}
    try:
        t0 = time.time()
        while not q.qmp_up(a.port):
            if p.poll() is not None or time.time() - t0 > 60:
                raise RuntimeError('QEMU did not come up: ' + q._read(os.path.join(a.out, 'qemu.out'))[:300])
            time.sleep(0.5)
        os.makedirs(os.path.join(a.out, 'screens'), exist_ok=True)
        scratch = os.path.join(a.out, 'g.ppm')
        t0 = time.time()
        n = 0
        while time.time() - t0 < a.minutes * 60 and p.poll() is None:
            name = os.path.join(a.out, 'screens', 's%03d.png' % n)
            s = q.shot(a.port, name, scratch)
            res['shots'].append({'t': round(time.time() - t0), 'png': name, 'digest': s.digest() if s else None})
            n += 1
            time.sleep(a.shot_every)
        res['alive_at_end'] = p.poll() is None
    except Exception as e:
        res['error'] = repr(e)
    finally:
        q.stop_qemu(p, a.port)
        res['exit'] = p.poll()
        with open(os.path.join(a.out, 'probe.json'), 'w') as f:
            json.dump(res, f, indent=1)
    return 0 if 'error' not in res else 3


if __name__ == '__main__':
    sys.exit(main())
