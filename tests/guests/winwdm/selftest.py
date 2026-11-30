"""Replay the older NT observation without booting a guest."""
import argparse
import json
from pathlib import Path
import struct
from tempfile import TemporaryDirectory
from unittest.mock import patch

import ntconvert as rig


HERE = Path(__file__).resolve().parent
FIXTURES = HERE / 'fixtures'


def rejects(call, expected, kind=ValueError):
    try:
        call()
    except kind as exc:
        assert expected in str(exc), str(exc)
    else:
        raise AssertionError('accepted input expected to fail: ' + expected)


def check_parsers(work, inventory, tree, debug):
    debug_path = FIXTURES / "nt40/debugcon-0.txt"
    assert b'host: node 0 rdcuxhci start device -> 0' in debug
    rig.check_debugcon(debug_path)
    assert rig.read_inventory(inventory, tree) == {
        'version': 1, 'flags': 0, 'controller_count': 1, 'port_count': 0,
        'bdf': '00:05.0', 'pci_id': '1b36:000d', 'node': 0, 'service': 'rdcuxhci',
    }
    controller = inventory.splitlines(keepends=True)[1]
    root_hub_node = inventory.replace(b'C\t0\t', b'C\t1\t')
    broken_tree = tree.replace(b'0 started rdcuxhci', b'0 stopped rdcuxhci')
    rejects(lambda: rig.read_inventory(b'H\t1\t0\t0\t0', b''), 'WDMHOST fault', rig.EmptyInventory)
    for bad_inv, bad_tree, reason in (
        (inventory.replace(b'H\t1', b'H\t2'), tree, 'complete v1'),
        (inventory.replace(b'H\t1\t0', b'H\t1\t1'), tree, 'complete v1'),
        (inventory + controller, tree, 'complete v1'),
        (inventory.replace(b'\t0\t5\t0\t', b'\t0\t6\t0\t'), tree, '00:05.0'),
        (inventory.replace(b'\t48\t4\t', b'\t32\t3\t'), tree, '00:05.0'),
        (inventory.replace(b'\t4\t2\r', b'\t4\t6\r'), tree, 'no started node'),
        (inventory.replace(b'C\t0\t', b'C\t4294967295\t'), tree, 'no started node'),
        (inventory, None, 'inventory node'),
        (inventory, tree.replace(b'0 started', b'9 started'), 'inventory node'),
        (inventory, tree.replace(b'rdcuxhci', b'rdcuehci'), 'inventory node'),
        (inventory, tree + tree, 'inventory node'),
        (inventory, broken_tree, 'inventory node'),
        (root_hub_node, tree, 'same PCI controller'),
        (inventory, tree.replace(b'DEV_000D&', b'DEV_000F&'), 'same PCI controller'),
    ):
        rejects(lambda: rig.read_inventory(bad_inv, bad_tree), reason)
    assert rig.read_inventory(root_hub_node, tree.replace(b'  1 started', b'  2 started')
                              .replace(b'0 started', b'1 started'))['node'] == 1

    dbg = work / 'debugcon-selftest.log'
    for log, reason in (
        (debug + b'host: rdcuxhci image failed c000003a\n', 'image failed'),
        (debug + b'host: rdcuxhci DriverEntry -> c0000001\n', 'DriverEntry'),
        (debug + b'host: node 7 function rdcuxhci AddDevice -> c0000001\n', 'AddDevice'),
        (debug + b'host: node 7 rdcuxhci start device -> c0000001\n', 'start device'),
        (debug + b'host: the kernel and the HAL not found -> c0000001\n', 'HAL not found'),
        (debug + b'WDMHOST failed to start\n', 'failed to start'),
        (debug.split(b'host: PCI walk')[0], 'completed WDMHOST PCI walk'),
        (debug.replace(b'rdcuxhci DriverEntry -> 0', b'rdcuxhci DriverEntry -> '),
         'successful rdcuxhci DriverEntry'),
        (b'', 'missing WDMHOST startup'),
    ):
        dbg.write_bytes(log)
        rejects(lambda: rig.check_debugcon(dbg), reason)
    dbg.write_bytes(debug)
    rig.check_debugcon(dbg)
    print('Inventory, tree and startup parser acceptance and rejection cases passed.')


def check_disk_preparation(work):
    from ntboot import Fat16, Hive, REG_DWORD, REG_MULTI_SZ, REG_SZ, SYSROOT
    from ntboot import checksum_ok, format_fat16, named, tiny_hive

    disk = work / 'prepared.img'
    host = work / 'host'
    host.mkdir()
    images = {'WDMHOST.SYS': b'host image', 'RDCUXHCI.SYS': b'xHCI image'}
    for name, data in images.items():
        (host / name).write_bytes(data)

    for system, list_sig in (('nt351', b'li'), ('nt40', b'lf')):
        format_fat16(disk)
        root = SYSROOT[system]
        system32 = root + r'\SYSTEM32'
        config = system32 + r'\CONFIG'
        drivers = system32 + r'\DRIVERS'
        fs = Fat16(disk)
        try:
            for parent, name in (('', root), (root, 'SYSTEM32'),
                                 (system32, 'CONFIG'), (system32, 'DRIVERS')):
                fs.add_folder(parent, name)
            fs.add_file(config, 'SYSTEM', tiny_hive(list_sig, default=2))
        finally:
            fs.close()

        rig.install_host(disk, system, host)
        fs = Fat16(disk, write=False)
        try:
            for name, data in images.items():
                assert fs.read_file(drivers + '\\' + name) == data, (system, name)
            hive = fs.read_file(config + r'\SYSTEM')
            fat_size = fs.spf * fs.bps
            assert fs.nfats == 2 and fs.read_at(fs.fat_off, fat_size) == fs.read_at(
                fs.fat_off + fat_size, fat_size), system
        finally:
            fs.close()
        assert checksum_ok(hive), system
        hv = Hive(hive)
        services = r'ControlSet002\Services'
        host_key = services + r'\WDMHOST'
        host_values = hv.values(hv.find(host_key))
        driver_values = hv.values(hv.find(host_key + r'\Drivers\rdcuxhci'))
        assert named(host_values, 'Start') == (REG_DWORD, 1), system
        assert named(host_values, 'ImagePath') == (
            REG_SZ, r'\SystemRoot\System32\drivers\WDMHOST.SYS'), system
        assert named(driver_values, 'ImagePath') == (
            REG_SZ, r'\SystemRoot\System32\drivers\rdcuxhci.sys'), system
        assert named(driver_values, 'HardwareIds') == (
            REG_MULTI_SZ, [r'PCI\CC_0C0330', r'USB\RDCUXHCI_ROOT_HUB', r'USB\CLASS_09']), system
        for name in ('atapi', 'Scsidisk', 'Atdisk'):
            service = hv.find(services + '\\' + name)
            assert named(hv.values(service), 'Start') == (REG_DWORD, 0), (system, name)
        disk.unlink()
    print('NT 3.51 and NT 4.0 observation hive and FAT16 read-back passed.')


def check_replay(work, windows, inventory, tree, debug):
    # A minimal MBR is enough to replay the disk identity check. FAT/hive
    # setup is exercised separately by check_disk_preparation.
    media = work / 'media'
    media.mkdir()
    rig.write_floppy(windows, media)
    vm, floppy = rig.session.rig.load_windows(windows)
    pkg = work / 'pkg'
    pkg.mkdir()
    (pkg / 'SHA256.TXT').write_bytes(b'')
    base = work / 'base.img'
    cases = (
        ('nt40', 'nt40', inventory, tree, None, False),
        ('nt351', 'nt351', inventory, tree, None, False),
        ('stopped-tree', 'nt40', inventory, tree.replace(b'0 started', b'0 stopped'),
         'inventory node', False),
        ('empty-inventory', 'nt40', b'H\t1\t0\t0\t0\r\n', b'', 'zero controllers', True),
    )
    for name, system, inv, host_tree, error, wdmhost_fault in cases:
        fixture = FIXTURES / system
        observed = {key: (fixture / f'convert-{key}.txt').read_bytes() for key in ('DISK', 'PLAN')}
        observed.update(INV=inv, TREE=host_tree, STATE=(FIXTURES / 'nt40/convert-STATE.txt').read_bytes(),
                        END=(rig.END + '\r\n').encode('ascii'))
        signature, sectors = {'nt40': (0x0a6b6b32, 1023057), 'nt351': (0xa86b6b46, 1022049)}[system]
        mbr = bytearray(512)
        mbr[446] = 0x80
        mbr[510:] = b'\x55\xaa'
        struct.pack_into('<I', mbr, 440, signature)
        struct.pack_into('<II', mbr, 454, 63, sectors)
        base.write_bytes(mbr)
        run = work / name
        args = argparse.Namespace(system=system, controller='xhci', windows=str(windows),
                                  media=str(media), base=str(base), pkg=str(pkg), host=str(pkg),
                                  probe='unused', qemu='unused', port=57000, trace='', run=str(run))

        def fake_start(number, command, ide, flop, wait):
            assert (number, command, ide, wait) == (0, r'a:\run.cmd', True, ('END.TXT', rig.END))
            cmd = rig.session.qemu_args(number, ide, flop)
            assert cmd[cmd.index('-machine') + 1] == 'pc,usb=off'
            assert cmd.count('qemu-xhci,id=x1,addr=0x5') == 1
            assert f'file={run / "sysdisk.img"},if=ide,index=0,format=raw' in cmd
            (run / 'debugcon-0.log').write_bytes(debug)
            return True

        with patch.object(rig.session, 'start', side_effect=fake_start) as start, \
             patch.object(rig.session.rig, 'load_windows', return_value=(vm, floppy)), \
             patch.object(floppy, 'get', side_effect=lambda _, key: observed[key.split('.')[0]]), \
             patch.object(rig, 'install_host', return_value=[]), patch.object(rig, 'stage_disk'):
            status = rig.run(args)
            start.assert_called_once()

        result = json.loads((run / 'result.json').read_text('ascii'))
        assert status == (0 if error is None else 2), result
        assert result['pass'] == (error is None) and result['controller_refusal'], result
        if error is None:
            assert result['inventory']['node'] == 0
        else:
            assert error in result['error'], result
        assert ('wdmhost_fault' in result) == wdmhost_fault, result
        assert base.read_bytes() == mbr
        assert (run / 'convert-INV.txt').read_bytes() == inv
        assert (run / 'convert-TREE.txt').read_bytes() == host_tree
        print(name + ' replay passed.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--work', required=True, type=Path, help='Existing directory for temporary files')
    parser.add_argument('--windows', type=Path, default=HERE.parents[2],
                        help='Root containing tests/guests/nt; defaults to this repository')
    args = parser.parse_args()
    capture = FIXTURES / 'nt40'
    inventory = (capture / 'convert-INV.txt').read_bytes()
    # HOSTCTL stdout adds a CR to each tree line ending.
    tree = (capture / 'convert-TREE.txt').read_bytes().replace(b'\r\n', b'\r\r\n')
    debug = (capture / 'debugcon-0.txt').read_bytes()
    with TemporaryDirectory(prefix='ntconvert-', dir=args.work.resolve()) as tmp:
        work = Path(tmp)
        check_parsers(work, inventory, tree, debug)
        check_disk_preparation(work)
        check_replay(work, args.windows.resolve(), inventory, tree, debug)
    print('Older NT observation self-tests passed.')


if __name__ == '__main__':
    main()
