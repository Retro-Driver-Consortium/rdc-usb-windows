"""i440FX command line and QMP controls for the cmrig fault legs."""

from ipaddress import IPv4Address
from pathlib import Path
import socket
import subprocess

import cm_eval as E
import qemuguest as q


ENCLOSURE = ('usb4-device,id=enc0,bus=u4.0,port=1,serial=USB4EMU01,'
             'dialect=usb4,device-model=asm2464,drive=nvme0')


def topology(leg):
    line = leg == 'x21line'
    devices = [
        'pci-bridge,id=rp,bus=pci.0,addr=5,chassis_nr=1,shpc=off,msi=off,'
        'bus-reserve=100,mem-reserve=64M',
        'usb4-asm-pci-usp,id=usp,bus=rp,addr=1,chassis_nr=2,shpc=off,msi=off',
        'usb4-asm-tunnel-bridge,id=tp0,bus=usp,addr=0,chassis_nr=3,msi=off,'
        'shpc-autoenable=on,bus-reserve=24,mem-reserve=16M',
        'usb4-asm-tunnel-bridge,id=tp1,bus=usp,addr=1,chassis_nr=4,msi=off,'
        'shpc-autoenable=on,bus-reserve=24,mem-reserve=16M',
        'usb4-asm-pci-bridge,id=d2,bus=usp,addr=2,chassis_nr=5,shpc=off,msi=off',
        'usb4-asm-pci-bridge,id=d3,bus=usp,addr=3,chassis_nr=6,msi=off,'
        'shpc=' + ('on' if line else 'off'),
        'usb4-asm-xhci,id=asmxhci,bus=d2,addr=0,p2=2,p3=2,msi=off,msix=off',
        'usb4-host,id=u4,bus=d3,addr=%d,host-model=asm4242,msi=off,msix=off,'
        'profile=usb4-generic,preos-cm=off,tunnel-port=tp0,tunnel-port2=tp1' % (1 if line else 0)
    ]
    if line:
        devices[5] += ',x-cfg-fault=0x3c:1:fwline=%d' % E.FW_LINES['d3']
        devices[-1] += ',x-cfg-fault=0x3c:1:fwline=%d' % E.FW_LINES['u4']
    return devices


def launch(a, tag, medium):
    folder = Path(a.dir)
    disk = folder / 'disk.qcow2'
    bin_dir = Path(a.qemu_dll)
    if not disk.exists():
        subprocess.run([str(bin_dir / 'qemu-img.exe'), 'create', '-q', '-f', 'qcow2',
                        '-F', 'qcow2', '-b', a.base, str(disk)], check=True)
    loopback = IPv4Address(socket.INADDR_LOOPBACK)
    debugcon = str(folder / ('debugcon-%s.log' % tag))
    debug_chardev = 'file,id=dbg,path=' + debugcon
    if a.leg == 'x21line' and tag == 'c':
        # stdout and stderr share qemu-c.out. Keep the raw guest log as well.
        debug_chardev = 'stdio,id=dbg,signal=off,logfile=' + debugcon
    args = [
        '-L', str(bin_dir / 'pc-bios'), '-machine', 'pc,usb=off,acpi=off',
        '-accel', 'tcg', '-cpu', 'pentium3', '-m', '256', '-nic', 'none',
        '-display', 'none', '-monitor', 'none', '-parallel', 'none',
        '-qmp', f'tcp:{loopback}:{a.port},server=on,wait=off',
        '-serial', 'file:' + str(folder / ('serial-%s.log' % tag)),
        '-chardev', debug_chardev,
        '-device', 'isa-debugcon,iobase=0xe9,chardev=dbg',
        '-action', 'reboot=shutdown',
        '-drive', 'if=none,id=hd0,format=qcow2,file=' + str(disk),
        '-device', 'ide-hd,drive=hd0,bus=ide.0,unit=0',
        '-drive', 'if=none,id=md0,format=raw,snapshot=on,file=fat:16:' + medium,
        '-device', 'ide-hd,drive=md0,bus=ide.0,unit=1',
        '-drive', 'if=none,id=cd0,media=cdrom,readonly=on,file=' + a.cdrom,
        '-device', 'ide-cd,drive=cd0,bus=ide.1,unit=0',
        '-boot', 'order=c',
    ]
    if a.leg == 'x17route':
        # The test never reads a volume. A private sparse namespace suffices.
        args += ['-drive', 'if=none,id=nvme0,file=null-co://,format=raw']
    if tag == 'c':
        events = ['usb4_cfg_fault_served', 'pci_cfg_write', 'pci_cfg_read']
        if a.leg == 'x17route':
            events.append('usb4_tp_insert')
        path = folder / 'trace-events.txt'
        path.write_text('\n'.join(events) + '\n', encoding='ascii')
        args += ['-trace', 'events=' + str(path)]
    for device in topology(a.leg):
        args += ['-device', device]
    return str(bin_dir / 'qemu-system-x86_64.exe'), args, ENCLOSURE if a.leg == 'x17route' else ''


def property_args(device, name):
    return {'path': '/machine/peripheral/' + device, 'property': name}


def armed_plug(port, case, enclosure):
    args = property_args('tp0', 'x-cfg-fault')
    rule = '0:4:seq=real/' + E.ROUTE_VALUES[case]
    q.qmp(port, 'stop')
    try:
        q.qmp(port, 'qom-set', dict(args, value=rule))
        actual = q.qmp(port, 'qom-get', args)
        count = q.qmp(port, 'qom-get', property_args('tp0', 'cfg-fault-served'))
        if actual != rule or type(count) is not int or count != 0:
            raise RuntimeError('model did not arm the script with an empty count')
        # No guest config access can occur between arming and attaching.
        result = q.hmp(port, 'device_add ' + enclosure).strip()
        if result:
            raise RuntimeError('device_add: ' + result)
    finally:
        q.qmp(port, 'cont')
    return actual


def pci_snapshot(buses):
    devices, ranges = {}, {}
    for d in buses:
        bdf = d['bus'] << 8 | d['slot'] << 3 | d['function']
        name = d['qdev_id']
        if name:
            devices[name] = [bdf, d['irq_pin'], d.get('irq')]
        if 'pci_bridge' in d:
            bridge = d['pci_bridge']
            if name:
                ranges[name] = [bridge['bus']['secondary'], bridge['bus']['subordinate']]
            desc, downstream = pci_snapshot(bridge.get('devices', []))
            devices.update(desc)
            ranges.update(downstream)
    return devices, ranges


def snapshot(port):
    roots = q.qmp(port, 'query-pci')
    return pci_snapshot([d for bus in roots for d in bus['devices']])
