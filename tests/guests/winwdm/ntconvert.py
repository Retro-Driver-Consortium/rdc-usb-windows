"""Read installed NT disk identity and the controller refusal through the guest queue."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct

import ntboot
import ntsysusb as session


EXE = r'C:\WCX4H\BOOT\CONVERT\X86\RDCUBOOT.EXE'
PROBE = r'C:\WCX4H\RDCUID.EXE'
END = 'WCX4H END'
REFUSAL = b'Boot operation refused. Reason 4, item 0.'
INVENTORY_SKIPPED = (
    b'The WDMHOST controller inventory was not requested because the Windows disk was not identified as USB.'
)
HOSTCTL = r'C:\WCX4H\HOSTCTL.EXE'


def batch():
    return [
        '@echo off',
        PROBE + r' >A:\DISK.TXT 2>&1',
        HOSTCTL + r' controllers /machine >A:\INV.TXT 2>&1',
        HOSTCTL + r' tree >A:\TREE.TXT 2>&1',
        EXE + r' /convert /list /source:C:\WCX4H >A:\PLAN.TXT 2>&1',
        'if errorlevel 6 goto bad',
        'if not errorlevel 5 goto bad',
        r'echo REFUSED>A:\STATE.TXT',
        'goto end',
        ':bad',
        r'echo UNEXPECTED EXIT>A:\STATE.TXT',
        ':end',
        r'echo ' + END + r'>A:\END.TXT',
    ]


def stage_disk(disk, package, probe, host):
    fs = ntboot.Fat16(str(disk))
    try:
        fs.add_folder('', 'WCX4H')
        for p in sorted(package.rglob('*')):
            parts = ('WCX4H', *p.relative_to(package).parts)
            parent = '\\'.join(parts[:-1])
            if p.is_dir():
                fs.add_folder(parent, parts[-1])
            else:
                fs.add_file(parent, parts[-1], p.read_bytes())
        fs.add_file('WCX4H', 'RDCUID.EXE', probe.read_bytes())
        fs.add_file('WCX4H', 'HOSTCTL.EXE', (host / 'HOSTCTL.EXE').read_bytes())
    finally:
        fs.close()


def install_host(disk, system, host):
    # Match HOSTCTL install followed by HOSTCTL boot for on-disk images
    # (rdc-winwdm f26463a0, docs/using/wdm-driver-host.md). Keep the IDE stack.
    svc = r'Services\WDMHOST'
    keys = [
        (svc, [('Type', ntboot.REG_DWORD, 1), ('Start', ntboot.REG_DWORD, 1),
               ('ErrorControl', ntboot.REG_DWORD, 1),
               ('ImagePath', ntboot.REG_SZ, r'\SystemRoot\System32\drivers\WDMHOST.SYS')]),
        (svc + r'\Drivers\rdcuxhci', [
            ('ImagePath', ntboot.REG_SZ, r'\SystemRoot\System32\drivers\rdcuxhci.sys'),
            ('HardwareIds', ntboot.REG_MULTI_SZ,
             [r'PCI\CC_0C0330', r'USB\RDCUXHCI_ROOT_HUB', r'USB\CLASS_09']),
        ]),
    ]
    drivers = {name: (host / name).read_bytes() for name in ('WDMHOST.SYS', 'RDCUXHCI.SYS')}
    return ntboot.prepare(str(disk), system, drivers, '', keys=keys, off=())


class EmptyInventory(ValueError):
    pass


def check_debugcon(path):
    raw = path.read_bytes()
    failure = re.compile(
        rb'image failed|boot start needs a boot image provider|'
        rb'^(?:host:|wdmhost\b).*(?:start failed|failed to start)|'
        rb'^host: (?:the kernel and the HAL not found|no thread for interfaces|'
        rb'rdcuxhci (?:has no ImagePath|cannot be hosted))|'
        rb'^host: .*(?:AddDevice|start device|DriverEntry) -> [89a-f][0-9a-f]{7}\b',
        re.I | re.M)
    for line in raw.splitlines():
        if failure.search(line):
            raise ValueError('host start failure in ' + path.name + ': ' +
                             line.decode('ascii', 'replace'))
    if not re.search(rb'^WINWDM host: .*\\Services\\WDMHOST at ', raw, re.I | re.M):
        raise ValueError('missing WDMHOST startup in ' + path.name)
    if not re.search(rb'^host: rdcuxhci DriverEntry -> (?:[0-9a-f]{1,7}|[0-7][0-9a-f]{7})\r?$',
                     raw, re.I | re.M):
        raise ValueError('missing successful rdcuxhci DriverEntry in ' + path.name)
    if not re.search(rb'^host: PCI walk: [1-9]\d* bus\(es\), [1-9]\d* function\(s\),', raw, re.M):
        raise ValueError('missing completed WDMHOST PCI walk in ' + path.name)


def read_inventory(raw, tree):
    # At rdc-winwdm f26463a0, HOSTCTL /machine emits
    # H(version, flags, controller count, port count),
    # then C(node, BDF, VID/PID, class/subclass/ProgIf, kind, state).
    lines = raw.splitlines()
    if lines == [b'H\t1\t0\t0\t0']:
        raise EmptyInventory('WDMHOST fault for rdc-winwdm: completed PCI walk but INV.TXT '
                             'has zero controllers with qemu-xhci at 00:05.0. '
                             'See debugcon-0.log, usbboot.log and convert-INV.txt.')
    if len(lines) != 2 or lines[0] != b'H\t1\t0\t1\t0':
        raise ValueError('expected a complete v1 inventory with one controller and no SCSI ports')
    fields = lines[1].split(b'\t')
    if len(fields) != 12 or fields[0] != b'C' or any(
            not re.fullmatch(rb'[0-9]{1,10}', field) for field in fields[1:]):
        raise ValueError('malformed WDMHOST v1 controller row')
    node, bus, slot, function, vendor, device, base_class, subclass, progif, kind, state = (
        int(field) for field in fields[1:])
    if (bus, slot, function, base_class, subclass, progif, kind) != (0, 5, 0, 12, 3, 48, 4):
        raise ValueError('expected the QEMU xHCI class 0C/03/30 at 00:05.0')
    if not 0 < vendor < 0xffff or not 0 <= device < 0xffff:
        raise ValueError('invalid PCI vendor or device ID')
    # WDMHOST assigns node zero first. Only 0xffffffff means unknown.
    if state != 2 or node >= 0xffffffff:
        raise ValueError('the QEMU xHCI controller has no started node')
    node_id = str(node).encode('ascii')
    rows = [line.split() for line in (tree or b'').splitlines()]
    matches = [row for row in rows if row[:1] == [node_id]]
    if len(matches) != 1 or matches[0][1:3] != [b'started', b'rdcuxhci']:
        raise ValueError('expected the inventory node started by rdcuxhci in the WDMHOST tree')
    pci_id = f'PCI\\VEN_{vendor:04X}&DEV_{device:04X}'.encode('ascii')
    # The root hub also uses rdcuxhci. Require the PCI function's ID.
    hardware_id = matches[0][3].upper() if len(matches[0]) > 3 else b''
    if hardware_id != pci_id and not hardware_id.startswith(pci_id + b'&'):
        raise ValueError('the started inventory node is not the same PCI controller')
    return {'version': 1, 'flags': 0, 'controller_count': 1, 'port_count': 0,
            'bdf': '00:05.0', 'pci_id': f'{vendor:04x}:{device:04x}', 'node': node,
            'service': 'rdcuxhci'}


def verify_package(pkg):
    files = {p.relative_to(pkg).as_posix(): p for p in pkg.rglob('*')
             if p.is_file() and p != pkg / 'SHA256.TXT'}
    for line in (pkg / 'SHA256.TXT').read_text('ascii').splitlines():
        expected, sep, name = line.partition('  ')
        p = files.pop(name, None)
        if not sep or p is None or hashlib.sha256(p.read_bytes()).hexdigest() != expected:
            raise ValueError('invalid package sum: ' + line)
    if files:
        raise ValueError('package includes unlisted files')


def collect(run, media):
    img = run / 'convert.img'
    shutil.copyfile(media / img.name, img)
    complete = session.start(0, r'a:\run.cmd', ide=True, flop=str(img),
                             wait=('END.TXT', END))
    result = {}
    for name in ('STATE', 'PLAN', 'DISK', 'INV', 'TREE', 'END'):
        try:
            data = session.floppy.get(img, name + '.TXT')
        except (OSError, KeyError, ValueError):
            continue
        (run / ('convert-' + name + '.txt')).write_bytes(data)
        result[name] = data
    return complete, result


def base_identity(base):
    with base.open('rb') as disk:
        mbr = disk.read(512)
    if mbr[510:512] != b'\x55\xaa' or mbr[446] != 0x80:
        raise ValueError('base must have an active first MBR partition')
    signature = struct.unpack_from('<I', mbr, 440)[0]
    first, sectors = struct.unpack_from('<II', mbr, 454)
    if not all((signature, first, sectors)):
        raise ValueError('base MBR signature or partition geometry is zero')
    return (f'{signature:08x}', first * 512, sectors * 512)


def disk_identity(raw):
    text = raw.decode('ascii').replace('\r\n', '\n')
    volume_link = re.search(r'^alias ([A-Z]:) \d+\n(\\Device\\Harddisk0\\Partition([1-9]\d*))$',
                            text, re.M | re.I | re.ASCII)
    disk_link = re.search(r'^alias PhysicalDrive0 \d+\n(\\Device\\Harddisk0\\Partition0)$',
                          text, re.M | re.I | re.ASCII)
    volume = re.search(r'^volume (\d+) (\d+) ([0-9a-f]{16}) ([0-9a-f]{16})$',
                       text, re.M | re.I | re.ASCII)
    layout = re.search(r'^layout (\d+) ([0-9a-f]{8})$', text, re.M | re.I | re.ASCII)
    entries = re.findall(r'^entry (\d+) (\d+) ([0-9a-f]{16}) ([0-9a-f]{16})$',
                         text, re.M | re.I | re.ASCII)
    if not all((volume_link, disk_link, volume, layout)):
        raise ValueError('missing direct DOS links, volume partition or disk layout')
    ordinal, recognized, start, length = (int(word, base) for word, base in
                                          zip(volume.groups(), (10, 10, 16, 16)))
    count, signature = int(layout[1]), int(layout[2], 16)
    matching = [e for e in entries if int(e[0]) == ordinal]
    if (ordinal != int(volume_link[3]) or not recognized or not signature or
            start >= 1 << 63 or not 0 < length < 1 << 63 or
            count != len(entries) or matching != [volume.groups()]):
        raise ValueError('volume link, partition information and disk layout disagree')
    return {'volume': volume_link[1], 'volume_target': volume_link[2],
            'disk': 'PhysicalDrive0', 'disk_target': disk_link[1], 'partition': ordinal,
            'signature': f'{signature:08x}', 'offset': start, 'length': length,
            'sha256': hashlib.sha256(struct.pack('<IQQ', signature, start, length)).hexdigest()}


def write_floppy(windows, media):
    _, floppy = session.rig.load_windows(windows)
    cmd = Path(media) / 'RUN.CMD'
    cmd.write_bytes(('\r\n'.join(batch()) + '\r\n').encode('ascii'))
    img = Path(media) / 'convert.img'
    floppy.make(img, [cmd], label='WCX4H')
    if floppy.get(img, 'RUN.CMD') != cmd.read_bytes():
        raise ValueError('observation floppy did not read back')
    cmd.unlink()


def run(a):
    session.configure(a)
    run = Path(a.run)
    disk = run / 'sysdisk.img'
    result = {'system': a.system, 'controller': a.controller, 'pass': False}
    try:
        verify_package(Path(a.pkg))
        expected = base_identity(Path(a.base))
        shutil.copyfile(a.base, disk)
        host = Path(a.host)
        verify_package(host)
        result['host_install'] = install_host(disk, a.system, host)
        stage_disk(disk, Path(a.pkg), Path(a.probe), host)
        session.disk = str(disk)
        complete, reading = collect(run, Path(a.media))
        check_debugcon(run / 'debugcon-0.log')
        if not complete or reading.get('END', b'').strip() != END.encode('ascii'):
            raise RuntimeError('guest did not complete the batch')
        plan = reading.get('PLAN', b'').splitlines()
        result['plan_exit'] = reading.get('STATE', b'').decode('ascii', 'replace').strip()
        result['controller_refusal'] = (
            result['plan_exit'] == 'REFUSED' and len(plan) >= 4 and
            plan[0].startswith(b'Recovery directory: ') and plan[1] == REFUSAL and
            plan[2] == INVENTORY_SKIPPED and plan[-1] == b'No changes.' and
            not any(line.startswith((b'OS ', b'Disk ', b'Controller ')) for line in plan))
        if not result['controller_refusal']:
            raise ValueError('converter did not report the IDE disk refusal with inventory skipped')
        result['refusal_sentence'] = plan[2].decode('ascii')
        identity = result['disk_identity'] = disk_identity(reading.get('DISK', b''))
        if (identity['signature'], identity['offset'], identity['length']) != expected:
            raise ValueError('guest disk identity differs from the base MBR')
        result['inventory'] = read_inventory(reading.get('INV', b''), reading.get('TREE'))
        result['pass'] = True
    except EmptyInventory as exc:
        result['wdmhost_fault'] = str(exc)
        result['error'] = str(exc)
    except (OSError, RuntimeError, ValueError) as exc:
        result['error'] = str(exc)
    (run / 'result.json').write_text(json.dumps(result, indent=2) + '\n', encoding='ascii')
    print(json.dumps(result, indent=2), flush=True)
    return 0 if result['pass'] else 2


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--windows', required=True)
    parser.add_argument('--media', required=True)
    parser.add_argument('--make-floppy', action='store_true')
    parser.add_argument('--system', choices=('nt40', 'nt351'))
    parser.add_argument('--controller', choices=('xhci',), default='xhci')
    for name in ('base', 'pkg', 'probe', 'qemu', 'run', 'host'):
        parser.add_argument('--' + name)
    parser.add_argument('--port', type=int)
    parser.add_argument('--trace', default='')
    a = parser.parse_args()
    if a.make_floppy:
        write_floppy(a.windows, a.media)
        return 0
    if not all(getattr(a, name) for name in ('system', 'base', 'pkg', 'probe', 'qemu', 'run', 'port', 'host')):
        parser.error('guest leg requires system, base, package, probe, QEMU, run folder and port')
    if not os.environ.get('GUESTQ_ID'):
        parser.error('guest legs require a queue job')
    return run(a)


if __name__ == '__main__':
    raise SystemExit(main())
