"""SuperSpeed FAT32 copy fixture for the release install rigs."""
import hashlib
import os
from pathlib import Path
import re
import struct
import subprocess
import time

import qemuguest as q
from stress import load_disk

COPY_BYTES = 64 << 20
DEVICE = 'installuas'


def prepare(rig, source_dir):
    medium = Path(rig.medium)
    rig.uas_source = medium / source_dir / 'UAS64.BIN'
    with rig.uas_source.open('xb') as stream:
        for _ in range(COPY_BYTES >> 20):
            stream.write(os.urandom(1 << 20))
    rig.uas_disk = Path(rig.dir) / 'uas.qcow2'
    load_disk.create(rig.qimg, rig.uas_disk, {'UASGATE.ID': b'install UAS\r\n'})
    (medium / 'UASCOPY.VBS').write_bytes(Path(__file__).with_name('UASCOPY.VBS').read_bytes())


def attach(rig):
    q.qmp(rig.qmp, 'blockdev-add', {'driver': 'qcow2', 'node-name': DEVICE,
                                  'file': {'driver': 'file', 'filename': str(rig.uas_disk)}})
    q.qmp(rig.qmp, 'device_add', {'driver': 'usb-uas', 'id': DEVICE, 'bus': 'xh.0',
                                 'port': '2', 'serial': 'RDCUINSTALLUAS'})
    q.qmp(rig.qmp, 'device_add', {'driver': 'scsi-hd', 'id': 'installuasdisk',
                                 'bus': DEVICE + '.0', 'drive': DEVICE})
    q.qmp(rig.qmp, 'qom-set', {'path': '/machine/peripheral/' + DEVICE,
                             'property': 'attached', 'value': True})
    for _ in range(5):
        usb = q.hmp(rig.qmp, 'info usb')
        if superspeed(usb):
            (Path(rig.dir) / 'uas-usb.txt').write_text(usb, encoding='ascii', errors='replace')
            (Path(rig.dir) / 'uas-boot.txt').write_text(rig.boots[-1], encoding='ascii')
            return
        time.sleep(1)
    raise RuntimeError('install UAS fixture did not attach at SuperSpeed')


def superspeed(usb):
    return any(re.search(r'\bspeed\s*:?\s*5000(?:\.0+)?\s*mb', line, re.I)
               and line.rstrip().endswith('ID: ' + DEVICE) for line in usb.splitlines())


def fat32_copy_hash(raw):
    """Read UAS64.BIN back from the private FAT32 image made by load_disk."""
    with raw.open('rb') as disk:
        mbr = disk.read(512)
        if (mbr[510:] != b'\x55\xaa' or mbr[450] != 0x0c
                or struct.unpack_from('<I', mbr, 454)[0] != load_disk.START):
            raise ValueError('invalid install UAS fixture partition')
        disk.seek((load_disk.START + load_disk.RESERVED) * load_disk.SECTOR)
        fat = disk.read(load_disk.FAT_SECTORS * load_disk.SECTOR)

        def clusters(first):
            seen = set()
            while first < 0x0ffffff8:
                if not 2 <= first < load_disk.CLUSTERS + 2 or first in seen:
                    raise ValueError('invalid install UAS FAT32 chain')
                seen.add(first)
                lba = load_disk.DATA_START + (first - 2) * load_disk.SPC
                disk.seek(lba * load_disk.SECTOR)
                block = disk.read(load_disk.CLUSTER)
                if len(block) != load_disk.CLUSTER:
                    raise ValueError('truncated install UAS FAT32 cluster')
                yield block
                first = struct.unpack_from('<I', fat, first * 4)[0] & 0x0fffffff

        for directory in clusters(2):
            for offset in range(0, len(directory), 32):
                entry = directory[offset:offset + 32]
                if not entry[0]:
                    return None
                if entry[:11] == b'UAS64   BIN' and not entry[11] & 0x18:
                    high, = struct.unpack_from('<H', entry, 20)
                    low, size = struct.unpack_from('<HI', entry, 26)
                    if size != COPY_BYTES:
                        return None
                    digest = hashlib.sha256()
                    for block in clusters((high << 16) | low):
                        size -= len(block)
                        if size < 0:
                            return None
                        digest.update(block)
                    return digest.hexdigest() if size == 0 else None
    return None


def readback(rig):
    raw = rig.uas_disk.with_suffix('.raw')
    try:
        subprocess.run([rig.qimg, 'convert', '-O', 'raw', str(rig.uas_disk), str(raw)],
                       check=True, capture_output=True, timeout=180)
        return {'bytes': rig.uas_source.stat().st_size,
                'rand_sha256': q.sha256_file(rig.uas_source),
                'stick_readback_sha256': {'UAS64.BIN': fat32_copy_hash(raw)}}
    except (OSError, ValueError, struct.error, subprocess.SubprocessError) as error:
        # Keep the rig result so the judge can compare this with the guest claim.
        return {'error': str(error)}
    finally:
        raw.unlink(missing_ok=True)
